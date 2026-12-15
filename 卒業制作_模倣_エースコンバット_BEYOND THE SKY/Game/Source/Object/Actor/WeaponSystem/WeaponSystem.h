// WeaponSystem.h
#pragma once

#include <array>
#include <vector>
#include "MachineGun/MachineGun.h"
#include "WeaponSpec.h"
#include "../Pilot/IPilot.h"

class Aircraft;

/// <summary>
/// 機体の武器（ミサイルの種類・弾数・ロックオンと、機関砲）。機体ごとに 1 つ持つ。
/// ミサイルの種類は WeaponType。性能は WeaponSpec.cpp の表で決まり、種類ごとに弾数を持つ。
/// ロックは、種類の maxTargets 機まで同時に持てる（ロック枠ごとに、進み具合を数える）。
/// </summary>
class WeaponSystem
{
public:
    WeaponSystem();

    // フレアの調整値
    static constexpr int   FLARE_COUNT = 12;        // 最初の数
    static constexpr float FLARE_INTERVAL = 2.5f;   // 撒いてから、次に撒けるまでの秒数
    static constexpr float FLARE_RANGE = 5000.0f;   // この距離までの、自分を追うミサイルに効く
    static constexpr float FLARE_CHANCE = 0.7f;     // 1 発ごとに、そらせる確率

    /// <summary>
    /// 毎フレーム呼ぶ。in の fire（ミサイル）・gun（機関砲）・switchWeapon（種類）・switchTarget（相手）・flare（フレア）を使う。
    /// </summary>
    void Update(Aircraft& owner, const FlightInput& in, float dt);

    /// <summary>次の種類へ切り替える（弾の残っている種類だけ。ロックはやり直し）。</summary>
    void NextWeapon();
    /// <summary>狙う相手を、ロックできる範囲の中の次の相手に切り替える（いちばん正面に近い相手、の代わりに）。</summary>
    void NextTarget();
    /// <summary>フレアを撒く。自分を追う近くのミサイルを、FLARE_CHANCE の確率でそらす。</summary>
    void DropFlare(Aircraft& owner);
    int  GetFlares() const { return m_flares; }   // フレアの残り
    /// <summary>ミサイル（全種類）・機関砲・フレアを最初の数に戻し、種類を最初のミサイルに戻す（チュートリアルの実戦の前）。</summary>
    void Refill();
    /// <summary>
    /// 積む特別なミサイルを 1 種類に決める（作業表 No.47）。ふつうのミサイル（MSL）と機関砲はいつも積む。
    /// ほかの特別なミサイルは 0 発にする（X で切り替えると、MSL ⇔ 選んだ特別なミサイル）。Refill しても、この選び方のまま。
    /// </summary>
    void SetSpecial(WeaponType special);
    WeaponType GetSpecial() const { return m_special; }   // 積んでいる特別なミサイル（COUNT = 全種類）

    WeaponType GetType() const { return m_type; }                            // いまの種類
    const WeaponSpec& GetSpec() const { return weapons::Spec(m_type); }      // いまの種類の性能
    const wchar_t* GetName() const { return GetSpec().hudName; }             // HUD に出す名前
    int      GetAmmo() const { return m_ammo[static_cast<int>(m_type)]; }    // いまの種類の、ミサイルの残り
    int      GetAmmo(WeaponType t) const { return m_ammo[static_cast<int>(t)]; }
    int      GetGunAmmo() const { return m_gun.GetAmmo(); }                  // 機関砲の残り

    int       GetLockCount() const { return m_lockCount; }                  // いま捉えている数（ロック途中を含む）
    Aircraft* GetLockTarget(int i = 0) const;                               // i 番目に捉えている機体（消えていれば nullptr）
    float     GetLockProgress(int i = 0) const;                             // i 番目のロックの進み具合（0〜1）
    bool      IsLockedAt(int i) const { return GetLockProgress(i) >= 1.0f && GetLockTarget(i) != nullptr; }
    bool      IsLocked() const { return IsLockedAt(0); }                    // いちばん正面の相手をロックできたか
    int       GetLockedCount() const;                                       // ロックが完了している数

    /// <summary>target を狙っている相手のロックの様子（HUD の LOCKED・警告音に使う）。</summary>
    enum class LockThreat { None, Locking, Locked };
    /// <summary>
    /// 陣営の違う機体の中に、target をロックしている（しかけている）機体があるか。いちばん危ないものを返す。
    /// 敵の AI は、ロックが完了してから AIPilot の FIRE_DELAY 秒たつまで撃たないので、LOCKED が出たら、よける準備ができる。
    /// </summary>
    static LockThreat FindLockThreat(const Aircraft& target);

private:
    struct LockSlot
    {
        Aircraft* target = nullptr;
        float     progress = 0.0f;   // 0〜1。1 でロック完了
    };

    void UpdateLockOn(Aircraft& owner, float dt);
    void Fire(Aircraft& owner);
    void LaunchOne(Aircraft& owner, Aircraft* target, float sideOffset);
    void ClearLocks();

    WeaponType m_type = WeaponType::Standard;
    std::array<int, static_cast<int>(WeaponType::COUNT)> m_ammo = {};
    std::array<LockSlot, weapons::MAX_LOCKS> m_locks = {};
    int   m_lockCount = 0;
    float m_cooldown = 0.0f;
    std::vector<Aircraft*> m_candidates;   // いまロックできる範囲にいる相手（正面に近い順）。狙う相手の切り替えに使う
    Aircraft* m_preferred = nullptr;       // Y で選んだ相手（範囲から外れたら、忘れる）
    int   m_flares = FLARE_COUNT;
    WeaponType m_special = WeaponType::COUNT;   // 積んでいる特別なミサイル（COUNT = 全種類。AI と、選ぶ前）
    float m_flareCooldown = 0.0f;
    MachineGun m_gun;            // 機関砲（ミサイルとは別の武器）
};
