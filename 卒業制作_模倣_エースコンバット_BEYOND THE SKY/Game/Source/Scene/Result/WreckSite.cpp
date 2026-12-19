#include "stdafx.h"
#include "WreckSite.h"
#include "ResultView.h"
#include <cmath>
#include <algorithm>
#include <string>
#include "../../Object/Terrain/SeaWave.h"
#include "../../Visual/VisualManager.h"

namespace {
	const char* const PART_PATH = "Assets/modelData/wreck_ally_";   // このあとに部品の名前と .tkm
	const char* const SCORCH_MODEL = "Assets/modelData/wreck_scorch.tkm";   // 半径 1 の、ふちがぎざぎざの薄い円
	const char* const OIL_MODEL = "Assets/modelData/wreck_oil.tkm";

	const float HOUR = 16.5f;               // 時刻（午後の遅い時間。光が斜めで、煙の形が見えやすい）
	const unsigned CLOUD_SEED = 4417;
	const int   CLOUD_CLUSTERS = 3;
	const float VIEW_NEAR = 0.3f, VIEW_FAR = 60000.0f;
	const float SHADOW_AREA = 60.0f;

	// 破片の置き方（落ちた場所からのずれ m、向きと傾き 度、地面・海面からの高さ）
	struct Place { const char* part; float x, z, yaw, pitch, roll, up; };
	const Place LAND[] = {
		{ "tail",    1.0f,  -2.0f,   25.0f,   6.0f,  14.0f, 1.10f },   // いちばん大きな塊。真ん中で燃えている
		{ "nose",   -7.5f,   8.0f,  -58.0f,  10.0f, -38.0f, 0.90f },
		{ "wing_r",  9.5f,   4.5f,  112.0f,   3.0f,   6.0f, 0.25f },
		{ "wing_l", -12.0f, -6.0f,  -35.0f,  -4.0f, 172.0f, 0.30f },
		{ "fin_r",   4.5f,  11.5f,   70.0f,  12.0f,  78.0f, 0.35f },
		{ "fin_l",  -4.0f, -11.0f,  200.0f,  -8.0f, -84.0f, 0.35f },
		{ "shard",   3.0f,   6.0f,   15.0f,  18.0f,  12.0f, 0.20f }, { "shard",  -5.0f,   2.5f,  80.0f, -12.0f,  30.0f, 0.20f },
		{ "shard",   7.0f,  -6.5f,  140.0f,  25.0f,  -8.0f, 0.20f }, { "shard", -9.0f,   1.0f, 210.0f,   8.0f, -22.0f, 0.15f },
		{ "shard",  12.5f,  -1.0f,  300.0f, -20.0f,  14.0f, 0.20f }, { "shard",  -1.5f, 14.0f,  45.0f,  10.0f,  40.0f, 0.20f },
		{ "shard",  15.0f,   9.0f,   95.0f,   6.0f,  10.0f, 0.15f }, { "shard", -15.0f,  5.0f, 170.0f, -15.0f,   5.0f, 0.15f },
		{ "shard",   2.0f, -14.0f,  250.0f,  12.0f, -30.0f, 0.20f }, { "shard",  -8.0f, 15.0f,  10.0f,  -6.0f,  18.0f, 0.15f },
	};
	const Place SEA[] = {                   // up がマイナス = 水に沈んでいる深さ
		{ "wing_r",  5.0f,   2.0f,   35.0f,   5.0f,   4.0f, -0.05f },
		{ "wing_l", -8.0f,   5.5f,  150.0f,  -6.0f, 176.0f, -0.08f },
		{ "tail",   -1.5f,  -4.5f,  -70.0f, -38.0f,  24.0f, -0.80f },   // 後ろを上にして、半分沈んでいる
		{ "fin_r",   9.5f,  -5.0f,  100.0f,   4.0f,  82.0f, -0.05f },
		{ "fin_l",  -4.0f,  12.0f,  230.0f,   7.0f, -80.0f, -0.10f },
		{ "shard",   2.5f,   8.0f,   20.0f,   6.0f,   8.0f, 0.02f }, { "shard",  -6.0f, -1.5f, 130.0f, -5.0f, 10.0f, 0.02f },
		{ "shard",  13.0f,   3.5f,   75.0f,   8.0f,  -6.0f, 0.02f }, { "shard", -13.0f, -3.0f, 260.0f,  4.0f, 12.0f, 0.02f },
		{ "shard",   3.0f, -12.0f,  310.0f,  -7.0f,   5.0f, 0.02f }, { "shard",  -9.5f, 13.0f, 190.0f,  5.0f, -9.0f, 0.02f },
		{ "shard",   7.5f,  10.5f,   55.0f,   3.0f,  11.0f, 0.02f },
	};

