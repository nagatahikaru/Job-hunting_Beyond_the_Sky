#include "stdafx.h"
#include "AIPilot.h"
#include "../../Aircraft.h"
#include "../../WeaponSystem/Missile/Missile.h"
#include "../../../MathUtil.h"
#include "../../../Altitude.h"
#include "../../../CombatHold.h"
#include "../../../Terrain/GroundField.h"
#include "../../FlightModel.h"
#include "../../../../Weather/Cloud/CloudField.h"
#include <cstdlib>
#include "../../../../Mission/MissionArea.h"

namespace {
    const float AREA_TURN_MARGIN = 3000.0f;   // 作戦空域の境目まで、これより近くて外へ向かっていたら、真ん中へ向きを変える（曲がり切るまでの余裕）
    const float AREA_TURN_GAIN = 1.3f;        // そのときの曲がる強さ（turnGain に掛ける）
    const float AREA_FACING_OK = 0.5f;        // 真ん中の向きとの内積がこれより大きければ、もう戻る向きなので任せる
}

namespace {
    const float SEARCH_INTERVAL = 0.5f;      // 索敵の間隔（秒）
    const float BREAK_TIME = 3.0f;      // 離脱する時間（秒）
    const float CRUISE_ALTITUDE = altitude::CRUISE;       // 巡航高度（高さの基準は Altitude.h）
    // これより低いと強制的に上昇する高さ・地面からの余裕・巡回の高さは、AIParams（minAltitude・groundClearance・patrolClearance）にした（市街地戦で低くするため）
    const float MAX_ALTITUDE = altitude::WARN_HIGH - 500.0f;      // これより高いと、強制的に降下（空気が薄く、推力・旋回が落ちる高さの手前）
    const float DEG_TO_RAD = 3.14159265f / 180.0f;
    const float PI = 3.14159265f;

    // 操縦（SteerToward）：実際の飛行機と同じく「傾けて（ロール）、引く（ピッチ）」で曲がる
    const float TURN_GAIN_BASE = 2.5f;      // ふつうの turnGain。これを基準に、ロールの速さも強さに合わせる
    const float ROLL_GAIN = 1.2f;           // 傾きのずれ（ラジアン）→ ロール入力
    const float BANK_PUSH_DEG = 120.0f;     // 相手がこれより下側にいて、
    const float PUSH_MAX_OFF_DEG = 15.0f;   // ずれがこれより小さいなら、背面にならずに軽く押して合わせる
    const float YAW_FINE_DEG = 10.0f;       // ずれがこれより小さいときだけ、ヨーで細かく合わせる（照準用）
    const float SHARP_TURN_DEG = 45.0f;     // 相手がこれより外れていたら、急旋回を使う
    const float SHARP_TURN_MIN_SPEED = 440.0f;    // 急旋回は速度を失うので、これより速いときだけ
    const float LEVEL_ROLL_GAIN = 1.0f / 0.6f;    // 翼を水平に戻すときのロールの強さ

    // 巡回と捜索
    const float PATROL_LEAD_ANGLE = 0.6f;   // 巡回の円の上で、いまの位置からどれだけ先（ラジアン）を目指すか。大きいほど内側を回る
    const float PATROL_THROTTLE = 0.6f;     // 巡回中のスロットル（燃料を節約するように、ゆっくり）
    const float THROTTLE_GAIN = 8.0f;       // 目標のスロットルとの差 → スロットル入力
    const float LOSE_TIME = 5.0f;           // 遠く離れたまま、これだけたったら見失う（秒）
    const float SEARCH_REACH = 2500.0f;     // 最後に見た場所に、ここまで近づいたら、探し終わり
    const float SEARCH_MAX_TIME = 25.0f;    // 探す時間の上限（秒）。過ぎたら巡回に戻る

    // 地形よけ
    const float TERRAIN_LOOKAHEAD = 8.0f;        // この秒数ぶん先の道筋の、いちばん高い地面を見る
    const float TERRAIN_MIN_LOOK_SPEED = 300.0f;   // 遅いときでも、この速さぶんの距離は見る
    const float TERRAIN_CLIMB_MIN_DEG = 10.0f;   // 登るときの、いちばん浅い角度
    const float TERRAIN_CLIMB_MAX_DEG = 40.0f;   // いちばん急な角度
    const float TERRAIN_CLIMB_PER_M = 0.01f;     // 足りない高さ 1 m あたり、登る角度を何度増やすか（2000 m 足りなければ +20 度）
    const float TERRAIN_SLOW_MARGIN = 60.0f;     // 速さが、高度の落ち始める速さ ＋ これより遅いときは、浅く登る（失速しない）
    const float TERRAIN_SLOW_MAX_DEG = 12.0f;
    const float TERRAIN_TURN_DEFICIT = 2500.0f;  // これより高さが足りない（登り切れない壁）なら、低いほうへ曲がる
    const float TERRAIN_SIDE_DEG = 60.0f;        // 曲がる先を調べる角度（左右）
    const float TERRAIN_GAIN_MUL = 1.5f;         // 地形よけの操縦の強さ（turnGain に掛ける）
    // 巡回の高さ（持ち場のまわりのいちばん高い地面より、どれだけ上か）は、AIParams::patrolClearance

