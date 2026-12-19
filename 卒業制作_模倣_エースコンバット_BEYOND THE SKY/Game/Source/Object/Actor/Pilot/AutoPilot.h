#pragma once
#include "IPilot.h"

/// <summary>
/// 自動操縦。翼を水平にして、地面をよけながらまっすぐ飛ぶだけ。撃たない。パッドも見ない。
/// 最後の敵を落としたあとの演出の間、自機を PlayerPilot から持ち替える（Aircraft::SetPilot）。
/// </summary>
class AutoPilot : public IPilot
{
public:
	FlightInput Decide(const Aircraft& self, float dt) override;
};
