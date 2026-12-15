// WeaponSystem.cpp
#include "stdafx.h"
#include "WeaponSystem.h"
#include "../Aircraft.h"
#include "Missile/Missile.h"
#include "../../MathUtil.h"
#include "../../../Weather/Cloud/CloudField.h"
#include <algorithm>
#include <cstdlib>

namespace {
    const float HIDDEN_DENSITY = 0.5f;     // 雲の濃さがこれ以上の場所に居ると、見えない（＝ロックできない）
    const float MISSILE_OFFSET = 2.0f;     // 機体の中心の、少し前から出す（m。機体は全長 19 m）
    const float SALVO_SIDE_OFFSET = 1.5f;  // 何発かまとめて撃つとき、左右に少しずらして出す（重ならないように）
    const float DEG_TO_RAD = 3.14159265f / 180.0f;
}

WeaponSystem::WeaponSystem()
{
    for (int i = 0; i < static_cast<int>(WeaponType::COUNT); i++) {
        m_ammo[i] = weapons::Spec(static_cast<WeaponType>(i)).ammo;   // 種類ごとに、表の弾数を積む
    }
}

void WeaponSystem::Refill()
{
    for (int i = 0; i < static_cast<int>(WeaponType::COUNT); i++) {
        m_ammo[i] = weapons::Spec(static_cast<WeaponType>(i)).ammo;
    }
    m_type = WeaponType::Standard;
    ClearLocks();   // 種類が変わるので、ロックはやり直し
    m_flares = FLARE_COUNT;
    m_gun.Refill();
    if (m_special != WeaponType::COUNT) SetSpecial(m_special);   // 選んだ積み方のまま
}

void WeaponSystem::SetSpecial(WeaponType special)
{
    m_special = special;
    for (int i = 0; i < static_cast<int>(WeaponType::COUNT); i++) {
        const WeaponType t = static_cast<WeaponType>(i);
        if (t == WeaponType::Standard) continue;
        m_ammo[i] = (t == special) ? weapons::Spec(t).ammo : 0;   // 選んでいない特別なミサイルは積まない
    }
    if (m_ammo[static_cast<int>(m_type)] <= 0) { m_type = WeaponType::Standard; ClearLocks(); }
}

Aircraft* WeaponSystem::GetLockTarget(int i) const
{
    if (i < 0 || i >= m_lockCount) return nullptr;
    Aircraft* t = m_locks[i].target;
    return Aircraft::Exists(t) ? t : nullptr;
}

float WeaponSystem::GetLockProgress(int i) const
{
    if (i < 0 || i >= m_lockCount) return 0.0f;
    return m_locks[i].progress;
}

int WeaponSystem::GetLockedCount() const
{
    int n = 0;
    for (int i = 0; i < m_lockCount; i++) if (IsLockedAt(i)) n++;
    return n;
}

WeaponSystem::LockThreat WeaponSystem::FindLockThreat(const Aircraft& target)
{
    LockThreat result = LockThreat::None;
    for (const Aircraft* a : Aircraft::GetAll()) {
        if (a == &target || a->IsDead() || a->GetTeam() == target.GetTeam()) continue;
        const WeaponSystem& w = a->GetWeapon();
        for (int i = 0; i < w.GetLockCount(); i++) {
            if (w.GetLockTarget(i) != &target) continue;
            if (w.IsLockedAt(i)) return LockThreat::Locked;   // いちばん危ない。すぐ返す
            result = LockThreat::Locking;
        }
    }
    return result;
}

void WeaponSystem::Update(Aircraft& owner, const FlightInput& in, float dt)
{
    m_cooldown -= dt;
    if (m_cooldown < 0.0f) m_cooldown = 0.0f;
    m_flareCooldown -= dt;
    if (m_flareCooldown < 0.0f) m_flareCooldown = 0.0f;

    if (in.switchWeapon) NextWeapon();
    if (in.switchTarget) NextTarget();
    if (in.flare) DropFlare(owner);

    UpdateLockOn(owner, dt);

    if (in.fire && m_cooldown <= 0.0f && GetAmmo() > 0) {
        Fire(owner);
    }
    m_gun.Update(owner, in.gun, dt);    // 機関砲は、自分で間隔と弾数を数える
}

void WeaponSystem::NextTarget()
{
    if (m_candidates.empty()) return;
    // いま先頭で狙っている相手の、次の相手（正面に近い順で）にする。最後まで行ったら最初へ
    Aircraft* current = (m_lockCount > 0) ? m_locks[0].target : nullptr;
    size_t idx = 0;
    for (size_t i = 0; i < m_candidates.size(); i++) {
        if (m_candidates[i] == current) { idx = (i + 1) % m_candidates.size(); break; }
    }
    m_preferred = m_candidates[idx];
}

void WeaponSystem::DropFlare(Aircraft& owner)
{
    if (m_flares <= 0 || m_flareCooldown > 0.0f) return;
    m_flares--;
    m_flareCooldown = FLARE_INTERVAL;

    // 自分を追っている、近くのミサイルを、確率でそらす（そらされたミサイルは、まっすぐ飛んでいく）
    QueryGOs<Missile>("missile", [&](Missile* m) {
        if (!m->IsFlying() || m->GetTarget() != &owner) return true;
        if ((m->GetPosition() - owner.GetPosition()).Length() > FLARE_RANGE) return true;
        const float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        if (r < FLARE_CHANCE) m->Decoy();
        return true;
    });

    // 見た目：機体の後ろに、明るい火の玉をいくつか
    if (ParticleSystem* ps = ParticleSystem::Get()) {
        for (int i = 0; i < 3; i++) {
            const float side = (i - 1) * 4.0f;   // 機体（翼の幅 12 m）の後ろ下に、左右に並べる
            ps->Explosion(owner.GetPosition() - owner.GetForward() * 15.0f + owner.GetRight() * side - owner.GetUp() * 2.0f, 0.2f);
        }
    }
}

