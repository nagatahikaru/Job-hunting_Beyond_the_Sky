#pragma once

// ====================================================================
//  1 フレームの中で、どの処理に何ミリ秒かかっているかを測る（FPS の調査。12/9 戦闘中だけ遅い件）
//  使い方：測りたい所を { ProfScope ps(prof::Id::Hud); ... } のように囲むだけ。
//          main のループの最後で prof::EndFrame() を呼ぶと、1 秒ごとに、重い順の 1 行を
//          出力ウィンドウ（[Prof] で検索）と、実行フォルダの profile_log.txt に出す。
//  止めるとき：FrameProfiler.cpp の ENABLED を false にする（何もしなくなる）
// ====================================================================
namespace prof {

/// <summary>測る区間の名前。足すときは、ここと FrameProfiler.cpp の NAMES に 1 行ずつ足す（同じ順番）。</summary>
enum class Id {
	Update,      // 全オブジェクトの Update（main）
	Render,      // 全オブジェクトの Render（main）
	Engine,      // RenderingEngine::Execute：描画の命令を積む（main）
	ImGui,       // ImGui の描画（main）
	Present,     // EndFrame：画面に出す（GPU の描画が終わるのを待つ時間も入る）
	Particles,   // 粒（煙・炎・風の筋）の更新
	Sound,       // 音の更新
	Terrain,     // 地形の更新と、墜落の判定
	Hud,         // HUD
	Minimap,     // ミニマップ
	OtherUI,     // 操作説明・高度計・時計・無線・チュートリアル
	Visual,      // 天候・空・雲（VisualManager::Update。Clouds を含む）
	Clouds,      // 描く雲を選ぶ（CloudRenderer::Update）
	Aircraft,    // 全機の Aircraft::Update の合計（AI・武器・風の筋を含む）
	Missile,     // 全部の Missile::Update の合計
	EngShadow,   // Engine の中：影（シャドウマップとぼかし）
	EngOpaque,   // Engine の中：不透明のモデル（機体・地形・海・空）
	EngTrans,    // Engine の中：半透明のモデル（雲・粒）
	EngPost,     // Engine の中：後処理（DoF・ブルーム・画面へのコピー・着氷・雨）
	EngUI,       // Engine の中：UI（スプライト・文字）
	UiHud,       // UI ごと（ここから最後まで UI。間に別の区間を入れない）：HUD（敵の印・攻撃の方向・ダメージの数字・武装の図を含む）
	UiMinimap,   // ミニマップ
	UiGuide,     // 操作説明
	UiAltimeter, // 高度計
	UiTimer,     // 時計
	UiRadio,     // 無線の字幕
	UiTutorial,  // チュートリアルの案内
	Count,       // 区間の数（区間ではない。いちばん最後に置く）
};

/// <summary>今の時刻（数え方は QueryPerformanceCounter）。</summary>
long long Now();
/// <summary>区間に、かかった時間を足す。</summary>
void Add(Id id, long long ticks);
/// <summary>1 フレームの終わりに 1 回呼ぶ。1 秒たつごとに、平均を 1 行で出す。</summary>
void EndFrame();
/// <summary>RenderingEngine::Execute の直後に 1 回呼ぶ。描画のパスごとの時間と、描いた数をためる。</summary>
void AddRenderStats();
/// <summary>UIManager が描き終わったときに呼ぶ（UIManager::Draw の中）。UI ごとの時間と、描いた数をためる。</summary>
void AddUICounts(Id id, long long ticks, int texts, int chars, int others, int batches);

}   // namespace prof

/// <summary>作ったときから、消えるまで（ブロックを抜けるまで）の時間を、その区間に足す。</summary>
class ProfScope
{
public:
	explicit ProfScope(prof::Id id) : m_id(id), m_start(prof::Now()) {}
	~ProfScope() { prof::Add(m_id, prof::Now() - m_start); }

private:
	prof::Id m_id;
	long long m_start;
};
