#pragma once
#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <functional>
#include "UIMotion.h"
#include "../Debug/FrameProfiler.h"   // 描画の時間と数を測る（FPS の調査）

// ====================================================================
//  UI 一式（宣言はこのヘッダー、中身は UIManager.cpp）
//   - UIElement  : 位置・大きさ・色などの共通部分（自分では動かない）
//   - UIRect     : 色つきの四角（帯・線・フラッシュなど）
//   - UIImage    : 画像（パスを渡して置く。レーダーの円など）
//   - UIText     : 文字
//   - UIManager  : 要素をまとめて更新・描画する。動かしたいときは、ここに頼む
//                  （動かす係 UIMover / UIRotator / UIFader / UIScaler / UISizer / UIBlinker を持ち、
//                    頼まれた内容に合わせて、それぞれの係を呼ぶ。係は UIMotion.h）
//  座標：画面の中心が (0, 0)、右が +X、上が +Y。1920 x 1080 の画面を想定した値で、そのまま書けばよい
//        （X は -960〜960、Y は -540〜540 が画面の内側。画面いっぱいなら AddScreen）
//  描画：UIManager::Draw() は RenderingEngine に「あとで描いて」と予約するだけ
// ====================================================================
namespace ui {

// UI の部品の共通部分
/// <summary>
/// UI の部品の共通部分。位置・大きさ・色などの「いまの状態」だけを持つ。
/// 動かしたいときは、UIManager の MoveTo / FadeTo / ... に、この部品を渡して頼む。
/// 座標は画面の中心が (0, 0)、右が +X、上が +Y（ピクセル）。
/// </summary>
class UIElement
{
public:
	virtual ~UIElement() {}

	/// <summary>位置（中心の座標）。画面の中心が (0, 0)、右 +X、上 +Y。</summary>
	Vector2 pos = { 0.0f, 0.0f };
	/// <summary>幅（ピクセル）。UIText では使わない。</summary>
	float   w = 100.0f;
	/// <summary>高さ（ピクセル）。UIText では使わない。</summary>
	float   h = 100.0f;
	/// <summary>色（x,y,z = 赤緑青、w = 不透明度 0〜1）。直接書き換えれば、すぐ変わる。</summary>
	Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };   // a が不透明度
	/// <summary>拡大率。1 = 元の大きさ。UIText では文字の大きさ。</summary>
	float   scale = 1.0f;
	/// <summary>回転（度）。</summary>
	float   rotationDeg = 0.0f;
	/// <summary>false にすると描かれない（動きの更新は続く）。</summary>
	bool    visible = true;
	/// <summary>点滅ぶんの不透明度の倍率。UIBlinker が書き換える（点滅しないなら 1）。普通は触らない。</summary>
	float   blinkMul = 1.0f;

	virtual void Draw(RenderContext& rc) = 0;
	/// <summary>見えていて、透明でないか（描かれるか）。</summary>
	bool IsShown() const { return visible && color.w * blinkMul > 0.001f; }
	virtual class UIText* AsText() { return nullptr; }   // 文字なら自分を返す（文字をまとめて描くための目印）
};

// 色つきの四角。「真っ白の 1 枚絵」を、色と大きさだけ変えて使い回す
/// <summary>色つきの四角。帯・線・黒幕・フラッシュなどに使う。白い 1 枚絵を、色と大きさだけ変えて使い回している。</summary>
class UIRect : public UIElement
{
public:
	/// <summary>初期化（UIManager::AddRect が呼ぶので、普通は直接呼ばない）。</summary>
	void Init();

	void Draw(RenderContext& rc) override;

private:
	static constexpr unsigned BASE = 100;   // 元の絵の大きさ。w / BASE が拡大率になる
	Sprite m_sprite;
};

// 画像
/// <summary>
/// 画像。パスを渡して置く。pos が中心、w / h が表示の大きさ（ピクセル）、color が色（白 = 元の色のまま）。
/// 同じ画像を何枚置いても、読み込みはエンジン側で使い回される。
/// </summary>
class UIImage : public UIElement
{
public:
	/// <summary>初期化（UIManager::AddImage が呼ぶので、普通は直接呼ばない）。</summary>
	/// <param name="path">DDS 画像のパス。</param>
	/// <param name="width">表示の幅。</param>
	/// <param name="height">表示の高さ。</param>
	void Init(const char* path, float width, float height);

