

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

Texture2D<float4> colorTexture : register(t0);
sampler Sampler : register(s0);
Texture2D<float4> mainTexture : register(t0); // ��������Łiw = �����j
Texture2D<float4> bokeTexture : register(t1); // �{�P��

PSInput VSMain(VSInput In)
{
    PSInput psIn;
    psIn.pos = mul(mvp, In.pos);
    psIn.uv = In.uv;
    return psIn;
}

cbuffer DofCb : register(b1)
{
    float focusDistance;
    float focusRange;
    float2 pad;
};

float4 PSMain(PSInput In) : SV_Target0
{
    float4 sharp = mainTexture.Sample(Sampler, In.uv);
    float3 boke = bokeTexture.Sample(Sampler, In.uv).xyz;
    float rate = saturate(abs(sharp.w - focusDistance) / focusRange);
    return float4(lerp(sharp.xyz, boke, rate), 1.0f);
}