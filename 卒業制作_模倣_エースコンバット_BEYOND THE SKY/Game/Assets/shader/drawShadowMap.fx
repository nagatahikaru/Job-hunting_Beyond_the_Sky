
// 影マップを描画するためのシェーダー。


struct SPSIn
{
    float4 pos : SV_POSITION; // Clip-space position.
    float4 posInLVP : TEXCOORD0; // ライトビュープロジェクション空間の座標
};



#include "ModelVSCommon.h"

SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;
    psIn.pos = CalcVertexPositionInWorldSpace(vsIn.pos, mWorldLocal, isUsePreComputedVertexBuffer);
    psIn.pos = mul(mView, psIn.pos);
    psIn.pos = mul(mProj, psIn.pos);
    // ライトカメラで描いているので、この pos がそのまま「ライトから見た座標」
    psIn.posInLVP = psIn.pos;
    return psIn;
    
}

//頂点シェーダーはmodel.fxと同じでいい（ModelVSCommon.hを参考に）。
//カメラとしてライトカメラが渡ってくるので、mView/mProjが勝手にライト視点になる
float4 PSMain(SPSIn psIn):SV_Target0
{
    //PSMainが返す値をガウシアンブラーに対応するためにz値を返すように変更
    //深度と深度の2乗を描く
    float z = psIn.posInLVP.z / psIn.posInLVP.w; //深度値   
    
    return float4(z, z * z, 0, 1);
}