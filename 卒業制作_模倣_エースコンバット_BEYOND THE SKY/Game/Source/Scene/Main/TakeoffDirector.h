#pragma once
#include "../../UI/TakeoffUI/TakeoffUI.h"

class Aircraft;
class AirBase;
class EventCamera;
class PlayerCamera;
class RadioManager;

/// <summary>
/// 出撃の演出の進行役。誘導路を走る（自動・3 カット）→ 管制塔の声で操縦を渡す → 滑走路を走って離陸（プレイヤー）→ 上昇
/// → 画面を暗くして、基地の世界から作戦の空（airStart）へ移す → 明るくして終わり。
/// Game が持ち、流れが Takeoff の間だけ Update を呼ぶ。終わったら Game が戦闘（Playing）へ進める。
/// </summary>
/// <example>
/// m_takeoff.Begin(player, &base, playerCamera, eventCamera, &radio, airStart, skipTaxi);   // 戦闘が始まるとき
/// m_takeoff.Update(dt);                                                          // 毎フレーム
/// if (m_takeoff.IsDone()) RequestFlow(GameFlowId::Playing);
/// </example>
class TakeoffDirector
{
public:
	/// <summary>案内の UI を作る（ロードのとき）。</summary>
	void Init() { m_ui.Init(); }
	/// <param name="airStart">作戦の空の、出撃の場所（暗い間に、ここへ移す）。</param>
	/// <param name="skipTaxi">true なら、滑走路の端から始める（やり直しのとき）。</param>
	void Begin(Aircraft* player, const AirBase* base, PlayerCamera* playerCamera, EventCamera* eventCamera, RadioManager* radio, const Vector3& airStart, bool skipTaxi);
	void Update(float dt);
	/// <summary>案内を描く。show = false（ポーズ中など）なら隠す。</summary>
	void Draw(bool show, float dt);
	bool IsDone() const { return m_phase == Phase::Done; }
	/// <summary>まだ基地の世界にいるか（Game は、その間だけ基地を描き、作戦の陸を隠す）。</summary>
	bool InBase() const { return m_inBase; }

private:
	enum class Phase
	{
		Idle,
		Taxi,    // 自動で、滑走路の端まで走る
		Roll,    // プレイヤーが、滑走路を走る
		Climb,   // 浮いた。決まった高さまで上る
		FadeOut, // 暗くする。暗くなったら、作戦の空へ移す
		FadeIn,  // 明るくする
		Done,
	};
	void StartCut(int cut);
	void PlaceOnPath(int cut, float t);   // 道の上の、t（0〜1）の場所に置く
	void HandOver();                      // 操縦を渡す
	void MoveToMission();                 // 暗い間に、作戦の空へ移す

	Phase m_phase = Phase::Idle;
	int   m_cut = 0;
	float m_time = 0.0f;                  // いまのカット・段階の秒
	float m_total = 0.0f;                 // 始まってからの秒
	bool  m_saidClear = false;
	bool  m_saidRotate = false;
	bool  m_inBase = false;
	Vector3 m_airStart = Vector3::Zero;

	Aircraft* m_player = nullptr;
	const AirBase* m_base = nullptr;
	PlayerCamera* m_playerCamera = nullptr;
	EventCamera* m_eventCamera = nullptr;
	RadioManager* m_radio = nullptr;
	TakeoffUI m_ui;
};
