#pragma once
#include <algorithm>
#include "../Weather/SkyModel.h"
#include "../Weather/SkyCube.h"
#include "../Weather/Cloud/CloudRenderer.h"
#include "../Weather/Cloud/CloudField.h"
#include "../Weather/Rain/RainState.h"
#include "../Weather/Lightning/LightningState.h"
#include "../Weather/Storm/StormField.h"
#include "../Weather/Storm/GlobalStorm.h"
#include "../Weather/Wind/WindField.h"
#include "../Object/Actor/Aircraft.h"
#include "../Effect/ParticleSystem.h"

/// <summary>
/// 見た目のマネージャー。空・雲・雨・雷・霧・光・時刻・着氷の画面効果を、ここ 1 か所で持つ。
/// SoundManager と同じく、外から Find() で取って、状態やイベントから見た目に干渉できる。
///   VisualManager::Find()->Flash(赤, 0.35f, 0.5f);   // 画面を赤く点滅
///   VisualManager::Find()->Strike(pos);              // 雷を落とす
///   VisualManager::Find()->SetTimeOfDay(18.0f);      // 夕方にする
/// Game が NewGO で作り、Game が消えるときに一緒に消す（Game が持っていた天候まわりを引き受けた）。
/// </summary>
class VisualManager : public IGameObject
{
public:
    /// <summary>いまのマネージャー。無ければ nullptr（呼ぶ側で確認する）。</summary>
    static VisualManager* Find() { return Slot(); }

    VisualManager() { Slot() = this; }
    ~VisualManager() { if (Slot() == this) Slot() = nullptr; }

    bool Start() override;

    void Update() override;

    void Render(RenderContext& rc) override { (void)rc; }

    /// <summary>描く準備ができているか（Start が終わったか）。</summary>
    bool IsReady() const { return m_ready; }
    /// <summary>空を描く（地面より先に）。</summary>
    void DrawSky(RenderContext& rc) { if (m_ready) m_sky.Draw(rc); }
    /// <summary>雲を描く（地面より後に）。</summary>
    void DrawClouds(RenderContext& rc) { if (m_ready) m_cloudView.Draw(rc); }

    // ---- 外から見た目に干渉する窓口 ----

    /// <summary>画面を、色を付けて一瞬光らせる。警報の赤い点滅などに使う。</summary>
    /// <param name="color">光の色。</param>
    /// <param name="strength">最初の強さ（0 から 1）。</param>
    /// <param name="duration">消えるまでの時間（秒）。</param>
    void Flash(const Vector3& color, float strength, float duration);
    /// <summary>いますぐ雷を 1 回落とす。</summary>
    void Strike(const Vector3& center) { m_lightning.Trigger(center); }
    /// <summary>時刻（0 から 24）。</summary>
    void  SetTimeOfDay(float h) { m_hour = h; }
    float TimeOfDay() const { return m_hour; }
    /// <summary>実時間 1 秒でゲーム内の時刻が何分進むか（0 なら止まる）。</summary>
    void SetTimeSpeed(float minPerSec) { m_timeSpeed = minPerSec; }
    /// <summary>嵐の中心での雨の強さ（0 から 1）。</summary>
    void SetStormStrength(float s) { m_stormStrength = s; }
    /// <summary>霧の濃さ（雨でさらに濃くなる）。</summary>
    void SetFogDensity(float d) { m_fogDensity = d; }

    /// <summary>出撃の開始時に呼ぶ。probability（0〜1）の確率で、全域ストームを発生させる。</summary>
    /// <param name="seed">乱数の種（出撃ごとに変える）。</param>
    /// <param name="probability">発生する確率（0.05 = 5%）。</param>
    /// <returns>発生させたら true。</returns>
    bool RollGlobalStorm(unsigned seed, float probability);
    /// <summary>いまの雨の強さ（0 から 1）。</summary>
    float Rain() const { return m_rainState.current; }

    /// <summary>ライトの値（ImGui のライト調整が読み書きする）。</summary>
    LightData& Light() { return m_light; }

    /// <summary>Weather ウィンドウ（ImGui）。</summary>
    void DrawDebugUi();

private:
    static VisualManager*& Slot() { static VisualManager* p = nullptr; return p; }

    // 時刻から空・光・霧を決めて、エンジンに渡す（Game::UpdateWeather だったもの）
    void UpdateWeather(float dt);

    SkyCube       m_sky;
    CloudRenderer m_cloudView;
    RainState     m_rainState;
    LightningState m_lightning;
    LightData     m_light;
    bool  m_ready = false;
    float m_hour = 10.0f;            // 時刻 (0-24)
    float m_timeSpeed = 0.0f;        // ゲーム内の分/実時間の秒（0 なら止まる）
    float m_fogDensity = 0.00008f;
    float m_stormStrength = 0.8f;    // 嵐の強さ（嵐の中心での雨の強さ 0～1）
    bool  m_stormsEnabled = true;    // false なら嵐の場所を無視して、どこでも同じ強さで降る（確認用）

    Vector3 m_flashColor = Vector3::Zero;
    float   m_flashStrength = 0.0f;
    float   m_flashDecay = 0.0f;
};
