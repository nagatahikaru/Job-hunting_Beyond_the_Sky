#include "stdafx.h"
#include "VisualManager.h"
#include <algorithm>
#include <random>
#include "imgui.h"
#include "../Object/PauseFlag.h"
#include "../Debug/FrameProfiler.h"

bool VisualManager::Start()
{
    m_sky.Init();          // 空
    m_cloudView.Init();    // 雲の見た目（雲のデータは Game が先に作っておく）
    m_ready = true;
    return true;
}

void VisualManager::Update()
{
    if (!m_ready || pauseflag::IsPaused()) return;     // ポーズ中は時刻も天候も止める
    ProfScope ps(prof::Id::Visual);   // 天候・空・雲の更新の時間を測る（FPS の調査）
    UpdateWeather(g_gameTime->GetFrameDeltaTime());
}

bool VisualManager::RollGlobalStorm(unsigned seed, float probability)
{
    GlobalStorm::Get().Reset();   // 前の出撃の状態を捨てる（雲は作り直し済み）
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    if (dist(rng) >= probability) return false;
    GlobalStorm::Get().Start(Vector3::Zero, seed);
    return true;
}

void VisualManager::Flash(const Vector3& color, float strength, float duration)
{
    m_flashColor = color;
    m_flashStrength = (std::max)(m_flashStrength, strength);
    m_flashDecay = strength / (std::max)(duration, 0.01f);
}

void VisualManager::DrawDebugUi()
{
    Aircraft* player = FindGO<Aircraft>("player");
    const bool playerOk = player && Aircraft::Exists(player);

    ImGui::Begin("Weather");
    ImGui::SliderFloat("Hour", &m_hour, 0.0f, 24.0f);
    ImGui::SliderFloat("Time Speed (min/sec)", &m_timeSpeed, 0.0f, 120.0f);
    ImGui::SliderFloat("Fog Density", &m_fogDensity, 0.0f, 0.0003f, "%.6f");
    ImGui::SliderFloat("Storm Strength", &m_stormStrength, 0.0f, 1.0f);
    ImGui::Checkbox("Storms by location", &m_stormsEnabled);
    ImGui::Text("Rain now: %.2f", m_rainState.current);
    {
        const GlobalStorm& gs = GlobalStorm::Get();
        static const char* PHASE_NAME[] = { "Idle", "Forming", "Mature", "Dissipating" };
        ImGui::Text("Global storm: %s  strength %.2f", PHASE_NAME[static_cast<int>(gs.GetPhase())], gs.Strength());
        if (ImGui::Button("Global storm now")) GlobalStorm::Get().Start(Vector3::Zero, std::random_device{}());
    }
    {
        float edge;
        if (StormField::Get().NearestEdgeDistance(g_camera3D->GetPosition(), edge)) {
            ImGui::Text(edge < 0.0f ? "In storm (%.0f m from edge)" : "Nearest storm edge: %.0f m", edge < 0.0f ? -edge : edge);
        }
    }
    ImGui::Checkbox("Lightning", &m_lightning.enabled);
    ImGui::SameLine();
    if (ImGui::Button("Strike now")) m_lightning.Trigger(g_camera3D->GetPosition());
    ImGui::SliderFloat("Wind Speed", &WindField::Get().speed, 0.0f, 150.0f);
    ImGui::SliderFloat("Wind Heading (deg)", &WindField::Get().headingDeg, 0.0f, 360.0f);
    ImGui::SliderFloat("Wind Gust", &WindField::Get().gust, 0.0f, 1.0f);
    if (playerOk) {
        float wx, wy, wz;
        const Vector3 pp = player->GetPosition();
        WindField::Get().VelocityAt(pp.x, pp.y, pp.z, wx, wy, wz);
        ImGui::Text("Wind here: (%.1f, %.1f, %.1f)", wx, wy, wz);

        const WeatherStatus& ws = player->GetWeather();
        ImGui::Separator();
        ImGui::Text("Cloud density: %.2f %s", ws.density, ws.InCloud() ? "(IN CLOUD)" : "");
        ImGui::Text("Icing: stage %d", ws.Stage());
        ImGui::ProgressBar(ws.icing);
        ImGui::Text("Vibration: %.2f  LockTime x%.2f", ws.vibration, ws.LockTimeMultiplier());
        float dist; Vector3 dir;
        if (CloudField::Get().Nearest(player->GetPosition(), dist, dir)) {
            ImGui::Text("Nearest cloud: %.0f m  dir (%.2f, %.2f, %.2f)", dist, dir.x, dir.y, dir.z);
        }
    }
    ImGui::End();
}

