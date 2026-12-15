/*!
 * @brief	スプライトシェーダー�?
 */

cbuffer cb : register(b0){
	float4x4 mvp;		// モ�?ルビュープロジェクション行�??
	float4 mulColor;	// 乗算カラー。ピクセルシェーダーの出力結果に乗算されます�?
};
struct VSInput{
	float4 pos : POSITION;
	float2 uv  : TEXCOORD0;
};

struct PSInput{
	float4 pos : SV_POSITION;
	float2 uv  : TEXCOORD0;
};

Texture2D<float4> colorTexture : register(t0);
sampler Sampler : register(s0);

PSInput VSMain(VSInput In) 
{
	PSInput psIn;
	psIn.pos = mul( mvp, In.pos );
	psIn.uv = In.uv;
	return psIn;
}
float4 PSMain( PSInput In ) : SV_Target0
{
	return colorTexture.Sample(Sampler, In.uv) * mulColor;
}
float4 PSMainGamma( PSInput In ) : SV_Target0
{
	float4 color = colorTexture.Sample(Sampler, In.uv) * mulColor;
	color.xyz =  pow(max( color.xyz, 0.0001f ), 1.0f/2.2f);
	return color;
}

// Final copy to the screen: soft-shoulder tone mapping.
// Below 0.8 the color is untouched; above it, it rolls off smoothly toward 1.0 (no hard clipping of HDR).
float4 PSMainToneMap( PSInput In ) : SV_Target0
{
	float4 color = colorTexture.Sample(Sampler, In.uv) * mulColor;
	float3 over = max(color.xyz - 0.8f, 0.0f);
	color.xyz = min(color.xyz, 0.8f) + 0.2f * (1.0f - exp(-over / 0.2f));
	return color;
}
