#pragma once
#include <memory>
#include "../IPilot.h"
#include "../StateMachine.h"

class Aircraft;
class AIPilot;

/// <summary>
/// AI の強さ・性格の設定。数字を変えるだけで、強い敵・弱い敵・おとなしい味方が作れる。
/// 3 つの見本（Easy / Normal / Hard）を用意してある。
/// </summary>
struct AIParams
{
    /// <summary>旋回の鋭さ。小さいほど、旋回が鈍い（弱い）。</summary>
    float turnGain = 2.5f;
    /// <summary>敵を見つける距離。</summary>
    float detectRange = 12000.0f;
    /// <summary>攻撃に移る距離。</summary>
    float attackRange = 7000.0f;
    /// <summary>自分に向かってくるミサイルに気づく確率（0 から 1。ミサイル 1 発ごとに 1 回だけ判定する）。</summary>
    float evadeSkill = 0.4f;
    /// <summary>ミサイルがこの距離まで近づいたら、回避を始める（近いほど、よけきれないことが多い）。ミサイル（1200 m/s）が着く約 0.5 秒前。</summary>
    float evadeRange = 600.0f;
    /// <summary>true なら、回避するときに急旋回を使う（ほぼ振り切れる）。本家の普通の敵機ほど上手くよけないよう、HARD（エース）だけ true。</summary>
    bool  evadeSharpTurn = false;
    /// <summary>後ろにつかれたことに気づく確率（0 から 1。追ってきた機体ごとに 1 回だけ判定する）。気づくと、旋回して反撃に転じる。</summary>
    float counterSkill = 0.6f;
    /// <summary>true なら、味方の AI は、手が空いているとき自機の横について飛ぶ。</summary>
    bool  followLeader = true;
    /// <summary>true なら、相手が横や後ろに大きく外れたとき、急旋回（プレイヤーの X と同じ）を使う。</summary>
    bool  useSharpTurn = true;
    /// <summary>
    /// 探知距離の外でも、この距離までの敵には向かっていく（管制から位置を教えてもらっている想定）。0 なら向かわず、持ち場を巡回する。
    /// 本家のように「現場まで飛んで、探して見つける」流れにするため、ふだんは 0（巡回）にしている。
    /// </summary>
    float huntRange = 0.0f;
    /// <summary>巡回するときの、持ち場（出撃した場所）からの半径。この円を回りながら、敵を探す。</summary>
    float patrolRadius = 8000.0f;
    /// <summary>敵を見つけたとき、この距離までの仲間に知らせる（仲間も一緒に追ってくる）。</summary>
    float alertRange = 25000.0f;
    /// <summary>追っている相手が、探知距離のこの倍より遠い所に LOSE_TIME 秒いたら、見失う（最後に見た場所を探しに行く）。</summary>
    float loseRangeMul = 1.5f;

    /// <summary>true ならミサイルを撃つ。false なら、ロックしても撃たずに追いかけるだけ（チュートリアルの練習相手）。</summary>
    bool  useMissiles = true;
    /// <summary>true なら機関砲を撃つ。</summary>
    bool  useGun = true;
    /// <summary>機体の最高速度の倍率（Game が出撃のときに Aircraft::SetSpeedScale へ渡す）。1 = ふつう。</summary>
    float speedScale = 1.0f;
    /// <summary>ミサイルを撃ったあと、次に撃てるまでの待ち時間の倍率。大きいほど、撃つ回数が減る。</summary>
    float fireCooldownMul = 1.0f;
    /// <summary>これより低いと、強制的に上昇する高さ（m）。ふつうは Altitude.h の COMBAT_MIN（1000 m）。</summary>
    float minAltitude = 1000.0f;
    /// <summary>この先の地面（山・ビル）から、これだけ上を保つ（m）。</summary>
    float groundClearance = 1000.0f;
    /// <summary>巡回の高さ：持ち場のまわりのいちばん高い地面より、これだけ上（m）。</summary>
    float patrolClearance = 2500.0f;