    const float EVADE_MIN_TIME = 1.5f;      // 回避を始めたら、最低これだけ続ける
    const float EVADE_CLEAR_TIME = 0.6f;      // 脅威が見えなくなってから、これだけ経ったら回避をやめる
    const float CLOUD_ENTER_DENSITY = 0.35f;     // これ以上の濃さの雲の中で、着氷が進んでいたら、雲から出る
    const int   CLOUD_ENTER_STAGE = 2;        // 着氷の段階がこれ以上
    const float CLOUD_EXIT_DENSITY = 0.05f;     // これ以下になったら、雲から出られたことにする
    const float CLOUD_MAX_TIME = 6.0f;      // 雲から出る動きを続ける最大時間
    const float HIGH_CLOUD_LEAVE_TIME = 2.0f;   // 高い雲（氷の粒）の中に、これだけ続けて居たら、傷む前に雲から出る（秒）

    const float FORMATION_SIDE = 300.0f;    // 自機の横（右）へのずれ
    const float FORMATION_BACK = 200.0f;    // 自機の後ろへのずれ
    const float FORMATION_NEAR = 160.0f;    // これより近ければ、旋回しない

    const float AI_MIN_SPEED = 360.0f;      // これより遅いと、減速をやめて加速する（失速させない）

    // 後ろにつかれたときの反撃
    const float CHASE_RANGE = 6000.0f;      // この距離までの敵が、後ろにいたら、追われているとみなす
    const float CHASE_BEHIND_COS = -0.5f;   // 自機の前方向と、敵への向きの内積がこれ以下なら「後ろ」
    const float CHASE_FACING_DEG = 30.0f;   // 敵の機首が、自機のほうへ、これ以内に向いていたら「狙われている」
    const float CHASE_NOTICE_TIME = 1.0f;   // これだけ続けて後ろにいたら、反撃を始める
    const float COUNTER_BREAK_TIME = 1.2f;  // 反撃の最初に、横上へ急旋回する時間
    const float COUNTER_MAX_TIME = 4.0f;    // 反撃を続ける最大時間
    const float COUNTER_DONE_DEG = 60.0f;   // 敵が、自機の前のこの角度以内に入ったら、反撃は成功（攻撃へ）
    const float COUNTER_GAIN = 1.5f;        // 反撃中の旋回の強さ（turnGain に掛ける）

    // ミサイルの撃ちすぎを防ぐ（複数機ミッションで、一斉にミサイルが飛んできて、よけようがなくなるのを防ぐ）
    const int   MAX_MISSILES_ON_TARGET = 2;   // 1 機を同時に狙ってよいミサイルの数（これ以上飛んでいたら、撃たずに待つ）
    const float SALVO_GAP = 2.5f;             // 同じ相手へ、ほかの機体が撃ってから、これだけ空ける（秒）
    const float FIRE_COOLDOWN_MIN = 6.0f;     // 撃ったあと、同じ AI が次に撃てるまでの秒数（この間でばらつかせる）
    const float FIRE_COOLDOWN_MAX = 10.0f;
    const float FIRST_FIRE_DELAY_MIN = 0.5f;  // 新しい相手を狙い始めてから、最初の 1 発まで待つ秒数（この間でばらつかせる）
    const float FIRST_FIRE_DELAY_MAX = 3.0f;

    float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
    float RandRange(float lo, float hi) { return lo + (hi - lo) * Rand01(); }

    // =====================================================================
    //  状態クラス：1 つの状態 = 1 つのクラス。切り替えは pilot.RequestState で頼む
    // =====================================================================

    // 巡航：敵を探す。味方は、自機の横についていく
    class PatrolState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            FlightInput in;
            m_searchTimer -= dt;
            if (m_searchTimer <= 0.0f) {
                m_searchTimer = SEARCH_INTERVAL;
                pilot.SetTarget(pilot.FindNearestEnemy(self));
            }
            if (pilot.Target() != nullptr) {
                pilot.AlertSquad(self, pilot.Target());   // 見つけた：近くの仲間にも知らせる
                pilot.RequestState(AIStateId::Chase);
                return in;
            }

            // 味方なら、自機の横についていく（敵や、自機がいなければ、巡航高度を保つ）
            Aircraft* leader = nullptr;
            if (pilot.Params().followLeader && self.GetTeam() == Team::Ally && !combathold::IsHeld()) {   // 自機が地上にいる間は、ついていかない
                leader = FindGO<Aircraft>("player");
                if (leader == &self || !Aircraft::Exists(leader) || leader->IsDead()) leader = nullptr;
            }
            if (leader != nullptr) {
                // 自機の右後ろの、決まった位置（編隊の位置）
                const Vector3 slot = leader->GetPosition() + leader->GetRight() * FORMATION_SIDE - leader->GetForward() * FORMATION_BACK;
                Vector3 to = slot - self.GetPosition();
                const float dist = to.Length();
                if (dist > FORMATION_NEAR) {
                    to = to * (1.0f / dist);
                    pilot.SteerToward(self, to, in, pilot.Params().turnGain * 0.8f);
                }
                else {
                    // 近くまで来たら、自機と同じ向きに飛ぶ
                    pilot.SteerToward(self, leader->GetForward(), in, pilot.Params().turnGain * 0.5f);
                }
                // 速度：遠ければ速く、近づきすぎたら、遅く（自機の速度を目安にする）
                in.throttle = util::ClampFloat((leader->GetSpeed() - self.GetSpeed()) * 0.05f + (dist - 100.0f) * 0.005f, -1.0f, 1.0f);
                return in;
            }

