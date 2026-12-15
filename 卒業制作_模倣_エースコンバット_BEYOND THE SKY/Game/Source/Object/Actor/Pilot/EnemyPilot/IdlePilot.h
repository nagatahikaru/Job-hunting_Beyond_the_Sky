#pragma once
#include "../IPilot.h"

// 何も操作しない（まっすぐ飛ぶだけ）。テスト用の的に使う
class IdlePilot : public IPilot
{
public:
    FlightInput Decide(const Aircraft& self, float dt) override { return FlightInput(); }
};