#pragma once
#include "../../UI/UIManager.h"
#include "../../UI/MenuRepeat.h"
#include <vector>

/// <summary>
/// ポーズの「作戦の状況」に出す数（Game がポーズを開くときに、まとめて渡す。ポーズ中は変わらない）。
/// 目標・失敗の条件の文は、言語を切り替えても書き直せるよう、PauseMenu が出撃の内容から作る。
/// </summary>
struct MissionStatus
{
	int   planesTotal = 0;    // 敵機の数（出撃したときの数）
	int   planesLeft = 0;     // 残っている敵機
	int   shipsTotal = 0;     // 敵の船の数（いないときは 0）
	int   shipsLeft = 0;
	float elapsed = 0.0f;     // 経過時間（秒）
	float timeLimit = 0.0f;   // 制限時間（秒。0 なら制限なし）
	bool  outside = false;    // 作戦空域の外にいるか
};
class SoundManager;

/// <summary>
/// ポーズ画面のメニュー。画面の真ん中に枠つきのウィンドウを出して、その中に選択肢を UI で出す（周りには、止まった戦闘の画面が見える）。
/// ウィンドウの大きさは、メイン・VOLUME・CONTROLS の画面ごとに、中身に合わせて伸び縮みする。
///   メイン：BACK TO STAGE（戦闘に戻る） / VOLUME（音量調節） / CONTROLS（全部の操作の一覧） / DAMAGE（ダメージの数字の ON・OFF） / LANGUAGE（日本語・英語） / BACK TO HOME（タイトルへ）
///   VOLUME：上下で項目、左右で音量（押しっぱなしで連続）、A か B でメインへ戻る（音量は保存する）
///   CONTROLS：全部の操作を一覧で出す（戦闘中の案内は基本の操作だけなので、残りはここで見る）。A で戦闘中の案内の ON・OFF、B でメインへ戻る
/// 操作は上下・決定（A）・戻る（B）。選んだ結果は GetResult で取り出す（Game の Paused 状態が見る）。
/// 音は SoundManager 経由（選択移動 SeCursor、決定 SeDecide。ポーズ中でも鳴る音）。
/// </summary>
/// <remarks>
/// 項目名は英語。CONTROLS の一覧には、日本語の短い説明も付けている（UI のフォントは日本語も出せる）。
/// ポーズ中は BGM・風の音・無線が消えているので、VOLUME で変えた BGM・音声（無線）の大きさは、戻るまで聞けない（効果音の大きさは、選択音で分かる）。
/// </remarks>
class PauseMenu : public IGameObject
{
public:
	/// <summary>メニューで選ばれた結果。</summary>
	enum class Result { None, Resume, Home, Retry };

	/// <summary>選ばれた結果（まだなら None）。</summary>
	Result GetResult() const { return m_result; }
	/// <summary>作戦の状況の数を渡す。NewGO の直後（Start の前）に呼ぶ。</summary>
	void SetStatus(const MissionStatus& status) { m_status = status; }

	bool Start() override;

	void Update() override;

private:
	enum class Mode { Main, Volume, Controls, Status };

	static const int MAIN_ROWS = 6;
	static const int ROW_RESUME = 0;      // メインの行の並び（親）
	static const int ROW_STATUS = 1;      // 作戦の状況（目標・失敗の条件・進み具合）
	static const int ROW_VOLUME = 2;
	static const int ROW_CONTROLS = 3;    // 操作一覧（A で、下の子の一覧に入れ替わる）
	static const int ROW_RETRY = 4;       // ミッションをやり直す（もう一度 A で決定）
	static const int ROW_HOME = 5;        // ミッション選択へ戻る
	static const int SUB_ROWS = 4;        // 操作一覧の中（子）の行の並び
	static const int SUB_VIEW = 0;        // 操作の一覧を見る
	static const int SUB_DAMAGE = 1;      // ダメージの数字の ON・OFF
	static const int SUB_LANGUAGE = 2;    // 言語（日本語 / English。作業表 No.23）
	static const int SUB_TAKEOFF = 3;     // 出撃の演出の ON・OFF（次の出撃・やり直しから効く）
	static const int VOL_ROWS = 4;
	static constexpr float BAR_LEFT = -250.0f;      // 音量の棒の左端
	static constexpr float BAR_W = 700.0f;          // 棒の長さ（音量 1 のとき）
	static constexpr float BAR_H = 26.0f;
	static constexpr float STEP = 0.05f;            // 1 回の音量の変化量
	// 選んでいる項目を際立たせる（作業表 No.40）
	static constexpr float SEL_SCALE = 1.65f;       // 選んでいる項目の文字の大きさ
	static constexpr float OTHER_SCALE = 1.2f;      // ほかの項目
	static constexpr float SCALE_FOLLOW = 12.0f;    // 大きさを変える速さ
	static constexpr float MARK_X = 400.0f;         // 左右のひし形の印の位置（カーソルの帯の端）

