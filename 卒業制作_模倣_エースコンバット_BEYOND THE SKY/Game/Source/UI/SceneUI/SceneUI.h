#pragma once
#include "../UIManager.h"

/// <summary>
/// 画面ひとつぶんの UI の親。画面（Title / Result など）の中には UI を置かず、
/// 画面ごとの UI クラス（TitleUI など）にまとめる。作る・更新する・消すのは、GameLoop の状態（画面と一緒に）。
/// 子クラスは OnBuild で部品を置く。黒幕（画面全体を覆う黒）は、この親が一番手前に置いて、明るくしてくれる。
/// </summary>
/// <example>
/// // GameLoop の状態が、画面と一緒に作る
/// m_ui.reset(new TitleUI());
/// m_ui->Build();            // 部品を置く（黒から明るくなる演出も始まる）
/// m_ui->Update(dt);         // 毎フレーム：動きを進めて、描画を予約する
/// m_ui->FadeOut(0.5f);      // 画面を出るとき：暗くする
/// </example>
class SceneUI
{
public:
	virtual ~SceneUI() {}

	/// <summary>部品を置く（OnBuild）。最後に黒幕を置いて、明るくしはじめる。1 回だけ呼ぶ。</summary>
	void Build();
	/// <summary>毎フレーム 1 回。OnUpdate のあと、動きを進めて、描画を予約する。</summary>
	/// <param name="dt">経過秒。</param>
	void Update(float dt);
	/// <summary>黒幕を暗くして、画面を出る演出をする。</summary>
	/// <param name="seconds">暗くなるまでの秒数。</param>
	void FadeOut(float seconds);
	/// <summary>黒幕は使わず、ほかの部品（文字・帯など）だけを透明にする。後ろの 3D の演出を見せたいときに使う。</summary>
	/// <param name="seconds">消えるまでの秒数。</param>
	void HideContents(float seconds);

protected:
	/// <summary>子クラスが部品を置く。</summary>
	virtual void OnBuild() = 0;
	/// <summary>毎フレームの、子クラス独自の更新（カーソルの脈打ちなど）。</summary>
	virtual void OnUpdate(float dt) { (void)dt; }
	/// <summary>始まるときに、黒から明るくなるまでの秒数。</summary>
	virtual float FadeInTime() const { return 0.5f; }

	ui::UIManager m_ui;

private:
	ui::UIRect* m_curtain = nullptr;   // 黒幕
};
