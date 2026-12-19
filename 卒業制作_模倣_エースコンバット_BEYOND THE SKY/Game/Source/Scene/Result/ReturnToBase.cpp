#include "stdafx.h"
#include "ReturnToBase.h"
#include "ResultView.h"
#include <cmath>
#include <algorithm>
#include "../../Visual/VisualManager.h"
#include "../../SoundManager/SoundManager.h"

namespace {
	const char* const PLANE_MODEL = "Assets/modelData/fighter_ally.tkm";
	const char* const GEAR_MODEL = "Assets/modelData/fighter_gear.tkm";
	const float HOUR = 17.0f;               // 時刻（夕方）
	const unsigned CLOUD_SEED = 1126;
	const int   CLOUD_CLUSTERS = 4;
	const float VIEW_NEAR = 0.5f, VIEW_FAR = 100000.0f;
	const float SHADOW_AREA = 80.0f;
	const float GEAR_HEIGHT = 1.95f;        // 車輪の底から、機体の中心まで

	// カットの長さ（秒）。4 つ目は終わらない
	const float CUT_APPROACH = 6.0f;
	const float CUT_TOUCH = 5.0f;
	const float CUT_ROLL = 5.0f;

	// 近づく・接地（基地の中の z。滑走路は -1250〜1250）
	const float LAND_SPEED = 75.0f;         // m/s（約 270 km/h）
	const float APPROACH_Z = -1560.0f;      // 山の基地は、これより手前（南）の地面が高くなるので、ここから近づく
	const float TOUCH_Z = -960.0f;          // 車輪が付く場所
	const float GLIDE = 0.065f;             // 1 m 進むと下りる高さ（約 3.7 度）
	const float TOUCH_START_Z = -1150.0f;   // 2 つ目のカットの始め
	const float NOSE_UP_DEG = 7.0f;         // 近づくときの機首上げ
	const float NOSE_DOWN_TIME = 1.6f;      // 接地のあと、機首を下ろすまで
	// 減速
	const float ROLL_Z = -330.0f, ROLL_SPEED_FROM = 44.0f, ROLL_SPEED_TO = 17.0f;
	// 格納庫の前（西を向いて止まる）
	const float PARK_X_FROM = -262.0f, PARK_X_TO = -322.0f, PARK_Z = -900.0f;
	const float PARK_TIME = 5.0f;
	const float ORBIT_RADIUS = 27.0f, ORBIT_HEIGHT = 5.5f, ORBIT_SPEED = 0.055f;   // ラジアン/秒
	const float ORBIT_START = 0.9f;

	const float VOICE_TIME = CUT_APPROACH + 4.0f;   // 管制塔「お帰りなさい」

	float Smooth(float t) { t = (std::min)(1.0f, (std::max)(0.0f, t)); return t * t * (3.0f - 2.0f * t); }

	// 車輪が付いたときの、白い煙
	ParticleDesc TireSmoke()
	{
		ParticleDesc d;
		d.lifeMin = 0.8f; d.lifeMax = 1.6f;
		d.speedMin = 1.0f; d.speedMax = 5.0f;
		d.posJitter = 0.6f;
		d.radiusStart = 0.5f; d.radiusEnd = 3.2f;
		d.colorStart = Vector4(0.85f, 0.85f, 0.86f, 0.6f); d.colorEnd = Vector4(0.8f, 0.8f, 0.82f, 0.0f);
		d.drag = 1.0f;
		return d;
	}
}

bool ReturnToBase::Start()
{
	m_savedNear = g_camera3D->GetNear();
	m_savedFar = g_camera3D->GetFar();
	m_saved = true;

	SetupSky();
	m_terrain.InitPreview(TerrainType::Sea);   // 広い海（基地のまわりの陸は、AirBase が持つ）
	m_base.InitForView(m_kind);
	m_plane.Init(PLANE_MODEL, nullptr, 0, enModelUpAxisY, true, false);
	m_gear.Init(GEAR_MODEL, nullptr, 0, enModelUpAxisY, true, false);
	m_particles.Init();

	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	RenderingEngine::GetInstance().SetShadowArea(SHADOW_AREA);
	PlacePlane(Vector3(0.0f, 60.0f, APPROACH_Z), 0.0f, NOSE_UP_DEG);
	LookAtPlane(m_base.At(26.0f, 4.0f, -1215.0f), 0.0f);   // 最初のフレームから、正しい場所を見る
	return true;
}

void ReturnToBase::SetupSky()
{
	// 戦闘の嵐・雨を持ち越さない
	StormField::Get().Clear();
	GlobalStorm::Get().Reset();
	RenderingEngine::GetInstance().SetIcing(0.0f);
	RenderingEngine::GetInstance().SetRain(0.0f);
	CloudField::Get().Generate(CLOUD_SEED, CLOUD_CLUSTERS, CloudRenderer::VIEW_RANGE);   // VisualManager より先に用意する

	const weather::SkyState s = weather::EvaluateSky(HOUR);
	SceneLight::GetInstance().SetDirection(s.lightDir);
	SceneLight::GetInstance().SetColor(s.sunColor);
	SceneLight::GetInstance().SetAmbientLight(s.ambient);
	m_visual = NewGO<VisualManager>(0, "returnVisual");
	m_visual->SetTimeOfDay(HOUR);
}

