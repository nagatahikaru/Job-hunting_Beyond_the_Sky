// SoundManager.h
// ゲーム側から音を鳴らすための窓口。エンジンの SoundEngine / SoundSource（XAudio2）を包んでいる。
//   ・「名前（snd::Id）」で鳴らす。ファイルパスや番号を、呼ぶ側が知らなくてよい
//   ・BGM（フェードで切り替え）／効果音（1回鳴らして終わり）／ループ音（風・雨・エンジン）を分けて扱う
//   ・音量は「全体 × 種類（BGM / 効果音 / 音声） × 1つ1つの基本音量」で決まる
//   ・音声ファイルが無くても落ちない（その音だけ鳴らない）
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace snd {

	/// <summary>鳴らす音の名前。追加するときは、COUNT の前に足して、下の SoundManager::Setup の表にも 1 行足す。</summary>
	enum class Id : int {
		BgmTitle,        ///< タイトルのBGM（ループ）。
		BgmBattle,       ///< 戦闘中のBGM（ループ）。
		BgmWin,          ///< 勝ったときのBGM。
		BgmLose,         ///< 負けたときのBGM。
		BgmMenu,         ///< ミッション選択・音量調整のBGM（ループ）。
		BgmBriefing,     ///< ロード画面のBGM（ループ）。
		BgmSortie,       ///< 戦闘中、敵がまだ遠いとき（巡回中）のBGM（ループ）。
		BgmCrisis,       ///< 戦闘中、エンジンが止まったとき（フレームアウト）のBGM（ループ）。
		BgmSettings,     ///< 音量調節の画面の、静かな BGM（ループ）。
		SeDecide,        ///< 決定音。
		SeMissileLaunch, ///< ミサイルの発射音。
		SeExplosion,     ///< 爆発音。
		SeHit,           ///< 命中音。
		SeLockTone,      ///< ロックオン中の「ピ…ピ…」（ロックが進むほど間隔が短くなる）。
		SeLockBeep,      ///< ロック完了後の「ピピピ…」。
		SeLockDone,      ///< ロックが完了した瞬間の音。
		SeWarning,       ///< 着氷が進んだときの警告音。
		SeThunder,       ///< 雷鳴。
		SePause,         ///< ポーズに入る・出るときの音（ポーズ中も鳴る）。
		SeCursor,        ///< メニューの選択を動かす音（ポーズ中も鳴る）。
		SeGun,           ///< 機関砲（4 発ぶんの短い音。撃っている間、4 発ごとに鳴らす）。
		LoopWind,        ///< 風の音（風の強さで音量が変わる）。
		LoopRain,        ///< 雨の音（雨の強さで音量が変わる）。
		LoopEngine,      ///< 自機のエンジン音（速度で音の高さが変わる）。
		// ---- 無線の音声（作業表 No.35）。RadioManager が 1 つずつ流す。Windows の読み上げ（Ichiro・Ayumi）で作り、無線らしく加工した ----
		VoiceStart,      ///< 司令部：作戦開始。
		VoiceContact,    ///< 司令部：敵機をレーダーで捉えた（味方がいないとき）。
		VoiceLastOne,    ///< 司令部：残り 1 機。
		VoiceTimeLow,    ///< 司令部：時間がない。
		VoiceComplete,   ///< 司令部：全機撃墜、帰投せよ。
		VoiceLowHpCmd,   ///< 司令部：損傷が大きい（味方がいないとき）。
		VoiceMissileCmd, ///< 司令部：ミサイル接近（味方がいないとき）。
		VoiceMissile,    ///< 僚機：ミサイルが来るぞ。
		VoiceHit,        ///< 僚機：被弾したぞ。
		VoiceKill,       ///< 僚機：撃墜確認、いい腕だ。
		VoiceAllyKill,   ///< 僚機：こちらも 1 機落とした。
		VoiceEngage,     ///< 僚機：敵機を確認、交戦に入る。
		VoiceLowHp,      ///< 僚機：煙が出てるぞ。
		VoiceAreaWarn,   ///< 司令部：作戦空域の境界に近づいている。
		VoiceAreaOut,    ///< 司令部：作戦空域を離脱している。直ちに戻れ。
		VoiceAreaFail,   ///< 司令部：作戦空域を離脱した。作戦は失敗だ。
		VoiceTowerTaxi,  ///< 管制塔：滑走路への進入を許可する。
		VoiceTowerClear, ///< 管制塔：離陸を許可する。ここから操縦を渡す。
		VoiceTowerRotate,///< 管制塔：速度よし。機首を上げろ。
		VoiceTowerGo,    ///< 管制塔：離陸を確認。
		VoiceTowerHome,  ///< 管制塔：お帰りなさい（帰還のリザルト）。
		VoiceLastDown,   ///< 司令部：最後の敵機の撃墜を確認。自動操縦に切り替える。
		COUNT
	};

	/// <summary>音の種類。種類ごとに音量を変えられる。</summary>
	/// 作業表 No.36：前の「環境音（AMBIENT）」の項目を「音声（VOICE）」にした。風・雨・エンジンの音は、効果音（SE）の音量で変わる。
	enum class Category : int { Bgm, Se, Voice, COUNT };
}

