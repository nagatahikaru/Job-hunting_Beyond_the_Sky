#include "stdafx.h"
#include "EventCamera.h"
#include <cmath>
#include <algorithm>
#include "../PauseFlag.h"
#include "../Actor/Aircraft.h"
#include "../Actor/ShipHull.h"
#include "../Wreck/Wreck.h"
#include "../Terrain/GroundField.h"

namespace {
	// 残骸を追うカメラ（m）
	const float CHASE_NEAR = 42.0f;         // 追い始めの距離
	const float CHASE_FAR = 85.0f;          // 落ちていくうちに、ここまで離れる
	const float CHASE_WIDEN_TIME = 4.0f;
	const float CHASE_BLAST = 190.0f;       // 爆発したあとの距離（火の玉と、飛び散る部品が入る広さ）
	const float CHASE_FOLLOW = 2.6f;        // 距離を変える速さ
	const float CHASE_HEIGHT = 0.22f;       // 距離に対する高さ
	const float CHASE_ORBIT = 0.16f;        // まわりを回る速さ（ラジアン/秒）
	const float CHASE_START_SIDE = 0.45f;   // 真後ろから、これだけ横にずらして始める（ラジアン）
	const float SHIP_DISTANCE = shiphull::LENGTH * 2.0f;   // 船は長いので、全長の 2 倍だけ離れる
	const float SHIP_ORBIT = 0.07f;
	const float EYE_CLEARANCE = 9.0f;       // カメラを、地面からこれより下げない

	// 地面の近くで待つカメラ
	const float GROUND_AHEAD = 120.0f;      // 落ちる所より、進む向きにこれだけ先
	const float GROUND_SIDE = 70.0f;
	const float GROUND_HEIGHT = 12.0f;
	const float GROUND_FALL_TIME = 1.6f;    // 落ちるまでのおおよその秒（落ちる所の見当に使う）

	float Smooth(float t) { t = (std::min)(1.0f, (std::max)(0.0f, t)); return t * t * (3.0f - 2.0f * t); }

	void Apply(const Vector3& eye, const Vector3& look)
	{
		g_camera3D->SetPosition(eye);
		g_camera3D->SetTarget(look);
		g_camera3D->SetUp(Vector3::AxisY);
		g_camera3D->Update();
	}
	float AboveGround(const Vector3& p, float clearance)
	{
		return (std::max)(p.y, GroundField::Get().HeightAt(p.x, p.z) + clearance);
	}
}

void EventCamera::PlayShot(const Shot& shot, const Aircraft* target)
{
	m_mode = Mode::Shot;
	m_shot = shot;
	m_plane = target;
	m_time = 0.0f;
}

void EventCamera::Chase(const Wreck* wreck)
{
	m_mode = Mode::Chase;
	m_wreck = wreck;
	m_time = 0.0f;
	const Vector3 v = wreck->GetVelocity();
	m_angle = std::atan2(-v.x, -v.z) + CHASE_START_SIDE;   // 進む向きの反対側（後ろ）
	m_distance = wreck->IsShip() ? SHIP_DISTANCE : CHASE_NEAR;
}

void EventCamera::WatchGround(const Wreck* wreck)
{
	m_mode = Mode::Ground;
	m_wreck = wreck;
	m_time = 0.0f;
	Vector3 v = wreck->GetVelocity();
	v.y = 0.0f;
	const Vector3 hit = wreck->GetFocus() + v * GROUND_FALL_TIME;
	if (v.Length() < 1.0f) v = Vector3::AxisZ;
	v.Normalize();
	m_eye = hit + v * GROUND_AHEAD + Vector3(v.z, 0.0f, -v.x) * GROUND_SIDE;
	m_eye.y = 0.0f;
	m_eye.y = AboveGround(m_eye, GROUND_HEIGHT);
}

void EventCamera::Stop()
{
	m_mode = Mode::None;
	m_plane = nullptr;
	m_wreck = nullptr;
}

void EventCamera::Update()
{
	if (m_mode == Mode::None || pauseflag::IsPaused()) return;
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	switch (m_mode) {
	case Mode::Shot:  UpdateShot(dt); break;
	case Mode::Chase: UpdateChase(dt); break;
	default:          Apply(m_eye, m_wreck->GetFocus()); break;
	}
}

void EventCamera::UpdateShot(float dt)
{
	(void)dt;
	if (m_plane == nullptr || !Aircraft::Exists(m_plane)) { Stop(); return; }
	const float t = Smooth(m_time / m_shot.seconds);
	Vector3 eye, look;
	eye.Lerp(t, m_shot.eyeFrom, m_shot.eyeTo);
	look.Lerp(t, m_shot.lookFrom, m_shot.lookTo);
	const Vector3 at = m_plane->GetPosition();
	if (m_shot.onPlane) {                        // 機体の向き（水平の回りだけ）に合わせて回す
		const Vector3 f = m_plane->GetForward();
		Quaternion yaw;
		yaw.SetRotation(Vector3::AxisY, std::atan2(f.x, f.z));
		yaw.Apply(eye);
		eye += at;
	}
	Apply(eye, at + look);
}

void EventCamera::UpdateChase(float dt)
{
	const bool ship = m_wreck->IsShip();
	float want = SHIP_DISTANCE;
	if (!ship) {
		want = CHASE_NEAR + (CHASE_FAR - CHASE_NEAR) * Smooth(m_time / CHASE_WIDEN_TIME);
		if (m_wreck->GetFate() != WreckFate::None) want = CHASE_BLAST;
	}
	m_distance += (want - m_distance) * (1.0f - std::exp(-CHASE_FOLLOW * dt));
	m_angle += (ship ? SHIP_ORBIT : CHASE_ORBIT) * dt;

	const Vector3 at = m_wreck->GetFocus();
	Vector3 eye = at + Vector3(std::sin(m_angle) * m_distance, m_distance * CHASE_HEIGHT, std::cos(m_angle) * m_distance);
	eye.y = AboveGround(eye, EYE_CLEARANCE);
	Apply(eye, at);
}