	// 焦げ跡・油の膜（ずれ m、半径）
	struct Stain { float x, z, radius; };
	const Stain SCORCH[] = { { 0.0f, 0.0f, 9.0f }, { -7.5f, 8.0f, 4.0f } };
	const Stain OIL[] = { { 0.0f, 0.0f, 13.0f }, { 9.0f, 6.0f, 7.0f }, { -10.0f, 3.0f, 8.0f } };
	const float SCORCH_UP = 0.14f, OIL_UP = 0.12f;   // 地面・海面と重なってちらつかないように、少し浮かせる

	const float STEP_LIMIT = 5.0f;          // 真ん中と高さがこれより違う所（崖・屋根のふち）には置かず、内側へ寄せる
	const float GROUND_RADIUS = 60.0f;      // 地面の三角形を集める範囲（カメラの場所まで入る）
	const float SEA_LEVEL = 0.5f;           // 正確に測って、これより低ければ海の場面にする

	// カメラ
	const float LAND_DIST_FROM = 44.0f, LAND_DIST_TO = 31.0f, LAND_HEIGHT = 6.0f;
	const float SEA_DIST_FROM = 34.0f, SEA_DIST_TO = 25.0f, SEA_HEIGHT = 3.8f;
	const float CAMERA_TIME = 22.0f;        // 近づき終わるまでの秒
	const float CAMERA_TURN = 0.016f;       // そのあとも、まわりをゆっくり回る（ラジアン/秒）
	const int   ANGLE_COUNT = 12;           // 試す向きの数

	const Vector3 WIND_DRIFT(2.2f, 0.0f, 0.8f);   // 煙を横へ流す

	float Smooth(float t) { t = (std::min)(1.0f, (std::max)(0.0f, t)); return t * t * (3.0f - 2.0f * t); }

	Quaternion Euler(float yaw, float pitch, float roll)
	{
		Quaternion q, p, y;
		q.SetRotationDeg(Vector3::AxisZ, roll);
		p.SetRotationDeg(Vector3::AxisX, pitch);
		y.SetRotationDeg(Vector3::AxisY, yaw);
		q.Multiply(p);
		q.Multiply(y);
		return q;
	}
	// 上向き（0, 1, 0）を、傾いた面の上向きへ回す
	Quaternion FromSlope(float slopeX, float slopeZ)
	{
		Vector3 n(-slopeX, 1.0f, -slopeZ);
		n.Normalize();
		Vector3 axis;
		axis.Cross(Vector3::AxisY, n);
		Quaternion q;
		const float s = axis.Length();
		if (s > 0.0001f) q.SetRotation(axis * (1.0f / s), std::asin((std::min)(1.0f, s)));
		return q;
	}
}

float WreckSite::GroundAt(float x, float z) const
{
	if (m_sea) return 0.0f;
	float h = 0.0f;   // 海面
	for (size_t i = 0; i + 2 < m_ground.size(); i += 3) {
		const Vector3& a = m_ground[i];
		const Vector3& b = m_ground[i + 1];
		const Vector3& c = m_ground[i + 2];
		const float det = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
		if (std::fabs(det) < 1e-4f) continue;   // 真上から見て線になる面（壁）
		const float l0 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / det;
		const float l1 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / det;
		const float l2 = 1.0f - l0 - l1;
		if (l0 < -0.0001f || l1 < -0.0001f || l2 < -0.0001f) continue;
		h = (std::max)(h, l0 * a.y + l1 * b.y + l2 * c.y);   // 重なっていたら、高いほう（屋根の上）
	}
	return h;
}

Quaternion WreckSite::SlopeRot(float x, float z, float span) const
{
	if (m_sea) return Quaternion();
	const float sx = (GroundAt(x + span, z) - GroundAt(x - span, z)) / (span * 2.0f);
	const float sz = (GroundAt(x, z + span) - GroundAt(x, z - span)) / (span * 2.0f);
	const float lim = 1.2f;   // 建物のふちなどで、立ってしまわないように
	return FromSlope((std::max)(-lim, (std::min)(lim, sx)), (std::max)(-lim, (std::min)(lim, sz)));
}

bool WreckSite::Start()
{
	m_savedNear = g_camera3D->GetNear();
	m_savedFar = g_camera3D->GetFar();
	m_saved = true;

	SetupSky();
	m_terrain.InitPreview(m_type);

	if (!m_sea) {
		m_terrain.CollectTriangles(m_center.x, m_center.z, GROUND_RADIUS, m_ground);
		m_center.y = GroundAt(m_center.x, m_center.z);
		if (m_center.y < SEA_LEVEL) m_sea = true;   // 戦闘の高さの表は粗いので、岸では「陸」と答えても、本当は海のことがある
	}
	if (m_sea) { m_center.y = 0.0f; SetupSea(); }
	else       SetupLand();
	SetupSmoke();

	RenderingEngine::GetInstance().SetShadowFocus(m_center);
	RenderingEngine::GetInstance().SetShadowArea(SHADOW_AREA);
	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	ChooseCamera();
	UpdateCamera();   // 最初のフレームから、正しい場所を見る
	return true;
}

