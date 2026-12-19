#include "stdafx.h"
#include "GameLoop.h"
#include <algorithm>
#include "../Title/Title.h"
#include "../Title/TitleBackground.h"
#include "../MissionSelect/MissionSelect.h"
#include "../MissionSelect/StagePreview.h"
#include "../../UI/SceneUI/TitleUI/TitleUI.h"
#include "../../UI/SceneUI/ResultUI/ResultUI.h"
#include "../../UI/SceneUI/LoadingUI/LoadingUI.h"
#include "../../UI/SceneUI/HangarUI/HangarUI.h"
#include "../../UI/SceneUI/TransitUI/TransitUI.h"
#include "../Hangar/Hangar.h"
#include "../VolumeTest/VolumeTest.h"
#include "../Main/Game.h"
#include "../Result/Result.h"
#include "../Result/ReturnToBase.h"
#include "../Result/WreckSite.h"
#include "../Result/BaseOffice.h"
#include "../../SoundManager/SoundManager.h"
#include "../../Object/GameSettings.h"

bool GameLoop::Start()
{
	m_fsm.Start(*this, SceneId::Title, &MakeSceneState);   // 最初の画面はタイトル
	return true;
}

// ブリーフィング（Loading）は、それ自体がロード画面なので、入るとき・出るときは挟まない（二重にしない）
bool GameLoop::NeedsTransit(SceneId from, SceneId to)
{
	if (from == SceneId::Transit || to == SceneId::Transit) return false;
	if (from == SceneId::Loading || to == SceneId::Loading) return false;
	return true;
}

void GameLoop::RequestScene(SceneId id)
{
	if (NeedsTransit(m_fsm.CurrentId(), id)) {
		m_transitTarget = id;              // つなぎのロードが終わったら、ここへ
		m_fsm.Request(SceneId::Transit);
	}
	else {
		m_fsm.Request(id);
	}
}

void GameLoop::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_fsm.Tick(dt);
	m_fsm.Current()->Update(*this, dt);
	m_fsm.Apply(*this, &MakeSceneState);   // 頼まれていたら、画面を切り替える（ここなら、Update の最中に消えない）
	UpdateSceneBgm();
}

namespace
{
	/// <summary>1 つの画面の BGM（曲と、前の曲から入れ替えるフェードの秒）。</summary>
	struct SceneMusic { snd::Id bgm; float fade; };

	/// <summary>
	/// 画面ごとの BGM の表。画面の曲を変えたいときは、ここを書き換える（曲を流す場所は、ここ 1 か所だけ）。
	/// 戦闘中は、最初にこの曲（巡回中の曲）を流し、そのあとの曲の入れ替え（戦闘・エンジン停止）は FlightSound が行う。
	/// </summary>
	SceneMusic SceneBgm(SceneId id, bool won)
	{
		switch (id) {
		case SceneId::Title:         return { snd::Id::BgmTitle,    1.5f };
		case SceneId::MissionSelect: return { snd::Id::BgmMenu,     1.0f };
		case SceneId::Volume:        return { snd::Id::BgmSettings, 1.0f };   // 静かな曲（音量を聞き比べやすい）
		case SceneId::Loading:       return { snd::Id::BgmBriefing, 1.0f };
		case SceneId::Hangar:        return { snd::Id::BgmBriefing, 1.0f };   // ブリーフィングと同じ曲を流し続ける（同じ曲なら、かけ直さない）
		case SceneId::Battle:        return { snd::Id::BgmSortie,   1.5f };
		case SceneId::Result:        return { won ? snd::Id::BgmWin : snd::Id::BgmLose, 0.8f };
		}
		return { snd::Id::BgmTitle, 1.5f };
	}
}

