/*!
 * @brief   Minimal model shader (STARTING POINT).
 *
 * Right now this only draws the albedo (base color) texture. There is NO lighting.
 * Your job is to add lighting here, step by step:
 *   1. ambient        (add a constant brightness)
 *   2. diffuse         (directional light + Lambert:  dot(normal, -lightDir))
 *   3. specular        (Phong / Blinn-Phong highlight)
 *   4. specular map    (control the highlight strength per-pixel with a texture)
 *   5. normal map      (per-pixel normals using the tangent space / TBN)
 *
 * See: 学習ガイド_自作レンダリングエンジン.md  (Phase 1)
 *
 * NOTE: To pass values (light direction/color, ambient, etc.) from C++ into this
 *       shader, add your own cbuffer here and fill it from a ConstantBuffer on the
 *       C++ side. The engine does NOT feed lighting data anymore (that used to be
 *       k2Engine's job, which you are now replacing).
 */

////////////////////////////////////////////////
// Pixel shader input.
////////////////////////////////////////////////
struct SPSIn
{
    float4 pos      : SV_POSITION;  // Clip-space position.
    float3 normal   : NORMAL;       // World-space normal.
    float3 tangent  : TANGENT;      // World-space tangent   (for normal mapping later).
    float3 biNormal : BINORMAL;     // World-space binormal  (for normal mapping later).
    float2 uv       : TEXCOORD0;    // UV.
    float3 worldPos : TEXCOORD1;    // World-space position  (for specular later).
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
    float spotAngle; // cos(spotAngle) で計算する
    float3 color;
    float pad;
};

///////////////////////////////////////
// Common vertex shader code.
// Provides: ModelCb(b0: mWorld/mView/mProj), SVSIn, bone matrices (t3),
//           and the entry points VSMain / VSMainSkin / VSMainInstancing, etc.
///////////////////////////////////////
#include "ModelVSCommon.h"

///////////////////////////////////////
// Shader resources.
// The tkm material binds the albedo texture to t0.
// (t1 = normal map, t2 = metallic/smooth — you can add them when you need them.)
///////////////////////////////////////
Texture2D<float4> albedoTexture : register(t0);
sampler Sampler : register(s0);

//model.fxのTexture2D宣言の近くに追加
cbuffer LightCb : register(b1)//b1＝拡張定数バッファーの届く場所
{
    float3 ambientLight;
    float3 ligDirection;    //追加(C++と同じ順番)
    float3 ligColor;        //追加
    float3 eyePos;
    float specPow;
    float4x4 mLVP; //ライトカメラの行列をC++から受け取る
    float shadowBias; //シャドウバイアス
    PointLight ptLights[4]; //点光源の配列
    int numPtLights; //点光源の数
    SpotLight spotLights[4]; //スポットライトの配列
    int numSpotLights; //スポットライトの数
    float4 fogParam;    // xyz = fog color, w = fog density (C++ fogColor / fogDensity)
    
};

//Texture2D宣言のところに追加
Texture2D<float4> specularMap : register(t2);//エンジンがt2に登録済み

Texture2D<float4> normalMap : register(t1); //エンジンがt1に登録済み

Texture2D<float4> g_shadowMap : register(t10); //ModelRender が t10 に繋いだシャドウマップ

////////////////////////////////////////////////
// Vertex shader core (called by the VSMain* entry points in ModelVSCommon.h).
////////////////////////////////////////////////
SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;

    // Local space -> world space.
    psIn.pos = CalcVertexPositionInWorldSpace(vsIn.pos, mWorldLocal, isUsePreComputedVertexBuffer);
    psIn.worldPos = psIn.pos;

    // World -> view -> projection (clip) space.
    psIn.pos = mul(mView, psIn.pos);
    psIn.pos = mul(mProj, psIn.pos);

    // World-space normal / tangent / binormal.
    CalcVertexNormalTangentBiNormalInWorldSpace(
        psIn.normal,
        psIn.tangent,
        psIn.biNormal,
        mWorldLocal,
        vsIn.normal,
        vsIn.tangent,
        vsIn.biNormal,
        isUsePreComputedVertexBuffer
    );

    psIn.uv = vsIn.uv;
    
    return psIn;
}


