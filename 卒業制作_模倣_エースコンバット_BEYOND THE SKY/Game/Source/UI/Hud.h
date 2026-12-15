#pragma once
#include <vector>
#include <cstdio>
#include "UIManager.h"
#include "../Object/Actor/Aircraft.h"
#include "../Object/PauseFlag.h"
#include "DamageNumbers/DamageNumbers.h"
#include "ThreatIndicator/ThreatIndicator.h"
#include "TargetMarkers/TargetMarkers.h"
#include "WeaponDiagram/WeaponDiagram.h"

/// <summary>
/// ゲーム中の HUD（画面に重ねる計器）。
/// 中央：照準／左右：速度・高度／左下：機体の耐久／右下：ミサイル残数／左上：残りの敵
/// 上：天候の警告（雲の中・着氷）／敵：ロックオンの枠（ロックが進むと縮み、完了で赤く点滅）
/// </summary>
/// <example>
/// // Game::Start で m_hud.Init();
/// // Game::Render で m_hud.Update(m_player, dt); m_hud.Draw();
/// </example>
//   中央：照準   左右：速度・高度   左下：機体の耐久   右下：ミサイル残数   左上：残りの敵
//   上：天候の警告（雲の中／着氷）   敵：ロックオンの枠（ロックが進むと枠が縮んで、完了で赤く点滅）
// 使い方：Init() を一度 → 毎フレーム Update(プレイヤー, dt) → Draw()
//   ※ Update は「全オブジェクトの更新が終わったあと」（Render の中）で呼ぶ。
//      カメラが動いたあとの行列で敵の画面上の位置を出さないと、枠が 1 フレーム遅れてずれる
class Hud
{
public:
	/// <summary>計器の部品を作る。シーンの開始時に 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>
	/// 表示する値を更新する。全オブジェクトの更新が終わったあと（Render の中）で呼ぶ。
	/// カメラが動いたあとの行列で敵の画面上の位置を出さないと、ロックの枠が 1 フレーム遅れてずれる。
	/// </summary>
	/// <param name="p">プレイヤーの機体。nullptr や撃墜済みなら、計器をすべて隠す。</param>
	/// <param name="dt">経過秒。</param>
	void Update(const Aircraft* p, float dt);

	/// <summary>描画を予約する。Update のあとに毎フレーム 1 回。</summary>
	void Draw() { m_ui.Draw(); }

	/// <summary>目的の文字を変える（チュートリアルなど）。Init のあとに呼ぶ。</summary>
	/// <param name="objectiveEn">左上に出す目的。</param>
	/// <param name="bannerEn">戦闘の始めに、MISSION START の下に出す文字。</param>
	/// <remarks>英語と日本語の両方を渡す（言語を切り替えたら、すぐ書き直す。作業表 No.23）。</remarks>
	void SetObjective(const wchar_t* objectiveEn, const wchar_t* objectiveJa, const wchar_t* bannerEn, const wchar_t* bannerJa)
	{
		m_objEn = objectiveEn; m_objJa = objectiveJa; m_bannerEn = bannerEn; m_bannerJa = bannerJa;
		m_lang = -1;   // 次の Update で、いまの言語の文字を入れる
	}
	/// <summary>地面が近いときの警告の高さ（m）を変える。市街地戦は低く飛ぶので、低くする（作業表 No.41）。</summary>
	void SetGroundWarning(float warn, float danger) { m_groundWarn = warn; m_groundDanger = danger; }
	/// <summary>作戦空域の様子を渡す（0 = 中、1 = 境目に近い、2 = 外。seconds は外にいられる残りの秒）。Game が毎フレーム。</summary>
	void SetAreaState(int state, float seconds) { m_areaState = state; m_areaSeconds = seconds; }

	/// <summary>
	/// 敵が落ちた。画面の中央に「DESTROYED」（味方が落としたなら「ENEMY DOWN」）と残りの敵の数を、少しの間出す（作業表 No.8）。
	/// Game が、撃墜の記録（Aircraft::TakeDowned）を受け取ったときに呼ぶ。
	/// </summary>
	/// <param name="byPlayer">自機が落としたか。</param>
	void OnEnemyDowned(bool byPlayer);

private:
	static constexpr int ROW_COUNT = 7;   // 右下の武器の表の行の数（HP・FLR・ミサイル 4 種・GUN）

	static constexpr int MAX_LOCK_BOXES = 4;   // 同時に出せるロックの枠の数（WeaponSpec の weapons::MAX_LOCKS と同じ）

	// 敵のいる画面上の位置に、ロックの枠を出す（MLM なら、捉えている全員に）
	void UpdateLock(const Aircraft& p);
	// i 番目のロックの枠を出す。画面に出せたら true
	bool DrawLockBox(const Aircraft& p, int i, float& outX, float& outY, float& outHalf, Vector4& outColor);

	void HideLock();

	// 戦闘の始めの「MISSION START ／ 目的」を、数秒だけ出して消す
	void UpdateBanner(bool alive, float dt);

