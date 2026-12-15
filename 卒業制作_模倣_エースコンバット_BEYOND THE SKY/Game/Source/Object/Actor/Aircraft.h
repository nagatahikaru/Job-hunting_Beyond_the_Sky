#pragma once
#include <memory>
#include <vector>
#include "Pilot/IPilot.h"
#include "WeaponSystem/WeaponSystem.h"
#include "../../Weather/Cloud/WeatherStatus.h"
#include "EngineFlameout.h"
#include "../../Effect/ParticleSystem.h"
#include "../../Effect/AeroEffects.h"
#include "../ModelProfile.h"

enum class Team { Ally, Enemy };

class Aircraft;

/// 撃墜の記録 1 件（どちらの陣営の機体が、誰に落とされたか）
struct DownedRecord
{
    Team team = Team::Enemy;              // 落ちた機体の陣営
    const Aircraft* attacker = nullptr;   // 落とした機体（撃たれずに落ちたら nullptr）。比べるだけに使う
};

class Aircraft : public IGameObject
{
public:
    ~Aircraft();

    // NewGO の直後に呼ぶ（Start が走る前に）
    void Setup(const char* tkmPath, Team team, const Vector3& pos,
        std::unique_ptr<IPilot> pilot);

    /// 出撃するときの向き（Setup の後、Start の前に呼ぶ。呼ばなければ +Z 向き）
    void SetInitialRotation(const Quaternion& rot) { m_initialRot = rot; }

    bool Start() override;
    void Update() override;
    void Render(RenderContext& rc) override;
    /// <summary>機体のモデルを描くか（操縦席の視点では、カメラが自機を描かないようにする）。</summary>
    void SetModelVisible(bool visible) { m_modelVisible = visible; }

    // ---- 外から見える情報（AI・ミサイル・カメラが使う）----
    Vector3    GetPosition() const { return m_position; }
    Vector3    GetForward()  const { return m_forward; }
    Vector3    GetUp()       const { return m_up; }
    Vector3    GetRight()    const { return m_right; }
    Quaternion GetRotation() const { return m_rot; }
    float      GetSpeed()    const { return m_speed; }
    float      GetThrottle() const { return m_throttle; }
    /// <summary>最高速度の倍率（1 = ふつう）。難易度 EASY の敵は 0.55（45% 遅い。作業表 No.31）。出撃の直後に 1 回だけ決める。</summary>
    void       SetSpeedScale(float s) { m_speedScale = s; }
    float      GetSpeedScale() const { return m_speedScale; }   // スロットル（0～1。エンジンをふかしている割合）
    Team       GetTeam()     const { return m_team; }
    IPilot*    GetPilot()    const { return m_pilot.get(); }   // 操縦している人（AI どうしで知らせ合うのに使う）

    // ---- ダメージ ----
    // attacker：撃った機体（戦果の記録に使う。比べるだけで、中身は触らない）。地形など、撃った機体が無いときは nullptr
    void TakeDamage(float d, const Aircraft* attacker = nullptr);
    bool IsDead() const { return m_hp <= 0.0f; }
    float GetHP() const { return m_hp; }
    /// <summary>当たった回数（1 以上の傷だけ数える）。HUD が、増えたのを見て、方向の矢印・赤い縁・揺れを出す。</summary>
    int   GetHitCount() const { return m_hitCount; }
    /// <summary>最後に当てられたとき、撃った機体がいた場所。撃った機体が分からないときは false。</summary>
    bool  GetLastHitFrom(Vector3& out) const { out = m_lastHitFrom; return m_hasHitFrom; }
    void Crash() { m_hp = 0.0f; m_crashed = true; }
    /// <summary>地面・海にぶつかって落ちたか（撃たれて落ちたときは false）。リザルトの背景を選ぶのに使う。</summary>
    bool IsCrashed() const { return m_crashed; }   // 地面・海に触れた：即、撃墜と同じ扱い（次の Update で爆発して消える）

    // 全機体の一覧（AI が「一番近い相手」を探すのに使う）
    static const std::vector<Aircraft*>& GetAll() { return s_all; }


    static bool Exists(const Aircraft* a)
    {
        return std::find(s_all.begin(), s_all.end(), a) != s_all.end();
    }

    // ---- 撃墜の記録（機体が爆発して消えるときに 1 件積む。Game が毎フレーム受け取って、戦果に数える）----
    static std::vector<DownedRecord> TakeDowned();      // たまった記録を受け取る（受け取ったら空になる）
    static void ClearDowned() { s_downed.clear(); }    // 戦闘の始めに、前の戦闘の残りを捨てる
     const WeaponSystem& GetWeapon() const { return m_weapon; }
    void RefillWeapons() { m_weapon.Refill(); }
    /// <summary>機体の改造（作業表 No.48）：曲がる速さ・加速・受ける傷の倍率。自機だけ、出撃のときに 1 回。</summary>
    void SetUpgrades(float turnMul, float accelMul, float damageMul) { m_upTurn = turnMul; m_upAccel = accelMul; m_upDamage = damageMul; }
    void SetSpecialWeapon(WeaponType t) { m_weapon.SetSpecial(t); }   // 積む特別なミサイルを決める（ブリーフィングで選んだもの。作業表 No.47）   // 弾・ミサイル・フレアを最初の数に戻す（チュートリアルの実戦の前）

