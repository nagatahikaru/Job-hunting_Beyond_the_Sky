#include "stdafx.h"
#include "Hangar.h"
#include <cmath>
#include "../../Object/ModelProfile.h"

namespace {
	// 部屋の置き場：地面の下の離れた所（戦闘の世界の空・地形・機体が、箱の中から見えない所）
	const Vector3 HANGAR_ORIGIN(0.0f, -5000.0f, 0.0f);
	const char* const ROOM_MODEL = "Assets/modelData/hangar.tkm";       // 箱を組んだ部屋（make_hangar.ps1 で作った。床の真ん中が原点、単位 m）
	const char* const PLANE_MODEL = "Assets/modelData/fighter_ally.tkm";

	// 自機の置き方
	const float PLANE_HEIGHT = 2.6f;       // 機体の中心の、床からの高さ（m）
	const float PLANE_YAW_DEG = 35.0f;     // 機首の向き（斜めに置くと、形が分かりやすい）

	// カメラ：機体のまわりを、だ円でゆっくり回る（部屋は幅 48 m・奥行き 60 m。壁に近づきすぎない大きさ）
	const float ORBIT_RX = 15.0f;          // 横の半径（m）
	const float ORBIT_RZ = 19.0f;          // 奥行きの半径（m）
	const float ORBIT_SPEED_DEG = 6.0f;    // 1 秒に回る角度
	const float ORBIT_START_DEG = 200.0f;  // 最初の角度（斜め前から）
	const float CAM_HEIGHT = 4.5f;         // カメラの、床からの高さ
	const float LOOK_HEIGHT = 2.2f;        // 見る点の、床からの高さ
	const float VIEW_NEAR = 0.3f;
	const float VIEW_FAR = 200.0f;

	// 光：天井の照明の下に点光源を 4 つ。日の光は弱く、環境光で暗い所を少し持ち上げる
	const Vector3 SUN_DIR(0.25f, -1.0f, 0.35f);
	const Vector3 SUN_COLOR(0.35f, 0.35f, 0.37f);
	const Vector3 AMBIENT(0.42f, 0.43f, 0.46f);
	const Vector3 LAMP_COLOR(1.0f, 0.95f, 0.85f);
	const float LAMP_RANGE = 34.0f;
	const float LAMP_Y = 14.6f;            // 照明の板（15.4 m）のすぐ下
	const float LAMP_XZ[4][2] = { { -10.0f, -12.0f }, { 10.0f, -12.0f }, { -10.0f, 12.0f }, { 10.0f, 12.0f } };
}

bool Hangar::Start()
{
	// 来たときの光とカメラを覚えておく（Cleanup で戻す）
	m_savedLight = SceneLight::GetInstance().GetLightData();
	m_savedNear = g_camera3D->GetNear();
	m_savedFar = g_camera3D->GetFar();
	m_saved = true;

	SceneLight& light = SceneLight::GetInstance();
	Vector3 dir = SUN_DIR;
	dir.Normalize();
	light.SetDirection(dir);
	light.SetColor(SUN_COLOR);
	light.SetAmbientLight(AMBIENT);
	light.GetLightData().fogDensity = 0.0f;   // 部屋の中に霧はかけない
	for (int i = 0; i < 4; i++) {
		PointLight p;
		p.position = HANGAR_ORIGIN + Vector3(LAMP_XZ[i][0], LAMP_Y, LAMP_XZ[i][1]);
		p.range = LAMP_RANGE;
		p.color = LAMP_COLOR;
		light.SetPointLight(i, p);
	}
	light.SetNumPointLights(4);

	// 部屋（影は落とさない・受けない。点光源と環境光で見せる）
	m_room.Init(ROOM_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_room.SetPosition(HANGAR_ORIGIN);
	m_room.Update();

	// 自機：戦闘と同じ大きさ（全長 19 m）と向きの補正（ModelProfile.cpp の表）
	m_plane.Init(PLANE_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_profile = ModelProfiles::Get().Find(PLANE_MODEL);
	m_plane.SetScale({ m_profile->scale, m_profile->scale, m_profile->scale });
	Quaternion yaw;
	yaw.SetRotationDegY(PLANE_YAW_DEG);
	m_plane.SetRotation(m_profile->Compose(yaw));
	m_plane.SetPosition(HANGAR_ORIGIN + Vector3(0.0f, PLANE_HEIGHT, 0.0f));
	m_plane.Update();

	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	m_angle = ORBIT_START_DEG;
	UpdateCamera(0.0f);
	return true;
}

void Hangar::Update()
{
	UpdateCamera(g_gameTime->GetFrameDeltaTime());
}

// カメラ：機体のまわりを、だ円でゆっくり回る
void Hangar::UpdateCamera(float dt)
{
	m_angle = std::fmod(m_angle + ORBIT_SPEED_DEG * dt, 360.0f);
	const float rad = m_angle * 3.14159265f / 180.0f;
	const Vector3 eye = HANGAR_ORIGIN + Vector3(std::sin(rad) * ORBIT_RX, CAM_HEIGHT, std::cos(rad) * ORBIT_RZ);
	const Vector3 look = HANGAR_ORIGIN + Vector3(0.0f, LOOK_HEIGHT, 0.0f);
	g_camera3D->SetPosition(eye);
	g_camera3D->SetTarget(look);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

void Hangar::Render(RenderContext& rc)
{
	m_room.Draw(rc);
	m_plane.Draw(rc);
}

void Hangar::Cleanup()
{
	if (!m_saved) return;
	SceneLight::GetInstance().GetLightData() = m_savedLight;   // 光を、来たときのまま戻す（点光源の数も）
	g_camera3D->SetNear(m_savedNear);
	g_camera3D->SetFar(m_savedFar);
	g_camera3D->Update();
	m_saved = false;
}
