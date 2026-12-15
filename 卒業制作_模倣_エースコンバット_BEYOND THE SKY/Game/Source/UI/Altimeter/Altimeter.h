#pragma once
#include <vector>
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 高度計（画面の右。縦に流れる目盛り）。現在の高度が中央に来るように、横線の目盛りが上下に流れる。
/// 100m ごとの短い線、500m ごとの長い線＋数字。地面の高さ（赤）と、エンジンが凍る高度（黄）の印も出す。
/// 自機が生きていて、ポーズ中でないときだけ出す（Hud と同じ判定）。
/// </summary>
/// <example>
/// // Game::Start で m_altimeter.Init();
/// // Game::Render で m_altimeter.Update(m_player, dt); m_altimeter.Draw();
/// </example>
class Altimeter
{
public:
	/// <summary>線と文字を作る。印の内容は、Altimeter.cpp の表で決める。シーンの開始時に 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>目盛りの位置・文字・印を更新する。毎フレーム 1 回。</summary>
	void Update(const Aircraft* p, float dt);

	/// <summary>描画を予約する。Update のあとに毎フレーム 1 回。</summary>
	void Draw() { m_ui.Draw(); }

private:
	ui::UIManager m_ui;
	std::vector<ui::UIElement*> m_base;   // 常に出す部品（縦線・中央の印）
	std::vector<ui::UIRect*> m_ticks;     // 目盛りの線（使い回す）
	std::vector<ui::UIText*> m_labels;    // 500m ごとの数字（使い回す）
	std::vector<ui::UIRect*> m_marks;     // 印の線（表と同じ順）
};
