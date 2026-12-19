// PlayerCamera.h
#pragma once
class Aircraft;

/// <summary>
/// 自機を映すカメラ。本家エースコンバット 7 と同じく、
///   右スティック：見回す（離すと、前に戻る）
///   右スティック押し込み：視点の切り替え（後ろから ⇔ 操縦席）
///   ※ 左右のスティックを両方押し込んだときは、フレア（PlayerPilot）なので、視点は変えない
/// </summary>
class PlayerCamera : public IGameObject
{
public:
    bool Start() override;
    void Update() override;
    void SetTarget(Aircraft* target);
    /// <summary>止める・戻す（演出のカメラ EventCamera が映している間は止める）。戻すと、自機の後ろからすぐ始まる。</summary>
    void SetPaused(bool paused);
    /// <summary>次のフレームで、カメラを一気に正しい場所へ置く（機体を遠くへ移したとき）。</summary>
    void Snap() { m_initialized = false; }
    void Render(RenderContext& rc) override;   // 操縦席の視点のときだけ、操縦席の中（計器盤・ひさし・枠・計器の画面）を描く
    ~PlayerCamera() override;   // 画角を元に戻す（ほかの画面のカメラに、広げた画角を残さない）

private:
    enum class View { Chase, Cockpit };   // 後ろから / 操縦席

    void UpdateViewSwitch();              // 右スティック押し込みで、視点を切り替える
    void UpdateCockpit(const Vector3& eye);   // 操縦席のモデルを、目の位置と機体の向きに合わせて置く
    void UpdateLook(float dt);            // 右スティックで、見回す向きを決める
    void UpdateSpeedFeel(const Vector3& camPos, const Vector3& lookDir, float dt);   // 速さを感じさせる：画角を広げ、風の筋を流す（作業表 No.46）

    Aircraft* m_target = nullptr;
    Vector3   m_cameraPos = Vector3::Zero;   // 後ろからの視点：機体からのカメラのずれ（操縦席の視点：カメラの位置）
    bool      m_initialized = false;
    bool      m_paused = false;

    View  m_view = View::Chase;
    float m_lookYaw = 0.0f;      // 見回している左右の角度（ラジアン。+ = 右）
    float m_lookPitch = 0.0f;    // 見回している上下の角度（ラジアン。+ = 上）
    bool  m_rsHeld = false;      // 右スティックを押し込んでいる途中か
    bool  m_rsCombo = false;     // 押し込んでいる間に、左スティックも押し込んだか（フレア）
    int   m_lastHits = 0;        // 前のフレームの、機体が当たった回数（増えたら揺らす）
    bool  m_hitsSeen = false;    // 当たった回数を、一度でも読んだか
    float m_hitShake = 0.0f;     // 当たったときの揺れの、残りの秒
    float m_baseFov = 0.0f;      // 始めの画角（ラジアン。消えるときに戻す）
    float m_fov = 0.0f;          // いまの画角（速いほど広げる。作業表 No.46）
    ModelRender m_cockpit;           // 操縦席の中のモデル（cockpit.tkm）
    bool  m_cockpitPlaced = false;   // 操縦席のモデルを置いたか（置いたときだけ描く）
    float m_streakAcc = 0.0f;    // 風の筋の粒を出す、端数の数
};
