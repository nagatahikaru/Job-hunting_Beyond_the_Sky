#include "stdafx.h"
#include "StagePreview.h"
#include <cmath>
#include "../../Visual/VisualManager.h"

namespace {
	const float HOUR = 11.0f;                   // 時刻（昼。地形がいちばん見やすい）
	const float FOG_DENSITY = 0.00001f;         // 霧（戦闘中の 1/8。遠くの山まで見えるように）
	const float VIEW_NEAR = 10.0f, VIEW_FAR = 220000.0f;   // 上空から陸全体（内陸は ±60 km）を見るので、遠くまで

	const unsigned CLOUD_SEED = 77;
	const int   CLOUD_CLUSTERS = 6;

	// カメラの回り方（陸の広さの半分 = half に対する倍率）
	const float ORBIT_RADIUS_MUL = 1.15f;       // 陸の真ん中から、これだけ離れて回る（陸全体が画面に入る）
	const float ORBIT_HEIGHT_MUL = 0.5f;        // この高さから見下ろす
	const float ORBIT_MIN_HEIGHT = 2500.0f;     // 小さい陸（街）でも、これより低くはしない
	const float ORBIT_PERIOD = 70.0f;           // 1 周する秒数（ゆっくり）
	const float BOB_AMOUNT = 0.15f;             // 高さを、ゆっくり上下させる割合（単調に見えないように）
	const float BOB_PERIOD = 23.0f;
	const float LOOK_UP_MUL = 0.05f;            // 見る場所を、地面より少し上にする（山の頂上が真ん中に来るくらい）
	const float CAMERA_FOLLOW = 1.5f;           // カメラが、回る道にそって動く速さ（大きいほど速い）

	// 地形を入れ替えるとき：暗くする → 真っ暗の間に入れ替える → 明るくする
	const float FADE_OUT_TIME = 0.25f;          // 暗くなるまでの秒
	const float FADE_IN_TIME = 0.25f;           // 明るくなるまでの秒

	const TerrainType TYPES[] = { TerrainType::Sea, TerrainType::Mountain, TerrainType::City, TerrainType::MountainCity, TerrainType::Coast, TerrainType::Inland };
}

bool StagePreview::Start()
{
	// 光：時刻から決める（空・雲の色とそろう）。タイトルの空と同じ作り方
	const weather::SkyState s = weather::EvaluateSky(HOUR);
	SceneLight::GetInstance().SetDirection(s.lightDir);
	SceneLight::GetInstance().SetColor(s.sunColor);
	SceneLight::GetInstance().SetAmbientLight(s.ambient);
	SceneLight::GetInstance().SetSpecPow(100.0f);

	// 雲（VisualManager より先に用意する）
	StormField::Get().Clear();
	GlobalStorm::Get().Reset();
	CloudField::Get().Generate(CLOUD_SEED, CLOUD_CLUSTERS, CloudRenderer::VIEW_RANGE);

	m_visual = NewGO<VisualManager>(0, "previewVisual");
	m_visual->SetTimeOfDay(HOUR);
	m_visual->SetFogDensity(FOG_DENSITY);

	// 地形は全種類、先に読み込んでおく（見た目だけ）
	static_assert(sizeof(TYPES) / sizeof(TYPES[0]) == TYPE_COUNT, "TYPES と TYPE_COUNT をそろえる");
	for (int i = 0; i < TYPE_COUNT; i++) m_stage[i].InitPreview(TYPES[i]);

	g_camera3D->SetNear(VIEW_NEAR);
	g_camera3D->SetFar(VIEW_FAR);
	m_ready = true;
	UpdateCamera(0.0f, true);   // 最初のフレームから、正しい場所を見る
	return true;
}

void StagePreview::Show(TerrainType type)
{
	if (!m_ready) { m_type = type; return; }   // Start の前：最初から、その地形を見せる
	if (type == m_type) {
		m_hasPending = false;   // 暗くしている途中で元の地形に戻った：入れ替えずに、そのまま明るくする
		return;
	}
	m_pending = type;           // 暗くしている途中なら、行き先だけを差し替える。明るくしている途中なら、そこから暗くし直す
	m_hasPending = true;
}

void StagePreview::UpdateFade(float dt)
{
	if (m_hasPending) {
		m_fade = (std::min)(1.0f, m_fade + dt / FADE_OUT_TIME);
		if (m_fade >= 1.0f) {   // 真っ暗：地形を入れ替えて、カメラを新しい場所へ一気に置く
			m_type = m_pending;
			m_hasPending = false;
			m_snap = true;
		}
	}
	else {
		m_fade = (std::max)(0.0f, m_fade - dt / FADE_IN_TIME);
	}
}

void StagePreview::Update()
{
	if (!m_ready) return;
	const float dt = g_gameTime->GetFrameDeltaTime();
	UpdateFade(dt);
	m_stage[static_cast<int>(m_type)].Update();   // 見せている地形だけ動かす（海の波）
	UpdateCamera(dt, m_snap);
	m_snap = false;
}

void StagePreview::UpdateCamera(float dt, bool snap)
{
	const Terrain& stage = m_stage[static_cast<int>(m_type)];
	const Vector3 center = stage.LandCenter();
	const float half = stage.LandHalfSize();

	// 陸の真ん中のまわりを回る。高さは、ゆっくり上下させる
	const float TWO_PI = 6.2831853f;
	m_angle += dt * TWO_PI / ORBIT_PERIOD;
	m_bobTime += dt;
	const float radius = half * ORBIT_RADIUS_MUL;
	const float baseHeight = (std::max)(half * ORBIT_HEIGHT_MUL, ORBIT_MIN_HEIGHT);
	const float height = baseHeight * (1.0f + BOB_AMOUNT * std::sin(m_bobTime * TWO_PI / BOB_PERIOD));
	const Vector3 wantPos = center + Vector3(std::sin(m_angle) * radius, height, std::cos(m_angle) * radius);
	const Vector3 wantLook = center + Vector3(0.0f, half * LOOK_UP_MUL, 0.0f);

	if (snap) { m_camPos = wantPos; m_camLook = wantLook; }
	else {
		const float t = 1.0f - std::exp(-CAMERA_FOLLOW * dt);   // 地形が変わったときも、ふわっと移る
		m_camPos += (wantPos - m_camPos) * t;
		m_camLook += (wantLook - m_camLook) * t;
	}

	g_camera3D->SetPosition(m_camPos);
	g_camera3D->SetTarget(m_camLook);
	g_camera3D->SetUp(Vector3::AxisY);
	g_camera3D->Update();
}

void StagePreview::Render(RenderContext& rc)
{
	if (!m_ready) return;
	if (m_visual) m_visual->DrawSky(rc);   // 空 → 地形 → 雲 の順（Game::Render と同じ）
	m_stage[static_cast<int>(m_type)].Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
}

void StagePreview::Cleanup()
{
	if (m_visual) { DeleteGO(m_visual); m_visual = nullptr; }
	CloudField::Get().Clear();
	RenderingEngine::GetInstance().SetIcing(0.0f);   // 次の画面に持ち越さない
	RenderingEngine::GetInstance().SetRain(0.0f);
}