/// <summary>
/// 音の管理。どこからでも SoundManager::Get() で使える（最初に呼ばれたときに作られる）。
/// 自分で毎フレーム更新される（フェード・ループ音の音量など）ので、呼ぶ側は更新を気にしなくてよい。
/// </summary>
/// <example>
/// SoundManager::Get().PlayBgm(snd::Id::BgmBattle);                       // BGM（前のBGMは自動でフェードアウト）
/// SoundManager::Get().PlaySE(snd::Id::SeDecide);                         // 効果音
/// SoundManager::Get().PlaySE3D(snd::Id::SeExplosion, pos);               // 位置つき（遠いほど小さい）
/// </example>
class SoundManager : public IGameObject {
public:
	/// <summary>唯一のインスタンスを取得する。最初の呼び出しで作って、音声ファイルを読み込む。</summary>
	static SoundManager& Get();

	// ================= 音量 =================

	/// <summary>全体の音量（0〜1）。</summary>
	float& MasterVolume() { return m_master; }
	/// <summary>種類ごとの音量（0〜1）。値を書き換えれば、次のフレームから反映される。</summary>
	/// <param name="c">BGM / 効果音 / 音声（無線）。</param>
	float& CategoryVolume(snd::Category c) { return m_catVolume[static_cast<int>(c)]; }
	/// <summary>音量を、初めの値に戻す（音量調節の画面の「初期の音量に戻す」）。保存はしない。</summary>
	void ResetVolumes() { m_master = DEFAULT_MASTER; m_catVolume[0] = DEFAULT_BGM; m_catVolume[1] = DEFAULT_SE; m_catVolume[2] = DEFAULT_VOICE; }

	// ================= BGM =================

	/// <summary>
	/// BGM を流す（ループ）。いま流れているBGMがあれば、フェードアウトさせて入れ替える。
	/// 同じBGMがすでに流れていれば、何もしない。
	/// </summary>
	/// <param name="id">BGM の名前。</param>
	/// <param name="fadeSec">フェードにかける秒数。</param>
	void PlayBgm(snd::Id id, float fadeSec = 1.5f);

	/// <summary>BGM を止める。フェードアウトして、終わったら消える。</summary>
	/// <param name="fadeSec">フェードアウトにかける秒数。</param>
	void StopBgm(float fadeSec = 1.5f);

	// ================= 効果音 =================

	/// <summary>効果音を 1 回鳴らす（鳴り終わったら自動で消える）。同じ音が 0.03 秒以内に続けて呼ばれたら、無視する。</summary>
	/// <param name="id">効果音の名前。</param>
	/// <param name="volume">この 1 回の音量の倍率（1 = そのまま）。</param>
	/// <param name="pitch">音の高さの倍率（1 = そのまま、2 = 1 オクターブ上）。</param>
	void PlaySE(snd::Id id, float volume = 1.0f, float pitch = 1.0f);

