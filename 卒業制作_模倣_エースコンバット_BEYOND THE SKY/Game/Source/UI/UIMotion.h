#pragma once
#include <vector>

// ====================================================================
//  UI の「動かし方」一式（宣言はこのヘッダー、中身は UIMotion.cpp）
//   - Ease / Tween : 加減速と、「A から B へ何秒で」動かす部品
//   - UIMotion     : 動かす係の親。対象（UIElement）ごとの動きを持ち、毎フレーム進める
//   - 子クラス     : UIMover（上下左右の位置調整）/ UIRotator（回転）/ UIFader（透明度）
//                    UIScaler（拡大）/ UISizer（幅と高さ）/ UIBlinker（点滅）
//  使う側はこれらを直接触らず、UIManager に「どう動かしたいか」を渡す。
//  UIManager が入力を見て、それぞれの子クラスの関数を呼ぶ。
// ====================================================================
namespace ui {

class UIElement;

// 加減速のしかた
/// <summary>動きの加減速のしかた。UIManager の MoveTo / FadeTo などで選ぶ。</summary>
enum class Ease {
	/// <summary>一定の速さ。</summary>
	Linear,
	/// <summary>ゆっくり始まって、だんだん速く。</summary>
	InCubic,
	/// <summary>速く始まって、だんだんゆっくり（滑り込む動き。よく使う）。</summary>
	OutCubic,
	/// <summary>始めと終わりがゆっくり。</summary>
	InOutCubic,
	/// <summary>行きすぎて、ちょっと戻る（ポンと出る動き）。</summary>
	OutBack,
};

/// <summary>加減速を適用する。t（0〜1）を、動きの進み具合（0〜1）に変換する。</summary>
/// <param name="e">加減速のしかた。</param>
/// <param name="t">時間の進み具合（0 = 始め、1 = 終わり）。範囲外は 0〜1 に丸める。</param>
/// <returns>動きの進み具合（0〜1）。OutBack だけは 1 を一瞬超える。</returns>
float ApplyEase(Ease e, float t);

// 1つの数値を、from から to へ動かす
/// <summary>1 つの数値を、from から to へ、決めた時間で動かす部品。UIMotion の子クラスが中で使っている。</summary>
class Tween
{
public:
	/// <summary>動かし始める。delay 秒待ってから、duration 秒かけて from から to へ動く。</summary>
	/// <param name="from">始めの値。</param>
	/// <param name="to">終わりの値。</param>
	/// <param name="duration">かける秒数。0 なら、待ち時間のあとすぐ to になる。</param>
	/// <param name="ease">加減速のしかた。</param>
	/// <param name="delay">始まるまでの待ち秒数。</param>
	void Start(float from, float to, float duration, Ease ease, float delay);

	/// <summary>時間を進めて、いまの値を value に書き込む。</summary>
	/// <param name="dt">経過秒。</param>
	/// <param name="value">書き込み先（UI の位置や透明度など）。</param>
	/// <returns>動いている間 true。動いていない（終わった）ときは何も書かずに false。</returns>
	bool Update(float dt, float& value);

	/// <summary>動いている最中か（待ち時間も含む）。</summary>
	bool IsActive() const { return m_active; }

private:
	float m_from = 0.0f, m_to = 0.0f, m_duration = 0.0f, m_delay = 0.0f, m_elapsed = 0.0f;
	Ease  m_ease = Ease::Linear;
	bool  m_active = false;
};

// 動かす係の親。対象ごとに「いまの動き」を 1 つずつ持つ
/// <summary>
/// 動かす係の親。UI 部品ごとに「いまの動き」を持ち、Update で毎フレーム進める。
/// 終わった動きは自動で捨てる。同じ部品に同じ種類の命令を出し直すと、いまの位置から新しい動きに差し替わる。
/// </summary>
class UIMotion
{
public:
	virtual ~UIMotion() {}