	void Draw(RenderContext& rc) override;

private:
	float  m_baseW = 1.0f, m_baseH = 1.0f;   // 読み込んだときの大きさ。w / m_baseW が拡大率になる
	Sprite m_sprite;
};

// 文字
/// <summary>文字。画像や四角と同じ部品なので、UIManager の MoveTo / FadeTo / Blink などで同じように動かせる。pos が文字の中心（SetPivot で左端・右端にもできる）、scale が大きさ、color が色。</summary>
class UIText : public UIElement
{
public:
	/// <summary>表示する文字を変える。毎フレーム変えてもよい（速度・高度の表示など）。</summary>
	/// <param name="t">新しい文字。内容はコピーされる。</param>
	void SetText(const wchar_t* t) { m_text = t; }
	/// <summary>pos が文字のどの位置にあたるかを決める。</summary>
	/// <param name="x">0 = 文字の左端、0.5 = 中央、1 = 右端。</param>
	/// <param name="y">0 = 下、0.5 = 中央、1 = 上。</param>
	void SetPivot(float x, float y) { m_pivot = { x, y }; }              // 0.5, 0.5 = 文字の中心が pos
	/// <summary>文字の影（ふち取り）を付ける。読みにくい背景の上で使う。</summary>
	/// <param name="on">影を付けるか。</param>
	/// <param name="offset">影のずれ（ピクセル）。</param>
	/// <param name="c">影の色。</param>
	void SetShadow(bool on, float offset, const Vector4& c);

	/// <summary>
	/// 文字の幅の上限（ピクセル）。0 なら上限なし。文字がこれより長くなると、収まるまで小さくして描く（枠からはみ出さないように）。
	/// scale はそのまま（短い文字に変えると、元の大きさに戻る）。
	/// </summary>
	float maxWidth = 0.0f;
	/// <summary>いまの文字の幅（ピクセル）。半角 1 文字 = 21.9 × scale、全角（日本語）はその 2 倍で数える。maxWidth で縮めたあとの幅。</summary>
	float Width() const;

	void Draw(RenderContext& rc) override;
	UIText* AsText() override { return this; }
	/// <summary>文字の数（計測用）。</summary>
	int Length() const { return static_cast<int>(m_text.size()); }
	/// <summary>影を付けているか（影ありは、影 4 回＋本体 1 回の 5 回描く）。</summary>
	bool HasShadow() const { return m_hasShadow; }
	void BeginBatch(RenderContext& rc) { m_font.Begin(rc); }   // 文字の描画をまとめる：最初に 1 回
	void EndBatch(RenderContext& rc) { m_font.End(rc); }       // 最後に 1 回
	void DrawInBatch(RenderContext& rc);                       // まとめの中で 1 つ描く（Begin / End は呼ばない）

private:
	float DrawScale() const;   // maxWidth に収まるように縮めた、描くときの大きさ

	std::wstring m_text;
	Vector2 m_pivot = { 0.5f, 0.5f };
	Font m_font;
	bool m_hasShadow = false;   // 影を付けているか（計測用）
};

// 要素をまとめて持つ。Update → Draw を毎フレーム呼ぶ。持ち主（シーン）が消えるときに、中身も一緒に消える
/// <summary>
/// UI 部品をまとめて持ち、更新・描画する。シーンのメンバにして、Update → Draw を毎フレーム呼ぶ。
/// 持ち主（シーン）が消えるとき、中の部品も一緒に消える。追加した順に重なる（あとのものが手前）。
/// </summary>
/// <example>
/// // Start で
/// auto* bar = m_ui.AddRect(0, 0, 400, 20, Vector4(1,1,1,0.8f));
/// m_ui.SizeTo(bar, 800, 20, 0.6f);
/// // Update で
/// m_ui.Update(dt);  m_ui.Draw();
/// </example>
class UIManager
{
public:
	/// <summary>色つきの四角を追加する。</summary>
	/// <param name="x">中心の X。</param>
	/// <param name="y">中心の Y。</param>
	/// <param name="width">幅（ピクセル）。</param>
	/// <param name="height">高さ（ピクセル）。</param>
	/// <param name="color">色（w = 不透明度）。</param>
	/// <returns>追加した部品へのポインタ。このあと UIManager の MoveTo などで動かせる。</returns>
	UIRect* AddRect(float x, float y, float width, float height, const Vector4& color);

