#include "stdafx.h"
#include "AutoPilot.h"
#include <cmath>
#include "EnemyPilot/AIPilot.h"
#include "../Aircraft.h"
#include "../../MathUtil.h"
#include "../../Terrain/GroundField.h"

namespace {
	const float CRUISE_THROTTLE = 0.65f;     // 巡航のスロットル（自機が何も押していないときと同じ）
	const float SAFE_CLEARANCE = 900.0f;     // 数秒先の地面まで、これだけ空ける（m）
	const float CLIMB_Y = 0.35f;             // 低いときに向ける、機首の上下（前方向の y。約 20 度）
	const float PITCH_GAIN = 3.0f;
}

FlightInput AutoPilot::Decide(const Aircraft& self, float dt)
{
	(void)dt;
	FlightInput in;
	const Vector3 fwd = self.GetForward();
	const Vector3 up = self.GetUp();

	// 水平に飛んだ先の地面が近いなら、上る
	Vector3 flat(fwd.x, 0.0f, fwd.z);
	if (flat.Length() < 0.01f) flat = Vector3::AxisZ;
	flat.Normalize();
	const bool low = GroundField::Get().MinClearanceAhead(self.GetPosition(), flat, self.GetSpeed()) < SAFE_CLEARANCE;

	in.roll = AIPilot::LevelRoll(self);
	// 背面の間は、ロールだけ（引くと地面へ向かうため）。+ のピッチ入力で機首が下がる
	const float weight = (up.y >= 0.0f) ? (std::max)(up.y, 0.5f) : 0.0f;
	in.pitch = util::ClampFloat((fwd.y - (low ? CLIMB_Y : 0.0f)) * PITCH_GAIN, -1.0f, 1.0f) * weight;
	const float throttle = low ? 1.0f : CRUISE_THROTTLE;
	in.throttle = util::ClampFloat((throttle - self.GetThrottle()) * 8.0f, -1.0f, 1.0f);
	return in;
}
