/*!
 * パーティクル用のシェーダー（球をインスタンス描画して、ふわっとした粒にする）
 *  - 球のモデル 1 個を、パーティクルの数だけ描く（SV_InstanceID で、何番目の粒かを知る）
 *  - 粒ごとのデータ（位置・半径・色）は、構造化バッファ（t10）から読む
 *  - 頂点シェーダー：球の向き（法線）だけ使い、位置と大きさは粒のデータで決める
 *  - 煙（PSMainSmoke）  ：半透明。ふちが薄く、太陽側が明るい。もこもこのノイズ入り
 *  - 光（PSMainGlow）   ：加算。中心が明るい。HDR の値（1 を超える色）をそのまま足して、ブルームで光らせる
 *  ※ α チャンネルは 0 を返す（加算）か、Material.cpp 側で守っている（半透明）ので、メイン RT の距離は壊れない
 */

// ---- モデル共通の定数バッファ（ModelVSCommon.h と同じ並び。自己完結させるため、ここに書く）----
cbuffer ModelCb : register(b0)
{
    float4x4 mWorld;
    float4x4 mView;
    float4x4 mProj;
};

struct SVSIn
{
    float4 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float3 tangent : TANGENT;
    float3 biNormal : BINORMAL;
    int4  Indices : BLENDINDICES0;
    float4 Weights : BLENDWEIGHT0;
};

struct SPSIn
{
    float4 pos   : SV_POSITION;
    float3 n     : TEXCOORD0;    // 球の法線（中心から外向き）
    float3 wpos  : TEXCOORD1;
    float4 color : TEXCOORD2;
};

// ---- パーティクル ----
cbuffer ParticleCb : register(b1)   // C++ の ParticleSystem::Cb と同じ並び（64バイト）
{
    float3 camPos;   float pad0;
    float3 toSun;    float pad1;
    float3 sunColor; float pad2;
    float3 ambient;  float pad3;
};

struct Particle
{
    float4 posSize;    // xyz = 位置、w = 半径
    float4 color;      // rgb = 色（光は 1 を超えてよい）、a = 濃さ
};
StructuredBuffer<Particle> g_particles : register(t10);

float Hash(float3 p)
{
    p = frac(p * 0.3183099f + 0.1f);
    p *= 17.0f;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float ValueNoise(float3 x)
{
    float3 i = floor(x);
    float3 f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(lerp(Hash(i + float3(0, 0, 0)), Hash(i + float3(1, 0, 0)), f.x),
                     lerp(Hash(i + float3(0, 1, 0)), Hash(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(Hash(i + float3(0, 0, 1)), Hash(i + float3(1, 0, 1)), f.x),
                     lerp(Hash(i + float3(0, 1, 1)), Hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
}

SPSIn VSMainParticle(SVSIn vsIn, uint instanceID : SV_InstanceID)
{
    Particle p = g_particles[instanceID];

    float3 n = normalize(vsIn.pos.xyz);                 // 球は原点中心なので、頂点位置がそのまま向き
    float3 wp = p.posSize.xyz + n * p.posSize.w;        // 粒の位置 + 向き × 半径

    SPSIn o;
    o.n = n;
    o.wpos = wp;
    o.color = p.color;
    o.pos = mul(mProj, mul(mView, float4(wp, 1.0f)));
    return o;
}

float4 PSMainSmoke(SPSIn In) : SV_Target0
{
    float3 n = normalize(In.n);
    float3 v = normalize(camPos - In.wpos);
    float facing = abs(dot(n, v));

    float lump = ValueNoise(In.wpos * 0.06f) - 0.5f;          // もこもこ
    float a = smoothstep(0.0f, 0.75f, facing + lump * 0.5f) * In.color.a;

    float l = saturate(dot(n, toSun) * 0.5f + 0.5f);
    float3 lit = lerp(ambient * 2.0f + 0.2f, sunColor + 0.2f, l * l);   // 太陽側が明るい
    return float4(In.color.rgb * lit, a);
}

float4 PSMainGlow(SPSIn In) : SV_Target0
{
    float3 n = normalize(In.n);
    float3 v = normalize(camPos - In.wpos);
    float facing = abs(dot(n, v));
    float a = pow(facing, 1.5f) * In.color.a;                  // 中心ほど明るい
    return float4(In.color.rgb * a, 0.0f);                     // 加算。α は 0（メイン RT の距離を壊さない）
}
