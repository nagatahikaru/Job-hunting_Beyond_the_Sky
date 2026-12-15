#pragma once
#include <vector>
#include "../UIManager.h"

class Aircraft;

/// <summary>点の種類（色と大きさは、Minimap.cpp の表で決める）。</summary>
enum class MinimapBlip { Enemy, Ally, MissileAlly, MissileEnemy, COUNT };

/// <summary>
/// ミニマップ（レーダー）。自機を中心に、機首が上になるように、近くの機体とミサイルを点で出す。
/// 敵＝赤、味方＝青、ミサイル＝黄（自機を狙う敵のミサイルは赤く点滅）、自機＝白。
/// 範囲の外にいるものは、円の縁に薄く出す。掃引線が通ったあとの点が、一瞬明るくなる。
/// </summary>
/// <example>
/// // Game::Start で m_minimap.Init();
/// // Game::Render で m_minimap.Update(m_player, dt); m_minimap.Draw();
/// </example>
class Minimap
{
public:
	/// <summary>部品（背景・掃引線・点の置き場・自機）を作る。シーンの開始時に 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>点の位置と色を更新する。p が nullptr・撃墜済み・ポーズ中なら、すべて隠す。毎フレーム 1 回。</summary>
	void Update(const Aircraft* p, float dt);

	/// <summary>描画を予約する。Update のあとに毎フレーム 1 回。</summary>
	void Draw() { m_ui.Draw(); }

private:
	void SetupFrame(const Aircraft& p);
	void UpdateSweep(float dt);
	void UpdateAircraft(const Aircraft& p);
	void UpdateMissiles(const Aircraft& p);

	/// <summary>点を 1 つ置く。target はワールドの位置、flash が true なら点滅、sweepFade が true なら掃引線で明るさが変わる。</summary>
	void PlaceBlip(ui::UIRect* blip, MinimapBlip kind, const Vector3& target, bool flash, bool sweepFade);

	/// <summary>プールの from 番目から後ろを、すべて隠す。</summary>
	void HideFrom(std::vector<ui::UIRect*>& pool, size_t from);

	ui::UIManager m_ui;
	std::vector<ui::UIElement*> m_base;       // 「自機が生きている間だけ出す」部品（背景・掃引線・自機）
	std::vector<ui::UIRect*> m_aircraftPool;  // 機体の点（使い回す）
	std::vector<ui::UIRect*> m_missilePool;   // ミサイルの点（使い回す）
	std::vector<ui::UIRect*> m_areaDots;      // 作戦空域の円（点を並べて描く）
	void UpdateArea();                        // 作戦空域の円の点を、自機から見た位置に置く
	ui::UIRect* m_sweep = nullptr;
	ui::UIText* m_rangeText = nullptr;   // いまの範囲（RANGE 12 km など）
	ui::UIText* m_rangePop = nullptr;    // 切り替えた瞬間に、円の上に大きく出す「RADAR RANGE 40 km」
	float m_popTimer = 0.0f;             // 「RADAR RANGE」を出している残りの秒
	int m_rangeIndex = 0;                // いまの範囲の番号（Minimap.cpp の RANGES の何番目か）

	// このフレームの、自機の位置と向き（水平）
	Vector3 m_origin = Vector3::Zero;
	Vector3 m_fwd = Vector3::AxisZ;
	Vector3 m_right = Vector3::AxisX;
	Vector3 m_lastForward = Vector3::AxisZ;   // 真上・真下を向いたとき用
	float m_selfY = 0.0f;
	float m_sweepDeg = 0.0f;   // 掃引線の角度（上から時計まわり）
	float m_time = 0.0f;
};