float4 CommonItems(SPSIn In, float shadow)
{
    float3 localNormal = normalMap.Sample(Sampler, In.uv).xyz;
    localNormal = (localNormal - 0.5f) * 2.0f; //色(0～1)→ベクトル(-1～+1)

    float3 normal = normalize(
        In.tangent * localNormal.x      //接線方向の成分
        + In.biNormal * localNormal.y   //従法線方向の成分
        + In.normal * localNormal.z); //元の法線方向の成分

    //補完で長さが縮むので必ず正規化
    float t = max(0.0f, dot(normal, -ligDirection)); //正面＝1、真横＝0、裏＝マイナス⇨0に切る
    float3 diffuse = ligColor * t;

    float3 refVec = reflect(ligDirection, normal); //反対ベクトル
    float3 toEye = normalize(eyePos - In.worldPos); //ピクセル→カメラの向き
    float t2 = pow(max(0.0f, dot(refVec, toEye)), specPow); //反射が目に向くほど１に近い
    float3 specular = ligColor * t2 * step(0.0001f, t); // 光が当たらない面（t=0）にはハイライトを出さない

    float4 albedoColor = albedoTexture.Sample(Sampler, In.uv);
    float specFactor = specularMap.Sample(Sampler, In.uv).r;
    specular *= specFactor;

    float3 lig = ambientLight + (diffuse + specular) * shadow; // 影は太陽光（拡散＋ハイライト）だけ暗くする（環境光は残る） //３つの要素が揃った！

    for (int i = 0;i<numPtLights; i++)
    {
        float3 ptLigDir = normalize(In.worldPos - ptLights[i].position); //ライト→ピクセルの向き（毎ピクセル違う！）
        float ptDistance = length(In.worldPos - ptLights[i].position); //ライト→ピクセルの距離（毎ピクセル違う！）
    
    //距離減衰：近い＝1、範囲の端＝0
        float affect = saturate(1.0f - ptDistance / ptLights[i].range); //saturateで0～1に制限
        affect = pow(affect, 3.0f); //距離減衰を強める（3乗）
    
        float ptT = max(0.0f, dot(normal, -ptLigDir)); //正面＝1、真横＝0、裏＝マイナス⇨0に切る
        float3 ptDiffuse = ptLights[i].color * ptT * affect;
    
        lig += ptDiffuse; //点光源の拡散光を加える
    }
    
    for (int i = 0; i < numSpotLights; i++)
    {
    // ① ライト → ピクセルの向きと距離（点光源と同じ）
        float3 toPixel = normalize(In.worldPos - spotLights[i].position); //ライト→ピクセルの向き（毎ピクセル違う！）
        float spDist = length(In.worldPos - spotLights[i].position); //ライト→ピクセルの距離（毎ピクセル違う！）

    // ② 距離による減衰（5-1 と同じ）
        float distAffect = saturate(1.0f - spDist / spotLights[i].range); //saturateで0～1に制限
        distAffect = pow(distAffect, 3.0f); //距離減衰を強める（3乗）
    // ③ 角度による減衰（スポットライトで増える部分）
        float3 spDir = normalize(spotLights[i].direction); // 向きを必ず正規化
        float cosTheta = dot( toPixel, spDir); // 2つの向きの内積
        float angle = acos(clamp(cosTheta, -1.0f, 1.0f)); // 内積から角度（ラジアン）へ
        float angleAffect = saturate(1.0f - angle / radians(spotLights[i].spotAngle)); // 範囲外は0、中心ほど1

    // ④ ランバート反射（点光源と同じ）
        float t = max(0.0f, dot(normal, -toPixel)); //正面＝1、真横＝0、裏＝マイナス⇨0に切る

    // ⑤ 全部を掛け合わせて、lig に足す
        lig += spotLights[i].color * t * distAffect * angleAffect;
    }
    albedoColor.xyz *= lig; //素材の色×光

    return albedoColor;
}


////////////////////////////////////////////////
// Pixel shader.
// For now: just output the albedo texture. Add your lighting here.
////////////////////////////////////////////////
// Distance fog (exp2): almost no effect when near, rises quickly when far.
float3 ApplyFog(float3 color, float dist)
{
    float f = 1.0f - exp(-pow(dist * fogParam.w, 2.0f));
    return lerp(color, fogParam.xyz, saturate(f));
}

