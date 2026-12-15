/*!
 * 空（スカイキューブ）のシェーダー。
 * sky.tkm（空のドーム）に、昼・朝焼け・夜 の3枚のキューブマップを時刻に応じた割合で混ぜて貼る。
 *
 * ポイント
 *  - 頂点シェーダーで z = w にして、深度を「一番奥（1.0）」に固定する。
 *    → ドームの大きさやカメラの far に関係なく、必ず「背景」になる。
 *  - キューブマップの引く向きは、ドームの頂点の「ワールド空間での向き」をそのまま使う。
 *  - α には「無限遠」を入れる（DoF が α を距離として読むため）。
 */

struct SPSIn
{
    float4 pos : SV_POSITION;
    float3 dir : TEXCOORD0;     // キューブマップを引く向き
};

#include "ModelVSCommon.h"

cbuffer SkyCb : register(b1)    // C++ の SkyCube::Cb と同じ順番・16バイト
{
    float wDay;
    float wSunrise;
    float wNight;
    float exposure;
};

TextureCube<float4> skyDay     : register(t10);
TextureCube<float4> skySunrise : register(t11);
TextureCube<float4> skyNight   : register(t12);
sampler Sampler : register(s0);

SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;

    float4 worldPos = CalcVertexPositionInWorldSpace(vsIn.pos, mWorldLocal, isUsePreComputedVertexBuffer);

    // 向き = 頂点の「回転だけ」をかけたもの（拡大・移動は向きに関係しない）
    psIn.dir = mul((float3x3)mWorldLocal, vsIn.pos.xyz);

    float4 p = mul(mView, worldPos);
    p = mul(mProj, p);
    p.z = p.w;                  // 深度を最奥に固定
    psIn.pos = p;
    return psIn;
}

float4 PSMain(SPSIn In) : SV_Target0
{
    float3 d = normalize(In.dir);
    float3 c = skyDay.Sample(Sampler, d).rgb * wDay
             + skySunrise.Sample(Sampler, d).rgb * wSunrise
             + skyNight.Sample(Sampler, d).rgb * wNight;
    return float4(c * exposure, 60000.0f);
}
