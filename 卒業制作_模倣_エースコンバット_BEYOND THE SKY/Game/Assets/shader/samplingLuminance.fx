

/*!
 * @brief	スプライトシェーダー�?
 */

cbuffer cb : register(b0)
{
    float4x4 mvp; // モ�?ルビュープロジェクション行�??
    float4 mulColor; // 乗算カラー。ピクセルシェーダーの出力結果に乗算されます�?
};
struct VSInput
{
    float4 pos : POSITION;
    float2 uv : TEXCOORD0;
};

struct PSInput
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

Texture2D<float4> mainTexture : register(t0);

sampler Sampler : register(s0);

cbuffer BloomCb : register(b1)
{
    float threshold;
    float3 pen;
};   // imgui �œ�����

PSInput VSMain(VSInput In)
{
    PSInput psIn;
    psIn.pos = mul(mvp, In.pos);
    psIn.uv = In.uv;
    return psIn;
}

float4 PSMain(PSInput In) : SV_Target0
{
    float4 color = mainTexture.Sample(Sampler, In.uv);
    float t = dot(color.xyz, float3(0.2125f, 0.7154f, 0.0721f)); // �P�x�i���邳�j���v�Z
    // soft threshold: ramps from 0 to full over 0.5 above the threshold (no hard edge)
    float w = saturate((t - threshold) / 0.5f);
    return float4(color.xyz * w, 1.0f);   // alpha = 1 (do not carry the distance alpha)
}