void GameLoop::UpdateSceneBgm()
{
	const SceneId now = m_fsm.CurrentId();
	if (now == SceneId::Transit) return;             // つなぎのロードの間は、前の曲のまま
	if (m_bgmApplied && now == m_bgmScene) return;   // 画面が変わったときだけ
	m_bgmApplied = true;
	m_bgmScene = now;
	const SceneMusic m = SceneBgm(now, BattleWon());
	SoundManager::Get().PlayBgm(m.bgm, m.fade);      // 前の曲は、自動でフェードアウトする
}

namespace
{
	const float MAX_UI_DT = 0.05f;   // 読み込みで重くなったフレームで、UI の演出が飛ばないための上限（秒）

	/// <summary>
	/// 「入るときに、画面のオブジェクトと、その画面の UI を作り、出るときに両方消す」状態の共通部分。
	/// 画面（T）は入力と流れだけを持ち、見た目は UI（UIT）が持つ。UI を作る・毎フレーム更新する・消すのは、この状態の役目。
	/// 画面ごとの違い（名前・作った直後の準備）だけを、継承した側が持つ。
	/// </summary>
	template <class T, class UIT>
	class UIObjectScene : public SceneState
	{
	public:
		explicit UIObjectScene(const char* name) : m_name(name) {}

		void Enter(GameLoop& loop) override
		{
			m_ui.reset(new UIT());
			m_object = NewGO<T>(0, m_name);
			Prepare(loop, *m_object, *m_ui);   // 作った直後（Start が走る前）の準備
			m_ui->Build();                     // UI の部品を置く（画面の Start より前に出来上がっている）
			m_object->SetUI(m_ui.get());
		}
		void Update(GameLoop& loop, float dt) override
		{
			(void)loop;
			if (m_ui) m_ui->Update((std::min)(dt, MAX_UI_DT));        // UI の更新と描画の予約は、状態がまとめて行う
		}
		void Exit(GameLoop& loop) override
		{
			(void)loop;
			if (m_object) { m_object->SetUI(nullptr); DeleteGO(m_object); m_object = nullptr; }   // 先に UI を外す（消える画面が、消えた UI を触らないように）
			m_ui.reset();
		}

	protected:
		/// <summary>画面と UI を作った直後の準備（UI の Build の前）。</summary>
		virtual void Prepare(GameLoop& loop, T& object, UIT& ui) { (void)loop; (void)object; (void)ui; }

	private:
		T* m_object = nullptr;
		std::unique_ptr<UIT> m_ui;
		const char* m_name;
	};

	/// <summary>タイトル。画面と UI のほかに、後ろの空も一緒に作って、出るときに片付ける。</summary>
	class TitleScene : public UIObjectScene<Title, TitleUI>
	{
	public:
		TitleScene() : UIObjectScene<Title, TitleUI>("title") {}
		void Enter(GameLoop& loop) override
		{
			m_background = NewGO<TitleBackground>(0, "titleBackground");
			UIObjectScene<Title, TitleUI>::Enter(loop);
		}
		void Exit(GameLoop& loop) override
		{
			UIObjectScene<Title, TitleUI>::Exit(loop);
			if (m_background) { m_background->Cleanup(); DeleteGO(m_background); m_background = nullptr; }
		}
	protected:
		void Prepare(GameLoop& loop, Title& title, TitleUI& ui) override
		{
			(void)loop; (void)ui;
			title.SetBackground(m_background);   // A を押したときに、機体が飛び去る演出をさせる
		}
	private:
		TitleBackground* m_background = nullptr;   // 後ろの空
	};

	/// <summary>ミッション選択。画面と UI のほかに、後ろのステージの空撮も一緒に作って、出るときに片付ける。</summary>
	class MissionSelectScene : public UIObjectScene<MissionSelect, MissionSelectUI>
	{
	public:
		MissionSelectScene() : UIObjectScene<MissionSelect, MissionSelectUI>("missionSelect") {}
		void Enter(GameLoop& loop) override
		{
			m_preview = NewGO<StagePreview>(0, "stagePreview");   // 画面より先に作る（画面の Start で、見せる地形を渡すため）
			UIObjectScene<MissionSelect, MissionSelectUI>::Enter(loop);
		}
		void Exit(GameLoop& loop) override
		{
			UIObjectScene<MissionSelect, MissionSelectUI>::Exit(loop);
			if (m_preview) { m_preview->Cleanup(); DeleteGO(m_preview); m_preview = nullptr; }
		}
	protected:
		void Prepare(GameLoop& loop, MissionSelect& select, MissionSelectUI& ui) override
		{
			(void)loop; (void)ui;
			select.SetPreview(m_preview);
		}
	private:
		StagePreview* m_preview = nullptr;   // 後ろのステージの空撮
	};

