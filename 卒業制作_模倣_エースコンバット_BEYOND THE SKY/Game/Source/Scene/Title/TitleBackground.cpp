#include "stdafx.h"
#include "TitleBackground.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include "../../Object/Altitude.h"
#include "../../Visual/VisualManager.h"

namespace {
	const char* const PLANE_PATH = "Assets/modelData/fighter_ally.tkm";          // 新しい戦闘機（自機・味方の塗り）
	const char* const PLANE_PATH_OLD = "Assets/modelData/FighterAircraft.tkm";    // 新しい戦闘機がまだ無いときに使う
	const float TITLE_SIZE_MUL = 1106.0f / 19.0f;   // 本物の大きさ（全長 19 m）に対する、タイトルの機体の倍率（前のモデルのままの大きさ 1106 にそろえる）
	const char* const SEA_PATH = "Assets/modelData/Sea.tkm";
	const float SEA_SCALE = 5.0f;               // Terrain と同じ広さ

	const float HOUR = 17.0f;                   // 時刻（夕方）
	const float FLOW_SPEED = 900.0f;            // 雲と海が後ろへ流れる速さ
	const float BANK_DEG = 8.0f;                // 機体の傾きの大きさ（度）
	const float BANK_PERIOD = 7.0f;             // 傾きが 1 往復する秒

	const unsigned CLOUD_SEED = 2026;
	const int   CLOUD_CLUSTERS = 4;
	const float CLOUD_AREA = CloudRenderer::VIEW_RANGE;   // 折り返しが見えないように、描画距離と同じにする
	const float LOW_CLOUD_SPREAD = 3000.0f;
	const int   LOW_CLOUD_PUFFS = 7;

	const float VIEW_NEAR = 100.0f, VIEW_FAR = 6000000.0f;   // PlayerCamera と同じ

	// 機体の下に敷く雲（全部で、描画の上限 CloudRenderer::MAX_PUFFS に収まる数にする）
	const Vector3 LOW_CLOUDS[] = {
		Vector3( 3500.0f, 4000.0f,   6000.0f),
		Vector3(-4000.0f, 3800.0f,  -3000.0f),
		Vector3( 5000.0f, 4200.0f,  -9000.0f),
		Vector3(-5500.0f, 4100.0f,  11000.0f),
	};

	// カメラの 1 カット（位置は、機体からのずれ。機首が +Z、右が +X）
	struct Shot
	{
		float seconds;
		Vector3 posFrom, posTo;     // カメラの位置
		Vector3 lookFrom, lookTo;   // 見る場所（上を見ると、機体は画面の下に寄る）
	};
	const Shot SHOTS[] = {
		{ 14.0f, Vector3( 700.0f, 120.0f,  500.0f), Vector3( 500.0f,  60.0f,  900.0f), Vector3(0.0f, 180.0f, 0.0f), Vector3(0.0f, 180.0f, 0.0f) },   // 右前
		{ 12.0f, Vector3(-350.0f, -60.0f, -900.0f), Vector3(-700.0f, 200.0f, -700.0f), Vector3(0.0f, 160.0f, 0.0f), Vector3(0.0f, 200.0f, 0.0f) },   // 左後ろ
		{ 12.0f, Vector3(-900.0f, 350.0f,  200.0f), Vector3(-600.0f, 500.0f, -300.0f), Vector3(0.0f, 150.0f, 0.0f), Vector3(0.0f, 180.0f, 0.0f) },   // 左上
	};
	const int SHOT_COUNT = static_cast<int>(sizeof(SHOTS) / sizeof(SHOTS[0]));

	// ---- 飛び去る演出（ミッション選択へ移るとき）----
	const float DEPART_SPEED = 200.0f;          // 飛び去りはじめの速さ（タイトルの機体の大きさで、1 秒に進む量）
	const float DEPART_ACCEL = 1800.0f;         // 加速（だんだん速くなって、遠ざかる）
	const float DEPART_CLIMB = 300.0f;          // 上昇の加速（少しずつ上がる）
	const float DEPART_PITCH_DEG = 8.0f;        // 機首を上げる角度
	const float DEPART_FLOW_GAIN = 0.6f;        // 雲と海の流れを、1 秒ごとにこの割合ずつ速くする
	const float TURN_TIME = 2.0f;               // カメラが真後ろへ回り込むまでの秒
	const float BEHIND_RADIUS = 1400.0f;        // 回り込んだあとの、機体からの水平の距離
	const float BEHIND_HEIGHT = 350.0f;         // 回り込んだあとの高さ
	const float BEHIND_LOOK_UP = 150.0f;        // 機体の少し上を見る
	const float CAMERA_FOLLOW_RATIO = 0.35f;    // カメラは、機体が進んだ距離のこの割合だけ進む（機体が遠ざかって見える）
	const float PI = 3.14159265f;

