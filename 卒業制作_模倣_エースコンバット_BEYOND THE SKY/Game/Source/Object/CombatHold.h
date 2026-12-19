#pragma once

/// <summary>
/// 「まだ戦わない」の旗（作りは PauseFlag と同じ）。離陸の間だけ Game が立てる。
/// 立っている間、AI は敵を探さず持ち場を回り、船は対空ミサイルを撃たない。動きそのものは止めない。
/// </summary>
namespace combathold
{
	inline bool& Flag() { static bool f = false; return f; }
	inline bool IsHeld() { return Flag(); }
	inline void Set(bool held) { Flag() = held; }
}