	// 項目名（いまの言語で。Lang.h）
	static const wchar_t* MainLabel(int row);
	static const wchar_t* SubLabel(int row);
	// いまの段（親か、操作一覧の中か）の、row 行目の文字。使わない行は空
	const wchar_t* RowLabel(int row) const;
	static const wchar_t* VolLabel(int row);
	// 言語に合わせて、文字を全部書き直す（開いたときと、言語を切り替えたとき）
	void ApplyLanguage();

	// ウィンドウの大きさを、いまの画面の大きさへ近づけて、枠・影・本体・見出し・題字を置き直す
	void UpdateWindow(float dt);

	void UpdateMain(SoundManager& sm);

	void UpdateVolume(SoundManager& sm);

	void UpdateControls(SoundManager& sm);
	void UpdateStatus(SoundManager& sm);
	void RefreshStatus();             // 作戦の状況の文字を、いまの数と言語で書き直す

	ui::UIManager m_bg;       // 画面全体の暗さ・ウィンドウ・題字（どの画面でも出す）
	ui::UIRect* m_winShadow = nullptr;   // ウィンドウの影
	ui::UIRect* m_winFrame = nullptr;    // ウィンドウの枠
	ui::UIRect* m_winBody = nullptr;     // ウィンドウの本体
	ui::UIRect* m_winHeader = nullptr;   // 上の見出しの帯
	ui::UIText* m_title = nullptr;       // 題字の PAUSE（見出しの帯の真ん中）
	float m_winW = 0.0f;                 // いまのウィンドウの大きさ（目標へなめらかに近づく）
	float m_winH = 0.0f;
	ui::UIManager m_main;     // メインの選択肢
	ui::UIManager m_vol;      // 音量の画面
	ui::UIManager m_ctrl;     // 操作の一覧の画面
	ui::UIManager m_stat;     // 作戦の状況の画面
	MissionStatus m_status;   // 作戦の状況の数（Game から）
	ui::UIText* m_statName = nullptr;      // ミッション名
	ui::UIText* m_statObjHead = nullptr;   // 見出し：目標
	ui::UIText* m_statObj = nullptr;
	ui::UIText* m_statFailHead = nullptr;  // 見出し：失敗の条件
	ui::UIText* m_statFail = nullptr;
	ui::UIText* m_statProgHead = nullptr;  // 見出し：進み具合
	ui::UIText* m_statPlanes = nullptr;    // 撃墜した敵機
	ui::UIText* m_statShips = nullptr;     // 沈めた船（船がいるときだけ）
	ui::UIText* m_statTime = nullptr;      // 経過時間・残り時間
	ui::UIText* m_statArea = nullptr;      // 作戦空域の中か外か
	ui::UIText* m_statFooter = nullptr;
	ui::UIRect* m_statBarFill = nullptr;   // 倒した割合の棒
	ui::UIText*   m_ctrlFooter = nullptr;   // 一覧の下の案内（戦闘中の案内が ON か OFF かも出す）
	ui::UIText*   m_mainFooter = nullptr;   // メインの下の案内
	ui::UIText*   m_mainTip = nullptr;      // メインの攻略のコツ
	ui::UIText*   m_volFooter = nullptr;    // VOLUME の下の案内
	std::vector<ui::UIText*> m_ctrlEn;      // CONTROLS：英語の操作名（英語のときだけ出す）
	std::vector<ui::UIText*> m_ctrlJa;      // CONTROLS：日本語の説明（日本語のときだけ出す）
	int m_appliedLanguage = -1;             // 文字を書いたときの言語（変わったら書き直す）
	Mode   m_mode = Mode::Main;
	Result m_result = Result::None;

	ui::UIRect* m_mainCursor = nullptr;
	ui::UIRect* m_mainMark[2] = {};               // 選んでいる項目の左右の、ひし形の印
	ui::UIText* m_mainText[MAIN_ROWS] = {};
	float       m_mainY[MAIN_ROWS] = {};
	int         m_mainSel = 0;
	bool        m_inSub = false;              // 操作一覧の中（子の一覧）を見ているか
	bool        m_retryConfirm = false;       // やり直す：1 回目の A を押した（もう一度 A で決定）
	ui::UIText* m_mainHead = nullptr;         // 子の一覧のときの見出し（操作一覧）

	ui::UIRect* m_volCursor = nullptr;
	float*      m_volValue[VOL_ROWS] = {};     // SoundManager が持っている音量（直接書き換える）
	ui::UIText* m_volName[VOL_ROWS] = {};
	ui::UIText* m_volNumber[VOL_ROWS] = {};
	ui::UIRect* m_volBack[VOL_ROWS] = {};
	ui::UIRect* m_volFill[VOL_ROWS] = {};
	float       m_volY[VOL_ROWS] = {};
	int         m_volSel = 0;

	std::vector<ui::UIElement*> m_ctrlKeyIcons;   // CONTROLS：ボタンの絵
	std::vector<ui::UIElement*> m_ctrlKeyTexts;   // CONTROLS：ボタンの名前（文字だけのとき）
	MenuRepeat m_nav;              // 上下左右（長押しで送り続ける。作業表 No.30）
	float m_inputLock = 0.25f;     // 開いた直後の押しっぱなし対策
	float m_time = 0.0f;
};
