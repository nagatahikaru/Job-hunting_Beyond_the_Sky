#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include "../Weather/Wind/WindField.h"

// =====================================================================
//  パーティクル（煙・爆発・ミサイルの尾）。Effekseer は使わず、自前。
//
//  ■ 設計のポイント：「どう出すか」を ParticleDesc（設定）にまとめて、外から渡す
//     - ParticleDesc    : 1 種類の粒の出し方（寿命・速さ・大きさ・色・浮力・風の受けやすさ…）
//     - ParticleSystem  : 粒を動かして描く。Emit(desc, 位置, 個数) で粒を出す
//     - ParticleEmitter : 「毎秒 N 粒」を出し続ける部品。動いているものの尾などに（前の位置との間を埋めて出す）
//     - ParticlePreset  : よく使う設定の見本（爆発・煙・炎…）。そのまま使っても、書き換えて使ってもよい
//
//  ■ 使い方
//     ParticleDesc d = ParticlePreset::Smoke(1.0f);   // 見本から始めて
//     d.buoyancy = 60.0f;  d.colorStart = ...;         // 好きなところだけ書き換える
//     ParticleSystem::Get()->Emit(d, 位置, 個数);       // 一度に出す（Get() が nullptr なら何もしない）
//
//     ParticleEmitter trail;  trail.desc = d;  trail.rate = 100.0f;   // 毎秒 100 粒
//     trail.Update(位置, dt);                                          // 毎フレーム呼ぶ
//
//  ■ 仕組み
//     - 粒は CPU で動かす。描画は球のモデル 1 個を「粒の数だけ」インスタンス描画（描画命令は 2 回：煙と光）
//     - 煙 = 半透明（遠い順に並べて描く）、光 = 加算（HDR の色を足して、ブルームで光らせる）
// =====================================================================

/// <summary>
/// 粒（パーティクル）1 種類の「出し方」の設定。
/// ParticlePreset の見本から始めて、変えたい項目だけ書き換えて使う。
/// </summary>
/// <example>
/// ParticleDesc d = ParticlePreset::BlackSmoke(1.0f);
/// d.buoyancy = 60.0f;                              // 好きなところだけ変える
/// ParticleSystem::Get()->Emit(d, 位置, 10);
/// </example>
struct ParticleDesc
{
	/// <summary>true = 光（加算。明るく光る。炎・火花向き）／ false = 煙（半透明。煙・雲向き）。</summary>
	bool  glow = false;

	/// <summary>寿命（秒）の最小。粒を出すたびに、lifeMin〜lifeMax からランダムに決まる。</summary>
	float lifeMin = 1.0f;
	/// <summary>寿命（秒）の最大。</summary>
	float lifeMax = 1.0f;

	/// <summary>初速の最小（1 秒あたりの移動量）。speedMin〜speedMax からランダムに決まる。</summary>
	float speedMin = 0.0f;
	/// <summary>初速の最大。</summary>
	float speedMax = 0.0f;

	/// <summary>粒が出ていく向きの中心。spread が小さいほど、この向きに揃う（正規化していなくてよい）。</summary>
	Vector3 direction = Vector3(0.0f, 1.0f, 0.0f);
	/// <summary>向きの散らし方。0 = direction にまっすぐ、1 = 全方向（球状に広がる）。</summary>
	float   spread = 1.0f;

	/// <summary>出る位置のばらつき（半径）。0 = 指定した位置にぴったり出る。</summary>
	float posJitter = 0.0f;

	/// <summary>粒の半径：出た瞬間。時間とともに radiusEnd まで変わる。</summary>
	float   radiusStart = 10.0f;
	/// <summary>粒の半径：消える瞬間。</summary>
	float   radiusEnd = 10.0f;
	/// <summary>色：出た瞬間（x,y,z = 赤緑青、w = 濃さ）。光（glow）は 1 を超えてよく、大きいほどブルームで強く光る。</summary>
	Vector4 colorStart = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	/// <summary>色：消える瞬間。w = 0 にすると、だんだん透明になって消える。</summary>
	Vector4 colorEnd   = Vector4(1.0f, 1.0f, 1.0f, 0.0f);

	/// <summary>空気抵抗。大きいほど、出てすぐに止まる。0 = 止まらない。</summary>
	float drag = 0.0f;
	/// <summary>浮力。プラスで上に昇る（煙）、マイナスで落ちる。</summary>
	float buoyancy = 0.0f;
	/// <summary>風の受けやすさ。0 = 風を受けない、1 = 風と同じ速さで流される（WindField の風）。</summary>
	float windFactor = 0.0f;
};

class ParticleSystem
{
public:
	/// <summary>
	/// 動いているパーティクルシステムを取得する。Game が持っているものが返る。
	/// </summary>
	/// <returns>まだ作られていない（または Game が終わった）ときは nullptr。使う前に必ず確認する。</returns>
	static ParticleSystem* Get() { return Slot(); }
	~ParticleSystem() { if (Slot() == this) Slot() = nullptr; }

	/// <summary>
	/// 初期化。シーンの開始時に 1 回だけ呼ぶ（Game::Start）。描画用のモデルとバッファを作る。
	/// </summary>
	void Init();

