#include "stdafx.h"
#include "CrashSite.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include "../../Object/ModelProfile.h"
#include "../../Visual/VisualManager.h"

namespace {
	const char* const GROUND_MODEL = "Assets/modelData/crashsite.tkm";      // 穴の真ん中が原点、単位 m
	const char* const PLANE_MODEL = "Assets/modelData/fighter_ally.tkm";
	const char* const PLANE_MODEL_OLD = "Assets/modelData/FighterAircraft.tkm";   // 新しい戦闘機がまだ無いとき

	const float HOUR = 16.5f;                   // 時刻（午後の遅い時間。光が斜めで、煙の形が見えやすい）
	const unsigned CLOUD_SEED = 4417;
	const int   CLOUD_CLUSTERS = 3;
	const float CLOUD_AREA = CloudRenderer::VIEW_RANGE;
	const float VIEW_NEAR = 0.3f, VIEW_FAR = 60000.0f;   // 単位 m（戦闘のカメラと同じくらい）
	const float SHADOW_AREA = 60.0f;            // 影を写す範囲（残骸のまわり）

	// 残骸の置き方：機首から、穴へ斜めに刺さっている（機体は +Z の向きに滑ってきた）
	const Vector3 WRECK_POS(0.0f, 1.6f, -3.0f);
	const float WRECK_YAW_DEG = 15.0f;
	const float WRECK_PITCH_DEG = 22.0f;        // プラスで機首が下がる
	const float WRECK_ROLL_DEG = 12.0f;

	// 煙と火の出る場所
	const Vector3 SMOKE_POS(0.5f, 0.5f, 1.5f);      // 残骸の真ん中
	const Vector3 TAIL_SMOKE_POS(-1.9f, 4.4f, -10.0f);   // 後ろのエンジン
	const Vector3 FIRE_POS(1.0f, -0.6f, 3.0f);      // 機首が刺さった所
	const Vector3 WIND_DRIFT(2.5f, 0.0f, 0.8f);     // 煙を横へ流す（風の代わり。1 秒の移動量）
	const float SMOKE_RATE = 30.0f;                 // 1 秒に出す粒の数
	const float TAIL_SMOKE_RATE = 12.0f;
	const float FIRE_RATE = 40.0f;

	// カメラ：離れた低い所から、煙の柱を見上げて、ゆっくり近づく
	const Vector3 EYE_FROM(-48.0f, 3.5f, -58.0f);
	const Vector3 EYE_TO(-34.0f, 3.0f, -42.0f);
	const Vector3 LOOK_FROM(0.0f, 8.0f, 0.0f);      // はじめは残骸と煙の根元
	const Vector3 LOOK_TO(0.0f, 22.0f, 0.0f);       // だんだん煙の上の方を見上げる
	const float CAMERA_TIME = 20.0f;                // 近づき終わるまでの秒

	float Smooth(float t) { t = (std::min)(1.0f, (std::max)(0.0f, t)); return t * t * (3.0f - 2.0f * t); }
	bool FileExists(const char* path) { std::ifstream f(path, std::ios::binary); return f.good(); }
}

bool CrashSite::Start()
{
	m_savedNear = g_camera3D->GetNear();
	m_savedFar = g_camera3D->GetFar();
	m_saved = true;

	SetupSky();

	// 地面：影を受ける（残骸の影が落ちる）
	m_ground.Init(GROUND_MODEL, nullptr, 0, enModelUpAxisY, false, true);
	m_ground.Update();

	// 残骸：戦闘と同じ大きさ（全長 19 m）。ヨー → ピッチ → ロールの順に傾ける
	const char* path = FileExists(PLANE_MODEL) ? PLANE_MODEL : PLANE_MODEL_OLD;
	m_wreck.Init(path, nullptr, 0, enModelUpAxisY, true, false);
	m_profile = ModelProfiles::Get().Find(path);
	m_wreck.SetScale({ m_profile->scale, m_profile->scale, m_profile->scale });
	Quaternion yaw, pitch, roll;
	yaw.SetRotationDegY(WRECK_YAW_DEG);
	pitch.SetRotationDeg(Vector3::AxisX, WRECK_PITCH_DEG);
	roll.SetRotationDeg(Vector3::AxisZ, WRECK_ROLL_DEG);
	Quaternion rot = yaw;
	rot.Multiply(pitch);
	rot.Multiply(roll);
	m_wreck.SetRotation(m_profile->Compose(rot));
	m_wreck.SetPosition(WRECK_POS);
	m_wreck.Update();

	RenderingEngine::GetInstance().SetShadowFocus(WRECK_POS);
	RenderingEngine::GetInstance().SetShadowArea(SHADOW_AREA);

	SetupSmoke();
	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	UpdateCamera(0.0f);   // 最初のフレームから、正しい場所を見る
	return true;
}

