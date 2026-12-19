#include "stdafx.h"
#include "ShipFleet.h"
#include <deque>
#include <cmath>
#include "Aircraft.h"
#include "ShipHull.h"
#include "../Terrain/GroundField.h"
#include "../../Mission/MissionArea.h"

namespace {
	// ---- 陣形と針路（演習の単縦陣・ジグザグ航行） ----
	const float SPACING = shiphull::SPACING;  // 船の前後の間隔（m）。SpawnShips の並べ方と同じ
	const float TRAIL_STEP = 20.0f;          // 先頭の通った跡を、何 m ごとに記録するか
	const float AIM_AHEAD = 300.0f;          // 後続は、持ち場より少し先の跡へ舵を向ける（跡からずれにくくする）
	const float ZIG_ANGLE_DEG = 25.0f;       // ジグザグで、基準の針路から左右へ振る角度
	const float ZIG_PERIOD = 40.0f;          // ジグザグを切り替える間隔（秒）
	const float MISSION_AREA_MARGIN = 1500.0f;   // 作戦空域の境目まで、これより近ければ、真ん中へ向け直す
	const float AREA_RADIUS = 6000.0f;       // 演習の海域の半径。外へ出そうなら、真ん中へ向け直す
	const float LAND_LOOKAHEAD = 2000.0f;    // この距離だけ先に陸があれば、真ん中へ向け直す
	const float LAND_CHECK_RADIUS = 800.0f;  // 陸を調べる広さ
	const float COURSE_CHECK = 5.0f;         // 海域・陸を調べる間隔（秒。毎フレームだと針路がぶれる）
	const float PI = 3.14159265f;

	// 艦隊の状態（.cpp の中だけ）
	std::vector<Aircraft*> s_ships;          // 先頭から順に
	std::deque<Vector3> s_trail;             // 先頭が通った跡（前が新しい）
	const Aircraft* s_lastLeader = nullptr;  // 前のフレームの先頭（入れ替わったのを見つける）
	float s_centerX = 0.0f, s_centerZ = 0.0f;
	float s_baseYaw = 0.0f;                  // 基準の針路
	float s_zigSign = 1.0f;                  // いま右（+1）・左（-1）のどちらへ振っているか
	float s_zigTimer = 0.0f;
	float s_checkTimer = 0.0f;

	float YawOf(float x, float z) { return std::atan2(x, z); }   // 向き（x, z）の角度（0 = +Z）

	// 生きている船を、先頭から順に返す
	std::vector<Aircraft*> AliveShips()
	{
		std::vector<Aircraft*> out;
		for (Aircraft* a : s_ships) {
			if (Aircraft::Exists(a) && !a->IsDead()) out.push_back(a);
		}
		return out;
	}

	// 先頭（生きている中で、いちばん前の船）
	Aircraft* Leader()
	{
		for (Aircraft* a : s_ships) {
			if (Aircraft::Exists(a) && !a->IsDead()) return a;
		}
		return nullptr;
	}

	// 先頭の位置から跡をさかのぼって、dist m 後ろの点を求める
	void PointBehind(const Vector3& from, float dist, float& outX, float& outZ)
	{
		Vector3 prev = from;
		float left = dist;
		for (const Vector3& p : s_trail) {
			const float dx = p.x - prev.x, dz = p.z - prev.z;
			const float seg = std::sqrt(dx * dx + dz * dz);
			if (seg >= left && seg > 0.0f) {
				const float t = left / seg;
				outX = prev.x + dx * t;
				outZ = prev.z + dz * t;
				return;
			}
			left -= seg;
			prev = p;
		}
		outX = prev.x;   // 跡が足りない：いちばん古い点
		outZ = prev.z;
	}
}

void fleet::Reset(const std::vector<Aircraft*>& ships, float centerX, float centerZ)
{
	s_ships = ships;
	s_trail.clear();
	s_lastLeader = nullptr;
	s_centerX = centerX;
	s_centerZ = centerZ;
	s_baseYaw = 0.0f;   // 出たときは +Z 向き（SpawnShips と同じ）
	s_zigSign = 1.0f;
	s_zigTimer = 0.0f;
	s_checkTimer = 0.0f;
}