	/// <summary>音量調整。</summary>
	class VolumeScene : public UIObjectScene<VolumeTest, VolumeUI>
	{
	public:
		VolumeScene() : UIObjectScene<VolumeTest, VolumeUI>("volumeTest") {}
	};

	/// <summary>
	/// ロード（ブリーフィング）。Game を作って、Start を 1 フレームに 1 段ずつ進めてもらう（地形・機体・天候などを用意する）。
	/// 全部用意できたら「A：次へ」を出し、A が押されたら暗くして、ロード済みの Game を整備場の画面に渡す。用意の間、Game の中身は動かない。
	/// 整備場から B で戻ってきたときは、ロード済みの Game をそのまま受け取る（作り直さない）。
	/// </summary>
	class LoadingScene : public SceneState
	{
	public:
		void Enter(GameLoop& loop) override
		{
			m_quick = loop.TakeQuickRetry();                 // やり直し：ブリーフィングで待たず、整備場も通らない
			m_game = loop.TakeLoadedGame();                  // 整備場から戻ってきたときは、ロード済み
			if (!m_game) m_game = NewGO<Game>(0, "game");
			m_ui.reset(new LoadingUI());
			m_ui->Setup(loop.GetSortie());
			m_ui->Build();
		}
		void Update(GameLoop& loop, float dt) override
		{
			if (!m_ui) return;
			m_ui->Update(dt);
			if (!m_game || m_handedOver) return;
			m_ui->SetProgress(m_game->LoadProgress());
			if (!m_finishing && m_game->IsLoaded() && m_ui->IsReady()) {
				// ロードが終わっても、ブリーフィング（目的・失敗の条件）を読み終えて A を押すまで待つ
				if (m_quick) { m_ui->Finish(); m_finishing = true; }
				else m_ui->ShowSortiePrompt();
				if (!m_finishing && g_pad[0]->IsTrigger(enButtonA)) {
					SoundManager::Get().PlaySE(snd::Id::SeDecide);
					m_ui->Finish();
					m_finishing = true;
				}
			}
			if (m_finishing && m_ui->IsFinished()) {
				m_game->SetQuickStart(m_quick);
				if (m_quick) {                       // やり直し：前と同じ装備を積み、使用料を払って、そのまま戦闘へ
					m_game->ApplyLoadout();
					GameSettings::Get().PaySortieFee();
				}
				loop.SetLoadedGame(m_game);          // 整備場（やり直しなら戦闘）の画面に渡す
				m_game = nullptr;
				m_handedOver = true;
				loop.RequestScene(m_quick ? SceneId::Battle : SceneId::Hangar);
			}
		}
		void Exit(GameLoop& loop) override
		{
			(void)loop;
			m_ui.reset();
			if (m_game) { m_game->Discard(); DeleteGO(m_game); m_game = nullptr; SoundManager::Get().StopLoops(); }   // 渡す前に抜けたときだけ残っている
		}
	private:
		Game* m_game = nullptr;
		std::unique_ptr<LoadingUI> m_ui;
		bool m_quick = false;                // やり直し（ロードのあと、すぐ戦闘へ）
		bool m_finishing = false;
		bool m_handedOver = false;
	};