            // 探知距離の外の敵へも向かう（管制から位置を教わっている想定）。近づいて見つけたら、上で Chase に移る
            if (pilot.Params().huntRange > 0.0f) if (Aircraft* prey = pilot.FindNearestEnemy(self, pilot.Params().huntRange)) {
                Vector3 toPrey = prey->GetPosition() - self.GetPosition();
                toPrey.Normalize();
                pilot.SteerToward(self, toPrey, in, pilot.Params().turnGain * 0.7f);
                in.throttle = 1.0f;
                return in;
            }

            // 巡回：持ち場（出撃した場所）のまわりを、円を描くように回りながら探す。速さはゆっくりめ
            Vector3 toPoint = pilot.PatrolPoint(self) - self.GetPosition();
            toPoint.Normalize();
            pilot.SteerToward(self, toPoint, in, pilot.Params().turnGain * 0.5f);
            in.throttle = util::ClampFloat((PATROL_THROTTLE - self.GetThrottle()) * THROTTLE_GAIN, -1.0f, 1.0f);
            return in;
        }
    private:
        float m_searchTimer = 0.0f;
    };

    // 機関砲を撃ってよいか：近くて、機首がほぼ相手のほうを向いている
    bool GunAligned(const Aircraft& self, const Vector3& dir, float dist)
    {
        const float GUN_RANGE = 600.0f, GUN_HALF_ANGLE_DEG = 4.0f;
        return dist < GUN_RANGE && self.GetForward().Dot(dir) > cosf(GUN_HALF_ANGLE_DEG * DEG_TO_RAD);
    }

    // 追跡：目標に機首を向けて近づく。近くて正面に捉えたら、攻撃へ
    class ChaseState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            FlightInput in;
            Aircraft* target = pilot.Target();
            if (target == nullptr) { pilot.RequestState(AIStateId::Patrol); return in; }

            Vector3 to = target->GetPosition() - self.GetPosition();
            const float dist = to.Length();
            const Vector3 dir = to * (1.0f / (dist < 1.0f ? 1.0f : dist));

            // 遠く離れたまま LOSE_TIME 秒たったら、見失う（最後に見た場所を、探しに行く）
            if (dist > pilot.Params().detectRange * pilot.Params().loseRangeMul) {
                m_farTime += dt;
                if (m_farTime > LOSE_TIME) {
                    pilot.LoseTarget(target->GetPosition());
                    pilot.RequestState(AIStateId::Search);
                    return in;
                }
            }
            else {
                m_farTime = 0.0f;
            }

            pilot.SteerToward(self, dir, in, pilot.Params().turnGain, true);
            in.throttle = (dist > pilot.Params().attackRange) ? 1.0f : 0.0f;       // 遠ければ加速

            in.gun = pilot.Params().useGun && GunAligned(self, dir, dist);

            // 近くて、機首が相手のほうを向いたら、攻撃へ
            if (dist < pilot.Params().attackRange && self.GetForward().Dot(dir) > cosf(25.0f * DEG_TO_RAD)) {
                pilot.RequestState(AIStateId::Attack);
            }
            return in;
        }
    private:
        float m_farTime = 0.0f;   // 遠く離れている時間
    };

    // 攻撃：ロックするまで追い続ける。ロックできたら撃って、離脱へ
    class AttackState : public AIState
    {
    public:
        void Enter(AIPilot& pilot) override { (void)pilot; m_lockedTime = 0.0f; }
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            FlightInput in;
            Aircraft* target = pilot.Target();
            if (target == nullptr) { pilot.RequestState(AIStateId::Patrol); return in; }

            Vector3 to = target->GetPosition() - self.GetPosition();
            const float dist = to.Length();
            const Vector3 dir = to * (1.0f / (dist < 1.0f ? 1.0f : dist));

            pilot.SteerToward(self, dir, in, pilot.Params().turnGain, true);

            in.gun = pilot.Params().useGun && GunAligned(self, dir, dist);           // 機関砲も撃つ

            if (self.GetWeapon().GetAmmo() <= 0) { pilot.RequestState(AIStateId::Patrol); return in; }

            // ロックが完了してから FIRE_DELAY 秒は撃たない（相手の画面に LOCKED が出て、よける準備ができるように）
            const bool lockedOnTarget = self.GetWeapon().IsLocked() && self.GetWeapon().GetLockTarget() == target;
            m_lockedTime = lockedOnTarget ? m_lockedTime + dt : 0.0f;
            if (lockedOnTarget) {
                if (m_lockedTime < FIRE_DELAY) return in;   // まだ撃たずに、狙い続ける
                // ロックできても、撃ちすぎになるなら撃たずに追い続ける（機関砲は撃つ）。撃てるようになったら撃つ
                if (!pilot.Params().useMissiles || !pilot.CanFireMissile(target)) return in;   // 撃たない設定（練習相手）なら、追うだけ
                pilot.OnMissileFired();
                in.fire = true;                       // ロックできたら、撃って、離脱へ
                pilot.RequestState(AIStateId::Break);
            }
            else if (self.GetForward().Dot(dir) < cosf(40.0f * DEG_TO_RAD) || pilot.StateTime() > 5.0f + FIRE_DELAY) {
                pilot.RequestState(AIStateId::Chase);            // 外れた、または、ロックに時間がかかる
            }
            return in;
        }
    private:
        static constexpr float FIRE_DELAY = 1.2f;   // ロックが完了してから撃つまでの秒（作業表 No.5：1?1.5 秒の猶予）
        float m_lockedTime = 0.0f;                  // いまの相手を、ロックし続けている秒
    };

    // 離脱：撃ったあと、敵から離れる
    class BreakState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            FlightInput in;
            if (pilot.Target() != nullptr) {
                // 敵から離れる方向へ
                Vector3 away = self.GetPosition() - pilot.Target()->GetPosition();
                away.Normalize();
                pilot.SteerToward(self, away, in, pilot.Params().turnGain);
            }
            in.throttle = 1.0f;
            if (pilot.StateTime() > BREAK_TIME) pilot.RequestState(AIStateId::Chase);
            return in;
        }
    };

    // 回避：自分を狙うミサイルの進行方向と直角に曲がる（ミサイルは急には曲がれないので、横へ逃げると振り切れる）
    class EvadeState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            FlightInput in;
            const Vector3& m = pilot.ThreatDir();
            // 横方向 = ミサイルの向きと真上の外積（水平で、ミサイルの進行方向と直角）
            Vector3 side(-m.z, 0.0f, m.x);
            if (side.Length() < 0.01f) side = self.GetRight();
            side.Normalize();
            if (side.Dot(self.GetRight()) < 0.0f) side = side * -1.0f;      // 自分が曲がりやすいほうへ
            Vector3 dir = side * 0.85f + Vector3(0.0f, -0.35f, 0.0f);          // 横へ、少し降下しながら
            dir.Normalize();
            pilot.SteerToward(self, dir, in, pilot.Params().turnGain * 1.4f, pilot.Params().evadeSharpTurn);   // 急旋回でよけるのは HARD（エース）だけ
            in.throttle = 1.0f;

            if (pilot.StateTime() > EVADE_MIN_TIME && pilot.NoThreatTime() > EVADE_CLEAR_TIME) {
                pilot.RequestState(pilot.Target() != nullptr ? AIStateId::Chase : AIStateId::Patrol);
            }
            return in;
        }
    };

    // 捜索：見失った相手を、最後に見た場所まで探しに行く。見つかれば追い、いなければ巡回へ戻る
    class SearchState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            FlightInput in;
            m_searchTimer -= dt;
            if (m_searchTimer <= 0.0f) {
                m_searchTimer = SEARCH_INTERVAL;
                if (Aircraft* found = pilot.FindNearestEnemy(self)) {
                    pilot.SetTarget(found);
                    pilot.AlertSquad(self, found);
                    pilot.RequestState(AIStateId::Chase);
                    return in;
                }
            }
            Vector3 to = pilot.LastKnown() - self.GetPosition();
            const float dist = to.Length();
            if (dist < SEARCH_REACH || pilot.StateTime() > SEARCH_MAX_TIME) {
                pilot.RequestState(AIStateId::Patrol);   // 着いた（いなかった）、または、探しすぎた
                return in;
            }
            to = to * (1.0f / dist);
            pilot.SteerToward(self, to, in, pilot.Params().turnGain * 0.8f);
            in.throttle = 1.0f;
            return in;
        }
    private:
        float m_searchTimer = 0.0f;
    };

    // 雲から出る：着氷が進んだとき、いちばん近い雲の中心から遠ざかる
    class ClearCloudState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            FlightInput in;
            float dist; Vector3 toCloud;
            if (CloudField::Get().Nearest(self.GetPosition(), dist, toCloud)) {
                pilot.SteerToward(self, toCloud * -1.0f, in, pilot.Params().turnGain);
            }
            in.throttle = 1.0f;
            if (self.GetWeather().density < CLOUD_EXIT_DENSITY || pilot.StateTime() > CLOUD_MAX_TIME) {
                pilot.RequestState(pilot.Target() != nullptr ? AIStateId::Chase : AIStateId::Patrol);
            }
            return in;
        }
    };

    // 反撃：後ろにつかれたら、横上へ急旋回して、追ってきた敵を前に捉え、攻撃に転じる
    class CounterState : public AIState
    {
    public:
        FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            FlightInput in;
            Aircraft* chaser = pilot.CounterTarget();
            if (chaser == nullptr || !Aircraft::Exists(chaser) || chaser->IsDead()) {
                pilot.RequestState(pilot.Target() != nullptr ? AIStateId::Chase : AIStateId::Patrol);
                return in;
            }

            Vector3 to = chaser->GetPosition() - self.GetPosition();
            const float dist = to.Length();
            const Vector3 dir = to * (1.0f / (dist < 1.0f ? 1.0f : dist));
            const float gain = pilot.Params().turnGain * COUNTER_GAIN;

            if (pilot.StateTime() < COUNTER_BREAK_TIME) {
                // 最初：敵のいる側へ、上に回り込むように、急旋回（敵の真正面に出ないよう、横と上を混ぜる）
                const float side = (self.GetRight().Dot(dir) >= 0.0f) ? 1.0f : -1.0f;
                Vector3 turn = self.GetRight() * side * 0.8f + self.GetUp() * 0.6f;
                turn.Normalize();
                pilot.SteerToward(self, turn, in, gain, true);
            }
            else {
                pilot.SteerToward(self, dir, in, gain, true);       // そのあとは、敵のほうへ、まっすぐ向き直る
            }
            in.throttle = (self.GetSpeed() > AI_MIN_SPEED) ? -1.0f : 0.0f;   // 減速して、旋回半径を縮める（遅すぎれば、やめる）
            in.gun = pilot.Params().useGun && GunAligned(self, dir, dist);

            if (self.GetForward().Dot(dir) > cosf(COUNTER_DONE_DEG * DEG_TO_RAD)) {
                pilot.SetTarget(chaser);                     // 前に捉えた：この敵を目標にして、攻撃へ
                pilot.RequestState(AIStateId::Attack);
            }
            else if (pilot.StateTime() > COUNTER_MAX_TIME) {
                if (pilot.Target() == nullptr) pilot.SetTarget(chaser);
                pilot.RequestState(AIStateId::Chase);          // 捉えきれなかった：追跡に戻る
            }
            return in;
        }
    };

    // 状態の名前から、状態のクラスを作る（新しい状態は、ここに 1 行足す）
    std::unique_ptr<AIState> MakeState(AIStateId id)
    {
        switch (id) {
        case AIStateId::Patrol:     return std::unique_ptr<AIState>(new PatrolState());
        case AIStateId::Chase:      return std::unique_ptr<AIState>(new ChaseState());
        case AIStateId::Attack:     return std::unique_ptr<AIState>(new AttackState());
        case AIStateId::Break:      return std::unique_ptr<AIState>(new BreakState());
        case AIStateId::Evade:      return std::unique_ptr<AIState>(new EvadeState());
        case AIStateId::ClearCloud: return std::unique_ptr<AIState>(new ClearCloudState());
        case AIStateId::Search:     return std::unique_ptr<AIState>(new SearchState());
        case AIStateId::Counter:    return std::unique_ptr<AIState>(new CounterState());
        }
        return std::unique_ptr<AIState>(new PatrolState());
    }
}