void fleet::Update(const Aircraft* caller, float dt)
{
	Aircraft* leader = Leader();
	if (leader == nullptr || leader != caller) return;   // 先頭から呼ばれたときだけ
	const Vector3 pos = leader->GetPosition();

	// 先頭が入れ替わった（前の先頭が沈んだ）：新しい先頭より前にある跡を捨てる
	if (leader != s_lastLeader) {
		const Vector3 fwd = leader->GetForward();
		while (!s_trail.empty() && (s_trail.front() - pos).Dot(fwd) > 0.0f) s_trail.pop_front();
		if (s_trail.empty()) {
			// 跡が無い（出た直後）：先頭の後ろへ、まっすぐな跡を入れておく
			const float need = SPACING * static_cast<float>(s_ships.size()) + AIM_AHEAD;
			for (float d = TRAIL_STEP; d <= need; d += TRAIL_STEP) s_trail.push_back(pos - fwd * d);
		}
		s_lastLeader = leader;
	}

	// 通った跡を記録して、使わない古い跡を捨てる
	if (s_trail.empty() || (s_trail.front() - pos).Length() >= TRAIL_STEP) s_trail.push_front(pos);
	const size_t keep = static_cast<size_t>((SPACING * static_cast<float>(s_ships.size()) + AIM_AHEAD) / TRAIL_STEP) + 8;
	while (s_trail.size() > keep) s_trail.pop_back();

	// ジグザグ：一定の時間ごとに、左右を切り替える
	s_zigTimer += dt;
	if (s_zigTimer >= ZIG_PERIOD) { s_zigTimer = 0.0f; s_zigSign = -s_zigSign; }

	// 海域の外へ出そう・陸が近い：基準の針路を、海域の真ん中へ向け直す
	s_checkTimer -= dt;
	if (s_checkTimer <= 0.0f) {
		s_checkTimer = COURSE_CHECK;
		const float yaw = LeaderYaw();
		const float aheadX = pos.x + std::sin(yaw) * LAND_LOOKAHEAD;
		const float aheadZ = pos.z + std::cos(yaw) * LAND_LOOKAHEAD;
		const float toCx = s_centerX - pos.x, toCz = s_centerZ - pos.z;
		const bool outside = (toCx * toCx + toCz * toCz) > AREA_RADIUS * AREA_RADIUS || missionarea::Margin(pos.x, pos.z) < MISSION_AREA_MARGIN;   // 演習の海域の外か、作戦空域の境目の近く
		const bool land = GroundField::Get().MaxHeightAround(aheadX, aheadZ, LAND_CHECK_RADIUS) > 0.0f;
		if (outside || land) s_baseYaw = YawOf(toCx, toCz);
	}
}

bool fleet::IsLeader(const Aircraft* ship)
{
	return ship != nullptr && Leader() == ship;
}

float fleet::LeaderYaw()
{
	return s_baseYaw + s_zigSign * ZIG_ANGLE_DEG * PI / 180.0f;
}

bool fleet::SlotPoint(const Aircraft* ship, float& slotX, float& slotZ, float& aimX, float& aimZ)
{
	const std::vector<Aircraft*> alive = AliveShips();
	if (alive.size() < 2 || alive[0] == ship) return false;   // 先頭・1 隻だけ
	int rank = -1;
	for (size_t i = 0; i < alive.size(); i++) {
		if (alive[i] == ship) { rank = static_cast<int>(i); break; }
	}
	if (rank < 0) return false;   // 艦隊に入っていない
	const Vector3 from = alive[0]->GetPosition();
	const float back = SPACING * static_cast<float>(rank);   // 沈んだ船の分は詰める
	PointBehind(from, back, slotX, slotZ);
	PointBehind(from, back - AIM_AHEAD, aimX, aimZ);
	return true;
}
