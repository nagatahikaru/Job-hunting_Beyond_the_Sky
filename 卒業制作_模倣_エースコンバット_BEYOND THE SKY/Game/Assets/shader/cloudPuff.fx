/*!
 * 雲の1個ぶん（ふわっとした半透明の球）のシェーダー。
 *  - 頂点シェーダー：球のモデルの「向き」だけ使い、大きさは cb の radius で決める
 *    （モデルの元の大きさに関係なく、半径 = radius の球になる）
 *  - ピクセルシェーダー：
 *      ・正面（視線と法線が平行）ほど濃く、ふちほど薄い → 輪郭がやわらかい
 *      ・ノイズでふちをもこもこさせる
 *      ・太陽側が明るく、反対側は環境光の色（時間帯で染まる）
 *      ・遠くは薄れて、霧の向こうに消える
 *  - α は「濃さ」。ブレンドは半透明（SrcAlpha / InvSrcAlpha）。メインRTの α（距離）は Material.cpp 側で守っている
 */

struct SPSIn
{
    float4 pos  : SV_POSITION;
    float3 n    : TEXCOORD0;    // 球の法線（中心から外向き）
    float3 wpos : TEXCOORD1;    // ワールド位置
};

#include "ModelVSCommon.h"

cbuffer CloudCb : register(b1)  // C++ の CloudRenderer::Cb と同じ順番・64バイト
{
    float3 toSun;   float opacity;
    float3 sunColor; float radius;
    float3 ambient;  float pad0;
    float3 camPos;   float fadeFar;
};

float Hash(float3 p)
{
    p = frac(p * 0.3183099f + 0.1f);
    p *= 17.0f;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// 値ノイズ（0〜1）
float ValueNoise(float3 x)
{
    float3 i = floor(x);
    float3 f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    float n000 = Hash(i + float3(0, 0, 0));
    float n100 = Hash(i + float3(1, 0, 0));
    float n010 = Hash(i + float3(0, 1, 0));
    float n110 = Hash(i + float3(1, 1, 0));
    float n001 = Hash(i + float3(0, 0, 1));
    float n101 = Hash(i + float3(1, 0, 1));
    float n011 = Hash(i + float3(0, 1, 1));
    float n111 = Hash(i + float3(1, 1, 1));
    return lerp(lerp(lerp(n000, n100, f.x), lerp(n010, n110, f.x), f.y),
                lerp(lerp(n001, n101, f.x), lerp(n011, n111, f.x), f.y), f.z);
}

SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;

    // 球の中心 = ワールド行列の平行移動。向き = 頂点位置に「回転だけ」かけたもの
    float3 center = float3(mWorldLocal[0][3], mWorldLocal[1][3], mWorldLocal[2][3]);
    float3 n = normalize(mul((float3x3)mWorldLocal, vsIn.pos.xyz));

    float3 wp = center + n * radius;        // 半径は cb の値で決める
    psIn.n = n;
    psIn.wpos = wp;
    psIn.pos = mul(mProj, mul(mView, float4(wp, 1.0f)));
    return psIn;
}

float4 PSMain(SPSIn In) : SV_Target0
{
    float3 n = normalize(In.n);
    float3 toCam = camPos - In.wpos;
    float dist = length(toCam);
    toCam /= max(dist, 0.0001f);

    // 表でも裏でも「正面ほど濃い」になるように絶対値
    float facing = abs(dot(n, toCam));
    float lump = ValueNoise(In.wpos * 0.004f) - 0.5f;               // ふちのもこもこ
    float a = smoothstep(0.05f, 0.8f, facing + lump * 0.6f) * opacity;

    // 遠くは薄れる
    a *= 1.0f - smoothstep(fadeFar * 0.6f, fadeFar, dist);

    // 明るさ：太陽側は日向の色、反対側は環境光ベースの影の色
    float l = saturate(dot(n, toSun) * 0.5f + 0.5f);
    l *= l;
    float3 shadowCol = ambient * 2.2f + 0.25f;
    float3 col = lerp(shadowCol, sunColor + 0.2f, l);

    return float4(col, a);
}