	/// <summary>全部の動きを dt 秒ぶん進める。終わった動きは捨てる。</summary>
	void Update(float dt);
	/// <summary>時間をかけて動いている最中のものが 1 つでもあるか（点滅や回り続ける動きは数えない）。</summary>
	bool IsAnimating() const;
	/// <summary>動きをすべて捨てる。UI 部品を消す前に呼ぶ。</summary>
	void Clear() { m_jobs.clear(); }

protected:
	struct Job
	{
		UIElement* target = nullptr;
		Tween a, b;                                // 数値 1 つ目・2 つ目の動き（位置なら X・Y）
		float p0 = 0.0f, p1 = 0.0f, p2 = 0.0f;     // 子クラスが自由に使う（点滅の周期など）
		float time = 0.0f;
	};

	/// <summary>target の動きを返す。なければ作る。</summary>
	Job& JobFor(UIElement* target);
	/// <summary>1 つの動きを進める。続けるなら true、終わったなら false。</summary>
	virtual bool Step(Job& job, float dt) = 0;

private:
	std::vector<Job> m_jobs;
};

/// <summary>位置の調整係。上・下・左・右に動かす、または指定の位置へ動かす。</summary>
class UIMover : public UIMotion
{
public:
	/// <summary>指定の位置へ動かす。</summary>
	void To(UIElement* e, float x, float y, float duration, Ease ease, float delay);
	/// <summary>X だけを指定の位置へ動かす（Y の動きはそのまま）。</summary>
	void ToX(UIElement* e, float x, float duration, Ease ease, float delay);
	/// <summary>Y だけを指定の位置へ動かす（X の動きはそのまま）。</summary>
	void ToY(UIElement* e, float y, float duration, Ease ease, float delay);
	/// <summary>いまの位置から distance ピクセル上へ。</summary>
	void Up(UIElement* e, float distance, float duration, Ease ease, float delay);
	/// <summary>いまの位置から distance ピクセル下へ。</summary>
	void Down(UIElement* e, float distance, float duration, Ease ease, float delay);
	/// <summary>いまの位置から distance ピクセル左へ。</summary>
	void Left(UIElement* e, float distance, float duration, Ease ease, float delay);
	/// <summary>いまの位置から distance ピクセル右へ。</summary>
	void Right(UIElement* e, float distance, float duration, Ease ease, float delay);

protected:
	bool Step(Job& job, float dt) override;
};

/// <summary>回転の調整係。指定の角度へ回す、いまの角度から回す、回り続けさせる。</summary>
class UIRotator : public UIMotion
{
public:
	/// <summary>指定の角度（度）まで回す。</summary>
	void To(UIElement* e, float degrees, float duration, Ease ease, float delay);
	/// <summary>いまの角度から degrees 度ぶん回す（プラスで反時計回り）。</summary>
	void By(UIElement* e, float degrees, float duration, Ease ease, float delay);
	/// <summary>1 秒に degreesPerSec 度の速さで回り続けさせる。0 で止める。</summary>
	void Spin(UIElement* e, float degreesPerSec);

protected:
	bool Step(Job& job, float dt) override;
};

/// <summary>不透明度の調整係。</summary>
class UIFader : public UIMotion
{
public:
	/// <summary>不透明度を指定の値（0〜1）まで変える。</summary>
	void To(UIElement* e, float alpha, float duration, Ease ease, float delay);

protected:
	bool Step(Job& job, float dt) override;
};

/// <summary>拡大率の調整係。</summary>
class UIScaler : public UIMotion
{
public:
	/// <summary>拡大率を指定の値まで変える。</summary>
	void To(UIElement* e, float scale, float duration, Ease ease, float delay);

protected:
	bool Step(Job& job, float dt) override;
};

/// <summary>幅と高さの調整係（UIRect / UIImage 用。線が伸びる、帯が広がるなど）。</summary>
class UISizer : public UIMotion
{
public:
	/// <summary>幅と高さを指定の値まで変える。</summary>
	void To(UIElement* e, float width, float height, float duration, Ease ease, float delay);

protected:
	bool Step(Job& job, float dt) override;
};

/// <summary>点滅の係。不透明度に minA〜maxA の倍率が、period 秒で 1 往復する形でかかる。</summary>
class UIBlinker : public UIMotion
{
public:
	/// <summary>点滅させる。period が 0 以下なら止めて、元の濃さに戻す。</summary>
	void Set(UIElement* e, float period, float minA, float maxA);

protected:
	bool Step(Job& job, float dt) override;
};

}   // namespace ui
