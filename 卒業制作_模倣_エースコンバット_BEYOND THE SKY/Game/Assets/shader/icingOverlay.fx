/*!
 * 着氷の画面エフェクト。画面のふちから凍っていき、着氷が進むほど中心に向かって広がる。
 *  - 凍る範囲 = 「中心からの距離」 + 「ノイズ」 が、着氷の量で決まるしきい値を超えたところ
 *  - 色は白〜薄い水色。結晶っぽいすじ（ridged noise）を足して、霜の模様にする
 *  - α ブレンドで画面に重ねる
 */

cbuffer cb : register(b0) {
    float4x4 mvp;
    float4 mulColor;
};

cbuffer IcingCb : register(b1)   // C++ の IcingCb と同じ並び（16バイト）
{
    float icing;
    float aspect;
    float2 pad;
};

struct VSInput { float4 pos : POSITION; float2 uv : TEXCOORD0; };
struct PSInput { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };

Texture2D<float4> colorTexture : register(t0);   // 使わない（スプライトに1枚必要なので置いてあるだけ）
sampler Sampler : register(s0);

PSInput VSMain(VSInput In)
{
    PSInput o;
    o.pos = mul(mvp, In.pos);
    o.uv = In.uv;
    return o;
}

float Hash(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float ValueNoise(float2 x)
{
    float2 i = floor(x);
    float2 f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x),
                lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
}

float4 PSMain(PSInput In) : SV_Target0
{
    // 中心からの距離（画面のかたち＝楕円のまま。四辺とも同じ幅で凍る）
    float2 c = (In.uv - 0.5f) * 2.0f;
    float r = length(c);
    float edge = smoothstep(0.25f, 1.0f, r);

    // 霜の模様：細かいノイズと、すじ状のノイズを重ねる
    float n = ValueNoise(In.uv * 14.0f) * 0.6f + ValueNoise(In.uv * 38.0f) * 0.4f;
    float ridged = 1.0f - abs(2.0f * ValueNoise(In.uv * 22.0f + 7.3f) - 1.0f);

    float v = edge + (n - 0.5f) * 0.55f;
    float threshold = 1.0f - icing * 0.9f;              // 着氷が進むほど、しきい値が下がって広がる
    float frost = smoothstep(threshold, threshold + 0.2f, v);

    float3 col = lerp(float3(0.78f, 0.88f, 0.97f), float3(1.0f, 1.0f, 1.0f), ridged);
    float a = frost * (0.55f + 0.35f * ridged);
    return float4(col, saturate(a));
}