	/// <summary>
	/// 整備場（作業表 ⑥）。ロード済みの Game を預かり、部屋と自機の 3D（Hangar）と、選ぶ画面（HangarUI）を作る。
	/// 出撃：選んだ武器と改造を自機に積み（ApplyLoadout）、使用料を払って、暗くしてから戦闘へ（Game を渡す）。
	/// 戻る：暗くしてからミッション選択へ（ロード済みの Game は消す）。
	/// </summary>
	class HangarScene : public SceneState
	{
	public:
		void Enter(GameLoop& loop) override
		{
			m_game = loop.TakeLoadedGame();
			m_hangar = NewGO<Hangar>(0, "hangar");
			m_ui.reset(new HangarUI());
			m_ui->Setup(loop.GetSortie());
			m_ui->Build();
		}
		void Update(GameLoop& loop, float dt) override
		{
			if (!m_ui) return;
			m_ui->Update((std::min)(dt, MAX_UI_DT));
			if (!m_finishing) {
				const HangarUI::Request req = m_ui->TakeRequest();   // A・B の判断は UI（2 段のメニューの、どこで押したか）
				if (req == HangarUI::Request::Sortie) {
					SoundManager::Get().PlaySE(snd::Id::SeDecide);
					if (m_game) m_game->ApplyLoadout();   // 整備場で選んだ特別な武器と改造を、自機に積む
					GameSettings::Get().PaySortieFee();  // 出撃のたびに、改造の使用料を払う
					m_next = SceneId::Battle;
					m_ui->Finish();
					m_finishing = true;
				}
				else if (req == HangarUI::Request::Back) {
					SoundManager::Get().PlaySE(snd::Id::SeCursor);
					m_next = SceneId::MissionSelect;
					m_ui->Finish();
					m_finishing = true;
				}
			}
			if (m_finishing && !m_handedOver && m_ui->IsFinished()) {
				if (m_next == SceneId::Battle) {   // 戦闘へは、ロード済みの Game を渡す（ミッション選択へ戻るときは、Exit で消す）
					loop.SetLoadedGame(m_game);
					m_game = nullptr;
				}
				m_handedOver = true;
				loop.RequestScene(m_next);
			}
		}
		void Exit(GameLoop& loop) override
		{
			(void)loop;
			m_ui.reset();
			if (m_hangar) { m_hangar->Cleanup(); DeleteGO(m_hangar); m_hangar = nullptr; }   // 光とカメラを戻してから消す
			if (m_game) { m_game->Discard(); DeleteGO(m_game); m_game = nullptr; SoundManager::Get().StopLoops(); }   // 渡さなかったときだけ残っている
		}
	private:
		Game* m_game = nullptr;
		Hangar* m_hangar = nullptr;
		std::unique_ptr<HangarUI> m_ui;
		SceneId m_next = SceneId::Battle;
		bool m_finishing = false;
		bool m_handedOver = false;
	};

	/// <summary>戦闘。ロード済みの Game を受け取って、動かしはじめる（中の「対戦の流れ」は Game が持つ）。</summary>
	class BattleScene : public SceneState
	{
	public:
		void Enter(GameLoop& loop) override
		{
			m_game = loop.TakeLoadedGame();
			if (!m_game) m_game = NewGO<Game>(0, "game");   // ロードを通らなかったとき（Game 自身が用意してから始まる）
			m_game->BeginBattle();
		}
		void Exit(GameLoop& loop) override
		{
			(void)loop;
			if (m_game) { m_game->Discard(); DeleteGO(m_game); m_game = nullptr; }
			SoundManager::Get().StopLoops();   // 風・雨・エンジンの音を、次の場面に残さない
		}
	private:
		Game* m_game = nullptr;
	};

