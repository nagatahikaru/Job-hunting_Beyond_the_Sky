/*!
 * @brief  海面のシェーダー（SeaSurface が使う）。
 *
 * 海のモデルは四角い板 1 枚なので、形は動かさず、ピクセルごとの「法線」で波を描く。
 *   - 波：向きと波長の違う 6 本の正弦波を重ねる（深い海の速さ  ω = √(g·k) で進む）
 *   - 遠い所の細かい波は、ちらつかないように薄くする
 *   - 色：水の色（テクスチャを世界の座標でくり返し貼る）＋ 空の映り込み（フレネル）＋ 太陽のきらめき
 * 時間は LightCb の末尾の elapsedTime（C++ の LightData::time）で受け取る。
 */

////////////////////////////////////////////////
// ピクセルシェーダーへの入力（model.fx と同じ形）
////////////////////////////////////////////////
struct SPSIn
{
    float4 pos      : SV_POSITION;
    float3 normal   : NORMAL;
    float3 tangent  : TANGENT;
    float3 biNormal : BINORMAL;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
};

struct PointLight
{
    float3 position;
    float range;
    float3 color;
    float pad;
};

struct SpotLight
{
    float3 position;
    float range;
    float3 direction;
    float spotAngle;
    float3 color;
    float pad;
};

#include "ModelVSCommon.h"

Texture2D<float4> albedoTexture : register(t0);
sampler Sampler : register(s0);
Texture2D<float4> g_shadowMap : register(t10);

// C++ の SceneLight::LightData と同じ並び（model.fx と同じ。末尾に時間だけ増えている）
cbuffer LightCb : register(b1)
{
    float3 ambientLight;
    float3 ligDirection;
    float3 ligColor;
    float3 eyePos;
    float specPow;
    float4x4 mLVP;
    float shadowBias;
    PointLight ptLights[4];
    int numPtLights;
    SpotLight spotLights[4];
    int numSpotLights;
    float4 fogParam;      // xyz = 霧の色（＝空の色）、w = 霧の濃さ
    float elapsedTime;    // 経過時間（秒）。波を動かす
};

////////////////////////////////////////////////
// 波の表（調整はここ）
////////////////////////////////////////////////
static const int WAVE_COUNT = 6;
// xy = 進む向き（正規化する）、z = 波長（m）、w = 傾きの強さ（波の高さ × 2π / 波長）
static const float4 WAVES[WAVE_COUNT] = {
    float4( 1.00f,  0.30f, 1400.0f, 0.10f),   // うねり（高い所からも見える）
    float4(-0.40f,  1.00f,  620.0f, 0.10f),
    float4( 0.80f, -0.60f,  260.0f, 0.09f),
    float4(-0.90f, -0.30f,  110.0f, 0.08f),
    float4( 0.20f,  0.95f,   45.0f, 0.07f),
    float4( 0.60f,  0.80f,   18.0f, 0.06f),   // さざ波（低く飛ぶと見える）
};
// 波の大きさ・速さのむら（作業表 No.18）：同じ正弦波が並ぶと、規則正しすぎて作り物に見える。本物の海は
//   ・大きい波が何本か続いて、小さくなる（「うねりの群れ」）→ 場所と時間で、ゆっくり振幅を変える
//   ・波の頂上の線はまっすぐでない → 位相を、ゆっくりした模様で少しずらす
//   ・波ごとに速さが少しずつ違う → 周波数を、波ごとに少しずらす
static const float GROUP_SCALE = 6.0f;      // 振幅のむらの模様の大きさ（波長の何倍か）
static const float GROUP_MIN = 0.35f;       // むらでいちばん小さくなったときの振幅の割合（1 = むらなし）
static const float GROUP_DRIFT = 0.015f;    // むらの模様が、時間でずれていく速さ（模様の大きさ / 秒）
static const float WARP_SCALE = 3.0f;       // 頂上の線を曲げる模様の大きさ（波長の何倍か）
static const float WARP_AMOUNT = 0.35f;     // 曲げる量（周期の何割か）
static const float SPEED_JITTER = 0.08f;    // 波ごとの速さのずれ（±8%）
static const float GRAVITY = 9.8f;
static const float WAVE_FADE_PER_LENGTH = 50.0f;   // 波長 × この値の距離で、その波は見えなくなる（遠くのちらつき防止）
static const float PI2 = 6.2831853f;