    /// <summary>
    /// 市街地戦の設定（作業表 No.41）：ビルの間で戦えるように、低く飛ぶ（下限 300 m、地面・ビルから 350 m、巡回は地面から 700 m）。
    /// </summary>
    static AIParams LowAltitude(AIParams p)
    {
        p.minAltitude = 300.0f;
        p.groundClearance = 350.0f;
        p.patrolClearance = 700.0f;
        return p;
    }

    /// <summary>
    /// 難易度 EASY にした設定（作業表 No.31）。今の強さ（HARD）から、動き・攻撃を制限する：
    /// 旋回を鈍く、見つける・攻撃する距離を短く、ミサイルをよけない・反撃しにくい、急旋回なし、撃つ間隔は 2 倍、速さは 45% 遅い。
    /// 味方には使わない（敵だけ弱くする）。
    /// </summary>
    static AIParams EasyMode(AIParams p)
    {
        p.turnGain *= 0.65f;
        p.detectRange *= 0.7f;
        p.attackRange *= 0.7f;
        p.evadeSkill *= 0.3f;
        p.counterSkill *= 0.3f;
        p.useSharpTurn = false;
        p.evadeSharpTurn = false;
        p.fireCooldownMul = 2.0f;
        p.speedScale = 0.55f;
        return p;
    }

    /// <summary>
    /// チュートリアルの練習相手（とても弱い）。撃ってこない・よけない・反撃しない・旋回がとても鈍い。
    /// 近くの自機に気づいて、ゆっくり追ってくるだけなので、後ろにつく練習ができる。
    /// </summary>
    static AIParams Trainee()
    {
        AIParams p;
        p.turnGain = 0.8f; p.detectRange = 6000.0f; p.attackRange = 3000.0f;
        p.evadeSkill = 0.0f; p.counterSkill = 0.0f; p.useSharpTurn = false; p.followLeader = false;
        p.patrolRadius = 3000.0f;
        p.useMissiles = false; p.useGun = false;
        return p;
    }
    /// <summary>弱い設定（旋回が鈍く、ミサイルによく気づかない）。</summary>
    static AIParams Easy()   { AIParams p; p.turnGain = 1.6f; p.detectRange = 8000.0f; p.attackRange = 5000.0f; p.evadeSkill = 0.2f; p.evadeRange = 500.0f; p.counterSkill = 0.3f; p.useSharpTurn = false; return p; }
    /// <summary>ふつう。</summary>
    static AIParams Normal() { return AIParams(); }
    /// <summary>強い設定（旋回が鋭く、遠くから見つけ、ミサイルをよける）。</summary>
    static AIParams Hard()   { AIParams p; p.turnGain = 3.5f; p.detectRange = 16000.0f; p.attackRange = 9000.0f; p.evadeSkill = 0.85f; p.evadeRange = 1000.0f; p.evadeSharpTurn = true; p.counterSkill = 0.9f; return p; }
};

/// <summary>AI の状態の名前。AIPilot::RequestState で、次の状態を頼むときに使う。</summary>
enum class AIStateId { Patrol, Chase, Attack, Break, Evade, ClearCloud, Counter, Search };

/// <summary>
/// AI の状態（ステートパターンの「状態」）。1 つの状態 = 1 つのクラス。
/// 新しい行動を足すときは、これを継承したクラスを作って、AIStateId と AIPilot.cpp の MakeState に足す。
/// 状態の切り替えは、状態の中から pilot.RequestState(...) で頼む（Update が終わったあとに切り替わる）。
/// </summary>
class AIState
{
public:
    virtual ~AIState() {}
    /// <summary>この状態に入ったとき、1 回だけ呼ばれる。</summary>
    virtual void Enter(AIPilot& pilot) { (void)pilot; }
    /// <summary>この状態でいる間、毎フレーム呼ばれる。操縦入力を返す。</summary>
    /// <param name="pilot">この状態を持っている AI（目標・設定・切り替えの窓口）。</param>
    /// <param name="self">AI が操縦している機体。</param>
    /// <param name="dt">経過秒。</param>
    virtual FlightInput Update(AIPilot& pilot, const Aircraft& self, float dt) = 0;
    /// <summary>この状態から出るとき、1 回だけ呼ばれる。</summary>
    virtual void Exit(AIPilot& pilot) { (void)pilot; }
};