// =====================================================================
//  AIPilot 本体：状態に任せる。割り込み（回避・雲）だけ、ここで見張る
// =====================================================================

AIPilot::AIPilot(const AIParams& params)
    : m_p(params)
{
    m_fsm.Start(*this, AIStateId::Patrol, &MakeState);
}

AIPilot::~AIPilot()
{
}

bool AIPilot::TargetIsValid() const
{
    return m_target != nullptr && Aircraft::Exists(m_target) && !m_target->IsDead();
}

Aircraft* AIPilot::FindNearestEnemy(const Aircraft& self, float range) const
{
    if (combathold::IsHeld()) return nullptr;   // 自機が離陸するまでは、だれも狙わない
    Aircraft* best = nullptr;
    float bestDist = range;
    for (Aircraft* a : Aircraft::GetAll()) {
        if (a == &self || a->IsDead()) continue;
        if (a->GetTeam() == self.GetTeam()) continue;
        const float d = (a->GetPosition() - self.GetPosition()).Length();
        if (d < bestDist) { bestDist = d; best = a; }
    }
    return best;
}

void AIPilot::SteerToward(const Aircraft& self, const Vector3& dir, FlightInput& out, float gain, bool allowSharpTurn) const
{
    const float r = self.GetRight().Dot(dir);     // +: 相手は右にいる
    const float u = self.GetUp().Dot(dir);        // +: 相手は上にいる
    const float f = self.GetForward().Dot(dir);   // 1 = 真正面、-1 = 真後ろ
    const float offAngle = acosf(util::ClampFloat(f, -1.0f, 1.0f));   // 機首と相手のずれ（ラジアン）

    // 相手は、機首を軸にして、機体の真上から右回りに何度の所にいるか。ここが 0 になるようにロールする
    float bank = atan2f(r, u);
    float pullSign = -1.0f;   // ピッチ入力は - で機首上げ（引く）
    // 相手が少しだけ下にいるなら、背面になってまで引かず、軽く押して合わせる
    if (fabsf(bank) > BANK_PUSH_DEG * DEG_TO_RAD && offAngle < PUSH_MAX_OFF_DEG * DEG_TO_RAD) {
        bank -= (bank > 0.0f ? PI : -PI);
        pullSign = 1.0f;
    }
    out.roll = util::ClampFloat(bank * ROLL_GAIN * (gain / TURN_GAIN_BASE), -1.0f, 1.0f);   // + で右へロール

    // 傾きが合ってくるほど強く引く（合っていないのに引くと、違う方向へ曲がる）
    const float aligned = util::ClampFloat(cosf(bank), 0.0f, 1.0f);
    out.pitch = pullSign * util::ClampFloat(offAngle * gain, 0.0f, 1.0f) * aligned;

    // 最後の細かい合わせは、ヨーで（機関砲の照準など）。大きく外れているうちは弱く
    out.yaw = util::ClampFloat(r * gain, -1.0f, 1.0f) * (offAngle < YAW_FINE_DEG * DEG_TO_RAD ? 1.0f : 0.3f);

    // 真後ろにいると、r も u も 0 に近く、向きが決まらない。とりあえず上へ引いて回り込む
    if (f < -0.95f) { out.roll = 0.0f; out.pitch = -1.0f; }

    // 急旋回：大きく外れていて、速さに余裕があるときだけ（プレイヤーの X と同じ効果）
    out.sharpTurn = allowSharpTurn && m_p.useSharpTurn
        && offAngle > SHARP_TURN_DEG * DEG_TO_RAD && self.GetSpeed() > SHARP_TURN_MIN_SPEED;
}