static const float TEX_TILE_LARGE = 900.0f;   // 水の色のテクスチャを、この大きさ（m）でくり返す
static const float TEX_TILE_SMALL = 230.0f;
static const float SUN_GLINT_POW = 600.0f;     // 太陽のきらめきの鋭さ
static const float SUN_GLINT_STRENGTH = 4.0f;
static const float SHEEN_POW = 60.0f;          // きらめきの周りの、ぼんやりした照り返し
static const float SHEEN_STRENGTH = 0.15f;
static const float FOAM_STRENGTH = 0.25f;      // 波の頂上の白い泡
static const float FOAM_DISTANCE = 8000.0f;    // これより遠い泡は描かない

////////////////////////////////////////////////
// 頂点シェーダー（model.fx と同じ）
////////////////////////////////////////////////
SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;
    psIn.pos = CalcVertexPositionInWorldSpace(vsIn.pos, mWorldLocal, isUsePreComputedVertexBuffer);
    psIn.worldPos = psIn.pos.xyz;
    psIn.pos = mul(mView, psIn.pos);
    psIn.pos = mul(mProj, psIn.pos);
    CalcVertexNormalTangentBiNormalInWorldSpace(
        psIn.normal, psIn.tangent, psIn.biNormal, mWorldLocal,
        vsIn.normal, vsIn.tangent, vsIn.biNormal, isUsePreComputedVertexBuffer);
    psIn.uv = vsIn.uv;
    return psIn;
}

// 2D の値ノイズ（0〜1）。波のむらの模様に使う
float Hash2(float2 q)
{
    q = frac(q * float2(0.1031f, 0.1030f));
    q += dot(q, q.yx + 33.33f);
    return frac((q.x + q.y) * q.x);
}
float Noise2(float2 x)
{
    float2 i = floor(x);
    float2 f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(Hash2(i), Hash2(i + float2(1, 0)), f.x),
                lerp(Hash2(i + float2(0, 1)), Hash2(i + float2(1, 1)), f.x), f.y);
}

////////////////////////////////////////////////
// 波：位置 p（水平の xz）での、傾き（dh/dx, dh/dz）と、高さの割合（-1〜1、泡に使う）
////////////////////////////////////////////////
void SampleWaves(float2 p, float dist, out float2 slope, out float crest)
{
    slope = float2(0.0f, 0.0f);
    float height = 0.0f;
    float heightMax = 0.0001f;

    [unroll]
    for (int i = 0; i < WAVE_COUNT; i++) {
        const float2 dir = normalize(WAVES[i].xy);
        const float wavelength = WAVES[i].z;
        const float steep = WAVES[i].w;

        // 遠いほど細かい波を薄く（1 ピクセルより細かい波は、ちらつくだけ）
        const float fade = saturate(1.0f - dist / (wavelength * WAVE_FADE_PER_LENGTH));
        if (fade <= 0.0f) continue;

        // 進む速さ：深い海の波は、波長が長いほど速い（周波数 = √(g / (2π·波長))）。波ごとに少しずらす
        const float jitter = 1.0f + SPEED_JITTER * sin(i * 2.399f);
        const float freq = sqrt(GRAVITY / (PI2 * wavelength)) * jitter;

        // むら：振幅の群れ（場所と時間でゆっくり変わる）と、頂上の線の曲がり
        const float2 seed = float2(i * 17.3f, i * 9.1f);   // 波ごとに違う模様
        const float group = lerp(GROUP_MIN, 1.0f,
            Noise2(p / (wavelength * GROUP_SCALE) + seed + dir * (elapsedTime * GROUP_DRIFT)));
        const float warp = (Noise2(p / (wavelength * WARP_SCALE) + seed.yx) - 0.5f) * WARP_AMOUNT;

        // 位相は「何周目か」の小数部分で求める（遠くまで飛んでも、float の精度が落ちない）
        const float cycles = frac(dot(dir, p) / wavelength) - frac(elapsedTime * freq) + warp;
        const float phase = cycles * PI2;

        // h = A·sin(位相)、A = 傾き / 波数  →  傾き = steep·dir·cos(位相)（むらの分だけ、高さ・傾きを変える）
        slope += dir * (steep * group * cos(phase) * fade);
        const float amp = steep * group * wavelength / PI2 * fade;
        height += amp * sin(phase);
        heightMax += amp;
    }
    crest = height / heightMax;
}

