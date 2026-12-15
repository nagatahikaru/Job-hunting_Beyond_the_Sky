// MissionArea.h
// 作戦空域（ミッションの有効範囲）。真ん中からの水平の距離（円）で決める。
//   ・Game が、地形を作ったあとに Set する（チュートリアルは Clear のまま＝範囲なし）
//   ・自機の警告・数え下げは Game、敵・味方の AI は AIPilot、船は ShipFleet、レーダーの円は Minimap が、ここを見る
// どこからでも読めるように、ポーズの旗（PauseFlag.h）と同じく、関数だけの小さな窓口にした。
#pragma once
#include <cmath>

namespace missionarea {

	struct State {
		bool  active = false;
		float x = 0.0f, z = 0.0f;   // 真ん中（ワールドの x, z）
		float radius = 0.0f;        // 半径（m）
	};
	inline State& Data() { static State s; return s; }

	/// <summary>作戦空域を決める（真ん中と半径）。</summary>
	inline void Set(float x, float z, float radius) { State& s = Data(); s.active = true; s.x = x; s.z = z; s.radius = radius; }
	/// <summary>作戦空域を無くす（チュートリアル・戦闘の終わり）。</summary>
	inline void Clear() { Data().active = false; }

	inline bool  Active()  { return Data().active; }
	inline float CenterX() { return Data().x; }
	inline float CenterZ() { return Data().z; }
	inline float Radius()  { return Data().radius; }

	/// <summary>真ん中からの水平の距離。</summary>
	inline float Distance(float x, float z) { const float dx = x - Data().x, dz = z - Data().z; return std::sqrt(dx * dx + dz * dz); }
	/// <summary>境目までの残りの距離（m）。外にいれば負。範囲が無いときは、とても大きな値。</summary>
	inline float Margin(float x, float z) { return Active() ? Radius() - Distance(x, z) : 1.0e9f; }
}
