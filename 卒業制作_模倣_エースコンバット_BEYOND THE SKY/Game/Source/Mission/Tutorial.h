#pragma once
#include "../UI/UIManager.h"

class Aircraft;
class Missile;

/// <summary>
/// チュートリアルの進め方。操作を 1 つずつ、画面の下の案内どおりに試してもらい、できたら次へ進む。
/// 全部試したら、撃ってこない練習相手（AIParams::Trainee）を出して、実戦の練習をする。
///   ・案内の内容と、できたかの判定は Tutorial.cpp の表（STEPS）。足したい操作は、表に 1 行足して、Check を 1 つ足す
///   ・「押し続ける」操作は、合わせて HOLD_TIME 秒押したらできたことにする（一瞬触っただけで進まないように）
///   ・ミサイルの練習では、ゆっくりまっすぐ飛ぶ的（ドローン）を前に出す
/// Game が持ち、戦闘中（Playing）だけ Update を呼ぶ。勝ち負けの判定は Game のまま（練習相手を出すまでは勝ちにしない）。
/// </summary>
/// <example>
/// // Game のロードで m_tutorial.Init();
/// // Game::Update（戦闘中だけ）で m_tutorial.Update(m_player, dt);
/// // Game::Render で m_tutorial.Draw(show, dt);
/// // 勝ちの判定で  if (!game.IsAnyEnemyAlive() && m_tutorial.IsFinished()) → 勝ち
/// </example>
class Tutorial
{
public:
	/// <summary>案内の文字を作る。ロードのときに 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>いまの操作ができたかを調べて、できたら次へ進める。戦闘中（ポーズしていない）だけ、毎フレーム呼ぶ。</summary>
	/// <param name="player">自機。落ちていたら何もしない。</param>
	/// <param name="dt">経過秒。</param>
	void Update(Aircraft* player, float dt);

	/// <summary>案内を描く。毎フレーム呼ぶ。</summary>
	/// <param name="visible">出すか（自機が生きていて、ポーズ中でないとき true）。</param>
	/// <param name="dt">経過秒。</param>
	void Draw(bool visible, float dt);

	/// <summary>練習相手まで出したか（ここからは、敵を全部落とせば勝ち）。</summary>
	bool IsFinished() const;

private:
	void Enter(int step, Aircraft& player);   // 次の操作に入る（的・練習相手を出す、比べる値を覚える）
	float Progress(int step, Aircraft& player, float dt);   // いまの操作の進み具合（0〜1。1 でできた）
	void LaunchPractice(Aircraft& player);   // よける練習のミサイルを、自機の後ろから撃つ（威力 0）
	void SpawnDrone(const Aircraft& player);
	void SpawnTrainee(const Aircraft& player);
	void RefreshText();

	ui::UIManager m_ui;
	ui::UIRect* m_panel = nullptr;
	ui::UIText* m_counter = nullptr;    // 「TRAINING 3 / 14」
	ui::UIText* m_title = nullptr;      // 操作の名前
	ui::UIText* m_text = nullptr;       // どうすればよいか
	ui::UIRect* m_barBack = nullptr;    // 進み具合の棒
	ui::UIRect* m_barFill = nullptr;
	ui::UIText* m_good = nullptr;       // できたときの「GOOD!」
	ui::UIText* m_retry = nullptr;      // よける練習で当たったときの「HIT! TRY AGAIN」

	int   m_step = -1;           // いまの操作の番号（-1 = まだ始まっていない）
	float m_wait = 0.0f;         // 戦闘が始まってから、案内を出すまでの待ち（MISSION START の表示と重ならないように）
	float m_hold = 0.0f;         // 押し続けた合計の秒
	int   m_count = 0;           // 押した回数（視点の切り替えなど）
	int   m_baseGun = 0;         // 練習を始めたときの、機関砲の残り
	int   m_baseFlares = 0;      // 練習を始めたときの、フレアの残り
	int   m_baseWeapon = 0;      // 練習を始めたときの、ミサイルの種類
	float m_doneTimer = 0.0f;    // 「GOOD!」を出している残りの秒（0 より大きい間は、次へ進む前の間）
	float m_progress = 0.0f;     // 棒に出す進み具合
	Aircraft* m_drone = nullptr; // ミサイルの練習の的
	Missile* m_practice = nullptr;   // よける練習のミサイル（使い回しの部品なので、消えない。飛んでいるかで見る）
	float m_practiceDist = 0.0f; // そのミサイルと自機の、最後に見た距離（消えたとき、当たったかを決める）
	float m_retryTimer = 0.0f;   // 当たったあと、もう一度撃つまでの秒
	Aircraft* m_trainee = nullptr;  // 練習相手（比べるだけ。消えたあとは触らない）
	bool  m_traineeSeen = false; // 練習相手が、一度でも一覧に入ったか（ここから勝ちの判定を許す）
	bool  m_prevRs = false;      // 右スティックの押し込み（前のフレーム）
	bool  m_keyboard = false;    // コントローラーがつながっていない（案内にキーボードのキーを出す）
	float m_padCheck = 0.0f;     // 次にコントローラーを調べるまでの秒
};