	// ---- 飛び去るときのジェットの炎（ノズルの位置は、モデルの中の m。機体の大きさを掛けて使う）----
	const Vector3 NOZZLE_POS[2] = { Vector3(-0.62f, -0.05f, -9.95f), Vector3(0.62f, -0.05f, -9.95f) };   // 新しい戦闘機の左右のノズルの口
	const float IGNITE_TIME = 0.3f;             // 押してから、炎が最大になるまでの秒（アフターバーナーに火が入る）
	const float FLAME_RATE = 260.0f;            // 1 秒に出す粒の数（1 本のノズルあたり）
	const float CORE_RATE = 200.0f;
	const float FLAME_LIFE_MIN = 0.10f, FLAME_LIFE_MAX = 0.20f;   // 粒の寿命（短いほど、炎が短い）
	const float FLAME_SPEED_M = 28.0f;          // 粒が後ろへ出る速さ（m/s。機体の大きさを掛ける）
	const float FLAME_RADIUS_M = 0.42f;         // 炎の太さ（m。ノズルの口とほぼ同じ）
	const Vector4 FLAME_COLOR_START(2.6f, 1.3f, 0.45f, 1.0f);   // 橙（1 を超えると、ブルームで光る）
	const Vector4 FLAME_COLOR_END(1.0f, 0.25f, 0.05f, 0.0f);
	const Vector4 CORE_COLOR_START(1.6f, 1.9f, 3.2f, 1.0f);    // 青白い芯
	const Vector4 CORE_COLOR_END(0.6f, 0.6f, 1.6f, 0.0f);

	Vector3 PlanePos() { return Vector3(0.0f, altitude::CRUISE, 0.0f); }

	float Smooth(float t) { t = (std::min)(1.0f, (std::max)(0.0f, t)); return t * t * (3.0f - 2.0f * t); }
	float Lerp(float a, float b, float t) { return a + (b - a) * t; }
	bool FileExists(const char* path) { std::ifstream f(path, std::ios::binary); return f.good(); }
}

bool TitleBackground::Start()
{
	SetupSky();
	SetupModels();
	SetupFlame();
	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	UpdateScenery(0.0f);
	UpdateCamera(0.0f);   // 最初のフレームから、正しい場所を見る
	return true;
}

void TitleBackground::SetupSky()
{
	// 前の出撃の嵐のデータを空にする（出撃のロードで、作り直される）
	StormField::Get().Clear();
	GlobalStorm::Get().Reset();

	// 雲のデータ（VisualManager より先に用意する）
	CloudField::Get().Generate(CLOUD_SEED, CLOUD_CLUSTERS, CLOUD_AREA);
	unsigned seed = CLOUD_SEED;
	for (const Vector3& c : LOW_CLOUDS) {
		CloudField::Get().AddStormCloud(c, LOW_CLOUD_SPREAD, LOW_CLOUD_PUFFS, ++seed);
	}

	// 光：時刻から決める（空・雲の色とそろう）
	const weather::SkyState s = weather::EvaluateSky(HOUR);
	SceneLight::GetInstance().SetDirection(s.lightDir);
	SceneLight::GetInstance().SetColor(s.sunColor);
	SceneLight::GetInstance().SetAmbientLight(s.ambient);
	SceneLight::GetInstance().SetSpecPow(100.0f);

	m_visual = NewGO<VisualManager>(0, "titleVisual");
	m_visual->SetTimeOfDay(HOUR);
}

void TitleBackground::SetupModels()
{
	const char* path = FileExists(PLANE_PATH) ? PLANE_PATH : PLANE_PATH_OLD;
	m_plane.Init(path, nullptr, 0, enModelUpAxisY, true, false);
	m_profile = ModelProfiles::Get().Find(path);
	// どちらのモデルでも、見た目の大きさを同じにする（本物の大きさ × TITLE_SIZE_MUL。前のモデルなら 1 倍）
	m_planeScale = m_profile->scale * TITLE_SIZE_MUL;
	m_plane.SetScale(Vector3(m_planeScale, m_planeScale, m_planeScale));
	m_sea.Init(SEA_PATH, nullptr, 0, enModelUpAxisZ, false, true);
	m_sea.SetScale(Vector3(SEA_SCALE, SEA_SCALE, SEA_SCALE));
	RenderingEngine::GetInstance().SetShadowFocus(PlanePos());
	RenderingEngine::GetInstance().SetShadowArea(2000.0f);   // タイトルの機体はモデルのままの大きさ（1.1 km）なので、影の範囲も広く（戦闘は 80 m）
}

