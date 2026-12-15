#pragma once

/// <summary>
/// メニューの上下左右（作業表 No.30）。押した瞬間に 1 回、そのまま長押しすると、少し待ってから次々に送る。
/// 十字キーと左スティックのどちらでも動かせる（キーボードは十字キーと同じキー）。
/// 毎フレーム Update を 1 回呼んでから、Fired で「いま 1 つ動かすか」を調べる。
/// </summary>
/// <example>
/// m_repeat.Update(dt);
/// if (m_repeat.Fired(MenuRepeat::Down)) MoveSelection(1);
/// if (m_repeat.Fired(MenuRepeat::Up))   MoveSelection(-1);
/// </example>
class MenuRepeat
{
public:
	enum Dir { Up, Down, Left, Right, COUNT };

	static constexpr float FIRST_DELAY = 0.40f;   // 押してから、連続で送り始めるまで（秒）
	static constexpr float INTERVAL = 0.09f;      // 連続で送る間隔（秒）
	static constexpr float STICK_ON = 0.6f;       // スティックをこれ以上倒したら、押したことにする

	/// <summary>入力を読む。毎フレーム 1 回。</summary>
	void Update(float dt)
	{
		for (int d = 0; d < COUNT; d++) {
			const bool held = IsHeld(static_cast<Dir>(d));
			m_fired[d] = false;
			if (held && !m_held[d]) {           // 押した瞬間
				m_fired[d] = true;
				m_timer[d] = FIRST_DELAY;
			}
			else if (held) {                    // 押し続けている
				m_timer[d] -= dt;
				if (m_timer[d] <= 0.0f) {
					m_fired[d] = true;
					m_timer[d] += INTERVAL;
				}
			}
			m_held[d] = held;
		}
	}

	/// <summary>このフレームで、その向きに 1 つ動かすか。</summary>
	bool Fired(Dir d) const { return m_fired[d]; }

	/// <summary>押しっぱなしの状態を忘れる（画面を切り替えた直後に、前の画面の長押しで勝手に動かないように）。</summary>
	void Reset()
	{
		for (int d = 0; d < COUNT; d++) { m_held[d] = true; m_fired[d] = false; m_timer[d] = FIRST_DELAY; }
	}

private:
	static bool IsHeld(Dir d)
	{
		switch (d) {
		case Up:    return g_pad[0]->IsPress(enButtonUp)    || g_pad[0]->GetLStickYF() > STICK_ON;
		case Down:  return g_pad[0]->IsPress(enButtonDown)  || g_pad[0]->GetLStickYF() < -STICK_ON;
		case Left:  return g_pad[0]->IsPress(enButtonLeft)  || g_pad[0]->GetLStickXF() < -STICK_ON;
		case Right: return g_pad[0]->IsPress(enButtonRight) || g_pad[0]->GetLStickXF() > STICK_ON;
		default:    return false;
		}
	}

	bool  m_held[COUNT] = {};
	bool  m_fired[COUNT] = {};
	float m_timer[COUNT] = {};
};
