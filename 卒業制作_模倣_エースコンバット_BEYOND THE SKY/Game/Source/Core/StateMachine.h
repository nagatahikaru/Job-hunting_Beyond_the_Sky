#pragma once
#include <memory>

/// <summary>
/// ステートパターンの「状態の入れ替え」を引き受ける共通部品。
/// 画面の流れ（GameLoop）・対戦の流れ（Game）・自機（PlayerPilot）・AI（AIPilot）が、すべてこれを使う。
/// State には Enter(Owner&) / Exit(Owner&) が必要。
/// 切り替えは Request で頼み、Apply で実行する（Update の途中で、実行中の状態が消えないように）。
/// </summary>
/// <typeparam name="Owner">状態を持つ側（AIPilot など）。</typeparam>
/// <typeparam name="Id">状態の名前（enum class）。</typeparam>
/// <typeparam name="State">状態の基底クラス。</typeparam>
template <class Owner, class Id, class State>
class StateMachine
{
public:
    /// <summary>状態の名前から、状態のクラスを作る関数の型。</summary>
    typedef std::unique_ptr<State>(*Factory)(Id);

    /// <summary>最初の状態に入る。</summary>
    void Start(Owner& owner, Id first, Factory make)
    {
        m_id = first;
        m_pending = first;
        m_has = false;
        m_time = 0.0f;
        m_state = make(first);
        m_state->Enter(owner);
    }

    /// <summary>今の状態にいる時間を進める。毎フレーム 1 回。</summary>
    void Tick(float dt) { m_time += dt; }

    /// <summary>次の状態を頼む。実際の切り替えは Apply で行われる。</summary>
    void Request(Id id) { m_pending = id; m_has = true; }

    /// <summary>頼まれていれば切り替える：Exit → 新しい状態を作る → Enter。</summary>
    void Apply(Owner& owner, Factory make)
    {
        if (!m_has) return;
        m_has = false;
        if (m_pending == m_id) return;
        m_state->Exit(owner);
        m_state = make(m_pending);        // 古い状態は、ここで消える（Update の外なので安全）
        m_id = m_pending;
        m_time = 0.0f;
        m_state->Enter(owner);
    }

    /// <summary>今の状態。</summary>
    State* Current() const { return m_state.get(); }
    /// <summary>今の状態の名前。</summary>
    Id CurrentId() const { return m_id; }
    /// <summary>今の状態に入ってからの時間（秒）。</summary>
    float Time() const { return m_time; }

private:
    std::unique_ptr<State> m_state;
    Id    m_id = Id();
    Id    m_pending = Id();
    bool  m_has = false;
    float m_time = 0.0f;
};