	/// <summary>
	/// つなぎのロード（場面と場面のあいだ）。NOW LOADING と伸びる棒を出し、ボタンなしで、GameLoop が覚えた行き先へ進む。
	/// </summary>
	class TransitScene : public SceneState
	{
	public:
		void Enter(GameLoop& loop) override
		{
			(void)loop;
			m_ui.reset(new TransitUI());
			m_ui->Build();
		}
		void Update(GameLoop& loop, float dt) override
		{
			if (!m_ui) return;
			m_ui->Update((std::min)(dt, MAX_UI_DT));
			if (!m_requested && m_ui->IsFinished()) {
				m_requested = true;
				loop.RequestScene(loop.TransitTarget());   // つなぎの中からは、直接切り替わる（NeedsTransit）
			}
		}
		void Exit(GameLoop& loop) override
		{
			(void)loop;
			m_ui.reset();
		}
	private:
		std::unique_ptr<TransitUI> m_ui;
		bool m_requested = false;
	};

	/// <summary>
	/// リザルト。直前の戦闘の結果を渡す（画面には勝敗だけ、UI には時間・撃墜・スコアまで）。
	/// 後ろには、結果に合わせた場面を 1 つ作り、出るときに片付ける：
	///   勝ち = 基地への帰還、陸か海に落ちた = その場所の残骸、空域から出た = 基地で反省文、
	///   空中で爆散した・時間切れ = 報告書（ResultUI が 2D で描く）。
	/// </summary>
	class ResultScene : public UIObjectScene<Result, ResultUI>
	{
	public:
		ResultScene() : UIObjectScene<Result, ResultUI>("result") {}
		void Enter(GameLoop& loop) override
		{
			const BattleResult& r = loop.GetBattleResult();
			const TerrainType terrain = loop.GetSortie().terrain;
			if (r.won) {
				m_home = NewGO<ReturnToBase>(0, "resultHome");
				m_home->Setup(loop.GetSortie().base);   // 出撃した基地へ帰る
			}
			else if (r.cause == LoseCause::LeftArea) {
				m_office = NewGO<BaseOffice>(0, "resultOffice");
			}
			else if (r.fate == WreckFate::FellLand || r.fate == WreckFate::FellSea) {
				m_wreck = NewGO<WreckSite>(0, "resultWreck");
				m_wreck->Setup(terrain, r.fallPos, r.fate == WreckFate::FellSea);
			}
			UIObjectScene<Result, ResultUI>::Enter(loop);
		}
		void Exit(GameLoop& loop) override
		{
			UIObjectScene<Result, ResultUI>::Exit(loop);
			if (m_home)   { m_home->Cleanup();   DeleteGO(m_home);   m_home = nullptr; }
			if (m_wreck)  { m_wreck->Cleanup();  DeleteGO(m_wreck);  m_wreck = nullptr; }
			if (m_office) { m_office->Cleanup(); DeleteGO(m_office); m_office = nullptr; }
		}
	protected:
		void Prepare(GameLoop& loop, Result& result, ResultUI& ui) override
		{
			result.Setup(loop.BattleWon());
			ui.Setup(loop.GetBattleResult());
		}
	private:
		ReturnToBase* m_home = nullptr;     // 勝ち：基地への帰還
		WreckSite* m_wreck = nullptr;       // 陸・海に落ちた：その場所の残骸
		BaseOffice* m_office = nullptr;     // 空域から出た：基地で反省文
	};
}

std::unique_ptr<SceneState> MakeSceneState(SceneId id)
{
	switch (id) {
	case SceneId::Title:  return std::unique_ptr<SceneState>(new TitleScene());
	case SceneId::MissionSelect: return std::unique_ptr<SceneState>(new MissionSelectScene());
	case SceneId::Loading: return std::unique_ptr<SceneState>(new LoadingScene());
	case SceneId::Hangar: return std::unique_ptr<SceneState>(new HangarScene());
	case SceneId::Volume: return std::unique_ptr<SceneState>(new VolumeScene());
	case SceneId::Battle: return std::unique_ptr<SceneState>(new BattleScene());
	case SceneId::Result: return std::unique_ptr<SceneState>(new ResultScene());
	case SceneId::Transit: return std::unique_ptr<SceneState>(new TransitScene());
	}
	return std::unique_ptr<SceneState>(new TitleScene());
}
