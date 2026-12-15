#include "stdafx.h"
#include "BaseOffice.h"
#include <cmath>

namespace {
	// 部屋の置き場：地面の下の離れた所（整備場と同じ考え方。閉じた箱なので、外は見えない）
	const Vector3 ORIGIN(0.0f, -5000.0f, 0.0f);
	const char* const ROOM_MODEL = "Assets/modelData/office.tkm";     // 床の真ん中が原点、+Z が机と窓、単位 m
	const char* const BODY_MODEL = "Assets/modelData/pilot.tkm";      // 部屋と同じ座標で作ってある
	const char* const HEAD_MODEL = "Assets/modelData/pilot_head.tkm";
	const char* const ARM_MODEL = "Assets/modelData/pilot_arm.tkm";
	const char* const PAPER_MODEL = "Assets/modelData/office_paper.tkm";

	// 部品の付け根（部屋の中の位置）
	const Vector3 NECK_POS(0.0f, 1.27f, 0.78f);
	const Vector3 SHOULDER_POS(0.25f, 1.25f, 0.75f);
	const Vector3 PAPER_POS(0.18f, 0.782f, 1.68f);
	const float PAPER_YAW_DEG = -8.0f;

	// 書く動き：小さく左右に揺らし、ときどき手を止める
	const float WRITE_PERIOD = 4.0f;       // 書く → 止まる、の 1 回の秒
	const float WRITE_PAUSE = 0.8f;        // そのうち、手を止める秒
	const float SCRIBBLE_DEG = 3.0f;       // 細かい揺れ（1 文字ずつ）
	const float SCRIBBLE_SPEED = 9.0f;
	const float LINE_DEG = 4.0f;           // 大きな揺れ（行を右へ進む）
	const float LINE_SPEED = 2.3f;
	const float HEAD_DOWN_DEG = 12.0f;     // 紙を見下ろす角度
	const float HEAD_TILT_DEG = 4.0f;      // ときどき首をかしげる大きさ

	// カメラ：斜め後ろ・肩の上から、机の上の紙を見る
	const Vector3 EYE_CENTER(0.9f, 1.75f, -0.2f);
	const float EYE_SWAY = 0.18f;          // 横に揺れる幅（m）
	const float EYE_SWAY_SPEED = 0.15f;
	const Vector3 LOOK(0.1f, 0.95f, 1.6f);
	const float VIEW_NEAR = 0.05f, VIEW_FAR = 50.0f;

	// 光：夕方の色の光を部屋の手前から（窓の明るい板と、パイロットの背中を照らす）、机の灯りと天井の灯り
	const Vector3 SUN_DIR(-0.2f, -0.6f, 1.0f);
	const Vector3 SUN_COLOR(0.55f, 0.40f, 0.26f);
	const Vector3 AMBIENT(0.30f, 0.30f, 0.33f);
	const Vector3 DESK_LAMP_POS(0.8f, 1.05f, 1.98f);
	const Vector3 DESK_LAMP_COLOR(1.6f, 1.2f, 0.7f);
	const float DESK_LAMP_RANGE = 2.6f;
	const Vector3 CEILING_LAMP_POS(0.0f, 2.8f, -0.6f);
	const Vector3 CEILING_LAMP_COLOR(0.75f, 0.78f, 0.85f);
	const float CEILING_LAMP_RANGE = 6.0f;

	const float PI = 3.14159265f;
}