/// <summary>
/// AI のパイロット。いまの状態（AIState）に、操縦を任せる。
///   Patrol（持ち場を巡回して探す。味方は自機の横につく）→ Chase（追う）→ Attack（ロックして撃つ）→ Break（離脱）
///   Search（見失った相手を、最後に見た場所まで探しに行く）→ 見つかれば Chase、いなければ Patrol
///   Evade（自分を狙うミサイルをよける。どの状態よりも優先）
///   ClearCloud（雲の中で着氷が進んだら、雲から出る）
///   Counter（後ろにつかれたら、急旋回して、反撃に転じる）
/// どの状態からでも起きる「割り込み」（Evade・ClearCloud・Counter）だけは、Decide が見張っている。
/// </summary>
class AIPilot : public IPilot
{
public:
    /// <param name="params">強さ・性格の設定。省略するとふつう。</param>
    explicit AIPilot(const AIParams& params = AIParams());
    ~AIPilot() override;

    FlightInput Decide(const Aircraft& self, float dt) override;

    // ---- 以下は、状態（AIState）が使う窓口 ----

    /// <summary>強さ・性格の設定。</summary>
    const AIParams& Params() const { return m_p; }
    /// <summary>いまの目標（いなければ nullptr）。</summary>
    Aircraft* Target() const { return m_target; }
    /// <summary>目標を決める。</summary>
    void SetTarget(Aircraft* t) { m_target = t; }
    /// <summary>いまの状態に入ってからの時間（秒）。</summary>
    float StateTime() const { return m_fsm.Time(); }
    /// <summary>いまの状態の名前。</summary>
    AIStateId CurrentState() const { return m_fsm.CurrentId(); }
    /// <summary>次の状態を頼む。いまの Update が終わったあとに切り替わる（Update の途中で、自分自身が消えないように）。</summary>
    void RequestState(AIStateId id) { m_fsm.Request(id); }
    /// <summary>自分を狙うミサイルの進行方向（Evade が使う）。</summary>
    const Vector3& ThreatDir() const { return m_threatDir; }
    /// <summary>ミサイルが見えなくなってからの時間（Evade が使う）。</summary>
    float NoThreatTime() const { return m_noThreatTime; }

    /// <summary>
    /// この AI が、いまミサイルを撃ってよいか（Attack が使う）。
    /// 自分の待ち時間が終わっていて、相手を狙うミサイルが多すぎず、ほかの機体が撃った直後でもないとき true。
    /// 複数機に一斉に撃たれて、よけようがなくなるのを防ぐ。
    /// </summary>
    bool CanFireMissile(const Aircraft* target) const;
    /// <summary>ミサイルを撃った。次に撃てるまでの待ち時間を決める（機体ごとにばらつかせる）。</summary>
    void OnMissileFired();

    /// <summary>後ろにつかれたときの、追ってきた機体（Counter が使う）。</summary>
    Aircraft* CounterTarget() const { return m_counterTarget; }

