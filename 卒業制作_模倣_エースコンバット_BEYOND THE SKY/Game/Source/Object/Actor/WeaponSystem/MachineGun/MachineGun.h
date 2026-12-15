// MachineGun.h
#pragma once

class Aircraft;

/// <summary>
/// 機関砲。トリガーを押している間、一定の間隔で 1 発ずつ撃つ。
/// 弾は瞬間に届く（機首の線に近い敵に当たる）。曳光弾の光は見た目だけ。
/// 持ち主（WeaponSystem）が、毎フレーム Update を呼ぶ。
/// </summary>
class MachineGun
{
public:
    /// <summary>毎フレーム 1 回。trigger が true の間、撃ち続ける。</summary>
    void Update(Aircraft& owner, bool trigger, float dt);

    static constexpr int AMMO = 600;         // 最初の弾数

    int GetAmmo() const { return m_ammo; }   // 残りの弾数
    void Refill() { m_ammo = AMMO; }         // 弾を最初の数に戻す（チュートリアルの実戦の前）

private:
    float m_cooldown = 0.0f;
    int   m_ammo = AMMO;
    bool  m_left = false;     // 左右の翼から、交互に撃つ
    int   m_shotCount = 0;    // 撃った数（4 発ごとに音を鳴らす）
};