// 太陽の影の明るさ（1 = 影なし、0.3 = 影の中）。model.fx の CalcShadow と同じ
float CalcShadow(float3 worldPos)
{
    float4 posInLVP = mul(mLVP, float4(worldPos, 1.0f));
    float2 shadowMapUV = posInLVP.xy / posInLVP.w;
    shadowMapUV *= float2(0.5f, -0.5f);
    shadowMapUV += 0.5f;
    float zInLVP = posInLVP.z / posInLVP.w;

    float probability = 1.0f;
    if (shadowMapUV.x > 0.0f && shadowMapUV.x < 1.0f
     && shadowMapUV.y > 0.0f && shadowMapUV.y < 1.0f)
    {
        float2 moments = g_shadowMap.SampleLevel(Sampler, shadowMapUV, 0).rg;
        float dispersion = max(moments.y - moments.x * moments.x, shadowBias);
        float lit = 1.0f;
        if (zInLVP > moments.x) {
            float d = zInLVP - moments.x;
            lit = dispersion / (dispersion + d * d);
        }
        probability = lerp(0.3f, 1.0f, lit);
    }
    return probability;
}

float3 ApplyFog(float3 color, float dist)
{
    float f = 1.0f - exp(-pow(dist * fogParam.w, 2.0f));
    return lerp(color, fogParam.xyz, saturate(f));
}

float4 PSMain(SPSIn In) : SV_Target0
{
    const float3 toEyeVec = eyePos - In.worldPos;
    const float dist = length(toEyeVec);
    const float3 toEye = toEyeVec / max(dist, 0.001f);
    const float2 p = In.worldPos.xz;

    // ---- 波の法線（海面は y が上の平面）----
    float2 slope;
    float crest;
    SampleWaves(p, dist, slope, crest);
    const float3 normal = normalize(float3(-slope.x, 1.0f, -slope.y));

    // ---- 水の色：元の大きな模様 ＋ 世界の座標でくり返し貼った細かい模様（流れて見える）----
    const float3 baseColor = albedoTexture.Sample(Sampler, In.uv).rgb;
    const float2 drift = float2(0.7f, 0.4f) * elapsedTime;   // 水面がゆっくり流れる（m/秒）
    const float3 tileA = albedoTexture.Sample(Sampler, (p + drift) / TEX_TILE_LARGE).rgb;
    const float3 tileB = albedoTexture.Sample(Sampler, float2(p.y - drift.y, -p.x + drift.x) / TEX_TILE_SMALL).rgb;
    const float3 waterColor = lerp(baseColor, (tileA + tileB) * 0.5f, 0.6f);

    // ---- 光 ----
    const float shadow = CalcShadow(In.worldPos);
    const float3 toLight = -ligDirection;
    const float sunUp = step(0.0f, toLight.y);                       // 太陽が水平線より下なら、きらめきなし
    const float diffuse = saturate(dot(normal, toLight));
    const float3 body = waterColor * (ambientLight + ligColor * diffuse * 0.8f * shadow);

    // 空の映り込み：真上から見ると水の色、浅い角度で見ると空の色（フレネル）
    const float fresnel = 0.02f + 0.98f * pow(1.0f - saturate(dot(normal, toEye)), 5.0f);
    const float3 skyColor = fogParam.xyz;

    // 太陽のきらめき（波の向きで、きらめく場所が細かく変わる）
    const float3 halfVec = normalize(toLight + toEye);
    const float nh = saturate(dot(normal, halfVec));
    const float3 glint = ligColor * (pow(nh, SUN_GLINT_POW) * SUN_GLINT_STRENGTH + pow(nh, SHEEN_POW) * SHEEN_STRENGTH) * shadow * sunUp;

    float3 color = lerp(body, skyColor, fresnel) + glint;

    // 波の頂上の泡（近くだけ）
    const float foam = saturate((crest - 0.55f) * 3.0f) * saturate(1.0f - dist / FOAM_DISTANCE);
    color = lerp(color, ambientLight + ligColor * 0.9f * shadow, foam * FOAM_STRENGTH);

    return float4(ApplyFog(color, dist), dist);   // alpha は距離（DoF が使う。model.fx と同じ）
}