float AIPilot::LevelRoll(const Aircraft& self)
{
    const float bank = atan2f(self.GetRight().y, self.GetUp().y);   // 0 = 水平、+ = 右翼が上（左に傾いている）
    return util::ClampFloat(bank * LEVEL_ROLL_GAIN, -1.0f, 1.0f);   // + で右へロール（右翼が下がる）
}

Vector3 AIPilot::PatrolPoint(const Aircraft& self) const
{
    // 持ち場のまわりの円の上で、いまの位置の角度から PATROL_LEAD_ANGLE だけ先の点（反時計まわりに回る）
    Vector3 rel = self.GetPosition() - m_patrolCenter;
    rel.y = 0.0f;
    const float angle = (rel.Length() < 1.0f) ? 0.0f : atan2f(rel.z, rel.x);
    const float next = angle + PATROL_LEAD_ANGLE;
    return Vector3(m_patrolCenter.x + cosf(next) * m_p.patrolRadius,
                   m_patrolCenter.y,                                   // 高さは、持ち場の高さ
                   m_patrolCenter.z + sinf(next) * m_p.patrolRadius);
}

void AIPilot::Alert(Aircraft* target)
{
    if (target == nullptr || TargetIsValid()) return;        // もう誰かを追っている
    const AIStateId now = m_fsm.CurrentId();
    if (now != AIStateId::Patrol && now != AIStateId::Search) return;   // 回避中などは、それを優先
    m_target = target;
    RequestState(AIStateId::Chase);
}

