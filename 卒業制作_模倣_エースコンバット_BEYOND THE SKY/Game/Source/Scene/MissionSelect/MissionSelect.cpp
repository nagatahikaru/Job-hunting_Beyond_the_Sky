#include "stdafx.h"
#include "MissionSelect.h"
#include "../../SoundManager/SoundManager.h"
#include "StagePreview.h"
#include "../../UI/MenuRepeat.h"
#include "../../Object/GameSettings.h"
#include <cstdlib>

namespace {
	const float LEAVE_TIME = 0.6f;       // 出撃を決めてから、次の画面まで

	// 選んでいる間：入力を読んで、窓口を呼ぶだけ
	class BrowseStep : public SelectState
	{
	public:
		void Enter(MissionSelect& select) override { (void)select; m_repeat.Reset(); }
		void Update(MissionSelect& select, float dt) override
		{
			m_repeat.Update(dt);   // 長押しで送り続ける（十字キー・左スティックどちらでも。作業表 No.30）
			if (!select.InputReady()) return;
			if (m_repeat.Fired(MenuRepeat::Right)) select.MoveCategory(1);
			if (m_repeat.Fired(MenuRepeat::Left))  select.MoveCategory(-1);
			if (m_repeat.Fired(MenuRepeat::Down))  select.MoveSelection(1);
			if (m_repeat.Fired(MenuRepeat::Up))    select.MoveSelection(-1);
			if (g_pad[0]->IsTrigger(enButtonX))     select.ToggleDifficulty();   // 難易度 EASY / HARD（作業表 No.31）
			if (g_pad[0]->IsTrigger(enButtonY))     select.ToggleTakeoff();      // 出撃の演出 ON / OFF
			if (g_pad[0]->IsTrigger(enButtonA))     select.Depart();
			else if (g_pad[0]->IsTrigger(enButtonB)) select.BackToTitle();
		}
	private:
		MenuRepeat m_repeat;
	};

	// 暗くなってから、次の画面へ
	class LeavingStep : public SelectState
	{
	public:
		void Enter(MissionSelect& select) override { select.FadeOut(LEAVE_TIME * 0.9f); }
		void Update(MissionSelect& select, float dt) override
		{
			(void)dt;
			if (select.StepTime() >= LEAVE_TIME) select.GoNext();
		}
	};

	// 状態の名前から、状態のクラスを作る（新しい状態は、ここに 1 行足す）
	std::unique_ptr<SelectState> MakeSelectState(SelectStepId id)
	{
		switch (id) {
		case SelectStepId::Browse:  return std::unique_ptr<SelectState>(new BrowseStep());
		case SelectStepId::Leaving: return std::unique_ptr<SelectState>(new LeavingStep());
		}
		return std::unique_ptr<SelectState>(new BrowseStep());
	}
}

bool MissionSelect::Start()
{
	// 前に選んだものを覚えている（リザルトから戻ったとき、同じ場所から始まる）
	if (GameLoop* loop = GameLoop::Find()) {
		const Sortie& last = loop->GetSortie();
		m_category = last.category;
		m_index[static_cast<int>(m_category)] = last.index;
	}

	m_fsm.Start(*this, SelectStepId::Browse, &MakeSelectState);
	m_top = 0;
	RefreshView();
	return true;
}

void MissionSelect::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_inputLock -= dt;

	m_fsm.Tick(dt);
	m_fsm.Current()->Update(*this, dt);
	m_fsm.Apply(*this, &MakeSelectState);

	if (m_ui && m_preview) m_ui->SetBackFade(m_preview->BackFade());   // ステージを入れ替えるときは、後ろを暗くする
}

void MissionSelect::MoveCategory(int dir)
{
	const int n = missions::CategoryCount();
	const int next = (static_cast<int>(m_category) + dir + n) % n;
	m_category = static_cast<MissionCategory>(next);
	m_top = 0;
	SoundManager::Get().PlaySE(snd::Id::SeCursor);
	RefreshView();
}

void MissionSelect::MoveSelection(int dir)
{
	int& idx = m_index[static_cast<int>(m_category)];
	const int count = missions::Count(m_category);
	idx = (idx + dir + count) % count;
	SoundManager::Get().PlaySE(snd::Id::SeCursor);
	RefreshView();
}

void MissionSelect::ToggleDifficulty()
{
	GameSettings& gs = GameSettings::Get();
	gs.difficulty = (gs.difficulty == GameSettings::DIFFICULTY_EASY) ? GameSettings::DIFFICULTY_HARD : GameSettings::DIFFICULTY_EASY;
	gs.Save();   // 次に起動したときも、同じ難易度で始まる
	SoundManager::Get().PlaySE(snd::Id::SeCursor);
	RefreshView();
}

void MissionSelect::ToggleTakeoff()
{
	GameSettings& gs = GameSettings::Get();
	gs.takeoffScene = !gs.takeoffScene;
	gs.Save();
	SoundManager::Get().PlaySE(snd::Id::SeCursor);
	RefreshView();
}

void MissionSelect::Depart()
{
	const int idx = m_index[static_cast<int>(m_category)];
	Sortie sortie;
	sortie.category = m_category;
	sortie.index = idx;
	const Mission mission = missions::Get(m_category, idx);
	sortie.terrain = mission.terrain;
	sortie.contentIndex = missions::ResolveContent(mission);   // ランダムの種類は、ここで内容（敵・味方）が決まる
	sortie.base = static_cast<BaseKind>(std::rand() % static_cast<int>(BaseKind::Count));   // 離陸する基地を抽選（海・山・街）。やり直しは同じ基地
	if (GameLoop* loop = GameLoop::Find()) loop->SetSortie(sortie);
	BeginLeave(SceneId::Loading);   // 戦闘に必要なものは、ロード画面で用意する
}

void MissionSelect::BackToTitle()
{
	BeginLeave(SceneId::Title);
}

void MissionSelect::BeginLeave(SceneId destination)
{
	m_destination = destination;
	SoundManager::Get().PlaySE(snd::Id::SeDecide);
	RequestStep(SelectStepId::Leaving);
}

void MissionSelect::FadeOut(float seconds)
{
	if (m_ui) m_ui->FadeOut(seconds);
}

void MissionSelect::GoNext()
{
	if (GameLoop* loop = GameLoop::Find()) loop->RequestScene(m_destination);
}

void MissionSelect::RefreshView()
{
	const int idx = m_index[static_cast<int>(m_category)];

	// 選んでいる行が見える範囲に入るように、スクロールする
	if (idx < m_top) m_top = idx;
	if (idx >= m_top + ROWS) m_top = idx - ROWS + 1;

	if (m_ui) {
		m_ui->Refresh(m_category, m_top, idx);
		m_ui->ShowDifficulty(GameSettings::Get().difficulty == GameSettings::DIFFICULTY_EASY);
		m_ui->ShowTakeoff(GameSettings::Get().takeoffScene);
	}
	if (m_preview) m_preview->Show(missions::Get(m_category, idx).terrain);   // 後ろの空撮を、選んでいる地形に
}