	/// <summary>
	/// 位置つきの効果音。聞く人（カメラ）から遠いほど小さくなり、maxDistance より遠いと鳴らさない。
	/// 左右の定位は付けない、距離だけの簡易版。
	/// </summary>
	/// <param name="id">効果音の名前。</param>
	/// <param name="pos">音が出た位置（ワールド座標）。</param>
	/// <param name="volume">この 1 回の音量の倍率。</param>
	/// <param name="maxDistance">この距離で聞こえなくなる。</param>
	/// <param name="pitch">音の高さの倍率。</param>
	void PlaySE3D(snd::Id id, const Vector3& pos, float volume = 1.0f, float maxDistance = 8000.0f, float pitch = 1.0f);

	// ================= 毎フレーム渡すもの =================

	/// <summary>聞く人の位置と向きを渡す（カメラの位置と注視点）。毎フレーム 1 回。</summary>
	/// <param name="pos">カメラの位置。</param>
	/// <param name="target">カメラの注視点。</param>
	void SetListener(const Vector3& pos, const Vector3& target);

	/// <summary>風と雨の環境音の強さを渡す。ループ音は最初に呼ばれたとき流し始め、音量はなめらかに追いかける。</summary>
	/// <param name="wind01">風の強さ（0〜1）。</param>
	/// <param name="rain01">雨の強さ（0〜1）。</param>
	void SetWeather(float wind01, float rain01);

	/// <summary>自機のエンジン音。速いほど高く、大きくなる。</summary>
	/// <param name="active">false なら消す（機体がないとき）。</param>
	/// <param name="speed01">速度（0 = 最低速度、1 = 最高速度）。</param>
	/// <param name="boost01">全開の強さ（0〜1。RT で全開にしている間 1）。音を大きく・高くする（作業表 No.46）。</param>
	void SetEngine(bool active, float speed01, float boost01 = 0.0f);

	/// <summary>ロックオンの状態を渡して、音を鳴らす。ロック中は「ピ…ピ…」、完了の瞬間に音、完了後は「ピピピ…」。</summary>
	/// <param name="progress">ロックの進み具合（0〜1）。</param>
	/// <param name="locked">ロックが完了したか。</param>
	void SetLockState(float progress, bool locked);

	/// <summary>着氷の段階を渡す。段階が上がった瞬間に、警告音を鳴らす。</summary>
	/// <param name="stage">着氷の段階（0〜3）。</param>
	void SetIcingStage(int stage);

	// ================= ポーズ =================

	/// <summary>
	/// ポーズ中の音の制限を入れる・解く。
	/// true の間は、ポーズ用の音（SePause）・選択音（SeCursor）・決定音（SeDecide）以外は、BGM も効果音も環境音も消える。
	/// 入った瞬間に、鳴っている効果音も止める。false にすると、BGM と環境音は次のフレームから元の音量に戻る。
	/// </summary>
	/// <param name="paused">true でポーズ中の制限を入れる。</param>
	void SetPaused(bool paused);
	/// <summary>ポーズ中の制限が入っているか。</summary>
	bool IsPaused() const { return m_paused; }

	// ================= 場面の切り替え =================

	/// <summary>ループ音（風・雨・エンジン）をすべて止める。戦闘が終わるときに呼ぶ。</summary>
	void StopLoops();

	/// <summary>ロックや着氷の「前回の状態」を初期化する。戦闘が始まるときに呼ぶ。</summary>
	void ResetState();

	// ================= 音量の保存 =================

	/// <summary>音量設定（全体・BGM・効果音・音声）を、実行フォルダの sound_settings.txt に保存する。音量を調整する画面から出るときに呼ぶ。</summary>
	void SaveSettings() const;

	// ================= 調べる（ImGui 用） =================

	/// <summary>この音の音声ファイルを読み込めたか。false なら、その音は鳴らない。</summary>
	bool IsLoaded(snd::Id id) const { return m_loaded[static_cast<int>(id)]; }
	/// <summary>この音の音声ファイルのパス。</summary>
	const char* PathOf(snd::Id id) const { return TableData()[static_cast<int>(id)].path; }