void AIPilot::AlertSquad(const Aircraft& self, Aircraft* target) const
{
    for (Aircraft* a : Aircraft::GetAll()) {
        if (a == &self || a->IsDead() || a->GetTeam() != self.GetTeam()) continue;
        if ((a->GetPosition() - self.GetPosition()).Length() > m_p.alertRange) continue;
        if (AIPilot* ai = dynamic_cast<AIPilot*>(a->GetPilot())) ai->Alert(target);   // 自機（プレイヤー）は AI ではないので、知らせない
    }
}

bool AIPilot::AvoidTerrain(const Aircraft& self, FlightInput& in) const
{
    const Vector3 pos = self.GetPosition();
    const Vector3 fwd = self.GetForward();
    const float lookDist = (std::max)(self.GetSpeed(), TERRAIN_MIN_LOOK_SPEED) * TERRAIN_LOOKAHEAD;
    const float aheadMax = GroundField::Get().MaxHeightAlong(pos, fwd, lookDist);            // 水平に進んだ先の、いちばん高い地面
    const float need = aheadMax + m_p.groundClearance;                                          // 保ちたい高さ
    const float diving = GroundField::Get().MinClearanceAhead(pos, fwd, self.GetSpeed());    // 今の向き（下向きも含む）のままの余裕
    if (pos.y >= need && diving >= m_p.groundClearance) return false;                           // 余裕がある

    // 進む向き（水平）。真上・真下を向いていて決まらないときは、機体の上の向き（引けば向かう向き）を使う
    Vector3 flat(fwd.x, 0.0f, fwd.z);
    if (flat.Length() < 0.1f) { flat = self.GetUp(); flat.y = 0.0f; }
    if (flat.Length() < 0.01f) flat = Vector3::AxisZ;
    flat.Normalize();

    // 登り切れないほど高い壁なら、左右 TERRAIN_SIDE_DEG 度の先も調べて、低いほうへ曲がる
    const float deficit = need - pos.y;
    if (deficit > TERRAIN_TURN_DEFICIT) {
        const float s = sinf(TERRAIN_SIDE_DEG * DEG_TO_RAD), c = cosf(TERRAIN_SIDE_DEG * DEG_TO_RAD);
        const Vector3 sideA(flat.x * c - flat.z * s, 0.0f, flat.x * s + flat.z * c);
        const Vector3 sideB(flat.x * c + flat.z * s, 0.0f, -flat.x * s + flat.z * c);
        const float ha = GroundField::Get().MaxHeightAlong(pos, sideA, lookDist);
        const float hb = GroundField::Get().MaxHeightAlong(pos, sideB, lookDist);
        if ((std::min)(ha, hb) < aheadMax) flat = (ha < hb) ? sideA : sideB;
    }

    // 登る角度：足りないほど急に。ただし遅いときは浅く（急に登ると失速して、かえって落ちる）。間に合わないときは強く
    float climbDeg = util::ClampFloat(TERRAIN_CLIMB_MIN_DEG + deficit * TERRAIN_CLIMB_PER_M, TERRAIN_CLIMB_MIN_DEG, TERRAIN_CLIMB_MAX_DEG);
    if (self.GetSpeed() < flightmodel::GlideSpeedAt(pos.y) + TERRAIN_SLOW_MARGIN) climbDeg = (std::min)(climbDeg, TERRAIN_SLOW_MAX_DEG);
    if (diving < m_p.groundClearance * 0.5f) climbDeg = (std::max)(climbDeg, 25.0f);

    const float rad = climbDeg * DEG_TO_RAD;
    Vector3 dir = flat * cosf(rad) + Vector3::AxisY * sinf(rad);
    dir.Normalize();
    SteerToward(self, dir, in, m_p.turnGain * TERRAIN_GAIN_MUL, false);   // 「傾けて引く」で、登る向きへ
    in.throttle = 1.0f;
    in.sharpTurn = false;
    return true;
}

