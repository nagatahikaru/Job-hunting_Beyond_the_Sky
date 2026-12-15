#pragma once

/// <summary>
/// 海面（高さ 0 m）。波打つ専用のシェーダー（Assets/shader/sea.fx）で描く。Terrain が持つ。
/// 海のモデルは四角い板 1 枚なので、形は動かさず、ピクセルごとの光の当たり方で波を見せる。
/// 波を動かす時間は、SceneLight の LightData::time で shader に渡す（Update で進める）。
/// </summary>
class SeaSurface
{
public:
	/// <summary>モデルとシェーダーを用意する。</summary>
	/// <param name="scale">海の板の大きさの倍率（モデルの元の大きさ × scale）。</param>
	void Init(float scale);

	/// <summary>波の時間を進める。毎フレーム 1 回呼ぶ（ポーズ中は止まる）。</summary>
	void Update(float dt);

	/// <summary>描画を頼む（実際の描画は RenderingEngine がまとめて行う）。</summary>
	void Draw();

private:
	Model m_model;
	Vector3 m_scale = Vector3::One;
	bool m_inited = false;
};