	// 警告（ミサイルに狙われている・地面が近い・高すぎる）
	void UpdateWarnings(const Aircraft& p);
	/// <summary>右下の武器の表（GUN・ミサイル・FLR・HP）を書き直す。</summary>
	void UpdateWeaponTable(const Aircraft& p);
	/// <summary>細い線の四角の枠を作る（計器の部品に入れる）。</summary>
	void AddFrame(float cx, float cy, float w, float h, const Vector4& color);

	// 「プレイヤーがいる間だけ出す」要素を覚えておく
	void Add(ui::UIElement* e) { m_base.push_back(e); }
	ui::UIText* AddText(const wchar_t* text, float x, float y, float scale, const Vector4& color, float pivotX);

	ui::UIManager m_ui;
	std::vector<ui::UIElement*> m_base;
	ui::UIText* m_speed = nullptr;       // 速度（照準の左の枠の中）
	ui::UIText* m_throttle = nullptr;    // エンジンをふかしている割合（速度の枠の下）
	ui::UIText* m_alt = nullptr;
	ui::UIText* m_rowName[ROW_COUNT] = {};   // 右下の表：名前（左そろえ）
	ui::UIText* m_rowValue[ROW_COUNT] = {};  // 右下の表：数（右そろえ）
	ui::UIText* m_rowSelect = nullptr;       // いま選んでいるミサイルの行の「>」
	ui::UIText* m_objective = nullptr;   // 左上：目的（DESTROY ALL ENEMIES）
	ui::UIText* m_enemy = nullptr;       // その下：残りの敵（REMAINING 2 / 3）
	ui::UIText* m_bannerTitle = nullptr; // 戦闘の始めに数秒だけ出す「MISSION START」
	ui::UIText* m_bannerSub = nullptr;   // その下の目的
	// 目的の文字（英語・日本語）。言語を切り替えたら書き直す
	const wchar_t* m_objEn = L"OBJECTIVE: DESTROY ALL ENEMIES";
	const wchar_t* m_objJa = L"目標：敵をすべて撃墜";
	const wchar_t* m_bannerEn = L"DESTROY ALL ENEMY AIRCRAFT";
	const wchar_t* m_bannerJa = L"敵機をすべて撃墜せよ";
	int m_lang = -1;                     // 文字を書いたときの言語
	float m_bannerTime = 0.0f;           // 戦闘が始まってからの時間（ポーズ中は進まない）
	int   m_enemyTotal = 0;              // 敵の最初の数（見えた中でいちばん多かった数）
	ui::UIText* m_cloudText = nullptr;
	ui::UIText* m_icingText = nullptr;
	ui::UIText* m_lockDist = nullptr;
	ui::UIText* m_lockText = nullptr;
	ui::UIRect* m_hpFill = nullptr;      // 右下の表の HP の棒
	ui::UIRect* m_hpBack = nullptr;      // その下地
	ui::UIRect* m_groundTint = nullptr;   // 地面が近いときの、画面全体の薄赤
	ui::UIText* m_missileAlert = nullptr;
	ui::UIText* m_groundAlert = nullptr;
	ui::UIText* m_areaText = nullptr;       // 作戦空域の警告・外にいるときの数え下げ（照準の下）
	int   m_areaState = 0;
	float m_areaSeconds = 0.0f;
	ui::UIText* m_engineText = nullptr;     // エンジンの着氷（ICING / FROZEN）
	ui::UIRect* m_lockBar[MAX_LOCK_BOXES][4] = {};   // [何番目のロック][上・下・左・右の線]
	DamageNumbers m_damage;                          // 当たったときのダメージの数字（設定で ON・OFF）
	ThreatIndicator m_threat;                        // 攻撃が来る方向の赤い矢印（ミサイル・当たった方向）
	WeaponDiagram m_weaponDiagram;                   // 武装の図解（右下。作業表 No.37）
	TargetMarkers m_markers;                         // 敵の印（画面の中は枠と距離、外は縁の矢印）
	ui::UIText* m_weaponPop = nullptr;   // 武器を切り替えた瞬間に、照準の下に出す名前
	ui::UIText* m_weaponPopJp = nullptr; // その下の、日本語の短い説明
	float m_weaponPopTimer = 0.0f;
	int   m_lastWeapon = -1;             // 前のフレームの武器の種類（-1 = まだ見ていない）
	ui::UIText* m_killTitle = nullptr;   // 撃墜の「DESTROYED」
	ui::UIText* m_killSub = nullptr;     // その下の「2 ENEMIES REMAINING」
	float m_killTimer = 0.0f;            // 撃墜の表示を出している残りの秒
	void UpdateKill(bool alive, float dt);
	float m_groundWarn = 1800.0f;        // これより地面が近いと ALTITUDE LOW（ふつうは Altitude.h の GROUND_WARN）
	float m_groundDanger = 800.0f;       // これより近いと PULL UP（GROUND_DANGER）
	float m_time = 0.0f;
};