void CrashSite::SetupSky()
{
	// 戦闘の嵐・雨を持ち越さない
	StormField::Get().Clear();
	GlobalStorm::Get().Reset();
	RenderingEngine::GetInstance().SetIcing(0.0f);
	RenderingEngine::GetInstance().SetRain(0.0f);

	CloudField::Get().Generate(CLOUD_SEED, CLOUD_CLUSTERS, CLOUD_AREA);   // 雲のデータ（VisualManager より先に用意する）

	const weather::SkyState s = weather::EvaluateSky(HOUR);
	SceneLight::GetInstance().SetDirection(s.lightDir);
	SceneLight::GetInstance().SetColor(s.sunColor);
	SceneLight::GetInstance().SetAmbientLight(s.ambient);

	m_visual = NewGO<VisualManager>(0, "crashVisual");
	m_visual->SetTimeOfDay(HOUR);
}

void CrashSite::SetupSmoke()
{
	m_particles.Init();   // 戦闘の ParticleSystem は消えているので、この場面の分を作る

	// 太い黒い煙：ゆっくり昇りながら広がり、灰色に薄れて消える
	ParticleDesc smoke;
	smoke.lifeMin = 7.0f;  smoke.lifeMax = 11.0f;
	smoke.speedMin = 2.0f; smoke.speedMax = 5.0f;
	smoke.direction = Vector3(0.15f, 1.0f, 0.05f);
	smoke.spread = 0.15f;
	smoke.posJitter = 1.5f;
	smoke.radiusStart = 1.8f; smoke.radiusEnd = 16.0f;
	smoke.colorStart = Vector4(0.08f, 0.075f, 0.07f, 0.85f);
	smoke.colorEnd = Vector4(0.30f, 0.30f, 0.32f, 0.0f);
	smoke.drag = 0.15f; smoke.buoyancy = 1.2f; smoke.windFactor = 0.0f;   // 風は WIND_DRIFT で足す（戦闘の風を使わない）
	m_smoke.desc = smoke;
	m_smoke.rate = SMOKE_RATE;

	// 細い煙（後ろのエンジン）
	ParticleDesc tail = smoke;
	tail.lifeMin = 5.0f; tail.lifeMax = 8.0f;
	tail.posJitter = 0.5f;
	tail.radiusStart = 1.0f; tail.radiusEnd = 8.0f;
	tail.colorStart = Vector4(0.15f, 0.14f, 0.13f, 0.7f);
	m_tailSmoke.desc = tail;
	m_tailSmoke.rate = TAIL_SMOKE_RATE;

	// 根元の火：小さく明るい粒が、すぐ消える
	ParticleDesc fire;
	fire.glow = true;
	fire.lifeMin = 0.4f; fire.lifeMax = 0.9f;
	fire.speedMin = 0.5f; fire.speedMax = 2.0f;
	fire.spread = 0.4f;
	fire.posJitter = 1.2f;
	fire.radiusStart = 0.8f; fire.radiusEnd = 2.0f;
	fire.colorStart = Vector4(3.0f, 1.5f, 0.4f, 1.0f);
	fire.colorEnd = Vector4(0.8f, 0.15f, 0.02f, 0.0f);
	fire.buoyancy = 4.0f;
	m_fire.desc = fire;
	m_fire.rate = FIRE_RATE;
}

void CrashSite::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	m_smoke.Update(SMOKE_POS, dt, WIND_DRIFT);
	m_tailSmoke.Update(TAIL_SMOKE_POS, dt, WIND_DRIFT);
	m_fire.Update(FIRE_POS, dt);
	m_particles.Update(dt);
	UpdateCamera(dt);
}

void CrashSite::UpdateCamera(float dt)
{
	(void)dt;
	const float t = Smooth(m_time / CAMERA_TIME);
	Vector3 eye, look;
	eye.Lerp(t, EYE_FROM, EYE_TO);
	look.Lerp(t, LOOK_FROM, LOOK_TO);
	g_camera3D->SetPosition(eye);
	g_camera3D->SetTarget(look);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

void CrashSite::Render(RenderContext& rc)
{
	if (m_visual) m_visual->DrawSky(rc);      // 空 → 地面・残骸 → 雲 → 煙 の順（Game::Render と同じ）
	m_ground.Draw(rc);
	m_wreck.Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
	m_particles.Draw();
}

void CrashSite::Cleanup()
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
