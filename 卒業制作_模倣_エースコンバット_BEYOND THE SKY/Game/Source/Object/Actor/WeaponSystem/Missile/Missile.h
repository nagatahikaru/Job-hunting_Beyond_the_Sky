// Missile.h
#pragma once
#include "../../Aircraft.h"
#include "../../../../Effect/ParticleSystem.h"
#include "../../../ModelProfile.h"
#include "../WeaponSpec.h"

class Missile : public IGameObject
{
public:
    // 使い回しの窓口。撃つときは Launch、先に用意しておくときは Prewarm
    // 飛び終わったミサイルは消さずに「待機」に戻して、次の Launch で使い回す（モデルの読み込みを毎回やらないため）
    static Missile* Launch(const Vector3& pos, const Vector3& dir, Team team, Aircraft* target, const Aircraft* shooter, const MissileSpec& spec);   // shooter：撃った機体（戦果の記録に使う）
    static void Prewarm(int count);

    bool Start() override;
    void Update() override;
    void Render(RenderContext& rc) override;

    // ---- 外から見える情報（AI が、自分に向かってくるミサイルを見つけるのに使う）----
    Vector3   GetPosition() const { return m_pos; }
    Vector3   GetDirection() const { return m_dir; }
    Team      GetTeam() const { return m_team; }
    Aircraft* GetTarget() const { return m_target; }   // 誘導している相手（直進なら nullptr。待機中も nullptr）
    bool      IsFlying() const { return m_inUse; }
    float     FlightTime() const { return m_life; }   // 撃ってからの秒数（AI が、続けて撃ちすぎないように使う）
    /// フレアにそらされた：目標を見失って、以後はまっすぐ飛ぶ
    void      Decoy() { m_target = nullptr; }     // 待機中のミサイルは false

private:
    void Init();                                   // モデルと尾の用意（作ったときに 1 回だけ）
    void Setup(const Vector3& pos, const Vector3& dir, Team team, Aircraft* target, const Aircraft* shooter, const MissileSpec& spec);   // 撃つたびの初期化
    void Recycle();                                // 飛び終わり。消さずに待機に戻す

    ModelRender m_model;
    const ModelProfile* m_profile = nullptr;   // 見た目の向きの補正
    Vector3   m_pos = Vector3::Zero;
    Vector3   m_dir = Vector3::AxisZ;
    Team      m_team = Team::Ally;
    Aircraft* m_target = nullptr;
    const Aircraft* m_shooter = nullptr;   // 撃った機体（命中したとき、この機体の戦果にする。比べるだけで、中身は触らない）
    float     m_life = 0.0f;
    MissileSpec m_spec = weapons::Spec(WeaponType::Standard).missile;   // この 1 発の性能（撃つたびに、武器の種類から受け取る）
    bool      m_inUse = false;      // true = 飛んでいる／false = 待機（使い回し用）
    bool      m_evadeChecked = false;   // 船を狙うとき：よけられたかを、もう決めたか（1 発につき 1 回だけ決める）
    ParticleEmitter m_smokeTrail;   // 白い尾
    ParticleEmitter m_flame;        // 先端の炎
};