float4 PSMain(SPSIn In) : SV_Target0
{
   
    float4 finalColor = CommonItems(In, 1.0f);
    

    
    float dist = length(In.worldPos - eyePos);
    return float4(ApplyFog(finalColor.xyz, dist), dist);   // alpha keeps the raw distance (DoF uses it)
}

// 太陽の影の明るさ係数（1 = 影なし、0.3 = 影の中）
float CalcShadow(SPSIn In)
{
    float4 posInLVP = mul(mLVP, float4(In.worldPos, 1.0f)); // ライトカメラから見た位置へ変換

    float2 shadowMapUV = posInLVP.xy / posInLVP.w;          // -1〜+1 の範囲に
    shadowMapUV *= float2(0.5f, -0.5f);
    shadowMapUV += 0.5f;                                    // 0〜1 の UV に変換（Y は上下反転）
    float zInLVP = posInLVP.z / posInLVP.w;                 // ライトから見た「自分」の深度

    float probability = 1.0f;                               // シャドウマップの外は、影なし
    if (shadowMapUV.x > 0.0f && shadowMapUV.x < 1.0f
     && shadowMapUV.y > 0.0f && shadowMapUV.y < 1.0f)
    {
        float Intensityoftheshadow = 0.3f;
        // r = 深度, g = 深度の2乗（1回の読みで両方取る。分岐した中でも安全な SampleLevel）
        float2 moments = g_shadowMap.SampleLevel(Sampler, shadowMapUV, 0).rg;
        float M1 = moments.x;
        float M2 = moments.y;
        float dispersion = max(M2 - M1 * M1, shadowBias);
        float Lightprobability = 1.0f;
        if (zInLVP > M1)
        {
            Lightprobability = dispersion / (dispersion + (zInLVP - M1) * (zInLVP - M1));
        }
        probability = lerp(Intensityoftheshadow, 1.0f, Lightprobability);
    }
    return probability;
}

float4 PSMainShadowReciever(SPSIn In) : SV_Target0
{
    float shadow = CalcShadow(In);
    float4 finalColor = CommonItems(In, shadow);

    float dist = length(In.worldPos - eyePos);
    return float4(ApplyFog(finalColor.xyz, dist), dist);   // alpha keeps the raw distance (DoF uses it)
}

/*
    //float isInShadow = 0;
       // 【Step 2-2 まで】黒が描いてあるかを見ていた
        float3 shadow = g_shadowMap.Sample(Sampler, shadowMapUV).xyz;
        finalColor.xyz *= shadow;
        // 【Step 2-3 から】深度を比較する
        float zInLVP = posInLVP.z / posInLVP.w; // ライトから見た「自分」の深度        
        // 【Step 2-4】ソフトシャドウ化のために、周囲のピクセルもサンプリングする:PCF
        for (int i = -1; i <= 1; i++)
        {
            for (int j = -1; j <= 1; j++)
            {
                float Shadowresolution = 1024.0f; // シャドウマップの解像度
                float2 offsetUV = float2(i / Shadowresolution, j / Shadowresolution) + shadowMapUV;
                offsetUV = clamp(offsetUV, 0.0f, 1.0f);
                float zInShadowMap = g_shadowMap.Sample(Sampler, offsetUV).r; // 「ライトに一番近い面」の深度      
                if (zInLVP > zInShadowMap + 0.001f)   // ← +0.001f がシャドウバイアス（下の⚠参照）
                {
                    // 自分より手前に何かある ＝ 遮られている ＝ 影の中
                    isInShadow++;
                }
            }
        }
        // 影の濃さを決める
        float Intensityoftheshadow =0.3f;        
        isInShadow = isInShadow / 9;
        float Proportionofshadow = lerp(1.0f, Intensityoftheshadow, isInShadow); // 影の濃さを 0〜1 に変換)      
        finalColor.xyz *= Proportionofshadow; // 影の濃さ（Phase 4 で imgui スライダーにする候補
*/

//　⚠シャドウアクネ： バイアス（上の +0.001f）を入れないと、 
//　モデルの表面に縞模様の影が出ます。
//　（深度の誤差で「 自分が自分を遮っている」と誤判定される）。 
//　逆にバイアスを大きくしすぎると影がずれて足元から浮きます
//　（ピーターパン現象）。 ちょうどいい値を探してください——
//　この調整は Phase4で imguiのスライダーを付けると劇的に楽になります。

