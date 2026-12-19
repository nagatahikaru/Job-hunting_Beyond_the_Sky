#include "stdafx.h"
#include "TakeoffDirector.h"
#include <cmath>
#include <algorithm>
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Base/AirBase.h"
#include "../../Object/Camera/EventCamera.h"
#include "../../Object/Camera/PlayerCamera.h"
#include "../../UI/Radio/RadioManager.h"

namespace {
	const float GEAR_HEIGHT = 1.95f;          // 車輪の底から、機体の中心まで（Aircraft.cpp と同じ）
	const float LINEUP_Z = -1105.0f;          // 滑走路で止まって、操縦を渡す場所（基地の中の z）
	const float CLEAR_VOICE_TIME = 2.4f;      // 最後のカットの、この秒に「離陸を許可する」
	const float SKIP_LOCK = 0.6f;             // 始まってすぐは、A でとばせない（出撃の A と混ざらないように）
	const float FADE_HEIGHT = 120.0f;         // 滑走路からこの高さまで上ったら、暗くして作戦の空へ
	const float FADE_PAST_END = 400.0f;       // 低いままでも、滑走路の端をこれだけ過ぎたら暗くする（その先の山に入らないように）
	const float CLIMB_TIME_MAX = 25.0f;       // 低く飛び続けても、この秒で暗くする
	const float FADE_OUT_TIME = 0.8f;         // 暗くする秒
	const float FADE_IN_TIME = 0.8f;          // 明るくする秒
	const float AIR_START_SPEED = 230.0f;     // 作戦の空に出たときの速さ（m/s）

	// 走る道（基地の中の x, z）。折れ線で書いて、角はあらかじめ点を増やして丸くしてある
	struct P { float x, z; };
	const P PATH_APRON[] = { { -312.0f, -900.0f }, { -244.0f, -900.0f } };                      // 格納庫の前から東へ
	const P PATH_TAXIWAY[] = { { -150.0f, -1010.0f }, { -150.0f, -1074.0f } };                  // 誘導路を南へ
	const P PATH_LINEUP[] = {                                                                   // 東へ進んで、滑走路で北へ曲がる
		{ -46.0f, -1180.0f }, { -25.0f, -1180.0f }, { -18.5f, -1179.1f }, { -12.5f, -1176.6f }, { -7.3f, -1172.7f },
		{ -3.3f, -1167.5f }, { -0.9f, -1161.5f }, { 0.0f, -1155.0f }, { 0.0f, LINEUP_Z } };

	struct Cut
	{
		const P* path; int count;
		float seconds;
		float slowEnd;      // 終わりでどれだけ遅くするか（0 = 同じ速さ、1 = 止まる）
		bool  onPlane;      // カメラの位置が、機体からのずれか（false なら基地の中の場所）
		Vector3 eyeFrom, eyeTo, lookFrom, lookTo;
	};
	const Cut CUTS[] = {
		// 格納庫の前：低い所から、こちらへ走ってくる機体を見る
		{ PATH_APRON, 2, 4.6f, 0.0f, false, Vector3(-214.0f, 2.4f, -921.0f), Vector3(-212.0f, 3.2f, -918.0f), Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f) },
		// 誘導路：横にならんで走る
		{ PATH_TAXIWAY, 2, 3.8f, 0.0f, true, Vector3(17.0f, 1.2f, 13.0f), Vector3(19.0f, 3.2f, -6.0f), Vector3(0.0f, 0.6f, 0.0f), Vector3(0.0f, 0.8f, 0.0f) },
		// 滑走路の端：高い所から、曲がってくる機体の後ろへ回り込んで、滑走路の先を見せる
		{ PATH_LINEUP, 9, 5.6f, 1.0f, false, Vector3(34.0f, 15.0f, -1218.0f), Vector3(0.0f, 5.5f, LINEUP_Z - 27.0f), Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, 3.2f, 4.0f) },
	};
	const int CUT_COUNT = static_cast<int>(sizeof(CUTS) / sizeof(CUTS[0]));

	float PathLength(const P* p, int n)
	{
		float len = 0.0f;
		for (int i = 0; i + 1 < n; i++) len += std::sqrt((p[i + 1].x - p[i].x) * (p[i + 1].x - p[i].x) + (p[i + 1].z - p[i].z) * (p[i + 1].z - p[i].z));
		return len;
	}
	// 道を distance だけ進んだ場所と、向き（ラジアン。0 = 北、+ = 東）
	void PointOnPath(const P* p, int n, float distance, float& x, float& z, float& yaw)
	{
		int i = 0;
		float seg = 0.0f;
		for (; i + 1 < n; i++) {
			seg = std::sqrt((p[i + 1].x - p[i].x) * (p[i + 1].x - p[i].x) + (p[i + 1].z - p[i].z) * (p[i + 1].z - p[i].z));
			if (distance <= seg || i + 2 == n) break;
			distance -= seg;
		}
		const float t = (std::min)(1.0f, distance / seg);
		x = p[i].x + (p[i + 1].x - p[i].x) * t;
		z = p[i].z + (p[i + 1].z - p[i].z) * t;
		yaw = std::atan2(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z);
	}
}

