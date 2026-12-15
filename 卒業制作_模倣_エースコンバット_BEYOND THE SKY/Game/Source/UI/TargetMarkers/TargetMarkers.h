#pragma once
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 敵の印（作業表 No.7）。遠くの敵は小さな点にしか見えないので、HUD で場所を知らせる。
///   ・画面の中の敵：赤い四角の枠と、その下に距離（「2.4 km」）
///   ・画面の外（横・後ろ）の敵：画面の縁に、そちらを向いた赤い矢印と距離
/// 近い敵ほど、枠・矢印を濃くする。ロックの枠（Hud）は、この上に重なる。
/// Hud が持ち、Hud::Update の中で毎フレーム呼ぶ（カメラが動いたあとの行列を使うため）。
/// </summary>
/// <example>
/// m_markers.Init(m_ui);               // Hud::Init
/// m_markers.Update(p, alive);         // Hud::Update
/// </example>
class TargetMarkers
{
public:
	/// <summary>印の部品を作る。Hud::Init の中で 1 回だけ呼ぶ。</summary>
	void Init(ui::UIManager& ui);

	/// <summary>印を、敵のいる場所に置く。</summary>
	/// <param name="p">自機。</param>
	/// <param name="show">出すか（自機が生きていて、ポーズ中でないとき true）。</param>
	void Update(const Aircraft* p, bool show);

private:
	static constexpr int MAX_MARKS = 12;   // 同時に出す印の数（近い順）

	struct Mark
	{
		ui::UIRect* box[4] = {};       // 画面の中：四角の枠（上・下・左・右）
		ui::UIRect* arrow[2] = {};     // 画面の外：くの字の矢印
		ui::UIText* dist = nullptr;    // 距離
	};

	void Hide(Mark& m);

	Mark m_marks[MAX_MARKS];
};