void WreckSite::SetupSky()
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
	m_visual = NewGO<VisualManager>(0, "wreckVisual");
	m_visual->SetTimeOfDay(HOUR);
}

void WreckSite::SetupLand()
{
	for (const Place& p : LAND) {
		Debris& d = m_debris[m_debrisCount++];
		d.model.Init((std::string(PART_PATH) + p.part + ".tkm").c_str(), nullptr, 0, enModelUpAxisY, true, false);
		// 崖や屋根のふちなら、内側へ寄せる
		float x = p.x, z = p.z, y = GroundAt(m_center.x + x, m_center.z + z);
		for (int i = 0; i < 3 && std::fabs(y - m_center.y) > STEP_LIMIT; i++) {
			x *= 0.5f; z *= 0.5f;
			y = GroundAt(m_center.x + x, m_center.z + z);
		}
		d.pos = Vector3(m_center.x + x, y + p.up, m_center.z + z);
		d.rot = Euler(p.yaw, p.pitch, p.roll);
		d.rot.Multiply(SlopeRot(d.pos.x, d.pos.z, 2.0f));
		d.model.SetPosition(d.pos);
		d.model.SetRotation(d.rot);
		d.model.Update();
	}
	for (const Stain& s : SCORCH) {
		ModelRender& m = m_stain[m_stainCount++];
		m.Init(SCORCH_MODEL, nullptr, 0, enModelUpAxisY, false, true);
		const float x = m_center.x + s.x, z = m_center.z + s.z;
		m.SetPosition(Vector3(x, GroundAt(x, z) + SCORCH_UP, z));
		m.SetRotation(SlopeRot(x, z, s.radius * 0.6f));
		m.SetScale(Vector3(s.radius, 1.0f, s.radius));
		m.Update();
	}
}

void WreckSite::SetupSea()
{
	for (const Place& p : SEA) {
		Debris& d = m_debris[m_debrisCount++];
		d.model.Init((std::string(PART_PATH) + p.part + ".tkm").c_str(), nullptr, 0, enModelUpAxisY, true, false);
		d.pos = Vector3(m_center.x + p.x, 0.0f, m_center.z + p.z);
		d.rot = Euler(p.yaw, p.pitch, p.roll);
		d.sink = -p.up;
	}
	for (const Stain& s : OIL) {
		ModelRender& m = m_stain[m_stainCount++];
		m.Init(OIL_MODEL, nullptr, 0, enModelUpAxisY, false, true);
		m.SetPosition(Vector3(m_center.x + s.x, OIL_UP + 0.01f * m_stainCount, m_center.z + s.z));   // 重なる所がちらつかないように、1 枚ずつ高さを変える
		m.SetScale(Vector3(s.radius, 1.0f, s.radius));
		m.Update();
	}
	UpdateFloat();
}

void WreckSite::SetupSmoke()
{
	m_particles.Init();   // 戦闘の ParticleSystem は消えているので、この場面の分を作る

	ParticleDesc smoke;   // ゆっくり昇りながら広がり、灰色に薄れて消える
	smoke.lifeMin = m_sea ? 4.5f : 7.0f;  smoke.lifeMax = m_sea ? 7.0f : 11.0f;
	smoke.speedMin = 2.0f; smoke.speedMax = m_sea ? 3.5f : 5.0f;
	smoke.direction = Vector3(0.15f, 1.0f, 0.05f);
	smoke.spread = 0.15f;
	smoke.posJitter = m_sea ? 0.6f : 1.5f;
	smoke.radiusStart = m_sea ? 0.7f : 1.8f; smoke.radiusEnd = m_sea ? 6.0f : 16.0f;
	smoke.colorStart = m_sea ? Vector4(0.22f, 0.22f, 0.23f, 0.45f) : Vector4(0.08f, 0.075f, 0.07f, 0.85f);
	smoke.colorEnd = Vector4(0.30f, 0.30f, 0.32f, 0.0f);
	smoke.drag = 0.15f; smoke.buoyancy = 1.2f; smoke.windFactor = 0.0f;   // 風は WIND_DRIFT で足す
	m_smoke.desc = smoke;
	m_smoke.rate = m_sea ? 11.0f : 30.0f;

	ParticleDesc fire;    // 小さく明るい粒が、すぐ消える
	fire.glow = true;
	fire.lifeMin = 0.4f; fire.lifeMax = 0.9f;
	fire.speedMin = 0.5f; fire.speedMax = 2.0f;
	fire.spread = 0.4f;
	fire.posJitter = 1.2f;
	fire.radiusStart = 0.8f; fire.radiusEnd = 2.0f;
	fire.colorStart = Vector4(3.0f, 1.5f, 0.4f, 1.0f);
	fire.colorEnd = Vector4(0.8f, 0.15f, 0.02f, 0.0f);
	fire.buoyancy = 4.0f;
	const float rates[] = { 42.0f, 20.0f, 13.0f };
	// 火元：尾の塊、機首、右の翼
	for (int i = 0; i < 3; i++) {
		m_fire[i].desc = fire;
		m_fire[i].rate = m_sea ? 0.0f : rates[i];
		m_firePos[i] = m_debris[i].pos + Vector3(0.0f, 0.3f, 0.0f);
		if (i > 0) { m_fire[i].desc.radiusStart = 0.5f; m_fire[i].desc.radiusEnd = 1.2f; m_fire[i].desc.posJitter = 0.7f; }
	}
}

