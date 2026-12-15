/*!
 * 雨の画面エフェクト。細い縦のすじが、斜めに落ちていく。
 *  - 画面を縦の「列」に区切り、列ごとに乱数で 落ちる速さ・位置・降る/降らない を決める
 *  - 3 層（細かく遅い → 太く速い）を重ねて、奥行きを出す
 *  - すじの先頭が明るく、尾が薄くなる
 *  - 雨の強さ（intensity）で、降る列の割合と濃さが変わる
 */

cbuffer cb : register(b0) {
    float4x4 mvp;
    float4 mulColor;
};

cbuffer RainCb : register(b1)   // C++ の RainCb と同じ並び（16バイト）
{
    float intensity;
    float time;
    float aspect;
    float pad;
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

float Hash11(float p)
{
    p = frac(p * 0.1031f);
    p *= p + 33.33f;
    p *= p + p;
    return frac(p);
}

float4 PSMain(PSInput In) : SV_Target0
{
    float a = 0.0f;

    [unroll]
    for (int layer = 0; layer < 3; layer++) {
        float columns = 70.0f + layer * 45.0f;               // 奥の層ほど細かい
        float x = (In.uv.x + In.uv.y * 0.10f) * aspect * columns;   // 斜めに傾ける
        float id = floor(x);
        float fx = frac(x);

        float rnd = Hash11(id + layer * 131.0f);
        float rnd2 = Hash11(id * 1.7f + layer * 53.0f);

        float present = step(1.0f - intensity * 0.6f, rnd2);   // 雨が強いほど、降る列が増える
        float speed = 1.2f + rnd * 0.8f + layer * 0.7f;
        float y = In.uv.y * (1.5f + layer * 0.5f) - time * speed + rnd * 10.0f;   // 下へ落ちる
        float fy = frac(y);

        float tail = saturate(1.0f - fy / 0.18f);                     // 先頭が濃く、尾が薄い
        float width = 1.0f - smoothstep(0.0f, 0.10f + layer * 0.03f, abs(fx - 0.5f));

        a += width * tail * present * (0.55f - layer * 0.1f);
    }

    return float4(0.85f, 0.90f, 1.0f, saturate(a) * intensity * 0.6f);
}