	/// <summary>画面いっぱいの四角を追加する。背景・黒幕・フラッシュなどに使う。大きさは画面に合わせて内部で決まる。</summary>
	/// <param name="color">色（w = 不透明度）。</param>
	/// <returns>追加した部品へのポインタ。</returns>
	UIRect* AddScreen(const Vector4& color);

	/// <summary>文字を追加する。</summary>
	/// <param name="text">表示する文字（ワイド文字列）。</param>
	/// <param name="x">文字の中心の X。</param>
	/// <param name="y">文字の中心の Y。</param>
	/// <param name="scale">文字の大きさ（1 = 元の大きさ）。</param>
	/// <param name="color">色（w = 不透明度）。</param>
	/// <returns>追加した部品へのポインタ。</returns>
	UIText* AddText(const wchar_t* text, float x, float y, float scale = 1.0f, const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });

	/// <summary>画像を追加する。</summary>
	/// <param name="path">DDS 画像のパス。</param>
	/// <param name="x">中心の X。</param>
	/// <param name="y">中心の Y。</param>
	/// <param name="width">表示の幅（ピクセル）。省略（0）なら、画像そのものの幅。</param>
	/// <param name="height">表示の高さ（ピクセル）。省略（0）なら、画像そのものの高さ。</param>
	/// <param name="color">色（白 = 元の色のまま、w = 不透明度）。</param>
	/// <returns>追加した部品へのポインタ。</returns>
	UIImage* AddImage(const char* path, float x, float y, float width = 0.0f, float height = 0.0f, const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });

	/// <summary>すべての部品の動きを進める。毎フレーム 1 回。</summary>
	/// <param name="dt">経過秒。</param>
	void Update(float dt);

	// ---- 動かしたい、と頼む（delay 秒待ってから始まる。種類がちがう動きは同時に動かせる）----
	// 受け取った内容を、持っている動かす係（UIMover など）に渡すだけ。動かし方の中身は UIMotion.cpp。

	/// <summary>指定の位置へ動かす（いまの位置から）。</summary>
	/// <param name="e">動かす部品。</param>
	/// <param name="x">行き先の X。</param>
	/// <param name="y">行き先の Y。</param>
	/// <param name="duration">かける秒数。</param>
	/// <param name="ease">加減速のしかた。</param>
	/// <param name="delay">始まるまでの待ち秒数。</param>
	/// <example>
	/// m_ui.MoveTo(title, 0, 100, 1.2f, Ease::OutCubic, 0.5f);   // 0.5 秒待って、1.2 秒で (0,100) へ
	/// </example>
	void MoveTo(UIElement* e, float x, float y, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_mover.To(e, x, y, duration, ease, delay); }
	/// <summary>いまの位置から distance ピクセル上へ動かす。</summary>
	void MoveUp(UIElement* e, float distance, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_mover.Up(e, distance, duration, ease, delay); }
	/// <summary>いまの位置から distance ピクセル下へ動かす。</summary>
	void MoveDown(UIElement* e, float distance, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_mover.Down(e, distance, duration, ease, delay); }
	/// <summary>いまの位置から distance ピクセル左へ動かす。</summary>
	void MoveLeft(UIElement* e, float distance, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_mover.Left(e, distance, duration, ease, delay); }
	/// <summary>いまの位置から distance ピクセル右へ動かす。</summary>
	void MoveRight(UIElement* e, float distance, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_mover.Right(e, distance, duration, ease, delay); }

	/// <summary>指定の角度（度）まで回す。</summary>
	void RotateTo(UIElement* e, float degrees, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_rotator.To(e, degrees, duration, ease, delay); }
	/// <summary>いまの角度から degrees 度ぶん回す。</summary>
	void RotateBy(UIElement* e, float degrees, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_rotator.By(e, degrees, duration, ease, delay); }
	/// <summary>1 秒に degreesPerSec 度の速さで回り続けさせる。0 で止める。</summary>
	void Spin(UIElement* e, float degreesPerSec) { m_rotator.Spin(e, degreesPerSec); }

	/// <summary>不透明度を、指定の値まで変える（0 = 透明、1 = 不透明）。</summary>
	void FadeTo(UIElement* e, float alpha, float duration, Ease ease = Ease::Linear, float delay = 0.0f) { m_fader.To(e, alpha, duration, ease, delay); }
	/// <summary>拡大率を、指定の値まで変える（OutBack にするとポンと出る）。</summary>
	void ScaleTo(UIElement* e, float scale, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_scaler.To(e, scale, duration, ease, delay); }
	/// <summary>幅と高さを、指定の値まで変える（線が伸びる、帯が広がるなど）。</summary>
	void SizeTo(UIElement* e, float width, float height, float duration, Ease ease = Ease::OutCubic, float delay = 0.0f) { m_sizer.To(e, width, height, duration, ease, delay); }
	/// <summary>点滅させる。不透明度に minA〜maxA の倍率が、period 秒で 1 往復する形でかかる。period が 0 以下で止める。</summary>
	void Blink(UIElement* e, float period, float minA, float maxA) { m_blinker.Set(e, period, minA, maxA); }

	// 描きたい、と RenderingEngine に予約する（実際に描くのは、画面を仕上げた最後）
	/// <summary>描画を予約する。毎フレーム 1 回。実際に描かれるのは、画面を仕上げた最後（RenderingEngine の UI パス）。</summary>
	void Draw();

	/// <summary>動いている最中の部品が 1 つでもあるか。演出が終わるまで待ちたいときに使う。</summary>
	bool IsAnyAnimating() const;

	/// <summary>持っている部品を、追加した順に 1 つずつ f に渡す（まとめて消す演出など）。</summary>
	template <class F> void ForEach(F f) { for (auto& e : *m_elements) f(e.get()); }

	/// <summary>部品をすべて消す。以前に受け取ったポインタは使えなくなる。</summary>
	void Clear();

	/// <summary>計測の名前を付ける（FPS の調査）。付けた UIManager だけ、描画の時間と描いた数を測る。</summary>
	void SetProfileId(prof::Id id) { m_profId = static_cast<int>(id); }
	/// <summary>true にすると、四角・画像を先に全部描き、文字を最後に 1 回でまとめて描く（戦闘中の UI 用。文字のまとめ描きは 1 回ごとに重いため）。false（既定）は追加した順に描く。</summary>
	void SetTextOnTop(bool on) { m_textOnTop = on; }

