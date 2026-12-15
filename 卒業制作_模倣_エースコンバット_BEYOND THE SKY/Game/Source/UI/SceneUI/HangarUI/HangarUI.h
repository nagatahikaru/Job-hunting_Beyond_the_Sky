#pragma once
#include "../SceneUI.h"
#include "../../../Mission/MissionTable.h"
#include "../../MenuRepeat.h"
#include "../../../Object/GameSettings.h"

/// <summary>
/// 整備場の UI（作業表 ⑥）。項目を、親（大きな項目）と子に分けた、入れ子のメニュー。
///   本体性能 ─ 旋回性能・耐久性能・スピード（改造の段階を、クレジットで上げ下げ）
///   ミサイル選択 ─ HMM・MLM・LRM（積む特別な武器）
///   出撃
/// はじめは親だけを並べ、親で A を押すと、左の枠の中身がその子の一覧に入れ替わる。B で親の一覧へ戻る。
///   ・左の枠：いまの段の一覧（見出しに、いまの場所）
///   ・右の枠：カーソルの項目の詳しい中身（段階・値段・説明・クレジット）
///   ・下：いまの段に合わせた操作の案内
/// 改造は、上げてもその場ではクレジットが減らない。出撃のたびに、段階に応じた使用料を払う（GameSettings::SortieFee）。
/// 出撃する・ミッション選択へ戻る、の判断はこの UI がして、GameLoop の HangarScene が TakeRequest で受け取る。
/// 後ろの 3D（部屋と自機）は Hangar が描く。
/// </summary>
class HangarUI : public SceneUI
{
public:
	/// <summary>この UI から、場面へのお願い。</summary>
	enum class Request { None, Sortie, Back };

	/// <summary>出撃するミッションを渡す（名前を見せる）。Build の前に呼ぶ。</summary>
	void Setup(const Sortie& sortie) { m_sortie = sortie; }
	/// <summary>出撃・戻る、のお願いを受け取る（受け取ったら None に戻る）。</summary>
	Request TakeRequest() { const Request r = m_request; m_request = Request::None; return r; }
	/// <summary>暗くしはじめる（このあとは、選ぶ操作を受け付けない）。</summary>
	void Finish();
	/// <summary>暗くなりきったか。</summary>
	bool IsFinished() const { return m_finishing && m_finishTimer >= FADE_OUT_TIME; }

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.6f; }

private:
	static constexpr float FADE_OUT_TIME = 0.4f;
	static constexpr int   GROUP_COUNT = 3;        // 大きな項目：本体性能・ミサイル選択・出撃
	static constexpr int   SUB_MAX = 3;            // 中の項目の数の上限
	static constexpr int   LEVELS = GameSettings::UPGRADE_MAX;

	void BuildMenu(float x);                       // 左の枠：見出しと、使い回す行
	void BuildDetail(float x);                     // 右の枠：詳しい中身
	void Refresh();                                // 文字と色を、いまの設定とカーソルに合わせる
	void RefreshDetail();                          // 右の枠
	void ChangeItem(int dir);                      // 中の項目を変える（性能は上げ下げ、ミサイルは積む）
	int  SubCount(int group) const;

	Sortie m_sortie;
	// 左の枠（行は使い回す。親の一覧と子の一覧で、中身を入れ替える）
	static constexpr int ROW_MAX = (GROUP_COUNT > SUB_MAX) ? GROUP_COUNT : SUB_MAX;
	ui::UIText* m_menuHead = nullptr;     // 見出し（いまの場所）
	// 1 行を列に分ける（名前の長さが違っても、列がそろう）
	ui::UIText* m_rowMark[ROW_MAX] = {};  // カーソルの「>」
	ui::UIText* m_rowText[ROW_MAX] = {};  // 名前
	ui::UIText* m_rowLevel[ROW_MAX] = {}; // 段階（本体性能の中だけ）
	ui::UIText* m_rowRight[ROW_MAX] = {}; // 右端：使用料、または [搭載中]
	float m_menuX = 0.0f;
	// 右の枠
	ui::UIText* m_detailHead = nullptr;   // 項目の名前
	ui::UIRect* m_levelBox[LEVELS] = {};  // 段階の四角
	ui::UIText* m_cost = nullptr;         // 次の値段（ミサイルは、積んでいるか）
	ui::UIText* m_desc = nullptr;         // 説明
	ui::UIText* m_info[SUB_MAX] = {};     // 大きな項目のときの、中の今の値の一覧
	ui::UIText* m_credits = nullptr;
	ui::UIText* m_fee = nullptr;          // 出撃の使用料の合計
	float m_detailX = 0.0f;
	ui::UIRect* m_leftFrame = nullptr;    // 枠の上の辺（操作している側を明るく）
	ui::UIRect* m_rightFrame = nullptr;
	ui::UIText* m_footer = nullptr;       // 操作の案内

	int   m_depth = 0;                    // 0 = 大きな項目を選んでいる、1 = 中の項目を選んでいる
	int   m_group = 0;                    // カーソルの大きな項目
	int   m_sub = 0;                      // カーソルの中の項目
	Request m_request = Request::None;
	float m_inputLock = 0.2f;             // 入った直後の A・B を、前の画面の押しっぱなしと取り違えない
	MenuRepeat m_nav;
	bool  m_finishing = false;
	float m_finishTimer = 0.0f;
};