	/// <summary>いま出ている粒を、すべて消す。</summary>
	void Clear() { m_particles.clear(); }

	// 光の情報（煙の明るさに使う）。時間帯に合わせて Game から毎フレーム渡す
	/// <summary>
	/// 煙の明るさに使う光の情報を渡す。時間帯・雨で変わるので、毎フレーム Game から渡す。
	/// </summary>
	/// <param name="toSun">太陽へ向かう向き（正規化済み）。</param>
	/// <param name="sunColor">太陽光の色。</param>
	/// <param name="ambient">環境光の色。</param>
	void SetLighting(const Vector3& toSun, const Vector3& sunColor, const Vector3& ambient);

	// ---- 粒を動かす ----
	/// <summary>
	/// 粒を動かす（位置・速度・寿命）。寿命が来た粒はここで消える。毎フレーム 1 回。
	/// </summary>
	/// <param name="dt">前のフレームからの経過秒。</param>
	void Update(float dt);

	// ---- 描画の予約（Render の中で呼ぶ：カメラが動いたあとの位置で、並べ替えと送信をするため）----
	/// <summary>
	/// 描画を予約する。Render の中（カメラが動いたあと）で毎フレーム呼ぶ。
	/// 煙は遠い順に並べて、光と一緒に 2 回のインスタンス描画にまとめる。
	/// </summary>
	void Draw();

	// =========================================================
	//  粒を出す
	// =========================================================

	// desc の出し方で、pos に count 個出す。baseVel は「出す側の速度」（動いている機体から出すときに足す）
	/// <summary>
	/// 粒を出す。出し方は desc で決める。
	/// </summary>
	/// <param name="desc">出し方の設定（寿命・速さ・色・浮力など）。</param>
	/// <param name="pos">出す位置（ワールド座標）。</param>
	/// <param name="count">一度に出す個数。毎フレーム出し続けたいときは ParticleEmitter を使う。</param>
	/// <param name="baseVel">出す側の速度。動いている機体から出すとき、その速度を足すと自然に見える。</param>
	void Emit(const ParticleDesc& desc, const Vector3& pos, int count = 1, const Vector3& baseVel = Vector3::Zero);

	// ---- よく使う組み合わせ（見本の設定を、まとめて出す）----

	// 爆発：閃光 + 火の玉 + 火花 + 黒い煙。scale が大きいほど、広く大きい
	/// <summary>
	/// 爆発を出す。閃光 + 火の玉 + 火花 + 黒い煙の組み合わせ。
	/// </summary>
	/// <param name="pos">爆発の中心（ワールド座標）。</param>
	/// <param name="scale">大きさの倍率。ミサイルの命中 = 1.0、機体の撃墜 = 1.8。</param>
	void Explosion(const Vector3& pos, float scale);

	// 見本の設定（ParticlePreset からも呼べる）
	/// <summary>爆発の閃光（一瞬だけ大きく光る）の設定。</summary>
	/// <param name="s">大きさの倍率。</param>
	static ParticleDesc ParticlePresetFlash(float s);
	/// <summary>爆発の火の玉（オレンジ色の光の粒）の設定。</summary>
	/// <param name="s">大きさの倍率。</param>
	static ParticleDesc ParticlePresetFireball(float s);
	/// <summary>爆発の火花（小さくて速い光の粒）の設定。</summary>
	/// <param name="s">大きさの倍率。</param>
	static ParticleDesc ParticlePresetSparks(float s);
	/// <summary>爆発の黒い煙（昇って、風に流される）の設定。</summary>
	/// <param name="s">大きさの倍率。</param>
	static ParticleDesc ParticlePresetBlackSmoke(float s);


private:
	static constexpr int MAX_PARTICLES = 1536;  // 煙・光それぞれの上限（超えた粒は、描画されない）。翼の空気の流れの分を足して増やした

	struct Particle {
		ParticleDesc desc;                    // 出し方（動き・色・大きさを、毎フレーム desc から読む）
		Vector3 pos, vel;
		float age = 0.0f, life = 1.0f;
	};

	struct GpuParticle {                      // シェーダーの Particle と同じ並び（32バイト）
		float posSize[4];
		float color[4];
	};

	struct Cb {                               // シェーダーの ParticleCb と同じ並び（64バイト）
		float camPos[3];   float pad0;
		float toSun[3];    float pad1;
		float sunColor[3]; float pad2;
		float ambient[3];  float pad3;
	};

	struct Layer {
		StructuredBuffer sb;
		Model model;
		Cb cb = {};
		std::array<GpuParticle, MAX_PARTICLES> gpu = {};
		int count = 0;
	};

	static ParticleSystem*& Slot() { static ParticleSystem* s = nullptr; return s; }

	void InitLayer(Layer& layer, const char* psEntry, AlphaBlendMode blend);

	// 煙は遠い順に並べて（奥から手前へ重ねる）、光は順不同。送った数だけ描く
	void DrawLayer(Layer& layer, bool glow, const Vector3& cam);

	// 乱数（見た目だけなので、rand で十分）
	static float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
	static float Rand(float a, float b) { return a + (b - a) * Rand01(); }
	static Vector3 RandDir();