    /// <summary>一番近い敵（陣営が違う機体）を探す。探知距離の外は見つからない。</summary>
    Aircraft* FindNearestEnemy(const Aircraft& self) const { return FindNearestEnemy(self, m_p.detectRange); }
    /// <summary>一番近い敵を、range までの距離で探す。</summary>
    Aircraft* FindNearestEnemy(const Aircraft& self, float range) const;
    /// <summary>
    /// 相手の方向 dir に向かうよう、操縦入力を作って out に書く（実際の飛行機と同じ「傾けて引く」曲がり方）。
    /// ロールで相手を機体の真上側に持ってきてから、ピッチで引く。最後の細かい合わせはヨー。
    /// </summary>
    /// <param name="gain">旋回の鋭さ。</param>
    /// <param name="allowSharpTurn">true なら、大きく外れているとき急旋回を使う（設定の useSharpTurn も true のとき）。</param>
    void SteerToward(const Aircraft& self, const Vector3& dir, FlightInput& out, float gain, bool allowSharpTurn = false) const;
    /// <summary>翼を水平に戻すロール入力（高度の立て直しの前に使う）。</summary>
    static float LevelRoll(const Aircraft& self);

    /// <summary>巡回で次に向かう点（持ち場のまわりの円の上の、少し先）。</summary>
    Vector3 PatrolPoint(const Aircraft& self) const;
    /// <summary>相手を見失った。最後に見た場所を覚えて、目標を外す（Search が探しに行く）。</summary>
    void LoseTarget(const Vector3& lastSeen) { m_lastKnown = lastSeen; m_target = nullptr; }
    /// <summary>最後に相手を見た場所。</summary>
    const Vector3& LastKnown() const { return m_lastKnown; }
    /// <summary>仲間から「敵を見つけた」と知らされた。手が空いていれば、その相手を追う。</summary>
    void Alert(Aircraft* target);
    /// <summary>近くの仲間（同じ陣営の AI）に、見つけた相手を知らせる。</summary>
    void AlertSquad(const Aircraft& self, Aircraft* target) const;

private:
    bool TargetIsValid() const;
    /// <summary>
    /// 地形よけ：この先の道筋のいちばん高い地面より上を保つよう、必要なら in を書き換える（書き換えたら true）。
    /// 足りなければ「傾けて引く」で登る。登り切れない壁なら、低いほうへ曲がりながら登る。
    /// </summary>
    bool AvoidTerrain(const Aircraft& self, FlightInput& in) const;
    bool ScanThreat(const Aircraft& self, Vector3& outMissileDir);
    bool ScanChaser(const Aircraft& self, float dt);
    void ApplyPendingState();

    AIParams  m_p;
    StateMachine<AIPilot, AIStateId, AIState> m_fsm;   // 状態の入れ替え（PlayerPilot と共通の部品）
    Aircraft* m_target = nullptr;

    // 巡回と捜索
    Vector3   m_patrolCenter = Vector3::Zero;   // 持ち場（最初の Decide のときの位置）
    bool      m_hasPatrolCenter = false;
    Vector3   m_lastKnown = Vector3::Zero;      // 見失った相手を、最後に見た場所

    // 後ろにつかれたときの反撃
    Aircraft* m_chaser = nullptr;          // いま後ろにいる敵（見張り用）
    float     m_chaserTime = 0.0f;         // その敵が、後ろにいつづけている時間
    bool      m_chaserNoticed = false;     // 気づいたか（敵ごとに 1 回だけ決める）
    Aircraft* m_counterTarget = nullptr;   // 反撃する相手（Counter に入るとき決める。旋回中に後ろから外れても、忘れない）

    // ミサイルの撃ちすぎを防ぐ
    float       m_fireCooldown = 0.0f;   // 次にミサイルを撃てるまでの秒数
    const Aircraft* m_lastTarget = nullptr;   // 前のフレームの目標（目標が変わったら、最初の 1 発まで少し待つ）

    // ミサイル回避
    const void* m_threat = nullptr;      // いま気にしているミサイル（見分けるためだけ。中身は触らない）
    bool        m_threatNoticed = false; // そのミサイルに気づいたか
    float       m_noThreatTime = 0.0f;   // 脅威が見えなくなってからの時間
    Vector3     m_threatDir = Vector3::AxisZ;
};