// basePos は基地の中の場所（y は、車輪の底の高さ）
void ReturnToBase::PlacePlane(const Vector3& basePos, float yawDeg, float pitchDeg)
{
	m_planePos = m_base.At(basePos.x, basePos.y + GEAR_HEIGHT, basePos.z);
	Quaternion rot, yaw;
	rot.SetRotationDeg(Vector3::AxisX, -pitchDeg);   // マイナスで機首が上がる
	yaw.SetRotationDeg(Vector3::AxisY, yawDeg);
	rot.Multiply(yaw);
	for (ModelRender* m : { &m_plane, &m_gear }) {
		m->SetPosition(m_planePos);
		m->SetRotation(rot);
		m->Update();
	}
	RenderingEngine::GetInstance().SetShadowFocus(m_planePos);
}

void ReturnToBase::LookAtPlane(const Vector3& eye, float lookUp)
{
	resultview::LookAt(eye, m_planePos + Vector3(0.0f, lookUp, 0.0f));
}

void ReturnToBase::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	m_particles.Update(dt);
	m_terrain.Update();   // 海の波
	m_base.Update();
	if (!m_spoke && m_time >= VOICE_TIME) {
		m_spoke = true;
		SoundManager::Get().PlaySE(snd::Id::VoiceTowerHome);
	}

	float t = m_time;
	if (t < CUT_APPROACH) {
		// 1：滑走路の手前で待つカメラへ、機体が下りてくる
		const float z = APPROACH_Z + LAND_SPEED * t;
		PlacePlane(Vector3(0.0f, (std::max)(0.0f, (TOUCH_Z - z) * GLIDE), z), 0.0f, NOSE_UP_DEG);
		LookAtPlane(m_base.At(26.0f, 4.0f, -1215.0f), 0.0f);
		return;
	}
	t -= CUT_APPROACH;
	if (t < CUT_TOUCH) {
		// 2：横にならんで、接地を見る
		const float z = TOUCH_START_Z + LAND_SPEED * t;
		const float touchTime = (TOUCH_Z - TOUCH_START_Z) / LAND_SPEED;
		const float nose = NOSE_UP_DEG * (1.0f - Smooth((t - touchTime) / NOSE_DOWN_TIME));
		PlacePlane(Vector3(0.0f, (std::max)(0.0f, (TOUCH_Z - z) * GLIDE), z), 0.0f, nose);
		if (!m_touched && t >= touchTime) {
			m_touched = true;
			for (float side : { -1.4f, 1.4f }) m_particles.Emit(TireSmoke(), m_planePos + Vector3(side, -GEAR_HEIGHT, -1.5f), 16, Vector3(0.0f, 0.0f, LAND_SPEED * 0.25f));
		}
		const float s = t / CUT_TOUCH;
		Vector3 eye = m_planePos + Vector3(21.0f - 3.0f * s, 0.0f, 10.0f - 16.0f * s);
		eye.y = (std::max)(m_base.DeckY() + 2.2f, m_planePos.y - 1.0f);
		LookAtPlane(eye, 0.6f);
		return;
	}
	t -= CUT_TOUCH;
	if (t < CUT_ROLL) {
		// 3：遅くなっていく機体。後ろに管制塔
		const float a = (ROLL_SPEED_TO - ROLL_SPEED_FROM) / CUT_ROLL;
		PlacePlane(Vector3(0.0f, 0.0f, ROLL_Z + ROLL_SPEED_FROM * t + 0.5f * a * t * t), 0.0f, 0.0f);
		LookAtPlane(m_base.At(38.0f, 3.2f, -215.0f), 2.5f);
		return;
	}
	t -= CUT_ROLL;
	// 4：格納庫の前へ入って止まる。そのあとは、ゆっくり回り続ける
	const float p = (std::min)(1.0f, t / PARK_TIME);
	PlacePlane(Vector3(PARK_X_FROM + (PARK_X_TO - PARK_X_FROM) * p * (2.0f - p), 0.0f, PARK_Z), -90.0f, 0.0f);
	const float angle = ORBIT_START + ORBIT_SPEED * t;
	LookAtPlane(m_planePos + Vector3(std::sin(angle) * ORBIT_RADIUS, ORBIT_HEIGHT, std::cos(angle) * ORBIT_RADIUS), 1.0f);
}

void ReturnToBase::Render(RenderContext& rc)
{
	if (m_visual) m_visual->DrawSky(rc);      // 空 → 地形・機体 → 雲 → 煙 の順（Game::Render と同じ）
	m_terrain.Draw(rc);
	m_base.Draw(rc);
	m_plane.Draw(rc);
	m_gear.Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
	m_particles.Draw();
}

void ReturnToBase::Cleanup()
{
	if (m_visual) { DeleteGO(m_visual); m_visual = nullptr; }
	CloudField::Get().Clear();
	m_particles.Clear();
	if (m_saved) {
		g_camera3D->SetNear(m_savedNear);
		g_camera3D->SetFar(m_savedFar);
		g_camera3D->Update();
		m_saved = false;
	}
}