void TitleBackground::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_particles.Update(dt);
	if (m_departing) { UpdateDeparture(dt); return; }
	UpdateScenery(dt);
	UpdateCamera(dt);
}

void TitleBackground::UpdateScenery(float dt)
{
	CloudField::Get().Drift(0.0f, -FLOW_SPEED, dt);
	m_seaZ -= FLOW_SPEED * dt;
	m_sea.SetPosition(Vector3(0.0f, 0.0f, m_seaZ));
	m_sea.Update();

	m_time += dt;
	Quaternion bank;
	bank.SetRotationDeg(Vector3::AxisZ, std::sin(m_time / BANK_PERIOD * 2.0f * 3.14159265f) * BANK_DEG);
	m_plane.SetPosition(PlanePos());
	m_plane.SetRotation(m_profile->Compose(bank));
	m_plane.Update();
}

void TitleBackground::UpdateCamera(float dt)
{
	m_shotTime += dt;
	if (m_shotTime >= SHOTS[m_shot].seconds) {   // 次のカットへ（最後まで行ったら、最初へ）
		m_shotTime = 0.0f;
		m_shot = (m_shot + 1) % SHOT_COUNT;
	}
	const Shot& s = SHOTS[m_shot];
	const float t = m_shotTime / s.seconds;
	Vector3 pos, look;
	pos.Lerp(t, s.posFrom, s.posTo);
	look.Lerp(t, s.lookFrom, s.lookTo);

	m_camOffset = pos;     // 飛び去る演出は、ここから始める
	m_lookOffset = look;
	g_camera3D->SetPosition(PlanePos() + pos);
	g_camera3D->SetTarget(PlanePos() + look);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

// ジェットの炎の出し方（光の粒。加算で光る）。大きさは、タイトルの機体の大きさに合わせる
void TitleBackground::SetupFlame()
{
	m_particles.Init();
	const float s = m_planeScale;
	ParticleDesc flame;
	flame.glow = true;
	flame.lifeMin = FLAME_LIFE_MIN;  flame.lifeMax = FLAME_LIFE_MAX;
	flame.speedMin = FLAME_SPEED_M * s;  flame.speedMax = FLAME_SPEED_M * 1.4f * s;
	flame.spread = 0.04f;
	flame.radiusStart = FLAME_RADIUS_M * s;  flame.radiusEnd = FLAME_RADIUS_M * 0.35f * s;   // 後ろほど細くなる
	flame.colorStart = FLAME_COLOR_START;  flame.colorEnd = FLAME_COLOR_END;
	ParticleDesc core = flame;
	core.lifeMin = FLAME_LIFE_MIN * 0.5f;  core.lifeMax = FLAME_LIFE_MAX * 0.5f;
	core.radiusStart = FLAME_RADIUS_M * 0.55f * s;  core.radiusEnd = FLAME_RADIUS_M * 0.2f * s;
	core.colorStart = CORE_COLOR_START;  core.colorEnd = CORE_COLOR_END;
	for (int i = 0; i < 2; i++) {
		m_flame[i].desc = flame;  m_flame[i].rate = 0.0f;
		m_core[i].desc = core;    m_core[i].rate = 0.0f;
	}
}

// ノズルの口の位置（モデルの中の位置 × 大きさ × 向き）から、機体の後ろへ吹かせる。機体の速さを足して、炎が機体に付いて見えるように
void TitleBackground::UpdateFlame(const Vector3& planePos, const Quaternion& rot, const Vector3& velocity, float dt)
{
	const float ignite = (std::min)(1.0f, m_departTime / IGNITE_TIME);
	Vector3 back(0.0f, 0.0f, -1.0f);
	rot.Apply(back);
	for (int i = 0; i < 2; i++) {
		Vector3 nozzle = NOZZLE_POS[i] * m_planeScale;
		rot.Apply(nozzle);
		const Vector3 at = planePos + nozzle;
		m_flame[i].desc.direction = back;  m_flame[i].rate = FLAME_RATE * ignite;
		m_core[i].desc.direction = back;   m_core[i].rate = CORE_RATE * ignite;
		m_flame[i].Update(at, dt, velocity);
		m_core[i].Update(at, dt, velocity);
	}
}

void TitleBackground::BeginDeparture()
{
	if (m_departing) return;
	m_departing = true;
	m_departTime = 0.0f;
	// いまのカメラの場所を、機体のまわりの角度・距離・高さに直しておく（そこから、なめらかに回り込む）
	m_camAngle0 = std::atan2(m_camOffset.x, m_camOffset.z);
	m_camRadius0 = std::sqrt(m_camOffset.x * m_camOffset.x + m_camOffset.z * m_camOffset.z);
	m_camHeight0 = m_camOffset.y;
}

// 飛び去る機体と、後ろへ回り込むカメラ
void TitleBackground::UpdateDeparture(float dt)
{
	m_departTime += dt;
	const float t = m_departTime;
	const float s = Smooth(t / TURN_TIME);   // カメラの回り込み（0 → 1）

	// 雲と海：加速している感じを出すため、流れも速くする
	const float flow = FLOW_SPEED * (1.0f + DEPART_FLOW_GAIN * t);
	CloudField::Get().Drift(0.0f, -flow, dt);
	m_seaZ -= flow * dt;
	m_sea.SetPosition(Vector3(0.0f, 0.0f, m_seaZ));
	m_sea.Update();

	// 機体：だんだん速く前（+Z）へ進み、少し上がる。傾きは水平へ戻し、機首を少し上げる
	const float forward = DEPART_SPEED * t + 0.5f * DEPART_ACCEL * t * t;
	const float climb = 0.5f * DEPART_CLIMB * t * t;
	const Vector3 planePos = PlanePos() + Vector3(0.0f, climb, forward);
	m_time += dt;
	const float bankDeg = std::sin(m_time / BANK_PERIOD * 2.0f * PI) * BANK_DEG * (1.0f - s);
	Quaternion bank, pitch;
	bank.SetRotationDeg(Vector3::AxisZ, bankDeg);
	pitch.SetRotationDeg(Vector3::AxisX, -DEPART_PITCH_DEG * s);   // マイナスで機首が上がる
	Quaternion rot = pitch;
	rot.Multiply(bank);
	const Quaternion worldRot = m_profile->Compose(rot);
	m_plane.SetPosition(planePos);
	m_plane.SetRotation(worldRot);
	m_plane.Update();
	// ノズルから炎（機体の速さ：前へ 初速 + 加速 × 秒、上へ 上昇の加速 × 秒）
	const Vector3 velocity(0.0f, DEPART_CLIMB * t, DEPART_SPEED + DEPART_ACCEL * t);
	UpdateFlame(planePos, worldRot, velocity, dt);

	// カメラ：機体のまわりの角度を、真後ろ（π）へ近い向きに回す。基準の点は、機体より遅く進む
	const float target = (m_camAngle0 >= 0.0f) ? PI : -PI;
	const float angle = Lerp(m_camAngle0, target, s);
	const float radius = Lerp(m_camRadius0, BEHIND_RADIUS, s);
	const float height = Lerp(m_camHeight0, BEHIND_HEIGHT, s);
	const Vector3 anchor = PlanePos() + Vector3(0.0f, climb * 0.5f, forward * CAMERA_FOLLOW_RATIO);
	const Vector3 eye = anchor + Vector3(std::sin(angle) * radius, height, std::cos(angle) * radius);
	const Vector3 look = planePos + Vector3(0.0f, Lerp(m_lookOffset.y, BEHIND_LOOK_UP, s), 0.0f);

	g_camera3D->SetPosition(eye);
	g_camera3D->SetTarget(look);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

void TitleBackground::Render(RenderContext& rc)
{
	if (m_visual) m_visual->DrawSky(rc);      // 空 → 海・機体 → 雲 の順（Game::Render と同じ）
	m_sea.Draw(rc);
	m_plane.Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
	m_particles.Draw();   // ジェットの炎（雲のあと。Game::Render と同じ順）
}

void TitleBackground::Cleanup()
{
	if (m_visual) { DeleteGO(m_visual); m_visual = nullptr; }
	CloudField::Get().Clear();
	m_particles.Clear();
	RenderingEngine::GetInstance().SetIcing(0.0f);   // 次の画面に持ち越さない
	RenderingEngine::GetInstance().SetRain(0.0f);
}