// まわりの向きを順に試して、カメラと残骸の間を地面がさえぎらない向きを選ぶ
void WreckSite::ChooseCamera()
{
	m_viewAngle = 0.7f;
	if (m_sea) return;
	float best = -1.0e9f;
	for (int i = 0; i < ANGLE_COUNT; i++) {
		const float a = 0.7f + 6.2831853f * static_cast<float>(i) / ANGLE_COUNT;
		const float ex = m_center.x + std::sin(a) * LAND_DIST_FROM, ez = m_center.z + std::cos(a) * LAND_DIST_FROM;
		const float eg = GroundAt(ex, ez);
		const float ey = (std::max)(eg, m_center.y) + LAND_HEIGHT;
		float room = 1.0e9f;       // 見る線と地面のすき間の、いちばん狭い所
		for (int k = 1; k <= 4; k++) {
			const float t = 0.2f * k;
			const float line = ey + (m_center.y + 2.0f - ey) * t;
			room = (std::min)(room, line - GroundAt(ex + (m_center.x - ex) * t, ez + (m_center.z - ez) * t));
		}
		const float score = (std::min)(room, 3.0f) - 0.05f * std::fabs(eg - m_center.y);   // 同じくらい見えるなら、平らなほう
		if (score > best) { best = score; m_viewAngle = a; }
	}
}

void WreckSite::UpdateFloat()
{
	const float time = SceneLight::GetInstance().GetLightData().time;   // 海のシェーダーと同じ時間
	for (int i = 0; i < m_debrisCount; i++) {
		Debris& d = m_debris[i];
		const seawave::Sample w = seawave::At(d.pos.x, d.pos.z, time);
		Quaternion rot = d.rot;
		rot.Multiply(FromSlope(w.slopeX, w.slopeZ));
		d.model.SetPosition(Vector3(d.pos.x, w.bob - d.sink, d.pos.z));
		d.model.SetRotation(rot);
		d.model.Update();
	}
}

void WreckSite::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	m_terrain.Update();   // 海の波の時間を進める
	if (m_sea) UpdateFloat();
	m_smoke.Update(m_sea ? m_debris[2].pos + Vector3(0.0f, 1.0f, 0.0f) : m_firePos[0], dt, WIND_DRIFT);
	if (!m_sea) for (int i = 0; i < 3; i++) m_fire[i].Update(m_firePos[i], dt);
	m_particles.Update(dt);
	UpdateCamera();
}

void WreckSite::UpdateCamera()
{
	const float t = Smooth(m_time / CAMERA_TIME);
	const float from = m_sea ? SEA_DIST_FROM : LAND_DIST_FROM, to = m_sea ? SEA_DIST_TO : LAND_DIST_TO;
	const float dist = from + (to - from) * t;
	const float angle = m_viewAngle + (m_sea ? CAMERA_TURN * m_time : 0.0f);   // 陸は、選んだ向きのまま近づく（回ると地面に隠れる）
	Vector3 eye(m_center.x + std::sin(angle) * dist, 0.0f, m_center.z + std::cos(angle) * dist);
	if (m_sea) eye.y = SEA_HEIGHT + 0.35f * std::sin(m_time * 0.6f);          // 小舟から見ているように、少し上下する
	else       eye.y = (std::max)(GroundAt(eye.x, eye.z), m_center.y) + LAND_HEIGHT;
	resultview::LookAt(eye, m_center + Vector3(0.0f, m_sea ? 1.2f : 3.0f + 3.0f * t, 0.0f));
}

void WreckSite::Render(RenderContext& rc)
{
	if (m_visual) m_visual->DrawSky(rc);      // 空 → 地形・残骸 → 雲 → 煙 の順（Game::Render と同じ）
	m_terrain.Draw(rc);

	for (int i = 0; i < m_stainCount; i++) m_stain[i].Draw(rc);
	for (int i = 0; i < m_debrisCount; i++) m_debris[i].model.Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
	m_particles.Draw();
}

void WreckSite::Cleanup()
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