	bool Start() override { return true; }

	/// <summary>フェードとループ音の音量を進める。自動で呼ばれる。</summary>
	void Update() override;

private:
	static const int LOOP_WIND = 0, LOOP_RAIN = 1, LOOP_ENGINE = 2, LOOP_COUNT = 3;
	static constexpr float MIN_INTERVAL = 0.03f;
	static const char* SETTINGS_FILE_NAME() { return "sound_settings.txt"; }

	struct Entry {
		const char* path;
		snd::Category category;
		float baseVolume;    // 音声ファイルごとの音量の補正（元の音が大きい・小さいを、ここでそろえる）
	};
	struct FadeOut { SoundSource* src = nullptr; snd::Id id = snd::Id::BgmTitle; float level = 0.0f; float rate = 1.0f; };
	struct Loop { SoundSource* src = nullptr; snd::Id id = snd::Id::LoopWind; float level = 0.0f; float target = 0.0f; float freq = 1.0f; };

	// 音の一覧。順番は snd::Id と同じにすること。
	static const Entry* TableData();
	/// <summary>ポーズ中でも鳴らしてよい音か。</summary>
	static bool PauseAudible(snd::Id id) { return id == snd::Id::SePause || id == snd::Id::SeCursor || id == snd::Id::SeDecide; }
	static SoundManager*& Instance() { static SoundManager* p = nullptr; return p; }
	static float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	/// <summary>音声ファイルを読み込む。ファイルが無い音は、読み込めなかったことにして、鳴らさない。</summary>
	void Setup();

	/// <summary>保存した音量設定を読み込む。ファイルが無ければ、初期値のまま。</summary>
	void LoadSettings();

	/// <summary>最終的な音量（全体 × 種類 × ファイルごとの補正）。</summary>
	float Gain(snd::Id id) const;

	void StartLoop(Loop& l, snd::Id id);

	static constexpr float DEFAULT_MASTER = 1.0f;                           // 初めの音量：全体
	static constexpr float DEFAULT_BGM = 0.7f;                              // 初めの音量：BGM
	static constexpr float DEFAULT_SE = 0.9f;                               // 初めの音量：効果音
	static constexpr float DEFAULT_VOICE = 0.9f;                            // 初めの音量：音声（無線）
	float m_master = DEFAULT_MASTER;
	float m_catVolume[3] = { DEFAULT_BGM, DEFAULT_SE, DEFAULT_VOICE };    // BGM / 効果音 / 音声（無線）
	float m_time = 0.0f;
	bool  m_paused = false;                          // ポーズ中の音の制限
	bool  m_loaded[static_cast<int>(snd::Id::COUNT)];
	float m_lastPlay[static_cast<int>(snd::Id::COUNT)];
	float m_seconds[static_cast<int>(snd::Id::COUNT)];   // 音の長さ（秒。読み込むときに、ファイルの大きさから出す）

	// 無線の声を聞かせる：声が鳴っている間、BGM とループの音を下げる（ダッキング）
	static constexpr float DUCK_LEVEL = 0.35f;      // 下げたときの倍率
	static constexpr float DUCK_SPEED = 5.0f;       // 1 秒に動く量（0.2 秒ほどで下がりきる）
	float m_duckUntil = -1.0f;                       // この時刻まで、下げる
	float m_duck = 1.0f;                             // いまの倍率（1 = 下げていない）

	SoundSource* m_bgm = nullptr;
	snd::Id      m_bgmId = snd::Id::BgmTitle;
	float        m_bgmLevel = 0.0f;
	float        m_bgmFadeInRate = 1.0f;
	std::vector<FadeOut> m_fading;
	Loop         m_loops[LOOP_COUNT];

	Vector3 m_listenerPos = Vector3::Zero;
	bool    m_wasLocked = false;
	float   m_nextBeep = 0.0f;
	int     m_icingStage = 0;
};