void TakeoffDirector::Begin(Aircraft* player, const AirBase* base, PlayerCamera* playerCamera, EventCamera* eventCamera, RadioManager* radio, const Vector3& airStart, bool skipTaxi)
{
	m_airStart = airStart;
	m_inBase = true;
	m_ui.SetCurtain(0.0f);
	m_player = player;
	m_base = base;
	m_playerCamera = playerCamera;
	m_eventCamera = eventCamera;
	m_radio = radio;
	m_total = 0.0f;
	m_player->SetProtected(true);       // 離陸が終わるまで、傷も墜落も受けない
	m_player->SetPitchDownLocked(true); // 作戦の空へ移るまで、下向きの操縦を受け付けない
	if (skipTaxi) { HandOver(); return; }
	m_phase = Phase::Taxi;
	m_playerCamera->SetPaused(true);
	StartCut(0);
	m_radio->Announce(RadioManager::Line::TowerTaxi, true);
}

void TakeoffDirector::StartCut(int cut)
{
	m_cut = cut;
	m_time = 0.0f;
	PlaceOnPath(cut, 0.0f);
	const Cut& c = CUTS[cut];
	EventCamera::Shot s;
	s.seconds = c.seconds;
	s.onPlane = c.onPlane;
	s.eyeFrom = c.onPlane ? c.eyeFrom : m_base->At(c.eyeFrom.x, c.eyeFrom.y, c.eyeFrom.z);
	s.eyeTo = c.onPlane ? c.eyeTo : m_base->At(c.eyeTo.x, c.eyeTo.y, c.eyeTo.z);
	s.lookFrom = c.lookFrom;
	s.lookTo = c.lookTo;
	m_eventCamera->PlayShot(s, m_player);
}

void TakeoffDirector::PlaceOnPath(int cut, float t)
{
	const Cut& c = CUTS[cut];
	const float len = PathLength(c.path, c.count);
	// 進み具合：slowEnd = 1 なら、終わりで止まる（t*(2-t)）。0 なら同じ速さ
	const float s = t + (t * (2.0f - t) - t) * c.slowEnd;
	const float speed = len / c.seconds * (1.0f + (1.0f - 2.0f * t) * c.slowEnd);
	float x, z, yaw;
	PointOnPath(c.path, c.count, len * s, x, z, yaw);
	// 曲がり角で向きが急に変わらないように、少し先の道の向きと混ぜる
	float x2, z2, yaw2;
	PointOnPath(c.path, c.count, (std::min)(len, len * s + 5.0f), x2, z2, yaw2);
	Quaternion rot;
	rot.SetRotation(Vector3::AxisY, (yaw + yaw2) * 0.5f);
	m_player->SetScripted(m_base->At(x, GEAR_HEIGHT, z), rot, speed);
}