void WeaponSystem::NextWeapon()
{
    // 次の種類から順に見て、弾が残っている種類にする（どれも空なら、そのまま）
    const int count = static_cast<int>(WeaponType::COUNT);
    for (int step = 1; step <= count; step++) {
        const int next = (static_cast<int>(m_type) + step) % count;
        if (m_ammo[next] > 0) {
            if (next != static_cast<int>(m_type)) {
                m_type = static_cast<WeaponType>(next);
                ClearLocks();   // ロックできる範囲が変わるので、やり直し
            }
            return;
        }
    }
}

void WeaponSystem::ClearLocks()
{
    for (LockSlot& s : m_locks) s = LockSlot();
    m_lockCount = 0;
    m_preferred = nullptr;
}

void WeaponSystem::UpdateLockOn(Aircraft& owner, float dt)
{
    const WeaponSpec& spec = GetSpec();
    const int maxTargets = (std::min)(spec.maxTargets, weapons::MAX_LOCKS);

    // 自分が濃い雲の中なら、周りが見えないので、ロックできない
    const bool ownerBlind = CloudField::Get().DensityAt(owner.GetPosition()) > HIDDEN_DENSITY;

    // 1) 範囲（正面から lockHalfAngleDeg 度・lockRange まで）に入っている敵を、正面に近い順に集める
    struct Candidate { Aircraft* a; float cos; };
    std::vector<Candidate> all;
    const float cosLimit = cosf(spec.lockHalfAngleDeg * DEG_TO_RAD);
    if (!ownerBlind) {
        for (Aircraft* a : Aircraft::GetAll()) {
            if (a == &owner || a->GetTeam() == owner.GetTeam() || a->IsDead()) continue;
            if (CloudField::Get().DensityAt(a->GetPosition()) > HIDDEN_DENSITY) continue;   // 雲の中の敵は、見えない

            Vector3 to = a->GetPosition() - owner.GetPosition();
            const float dist = to.Length();
            if (dist > spec.lockRange || dist < 1.0f) continue;
            const float c = owner.GetForward().Dot(to * (1.0f / dist));   // 1 に近いほど、正面
            if (c < cosLimit) continue;
            all.push_back({ a, c });
        }
    }
    std::sort(all.begin(), all.end(), [](const Candidate& x, const Candidate& y) { return x.cos > y.cos; });
    m_candidates.clear();
    for (const Candidate& c : all) m_candidates.push_back(c.a);

    // Y で選んだ相手がまだ範囲にいれば、先頭（いちばん優先）にする。いなければ忘れる
    if (m_preferred != nullptr) {
        auto it = std::find_if(all.begin(), all.end(), [&](const Candidate& c) { return c.a == m_preferred; });
        if (it == all.end()) m_preferred = nullptr;
        else std::rotate(all.begin(), it, it + 1);   // その相手を先頭へ（残りの順番は、そのまま）
    }

    std::array<Candidate, weapons::MAX_LOCKS> best = {};
    const int found = (std::min)(static_cast<int>(all.size()), maxTargets);
    for (int i = 0; i < found; i++) best[i] = all[i];

    // 2) 前のフレームから捉え続けている相手は、ロックの進み具合を引き継ぐ。新しい相手は 0 から
    std::array<LockSlot, weapons::MAX_LOCKS> next = {};
    const float rate = dt / (spec.lockTime * owner.GetWeather().LockTimeMultiplier());   // 着氷でロックが遅くなる
    for (int i = 0; i < found; i++) {
        float progress = 0.0f;
        for (int j = 0; j < m_lockCount; j++) {
            if (m_locks[j].target == best[i].a) { progress = m_locks[j].progress; break; }
        }
        next[i].target = best[i].a;
        next[i].progress = util::ClampFloat(progress + rate, 0.0f, 1.0f);
    }
    m_locks = next;
    m_lockCount = found;
}

void WeaponSystem::Fire(Aircraft& owner)
{
    const WeaponSpec& spec = GetSpec();
    int& ammo = m_ammo[static_cast<int>(m_type)];

    // ロックが完了している相手を集める（いなければ、ロックなしで 1 回分をまっすぐ撃つ）
    std::array<Aircraft*, weapons::MAX_LOCKS> targets = {};
    int targetCount = 0;
    for (int i = 0; i < m_lockCount; i++) {
        if (IsLockedAt(i)) targets[targetCount++] = GetLockTarget(i);
    }
    if (targetCount == 0) { targets[0] = nullptr; targetCount = 1; }

    // 1 機につき missilesPerTarget 発ずつ。弾が足りなくなったら、そこまで
    int shot = 0;
    for (int i = 0; i < targetCount && ammo > 0; i++) {
        for (int k = 0; k < spec.missilesPerTarget && ammo > 0; k++) {
            const float side = (shot % 2 == 0 ? 1.0f : -1.0f) * SALVO_SIDE_OFFSET * static_cast<float>((shot + 1) / 2);   // 0, +8, -8, +16, ...
            LaunchOne(owner, targets[i], side);
            ammo--;
            shot++;
        }
    }
    m_cooldown = spec.fireInterval;
}

void WeaponSystem::LaunchOne(Aircraft& owner, Aircraft* target, float sideOffset)
{
    const Vector3 pos = owner.GetPosition() + owner.GetForward() * MISSILE_OFFSET + owner.GetRight() * sideOffset;
    Missile::Launch(pos, owner.GetForward(), owner.GetTeam(), target, &owner, GetSpec().missile);   // target が nullptr ならまっすぐ飛ぶ
}
