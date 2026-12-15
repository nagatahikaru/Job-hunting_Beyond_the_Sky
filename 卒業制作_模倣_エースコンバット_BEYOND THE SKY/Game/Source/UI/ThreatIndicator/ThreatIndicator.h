#pragma once
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 攻撃が来る方向を、照準のまわりの赤い矢印（くの字）で知らせる（作業表 No.6）。
///   ・自分を追ってくるミサイル：近いほど大きく・速く点滅する。ミサイルが消えるまで出し続ける
///   ・当たった（撃たれた）方向：撃ってきた機体がいた方向に、HIT_SHOW 秒だけ出して薄れていく
/// 矢印は、カメラから見た向きを画面に写して、楕円の上に置く（後ろから来るなら、画面の下側に出る）。
/// Hud が持ち、Hud::Update の中で毎フレーム呼ぶ。
/// </summary>
/// <example>
/// m_threat.Init(m_ui);                 // Hud::Init
/// m_threat.Update(p, alive, dt);       // Hud::Update（p は自機。alive が false なら全部隠す）
/// </example>
class ThreatIndicator
{
public:
	/// <summary>矢印の部品を作る。Hud::Init の中で 1 回だけ呼ぶ。</summary>
	void Init(ui::UIManager& ui);

	/// <summary>矢印の場所と濃さを決める。カメラが動いたあと（Hud::Update の中）で呼ぶ。</summary>
	/// <param name="p">自機。</param>
	/// <param name="show">出すか（自機が生きていて、ポーズ中でないとき true）。</param>
	/// <param name="dt">経過秒。</param>
	void Update(const Aircraft* p, bool show, float dt);

	/// <summary>
	/// くの字の矢印（線 2 本）を、tip を先にして dirDeg の向き（画面の右が 0 度、反時計まわり）に置く。
	/// 敵の印（TargetMarkers）の、画面の外の矢印でも使う。
	/// </summary>
	static void PlaceChevron(ui::UIRect* bars[2], const Vector2& tip, float dirDeg, float size, float alpha);
	/// <summary>world の場所 from が、カメラから見て画面のどちら向きにあるか（度。画面の右が 0、上が 90）。</summary>
	static float ScreenDirectionDeg(const Vector3& from);

private:
	static constexpr int MAX_ARROWS = 6;   // 同時に出せる矢印の数（ミサイル 5 本 ＋ 当たった方向 1 本）

	struct Arrow
	{
		ui::UIRect* bar[2] = {};   // くの字の 2 本の線
	};

	// 矢印 1 本を、world の場所 from の方向に出す。size は大きさの倍率、alpha は濃さ
	void Place(Arrow& a, const Vector3& from, float size, float alpha);
	void Hide(Arrow& a);

	Arrow m_arrows[MAX_ARROWS];
	ui::UIRect* m_edge[8] = {};    // 当たったときに赤く光る、画面の縁（上・下・左・右 × 外側の濃い帯・内側の薄い帯）（作業表 No.10）
	float m_edgeTimer = 0.0f;      // 縁を光らせている残りの秒
	float m_soundCooldown = 0.0f;  // 次に当たった音を鳴らせるまでの秒
	ui::UIRect* m_warnEdge[8] = {};   // ミサイルが来る側の画面の端を、赤く脈打たせる帯（上・下・左・右 × 2 段。作業表 No.33）
	int   m_lastHitCount = 0;      // 前のフレームの、自機が当たった回数（増えたら、当たった方向を出す）
	float m_hitTimer = 0.0f;       // 当たった方向を出している残りの秒
	Vector3 m_hitFrom = Vector3::Zero;
	float m_time = 0.0f;           // 点滅に使う
	bool  m_started = false;       // 当たった回数を、一度でも読んだか（最初の値を「増えた」と見ないため）
};