	struct Item { float d2; int idx; };

	Layer m_smoke, m_glow;
	std::vector<Particle> m_particles;
	std::vector<Item> m_work;
	Vector3 m_toSun = Vector3(0.0f, 1.0f, 0.0f);
	Vector3 m_sunColor = Vector3(1.0f, 1.0f, 1.0f);
	Vector3 m_ambient = Vector3(0.3f, 0.3f, 0.3f);
	bool m_inited = false;
};

/// <summary>よく使う ParticleDesc の見本集。そのまま使っても、戻り値を書き換えて使ってもよい。</summary>
namespace ParticlePreset
{
	/// <summary>爆発の閃光の見本。 戻り値の設定を書き換えて使ってもよい。</summary>
	/// <param name="s">大きさの倍率。</param>
	inline ParticleDesc Flash(float s = 1.0f)      { return ParticleSystem::ParticlePresetFlash(s); }
	/// <summary>爆発の火の玉の見本。 戻り値の設定を書き換えて使ってもよい。</summary>
	/// <param name="s">大きさの倍率。</param>
	inline ParticleDesc Fireball(float s = 1.0f)   { return ParticleSystem::ParticlePresetFireball(s); }
	/// <summary>爆発の火花の見本。 戻り値の設定を書き換えて使ってもよい。</summary>
	/// <param name="s">大きさの倍率。</param>
	inline ParticleDesc Sparks(float s = 1.0f)     { return ParticleSystem::ParticlePresetSparks(s); }
	/// <summary>爆発の黒い煙の見本。 戻り値の設定を書き換えて使ってもよい。</summary>
	/// <param name="s">大きさの倍率。</param>
	inline ParticleDesc BlackSmoke(float s = 1.0f) { return ParticleSystem::ParticlePresetBlackSmoke(s); }

	// ミサイルの白い尾
	/// <summary>ミサイルの白い煙の尾の見本。ParticleEmitter と組み合わせて使う（毎秒 120 粒が目安）。</summary>
	ParticleDesc MissileSmoke();
	// ミサイルの先端の炎
	/// <summary>ミサイルの先端の炎（一瞬の光）の見本。ParticleEmitter と組み合わせて使う（毎秒 60 粒が目安）。</summary>
	ParticleDesc MissileFlame();
	// 被弾した機体の黒煙
	/// <summary>被弾した機体が引く黒煙の見本。ParticleEmitter と組み合わせて使う（毎秒 25 粒が目安）。</summary>
	ParticleDesc DamageSmoke();

	// ---- 空気の流れ（機体が空気を切り裂いて飛んでいる感じを出す）----
	/// <summary>翼端の白い筋（翼端渦で空気が冷えて、水蒸気が見える）。細く、少しのあいだ空中に残る。</summary>
	ParticleDesc WingtipVapor();
	/// <summary>翼の上に湧く白い雲（強く引いたとき、翼の上の空気が冷えて、一瞬だけ雲になる）。ふわっと大きく、すぐ消える。</summary>
	ParticleDesc WingVapor();
	/// <summary>機体を包む白い輪（音速近くで、衝撃波のところに一瞬できる雲）。</summary>
	ParticleDesc ShockCone();
}

/// <summary>
/// 「毎秒 N 粒」を出し続ける部品。動いているものの尾・煙に使う。
/// 1 フレームで進んだ距離の間を埋めて出すので、速く動いても粒が点々にならない。
/// 出す数は時間（rate × dt）で決まるので、フレームレートが変わっても煙の濃さは変わらない。
/// </summary>
/// <example>
/// ParticleEmitter trail;
/// trail.desc = ParticlePreset::MissileSmoke();   // 出し方（Start で 1 回）
/// trail.rate = 120.0f;                           // 毎秒 120 粒
/// trail.Update(位置, dt);                        // 毎フレーム呼ぶ
/// </example>
class ParticleEmitter
{
public:
	/// <summary>出し方の設定。ParticlePreset の見本を代入して、必要なら書き換える。</summary>
	ParticleDesc desc;
	/// <summary>1 秒あたりに出す粒の数。多いほど煙が濃くなる。</summary>
	float rate = 30.0f;

	/// <summary>
	/// 出すのをやめている間（条件を満たさない間）に毎フレーム呼ぶ。前の位置を忘れる。
	/// 忘れないと、再開した瞬間に、離れた 2 点の間を煙で結んでしまう。
	/// </summary>
	void Reset() { m_hasPrev = false; m_acc = 0.0f; }

	/// <summary>
	/// 毎フレーム呼ぶ。前回の位置から pos までの間に、rate × dt 個の粒を並べて出す。
	/// </summary>
	/// <param name="pos">今の位置（ワールド座標）。</param>
	/// <param name="dt">前のフレームからの経過秒。</param>
	/// <param name="baseVel">出す側の速度（省略可）。</param>
	void Update(const Vector3& pos, float dt, const Vector3& baseVel = Vector3::Zero);

private:
	Vector3 m_prev = Vector3::Zero;
	bool  m_hasPrev = false;
	float m_acc = 0.0f;
};