// 自分を狙っているミサイルのうち、いちばん近いものを探す。見つかったら、その進行方向を返す
bool AIPilot::ScanThreat(const Aircraft& self, Vector3& outMissileDir)
{
    const Missile* nearest = nullptr;
    float best = m_p.evadeRange;
    QueryGOs<Missile>("missile", [&](Missile* m) {
        if (m->GetTarget() != &self) return true;               // 自分を狙っていないミサイルは、気にしない
        const float d = (self.GetPosition() - m->GetPosition()).Length();
        if (d < best) { best = d; nearest = m; }
        return true;
    });
    if (nearest == nullptr) return false;

    // 新しいミサイルなら、気づくかどうかを、ここで 1 回だけ決める（毎フレーム決めると、必ず気づいてしまう）
    if (m_threat != nearest) {
        m_threat = nearest;
        m_threatNoticed = (Rand01() < m_p.evadeSkill);
    }
    outMissileDir = nearest->GetDirection();
    return m_threatNoticed;
}

// ミサイルを撃ってよいか：自分の待ち時間が終わり、相手を狙うミサイルが少なく、ほかの機体が撃った直後でない
bool AIPilot::CanFireMissile(const Aircraft* target) const
{
    if (m_fireCooldown > 0.0f || target == nullptr) return false;
    int  flying = 0;
    bool recent = false;
    QueryGOs<Missile>("missile", [&](Missile* m) {
        if (!m->IsFlying() || m->GetTarget() != target) return true;   // この相手を狙っていないミサイル（フレアでそれたものも）は、数えない
        ++flying;
        if (m->FlightTime() < SALVO_GAP) recent = true;
        return true;
    });
    return flying < MAX_MISSILES_ON_TARGET && !recent;
}

// ミサイルを撃った：次に撃てるまで待つ。機体ごとにばらつかせて、発射のタイミングをずらす
void AIPilot::OnMissileFired()
{
    m_fireCooldown = RandRange(FIRE_COOLDOWN_MIN, FIRE_COOLDOWN_MAX) * m_p.fireCooldownMul;   // EASY は長く待つ
}

// 後ろにつかれていないか見張る。つかれて、一定時間たち、気づいたら true（気づくかは、追ってきた機体ごとに 1 回だけ決める）
bool AIPilot::ScanChaser(const Aircraft& self, float dt)
{
    const float cosFacing = cosf(CHASE_FACING_DEG * DEG_TO_RAD);
    Aircraft* found = nullptr;
    float best = CHASE_RANGE;
    for (Aircraft* a : Aircraft::GetAll()) {
        if (a == &self || a->IsDead() || a->GetTeam() == self.GetTeam()) continue;
        Vector3 to = a->GetPosition() - self.GetPosition();
        const float d = to.Length();
        if (d >= best || d < 1.0f) continue;
        to = to * (1.0f / d);
        if (self.GetForward().Dot(to) > CHASE_BEHIND_COS) continue;           // 後ろにいない
        if (a->GetForward().Dot(to * -1.0f) < cosFacing) continue;           // こちらを向いていない
        best = d;
        found = a;
    }

    if (found == nullptr) { m_chaser = nullptr; m_chaserTime = 0.0f; return false; }
    if (found != m_chaser) {
        m_chaser = found;
        m_chaserTime = 0.0f;
        m_chaserNoticed = (Rand01() < m_p.counterSkill);
    }
    else {
        m_chaserTime += dt;
    }
    return m_chaserNoticed && m_chaserTime >= CHASE_NOTICE_TIME;
}

// 頼まれた状態に切り替える：出る状態の Exit → 新しい状態を作る → 入る状態の Enter
void AIPilot::ApplyPendingState()
{
    m_fsm.Apply(*this, &MakeState);
}