bool BaseOffice::Start()
{
	// 来たときの光とカメラを覚えておく（Cleanup で戻す）
	m_savedLight = SceneLight::GetInstance().GetLightData();
	m_savedNear = g_camera3D->GetNear();
	m_savedFar = g_camera3D->GetFar();
	m_saved = true;
	RenderingEngine::GetInstance().SetIcing(0.0f);   // 戦闘の雨・着氷を持ち越さない
	RenderingEngine::GetInstance().SetRain(0.0f);
	SetupLight();

	// 部屋とパイロット（影は使わない。点光源と環境光で見せる）
	m_room.Init(ROOM_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_room.SetPosition(ORIGIN);
	m_room.Update();
	m_body.Init(BODY_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_body.SetPosition(ORIGIN);
	m_body.Update();
	m_head.Init(HEAD_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_arm.Init(ARM_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	m_paper.Init(PAPER_MODEL, nullptr, 0, enModelUpAxisY, false, false);
	Quaternion paperYaw;
	paperYaw.SetRotationDegY(PAPER_YAW_DEG);
	m_paper.SetRotation(paperYaw);
	m_paper.SetPosition(ORIGIN + PAPER_POS);
	m_paper.Update();

	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	UpdatePilot(0.0f);
	UpdateCamera(0.0f);
	return true;
}

void BaseOffice::SetupLight()
{
	SceneLight& light = SceneLight::GetInstance();
	Vector3 dir = SUN_DIR;
	dir.Normalize();
	light.SetDirection(dir);
	light.SetColor(SUN_COLOR);
	light.SetAmbientLight(AMBIENT);
	light.GetLightData().fogDensity = 0.0f;   // 部屋の中に霧はかけない

	PointLight desk;
	desk.position = ORIGIN + DESK_LAMP_POS;
	desk.range = DESK_LAMP_RANGE;
	desk.color = DESK_LAMP_COLOR;
	light.SetPointLight(0, desk);
	PointLight ceiling;
	ceiling.position = ORIGIN + CEILING_LAMP_POS;
	ceiling.range = CEILING_LAMP_RANGE;
	ceiling.color = CEILING_LAMP_COLOR;
	light.SetPointLight(1, ceiling);
	light.SetNumPointLights(2);
}

void BaseOffice::Update()
{
	m_time += g_gameTime->GetFrameDeltaTime();
	UpdatePilot(m_time);
	UpdateCamera(m_time);
}

// 書く腕と、頭の傾き
void BaseOffice::UpdatePilot(float t)
{
	// 書いている間は 1、手を止めている間は 0（なめらかに切り替える）
	const float phase = std::fmod(t, WRITE_PERIOD);
	float writing = 1.0f;
	if (phase > WRITE_PERIOD - WRITE_PAUSE) {
		const float p = (phase - (WRITE_PERIOD - WRITE_PAUSE)) / WRITE_PAUSE;   // 0 → 1
		writing = 0.5f + 0.5f * std::cos(p * 2.0f * PI);                         // 1 → 0 → 1
	}
	const float yawDeg = (std::sin(t * SCRIBBLE_SPEED) * SCRIBBLE_DEG + std::sin(t * LINE_SPEED) * LINE_DEG) * writing;
	const float pitchDeg = std::sin(t * SCRIBBLE_SPEED * 1.4f) * 1.5f * writing;
	Quaternion armYaw, armPitch;
	armYaw.SetRotationDegY(yawDeg);
	armPitch.SetRotationDeg(Vector3::AxisX, pitchDeg);
	Quaternion arm = armYaw;
	arm.Multiply(armPitch);
	m_arm.SetRotation(arm);
	m_arm.SetPosition(ORIGIN + SHOULDER_POS);
	m_arm.Update();

	// 頭：紙を見下ろし、ゆっくり首をかしげる（手を止めると、少し顔を上げる）
	Quaternion nod, tilt;
	nod.SetRotationDeg(Vector3::AxisX, HEAD_DOWN_DEG * (0.6f + 0.4f * writing) + std::sin(t * 0.7f) * 2.0f);
	tilt.SetRotationDeg(Vector3::AxisZ, std::sin(t * 0.4f) * HEAD_TILT_DEG);
	Quaternion head = tilt;
	head.Multiply(nod);
	m_head.SetRotation(head);
	m_head.SetPosition(ORIGIN + NECK_POS);
	m_head.Update();
}

void BaseOffice::UpdateCamera(float t)
{
	const Vector3 eye = ORIGIN + EYE_CENTER + Vector3(std::sin(t * EYE_SWAY_SPEED) * EYE_SWAY, 0.0f, 0.0f);
	g_camera3D->SetPosition(eye);
	g_camera3D->SetTarget(ORIGIN + LOOK);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

void BaseOffice::Render(RenderContext& rc)
{
	m_room.Draw(rc);
	m_body.Draw(rc);
	m_head.Draw(rc);
	m_arm.Draw(rc);
	m_paper.Draw(rc);
}

void BaseOffice::Cleanup()
{
	if (!m_saved) return;
	SceneLight::GetInstance().GetLightData() = m_savedLight;   // 光を、来たときのまま戻す（点光源の数も）
	g_camera3D->SetNear(m_savedNear);
	g_camera3D->SetFar(m_savedFar);
	g_camera3D->Update();
	m_saved = false;
}
