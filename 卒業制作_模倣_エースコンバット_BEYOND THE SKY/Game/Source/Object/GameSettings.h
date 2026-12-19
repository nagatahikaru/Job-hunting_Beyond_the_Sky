#pragma once

/// <summary>
/// ゲーム全体の設定の置き場（音量以外）。GameSettings::Get() で、どこからでも読み書きできる（SoundManager と同じ使い方）。
/// 実行フォルダの game_settings.txt に保存する。音量は、別のファイル（sound_settings.txt）で、SoundManager が持つ。
/// </summary>
class GameSettings
{
public:
	static GameSettings& Get();

	/// <summary>操作ボタンの案内（左上）を出すか。ポーズ画面の CONTROLS で切り替える。</summary>
	bool showControlGuide = true;
	/// <summary>弾が当たったとき、ダメージの数字を出すか。ポーズ画面の DAMAGE で切り替える。</summary>
	bool showDamageNumbers = true;
	/// <summary>操作説明のボタンを、絵（ボタン・スティックの画像）で出すか。false なら文字だけ（作業表 No.39）。ポーズ画面の CONTROLS の X で切り替える。</summary>
	bool showButtonIcons = true;
	/// <summary>出撃の演出（基地から離陸する）を入れるか。false なら、作戦の空中から始まる。タイトルの X・作戦選択の Y・ポーズの「操作方法」の中で切り替える。</summary>
	bool takeoffScene = true;
	/// <summary>難易度（作業表 No.31）。0 = EASY（敵の動き・攻撃を制限し、敵の速さを 45% 落とす）、1 = HARD（これまでの強さ）。ミッション選択の X で切り替える。</summary>
	int difficulty = DIFFICULTY_HARD;
	/// <summary>出撃のときに積む特別なミサイル（WeaponType の番号：1 = HMM、2 = MLM、3 = LRM。作業表 No.47）。ブリーフィングで左右で選ぶ。</summary>
	int specialWeapon = 1;
	/// <summary>機体の改造（作業表 No.48）。戦果で貯めたクレジットで、ブリーフィングで上げ下げする。</summary>
	static constexpr int UPGRADE_COUNT = 3;   // 0 = 運動性（曲がる速さ）、1 = エンジン（加速）、2 = 装甲（受ける傷）
	static constexpr int UPGRADE_MAX = 3;     // 段階の上限
	int credits = 0;                          // 持っているクレジット（勝つと、スコアと同じだけ増える）
	int upgrade[UPGRADE_COUNT] = {};          // 改造の段階（0〜UPGRADE_MAX）
	/// <summary>段階 level に上げるのに必要なクレジット。</summary>
	static int UpgradeCost(int level) { return 1500 * level; }
	/// <summary>段階 level の、出撃 1 回の使用料。全部を最大にすると 1 回 15,000 CR（高い成績を出さないと、クレジットがマイナスになる）。</summary>
	static int LevelFee(int level) { static const int FEE[UPGRADE_MAX + 1] = { 0, 1500, 3200, 5000 }; return FEE[level < 0 ? 0 : (level > UPGRADE_MAX ? UPGRADE_MAX : level)]; }
	/// <summary>いまの改造で、出撃 1 回に払う使用料の合計。</summary>
	int SortieFee() const { int sum = 0; for (int i = 0; i < UPGRADE_COUNT; i++) sum += LevelFee(upgrade[i]); return sum; }
	/// <summary>出撃するときに、使用料を払って保存する（マイナスになってもよい）。整備場の出撃と、ポーズのやり直しで呼ぶ。</summary>
	void PaySortieFee() { credits -= SortieFee(); Save(); }
	/// <summary>改造の効果の倍率（曲がる速さ・加速・受ける傷）。</summary>
	float TurnMul() const { return 1.0f + 0.06f * static_cast<float>(upgrade[0]); }
	float AccelMul() const { return 1.0f + 0.15f * static_cast<float>(upgrade[1]); }
	float DamageMul() const { return 1.0f - 0.08f * static_cast<float>(upgrade[2]); }

	/// <summary>文字の言語（作業表 No.23）。LANGUAGE_JA = 日本語（初めはこちら）、LANGUAGE_EN = 英語。ポーズメニューとタイトルの VOLUME で切り替える。</summary>
	int language = LANGUAGE_JA;
	static constexpr int LANGUAGE_JA = 0;
	static constexpr int LANGUAGE_EN = 1;

	static constexpr int DIFFICULTY_EASY = 0;
	static constexpr int DIFFICULTY_HARD = 1;
	/// <summary>いまの難易度の名前（EASY / HARD）。</summary>
	const wchar_t* DifficultyName() const
	{
		// Lang.h がこのファイルを読み込むので、ここでは lang::T を使わず、言語を直接見る
		const bool ja = language == LANGUAGE_JA;
		if (difficulty == DIFFICULTY_EASY) return ja ? L"易しい" : L"EASY";
		return ja ? L"難しい" : L"HARD";
	}

	/// <summary>game_settings.txt から読む。ファイルが無い、読めないときは、いまの値のまま。</summary>
	void Load();
	/// <summary>game_settings.txt に保存する。設定を変えたときに呼ぶ。</summary>
	void Save() const;

private:
	static const char* FILE_NAME() { return "game_settings.txt"; }
};