FlightInput AIPilot::Decide(const Aircraft& self, float dt)
{
    m_fsm.Tick(dt);
    if (!m_hasPatrolCenter) {
        // 最初の位置が持ち場。巡回の高さは、持ち場のまわりのいちばん高い地面より上にする（山に突っ込まないように）
        m_patrolCenter = self.GetPosition();
        const float ground = GroundField::Get().MaxHeightAround(m_patrolCenter.x, m_patrolCenter.z, m_p.patrolRadius + 3000.0f, 1500.0f);
        m_patrolCenter.y = (std::max)(m_patrolCenter.y, (std::min)(ground + m_p.patrolClearance, MAX_ALTITUDE));
        m_hasPatrolCenter = true;
    }
    if (!TargetIsValid()) m_target = nullptr;     // 消えた目標は、忘れる

    // ミサイルの待ち時間。新しい相手を狙い始めたら、最初の 1 発まで少し待つ（見つけた仲間が、同時に撃たないように）
    m_fireCooldown -= dt;
    if (m_target != m_lastTarget) {
        if (m_target != nullptr) m_fireCooldown = (std::max)(m_fireCooldown, RandRange(FIRST_FIRE_DELAY_MIN, FIRST_FIRE_DELAY_MAX));
        m_lastTarget = m_target;
    }

    // ---- 割り込み 1：自分を狙うミサイル（いちばん優先）----
    Vector3 missileDir;
    if (ScanThreat(self, missileDir)) {
        m_noThreatTime = 0.0f;
        m_threatDir = missileDir;
        if (m_fsm.CurrentId() != AIStateId::Evade) RequestState(AIStateId::Evade);
    }
    else {
        m_noThreatTime += dt;
    }
    ApplyPendingState();

    // ---- 割り込み 2：濃い雲の中で着氷が進んだら、雲から出る（回避中は、回避を優先）----
    if (m_fsm.CurrentId() != AIStateId::Evade && m_fsm.CurrentId() != AIStateId::ClearCloud) {
        const WeatherStatus& w = self.GetWeather();
        const bool iced = w.density > CLOUD_ENTER_DENSITY && w.Stage() >= CLOUD_ENTER_STAGE;   // 着氷が進んだ
        const bool hail = w.highCloudTime > HIGH_CLOUD_LEAVE_TIME;                            // 高い雲に長く居る（傷む前に出る）
        if (iced || hail) RequestState(AIStateId::ClearCloud);
    }
    ApplyPendingState();

    // ---- 割り込み 3：後ろにつかれたら、反撃（回避・雲から出るのを、優先）----
    const bool chased = ScanChaser(self, dt);
    const AIStateId now = m_fsm.CurrentId();
    if (chased && now != AIStateId::Evade && now != AIStateId::ClearCloud && now != AIStateId::Counter) {
        m_counterTarget = m_chaser;
        RequestState(AIStateId::Counter);
    }
    ApplyPendingState();

    // ---- いまの状態に、操縦を任せる ----
    FlightInput in = m_fsm.Current()->Update(*this, self, dt);
    ApplyPendingState();                   // 状態が切り替えを頼んでいたら、次のフレームから新しい状態

    // 遅すぎるときは、どの状態でも、加速する（失速させない）
    if (self.GetSpeed() < AI_MIN_SPEED && in.throttle < 1.0f) in.throttle = 1.0f;

    // 低すぎるときは、どの状態でも、強制的に上昇する
    if (self.GetPosition().y < m_p.minAltitude) {
        in.roll = LevelRoll(self);                            // 傾いたまま引くと横に曲がるだけなので、まず翼を水平に
        in.pitch = (self.GetUp().y > 0.3f) ? -1.0f : (self.GetUp().y < -0.3f ? 1.0f : 0.0f);   // 機首を空へ（背面なら押すと空へ向く）
        in.yaw = 0.0f;
        in.sharpTurn = false;
    }
    // 高すぎるときは、どの状態でも、強制的に降下する
    else if (self.GetPosition().y > MAX_ALTITUDE) {
        in.roll = LevelRoll(self);
        in.pitch = (self.GetUp().y > 0.3f) ? 1.0f : (self.GetUp().y < -0.3f ? -1.0f : 0.0f);   // 機首を下へ（背面なら引くと下へ向く）
        in.yaw = 0.0f;
        in.sharpTurn = false;
    }
    // 地形（山・町・海）：この先の道筋の地面より上を保つ。どの状態でも、いちばん優先（天井より優先）
    // 作戦空域：境目が近く、外へ向かっていたら、どの状態でも真ん中へ向ける（外へ出ない）。地形をよけるのは、さらに優先
    if (missionarea::Active()) {
        const Vector3 pos = self.GetPosition();
        if (missionarea::Margin(pos.x, pos.z) < AREA_TURN_MARGIN) {
            Vector3 toCenter(missionarea::CenterX() - pos.x, 0.0f, missionarea::CenterZ() - pos.z);
            Vector3 flat = self.GetForward();
            flat.y = 0.0f;
            if (toCenter.Length() > 1.0f && flat.Length() > 0.01f) {
                toCenter.Normalize();
                flat.Normalize();
                if (flat.Dot(toCenter) < AREA_FACING_OK) SteerToward(self, toCenter, in, m_p.turnGain * AREA_TURN_GAIN, true);
            }
        }
    }
    AvoidTerrain(self, in);
    return in;
}
