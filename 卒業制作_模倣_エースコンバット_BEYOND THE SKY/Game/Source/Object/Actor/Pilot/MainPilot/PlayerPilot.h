// PlayerPilot.h
#pragma once
#include "../IPilot.h"
#include "../StateMachine.h"

class PlayerPilot;

/// <summary>自機パイロットの状態の名前。</summary>
enum class PlayerStateId
{
    Flying,    // 通常の操縦
    Warning,   // 自分を狙うミサイルが近い（警報音と画面の点滅を出す）
};

/// <summary>
/// 自機パイロットの状態（ステートパターンの「状態」）。AIState と同じ形。
/// 新しい状態を足すときは、これを継承して、PlayerStateId と PlayerPilot.cpp の MakeState に足す。
/// ※ 撃墜されると機体ごと消えるので、「撃墜」や「観戦」は Game 側の流れ（GameState）で扱う。
/// </summary>
class PlayerState
{
public:
    virtual ~PlayerState() {}
    virtual void Enter(PlayerPilot& pilot) { (void)pilot; }
    virtual FlightInput Update(PlayerPilot& pilot, const Aircraft& self, float dt) = 0;
    virtual void Exit(PlayerPilot& pilot) { (void)pilot; }
};

/// <summary>
/// 自機のパイロット。パッドの入力を操縦入力に変えるのは変わらず、
/// 状態（Flying / Warning）ごとに、音や画面の演出を外から出す。
/// </summary>
class PlayerPilot : public IPilot
{
public:
    PlayerPilot();
    ~PlayerPilot() override;

    FlightInput Decide(const Aircraft& self, float dt) override;

    /// <summary>次の状態を頼む（Update が終わったあとに切り替わる）。</summary>
    void RequestState(PlayerStateId id) { m_fsm.Request(id); }
    /// <summary>今の状態。</summary>
    PlayerStateId CurrentState() const { return m_fsm.CurrentId(); }
    /// <summary>今の状態に入ってからの時間（秒）。</summary>
    float StateTime() const { return m_fsm.Time(); }

    /// <summary>パッドの入力を、操縦入力に変える（どの状態でも共通）。</summary>
    FlightInput ReadPad() const;

private:
    StateMachine<PlayerPilot, PlayerStateId, PlayerState> m_fsm;
    bool m_flareComboPrev = false;   // 前のフレームに、左右のスティックを両方押し込んでいたか（押した瞬間だけフレアを出すため）
};