void VisualManager::UpdateWeather(float dt)
{
    // 時間を進める（m_timeSpeed は「実時間1秒で、ゲーム内の時刻が何分進むか」。0 なら止まる）
    m_hour += dt * m_timeSpeed / 60.0f;
    if (m_hour >= 24.0f) m_hour -= 24.0f;

    weather::SkyState s = weather::EvaluateSky(m_hour);

    // 雨：強さをなめらかに追いかけて、光・空を弱める（霧は下で濃くする）
    // 雨の強さ = 嵐の強さ × いまのカメラ位置が嵐の中にどれだけ入っているか（嵐の外では降らない）
    float coverage = m_stormsEnabled ? StormField::Get().CoverageAt(g_camera3D->GetPosition()) : 1.0f;
    coverage = (std::max)(coverage, GlobalStorm::Get().CoverageAt(g_camera3D->GetPosition()));   // 全域ストームがあれば、強いほうを採る
    m_rainState.target = m_stormStrength * coverage;
    m_rainState.Update(dt);

    // 風：時間を進めて、雲と嵐を風で流す
    WindField::Get().Update(dt);
    {
        float vx, vz;
        WindField::Get().BaseVelocity(vx, vz);
        CloudField::Get().Drift(vx, vz, dt);
        StormField::Get().Drift(vx, vz, dt);
        GlobalStorm::Get().Update(dt, vx, vz);
    }
    {
        const float rl = m_rainState.LightMultiplier();
        const float ra = m_rainState.AmbientMultiplier();
        const float g = m_rainState.SkyGrayBlend();
        s.sunColor.x *= rl;  s.sunColor.y *= rl;  s.sunColor.z *= rl;
        s.ambient.x *= ra;   s.ambient.y *= ra;   s.ambient.z *= ra;
        // 空は「同じ明るさの灰色」に寄せる（暗い夜は暗いまま）
        const float lum = (s.skyColor.x + s.skyColor.y + s.skyColor.z) / 3.0f * 0.85f;
        s.skyColor.x += (lum - s.skyColor.x) * g;
        s.skyColor.y += (lum - s.skyColor.y) * g;
        s.skyColor.z += (lum - s.skyColor.z) * g;
    }

    // 雷：光った一瞬、空と環境光を白く持ち上げる（雲は環境光で染まるので、雲も一緒に光る）
    m_lightning.Update(dt, m_rainState.current, g_camera3D->GetPosition());
    {
        const float fl = m_lightning.Flash();
        s.ambient.x += fl * 0.9f;  s.ambient.y += fl * 0.9f;  s.ambient.z += fl * 1.0f;
        s.skyColor.x += (0.85f - s.skyColor.x) * fl * 0.7f;
        s.skyColor.y += (0.90f - s.skyColor.y) * fl * 0.7f;
        s.skyColor.z += (1.00f - s.skyColor.z) * fl * 0.7f;
    }

    // 外から頼まれた点滅（警報の赤など）：環境光に色を足す。時間で薄れていく
    if (m_flashStrength > 0.0f) {
        s.ambient.x += m_flashColor.x * m_flashStrength;
        s.ambient.y += m_flashColor.y * m_flashStrength;
        s.ambient.z += m_flashColor.z * m_flashStrength;
        m_flashStrength = (std::max)(0.0f, m_flashStrength - m_flashDecay * dt);
    }

    // ライト調整ウィンドウ（Game の ImGui）が、この値を表示・上書きできるように m_light に入れる
    m_light.direction    = s.lightDir;
    m_light.ligColor     = s.sunColor;
    m_light.ambientLight = s.ambient;

    const Vector3 toSun(-s.lightDir.x, -s.lightDir.y, -s.lightDir.z);
    m_sky.Update(g_camera3D->GetPosition(), weather::EvaluateSkyWeights(m_hour));
    // 雲：太陽の向き（光が進む向きの逆）と色を渡して、時間帯に合わせて染める
    m_cloudView.Update(g_camera3D->GetPosition(), toSun, s.sunColor, s.ambient);
    if (ParticleSystem* ps = ParticleSystem::Get()) ps->SetLighting(toSun, s.sunColor, s.ambient);
    RenderingEngine::GetInstance().SetSkyColor(s.skyColor);
    SceneLight::GetInstance().SetFog(s.skyColor, m_fogDensity * m_rainState.FogMultiplier());   // 空の色 = 霧の色 → 地平線がなじむ

    // 着氷の画面エフェクト：プレイヤーの着氷の量をそのまま渡す（機体がなければ 0）
    float icing = 0.0f;
    Aircraft* player = FindGO<Aircraft>("player");
    if (player && Aircraft::Exists(player)) {
        // 雲の中の着氷（6000〜8500 m の雲）の量で、画面を凍らせる
        icing = player->GetWeather().icing;
    }
    RenderingEngine::GetInstance().SetIcing(icing);
    RenderingEngine::GetInstance().SetRain(m_rainState.current);
}