    /// <summary>
    /// 海の上の船にする（作業表 No.42。Start の前に呼ぶ）。飛ばずに海面（高さ 0）をゆっくり走り、近くの敵機へ対空ミサイルを撃つ。
    /// 天候・エンジン・機関砲・墜落の判定は使わない。ミサイル・機関砲で狙えて、落とすと撃墜と同じに数える。
    /// </summary>
    /// <param name="samInterval">対空ミサイルを撃つ間隔（秒）。</param>
    void SetSurfaceShip(float samInterval) { m_isShip = true; m_samInterval = samInterval; }
    bool IsShip() const { return m_isShip; }
    /// <summary>
    /// 船：この船を狙うミサイルが飛んでいる間、ミサイルが毎フレーム呼ぶ（船のレーダーが見つけた）。
    /// 回避がまだなら始める（最大の舵と速さで、ミサイルと反対側へ曲がる）。最後に呼ばれてから少したつと、回避を終えて陣形へ戻る。
    /// </summary>
    void WarnMissile(const Vector3& missilePos);
    /// <summary>船：回避を始めてからの秒数（回避していなければ 0）。ミサイルが、よけられたかを決めるのに使う。</summary>
    float EvadeElapsed() const { return m_evadeTime > 0.0f ? m_evadeTime : 0.0f; }

    // 天候の影響（雲の中か、着氷の段階）
    const WeatherStatus& GetWeather() const { return m_weather; }
    // エンジンの着氷（高い所で止まる）
    const EngineFlameout& GetEngine() const { return m_engine; }   // エンジン（高い所で遅いと止まる：フレームアウト）


private:
    void ApplyInput(const FlightInput& in, float dt);
    void UpdateAxes();
    void UpdateShip(float dt);   // 船の動きと、対空ミサイル

    ModelRender m_model;
    bool m_modelVisible = true;   // 機体のモデルを描くか（SetModelVisible で切り替える）
    std::string m_tkmPath;
    std::unique_ptr<IPilot> m_pilot;

    Vector3    m_position = Vector3::Zero;
    Quaternion m_rot;
    Quaternion m_initialRot = Quaternion::Identity;   // 出撃するときの向き
    Vector3    m_forward = Vector3::AxisZ;
    Vector3    m_up = Vector3::AxisY;
    Vector3    m_right = Vector3::AxisX;
    const ModelProfile* m_profile = nullptr;   // 見た目の向きの補正（共有テーブルから Start で取得）
    float m_speed = 320.0f;
    float m_throttle = 0.95f;   // スロットル（0～1）。速度は、この割合の速度へ、時間をかけて近づく
    float m_hp = 100.0f;
    bool  m_crashed = false;   // 地面・海にぶつかって落ちた（Crash）
    const Aircraft* m_lastAttacker = nullptr;
    int     m_hitCount = 0;
    float   m_speedScale = 1.0f;              // 最高速度の倍率（難易度 EASY の敵だけ、1 より小さい）                   // 当たった回数（HUD の演出の合図）
    Vector3 m_lastHitFrom = Vector3::Zero;    // 最後に撃ってきた機体の場所
    bool    m_hasHitFrom = false;   // 最後に当ててきた機体（墜落でも、この機体の戦果になる）
    Team  m_team = Team::Enemy;
    WeaponSystem m_weapon;
    WeatherStatus m_weather;
    EngineFlameout m_engine;
    ParticleEmitter m_damageSmoke;   // 被弾時の黒煙
    AeroEffects m_aero;              // 空気の流れ（翼端の白い筋・翼の上の雲・機体を包む輪）
    float m_lastPull = 0.0f;         // いまの機首の引き具合（ApplyInput で求めて、m_aero に渡す）
    bool  m_isShip = false;          // 海の上の船（作業表 No.42）
    float m_upTurn = 1.0f, m_upAccel = 1.0f, m_upDamage = 1.0f;   // 改造の倍率（作業表 No.48）
    float m_samInterval = 10.0f;     // 船：対空ミサイルの間隔（秒）
    float m_samTimer = 5.0f;         // 船：次の対空ミサイルまで（最初は少し待つ）
    float m_evadeTime = -1.0f;       // 船：回避を始めてからの秒数（-1 = 回避していない）
    float m_sinceWarn = 0.0f;        // 船：最後にミサイルの警告を受けてからの秒数
    Vector3 m_threatPos = Vector3::Zero;   // 船：最後に警告してきたミサイルの位置（反対側へ曲がる）
    ParticleEmitter m_wake;          // 船：船尾の航跡（白い波）

    static std::vector<Aircraft*> s_all;
    static std::vector<DownedRecord> s_downed;   // まだ受け取られていない、撃墜の記録
};