void TakeoffDirector::HandOver()
{
	m_phase = Phase::Roll;
	m_time = 0.0f;
	m_player->SetScripted(m_base->At(0.0f, GEAR_HEIGHT, LINEUP_Z), Quaternion::Identity, 0.0f);
	m_player->BeginTakeoffRoll(m_base->At(0.0f, 0.0f, 0.0f).x, m_base->DeckY(), m_base->RunwayEndZ());
	m_eventCamera->Stop();
	m_playerCamera->SetPaused(false);
	if (!m_saidClear) { m_saidClear = true; m_radio->Announce(RadioManager::Line::TowerClear, true); }
}

// 真っ暗な間に、基地の世界から作戦の空へ。向きは北・水平、車輪はしまった形
void TakeoffDirector::MoveToMission()
{
	m_player->PlaceInAir(m_airStart, Quaternion::Identity, AIR_START_SPEED);
	m_player->SetProtected(false);
	m_player->SetPitchDownLocked(false);
	m_playerCamera->Snap();
	m_inBase = false;
}

void TakeoffDirector::Update(float dt)
{
	if (m_phase == Phase::Idle || m_phase == Phase::Done) return;
	m_time += dt;
	m_total += dt;

	switch (m_phase) {
	case Phase::Taxi:
		if (m_total > SKIP_LOCK && g_pad[0]->IsTrigger(enButtonA)) { HandOver(); return; }
		if (m_cut == CUT_COUNT - 1 && m_time >= CLEAR_VOICE_TIME && !m_saidClear) {
			m_saidClear = true;
			m_radio->Announce(RadioManager::Line::TowerClear, true);
		}
		if (m_time >= CUTS[m_cut].seconds) {
			if (m_cut + 1 < CUT_COUNT) StartCut(m_cut + 1);
			else HandOver();
			return;
		}
		PlaceOnPath(m_cut, m_time / CUTS[m_cut].seconds);
		break;

	case Phase::Roll:
		if (!m_saidRotate && m_player->GetSpeed() >= Aircraft::RotateSpeed()) {
			m_saidRotate = true;
			m_radio->Announce(RadioManager::Line::TowerRotate, true);
		}
		if (!m_player->IsOnGround()) { m_phase = Phase::Climb; m_time = 0.0f; }
		break;

	case Phase::Climb:
		if (m_player->GetPosition().y - m_base->DeckY() >= FADE_HEIGHT || m_player->GetPosition().z > m_base->RunwayEndZ() + FADE_PAST_END || m_time > CLIMB_TIME_MAX) {
			m_radio->Announce(RadioManager::Line::TowerGo, true);   // 「健闘を祈る」は、暗い間も続けて聞こえる
			m_phase = Phase::FadeOut;
			m_time = 0.0f;
		}
		break;

	case Phase::FadeOut:
		m_ui.SetCurtain((std::min)(1.0f, m_time / FADE_OUT_TIME));
		if (m_time >= FADE_OUT_TIME) {
			MoveToMission();
			m_phase = Phase::FadeIn;
			m_time = 0.0f;
		}
		break;

	case Phase::FadeIn:
		m_ui.SetCurtain((std::max)(0.0f, 1.0f - m_time / FADE_IN_TIME));
		if (m_time >= FADE_IN_TIME) {
			m_ui.SetCurtain(0.0f);
			m_phase = Phase::Done;
		}
		break;
	default: break;
	}
}

void TakeoffDirector::Draw(bool show, float dt)
{
	TakeoffUI::Guide guide = TakeoffUI::Guide::None;
	float speed = 0.0f, rate = 0.0f, height = 0.0f;
	if (show && m_player && Aircraft::Exists(m_player)) {
		speed = m_player->GetSpeed();
		height = m_player->GetPosition().y - m_base->DeckY();
		rate = speed / Aircraft::RotateSpeed();
		switch (m_phase) {
		case Phase::Taxi:  guide = TakeoffUI::Guide::Skip; break;
		case Phase::Roll:  guide = m_saidRotate ? TakeoffUI::Guide::Rotate : TakeoffUI::Guide::Accelerate; break;
		case Phase::Climb: guide = TakeoffUI::Guide::Climb; rate = height / FADE_HEIGHT; break;
		default: break;
		}
	}
	m_ui.Update(guide, speed, rate, height, dt);
	m_ui.Draw();
}
