#pragma once
#include "../../Effect/ParticleSystem.h"
#include "WreckFate.h"

/// <summary>壊れ方の種類。</summary>
enum class WreckKind
{
	WingLost,   // 翼がもげて、回りながら落ち、地面・海で爆発
	Blast,      // その場で大爆発して、部品が飛び散る
	Burn,       // 燃えながら落ちて、少しあとに空中で爆発
	Crash,      // 地面・海にぶつかった（その場で爆発して、破片が散る）
	Ship,       // 船：爆発が続いて、傾いて沈む
};


/// <summary>
/// 壊れた機体（残骸）。機体（Aircraft）が落ちた瞬間に、位置・向き・速さを受け取って、落ちていく様子を見せる。
/// 見せるだけの物で、当たり判定も、撃墜の数にも関わらない（Aircraft は、今までどおりその場で消える）。
/// 敵・味方・自機・船の、どれが落ちても同じ所（Aircraft::Update）から作られる。
/// モデルの読み込みで止まらないように、ロードのときに用意して使い回す（Missile と同じ考え）。
/// </summary>
/// <example>
/// Wreck::Prewarm(Wreck::Look::Enemy, 4);                                   // ロードのとき
/// Wreck* w = Wreck::Spawn(Wreck::Look::Enemy, WreckKind::WingLost, pos, rot, vel);   // 落ちたとき
/// </example>
class Wreck : public IGameObject
{
public:
	/// <summary>見た目（塗り）。</summary>
	enum class Look { Ally, Enemy, Ship };

	/// <summary>残骸を 1 つ出す。待機中の物があれば使い、無ければ作る。</summary>
	static Wreck* Spawn(Look look, WreckKind kind, const Vector3& pos, const Quaternion& rot, const Vector3& velocity);
	/// <summary>待機中の残骸が count 個になるまで、作っておく。</summary>
	static void Prewarm(Look look, int count);
	/// <summary>全部消す（戦闘の片付け）。</summary>
	static void DeleteAll();

	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>カメラが見る点（胴体。爆散したあとは、爆発した場所）。</summary>
	Vector3 GetFocus() const { return m_pos; }
	Vector3 GetVelocity() const { return m_vel; }
	bool IsShip() const { return m_look == Look::Ship; }
	/// <summary>最期がどうなったか（落ちている途中は None）。</summary>
	WreckFate GetFate() const { return m_fate; }
	/// <summary>いま終わりにしたら、どうなったことにするか（演出を飛ばしたときに使う）。</summary>
	WreckFate PredictFate() const;
	/// <summary>最期が決まってからの秒数（決まっていなければ 0）。</summary>
	float TimeSinceFate() const { return m_fateTime; }
	/// <summary>出てからの秒数。</summary>
	float Age() const { return m_age; }

	/// <summary>maxSec 秒までに落ちきらなければ、空中で爆発させる（最後の 1 機を、待たせずに見せるため）。</summary>
	void SetTimeLimit(float maxSec) { m_limit = maxSec; }
	/// <summary>地面のすぐ上まで、一気に移す（高い空から落ちるのを待たずに、落ちる瞬間を見せるため）。</summary>
	void JumpNearGround();

private:
	// 部品の番号
	enum Part { NOSE, TAIL, WING_R, WING_L, FIN_R, FIN_L, SHARD, PART_COUNT = SHARD + 5 };

	struct Piece
	{
		ModelRender model;
		Vector3 pivot;                 // 機体の中心から見た、部品の中心
		Vector3 pos, vel;
		Quaternion rot;
		Vector3 spinAxis = Vector3::AxisX;
		float spinDeg = 0.0f;          // 1 秒に回る角度
		float smokeTime = 0.0f;        // 煙を引く残りの秒
		bool attached = true;          // まだ機体に付いているか
		bool visible = true;
		bool landed = false;           // 地面に落ちて止まったか
		ParticleEmitter smoke;
	};

	void InitModels();
	void Begin(WreckKind kind, const Vector3& pos, const Quaternion& rot, const Vector3& velocity);
	void UpdateFall(float dt);          // 翼がもげた・燃えている機体が落ちる
	void UpdateShip(float dt);
	void UpdatePieces(float dt);
	void Detach(int part, const Vector3& vel, float spinDeg, float smokeTime);
	void BlowUp(float scale, float scatter, float upward);   // 爆発して、残りの部品をばらまく
	void HitGround();
	void SetFate(WreckFate f) { if (m_fate == WreckFate::None) m_fate = f; }
	void ApplyModels();

	Look  m_look = Look::Enemy;
	WreckKind m_kind = WreckKind::WingLost;
	bool  m_inUse = false;
	bool  m_broken = false;             // もう爆発して、ばらばらになったか
	Piece m_piece[PART_COUNT];
	ModelRender m_ship;
	Vector3 m_pos, m_vel;
	Quaternion m_rot;
	float m_age = 0.0f;
	float m_rollRate = 0.0f;            // 1 秒に回る角度（落ちるほど速くなる）
	float m_rollSide = 1.0f;
	float m_blastAt = 0.0f;             // この秒に空中で爆発（0 なら、しない）
	float m_limit = 0.0f;
	float m_nextBang = 0.0f;            // 船：次の爆発まで
	WreckFate m_fate = WreckFate::None;
	float m_fateTime = 0.0f;
	ParticleEmitter m_fire, m_smoke;
};
