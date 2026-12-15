#pragma once
#include "../../Object/Terrain/Terrain.h"

class VisualManager;

/// <summary>
/// ミッション選択の後ろに出す、ステージの空撮。選んでいるミッションの地形を、カメラが上空からぐるっと回って見せる。
/// どこで戦うのか（海・山・街）を、出撃の前に見られるようにするため。
///   ・地形は 4 種類とも、最初にまとめて読み込んでおく（カーソルを動かすたびに読み込むと、引っかかるため）。
///     見た目だけで、当たり判定の表は作らない（Terrain::InitPreview）。
///   ・カメラは、陸の真ん中のまわりを、陸の広さに合わせた半径と高さで回る。地形が変わると、なめらかに次の場所へ移る。
/// 作る・片付けるのは GameLoop のミッション選択の状態（片付けは、DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
/// <example>
/// // ミッション選択で、選んでいる行が変わったら
/// preview->Show(missions::Get(category, index).terrain);
/// </example>
class StagePreview : public IGameObject
{
public:
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>見せる地形を変える。Start の前に呼んでもよい（Start で反映する）。
	/// Start のあとは、すぐには変えず、いまの地形を暗くしてから入れ替え、明るくして見せる（BackFade）。</summary>
	void Show(TerrainType type);

	/// <summary>地形を入れ替えるときの暗さ（0 = 見えている、1 = 真っ暗）。UI が、後ろに黒い幕を掛けるのに使う。</summary>
	float BackFade() const { return m_fade; }
	/// <summary>空と雲を片付ける。DeleteGO の前に 1 回呼ぶ。</summary>
	void Cleanup();

private:
	static const int TYPE_COUNT = 6;   // TerrainType の数

	void UpdateCamera(float dt, bool snap);
	void UpdateFade(float dt);          // 暗くする → 入れ替える → 明るくする

	Terrain m_stage[TYPE_COUNT];        // 地形ごとに 1 つ（TerrainType の順）
	VisualManager* m_visual = nullptr;
	TerrainType m_type = TerrainType::Sea;
	TerrainType m_pending = TerrainType::Sea;   // 次に見せる地形（暗くなりきったら入れ替える）
	bool  m_hasPending = false;         // 入れ替えを待っているか
	float m_fade = 0.0f;                // 暗さ（0〜1）
	bool  m_ready = false;              // Start が終わったか
	bool  m_snap = true;                // 次のカメラ更新で、目標の位置へ一気に置く（最初の 1 回）
	float m_angle = 0.0f;               // カメラが回った角度（ラジアン）
	float m_bobTime = 0.0f;             // 高さの上下に使う秒
	Vector3 m_camPos = Vector3::Zero;   // いまのカメラの位置（目標へなめらかに近づく）
	Vector3 m_camLook = Vector3::Zero;  // いま見ている場所
};
