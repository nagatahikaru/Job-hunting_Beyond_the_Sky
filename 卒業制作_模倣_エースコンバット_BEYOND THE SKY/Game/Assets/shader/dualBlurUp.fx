/*!
 * @brief	ã‚¹ãƒ—ãƒ©ã‚¤ãƒˆã‚·ã‚§ãƒ¼ãƒ€ãƒ¼ã€?
 */

cbuffer cb : register(b0)
{
    float4x4 mvp; // ãƒ¢ãƒ?ãƒ«ãƒ“ãƒ¥ãƒ¼ãƒ—ãƒ­ã‚¸ã‚§ã‚¯ã‚·ãƒ§ãƒ³è¡Œå??
    float4 mulColor; // ä¹—ç®—ã‚«ãƒ©ãƒ¼ã€‚ãƒ”ã‚¯ã‚»ãƒ«ã‚·ã‚§ãƒ¼ãƒ€ãƒ¼ã®å‡ºåŠ›çµæœã«ä¹—ç®—ã•ã‚Œã¾ã™ã€?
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

Texture2D<float4> srcTexture : register(t0);

sampler Sampler : register(s0);

PSInput VSMain(VSInput In)
{
    PSInput psIn;
    psIn.pos = mul(mvp, In.pos);
    psIn.uv = In.uv;
    return psIn;
}

float4 PSMain(PSInput In) : SV_Target0
{
	// ‹¤’ÊF“ü—ÍƒeƒNƒXƒ`ƒƒ‚Ì”¼ƒsƒNƒZƒ‹•‚ğ‹‚ß‚é
    float2 size;
    srcTexture.GetDimensions(size.x, size.y);
    float2 o = 0.5f / size;
	// --- ƒAƒbƒvƒTƒ“ƒvƒ‹i8ƒ^ƒbƒvjF•HŒ`‚ÉL‚°‚È‚ª‚çŠg‘å ---
    float4 sum = 0;
    sum += srcTexture.Sample(Sampler, In.uv + float2(-o.x * 2.0f, 0));
    sum += srcTexture.Sample(Sampler, In.uv + float2(-o.x, o.y)) * 2.0f;
    sum += srcTexture.Sample(Sampler, In.uv + float2(0, o.y * 2.0f));
    sum += srcTexture.Sample(Sampler, In.uv + float2(o.x, o.y)) * 2.0f;
    sum += srcTexture.Sample(Sampler, In.uv + float2(o.x * 2.0f, 0));
    sum += srcTexture.Sample(Sampler, In.uv + float2(o.x, -o.y)) * 2.0f;
    sum += srcTexture.Sample(Sampler, In.uv + float2(0, -o.y * 2.0f));
    sum += srcTexture.Sample(Sampler, In.uv + float2(-o.x, -o.y)) * 2.0f;
    return sum / 12.0f;
}