private:
	// 描画の予約（あとで実行される）が、持ち主より長生きしても大丈夫なように、共有して持つ
	using ElementList = std::vector<std::unique_ptr<UIElement>>;
	std::shared_ptr<ElementList> m_elements = std::make_shared<ElementList>();
	UIMover   m_mover;      // 上下左右の位置調整
	UIRotator m_rotator;    // 回転
	UIFader   m_fader;      // 不透明度
	UIScaler  m_scaler;     // 拡大率
	UISizer   m_sizer;      // 幅と高さ
	UIBlinker m_blinker;    // 点滅
	int m_profId = -1;      // 計測の名前（-1 = 測らない）
	bool m_textOnTop = false;   // 文字を最後にまとめて描くか（SetTextOnTop）
};

// ---- 文字の位置合わせ ----
// エンジンの文字は「左上が基準」だが、UIText が文字数から幅を求めて直すので、pos は文字の中心（SetPivot で左端・右端）になる。
/// <summary>文字を入れて、(x, y) が文字の中心（center が false なら、左端の高さの中心）になるように置く。</summary>
void SetLabel(UIText* t, const wchar_t* s, float x, float y, float scale, bool center);
/// <summary>文字を追加して、SetLabel と同じ基準で置く。</summary>
UIText* AddLabel(UIManager& ui, const wchar_t* s, float x, float y, float scale, const Vector4& color, bool center);

}   // namespace ui
