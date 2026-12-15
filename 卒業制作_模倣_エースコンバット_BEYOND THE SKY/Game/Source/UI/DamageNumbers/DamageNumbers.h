#pragma once
#include <vector>
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 弾が当たったとき、与えたダメージの数字を画面に出す（HUD の一部）。
///   ・プレイヤーが当てた：当たった機体の位置に白い数字（撃墜した一撃はオレンジで大きく、DESTROYED を付ける）
///   ・プレイヤーが当てられた：耐久バー（左下）の上に赤い数字
/// 機関砲は 1 発が小さい（2）ので、同じ相手に続けて当たった分は、1 つの数字に足していく。
/// 出す・出さないは、ポーズ画面の DAMAGE で切り替える（GameSettings::showDamageNumbers）。
/// </summary>
/// <remarks>
/// 当たった瞬間は、Aircraft::TakeDamage から Report を呼んで、「当たった記録」をためておくだけ。
/// 画面に出すのは Hud::Update の中（カメラが動いたあと）で、ためた記録をまとめて取り出す。
/// こうすると、機体の側は UI のことを知らなくてよい（記録を置くだけ）。
/// </remarks>
class DamageNumbers
{
public:
	/// <summary>当たったことを記録する。Aircraft::TakeDamage が、耐久を減らした直後に呼ぶ。</summary>
	/// <param name="victim">当たった機体（耐久を減らしたあと）。</param>
	/// <param name="damage">減らした量。</param>
	/// <param name="attacker">撃った機体（地形・高い雲などは nullptr。数字は出さない）。</param>
	static void Report(const Aircraft& victim, float damage, const Aircraft* attacker);

	/// <summary>数字の部品を ui に作る。Hud::Init で 1 回。</summary>
	void Init(ui::UIManager& ui);

	/// <summary>ためた記録を取り出して、数字を動かす。Hud::Update で毎フレーム。</summary>
	/// <param name="player">プレイヤーの機体（誰が当てたか・当てられたかを見分ける）。</param>
	/// <param name="show">false なら、記録は捨てて、数字を全部隠す（設定 OFF・ポーズ中・撃墜後）。</param>
	void Update(const Aircraft* player, bool show, float dt);

private:
	static constexpr int POOL = 12;   // 同時に出せる数字の数

	// 1 回の「当たった」記録
	struct Hit {
		const Aircraft* victim;
		const Aircraft* attacker;
		float damage;
		Vector3 pos;      // 当たったときの位置（撃墜されて機体が消えても、ここに出す）
		bool killed;
	};
	static std::vector<Hit> s_hits;

	// 画面に出している 1 つの数字
	struct Number {
		ui::UIText* text = nullptr;
		const Aircraft* victim = nullptr;   // 見分けるためだけ（中身は Exists で確かめてから触る）
		bool onPlayer = false;              // true = 自分が当てられた（耐久バーの上に出す）
		bool killed = false;
		float total = 0.0f;                 // 足し合わせたダメージ
		float age = -1.0f;                  // 出てからの秒（上へ動く量に使う）。マイナスなら空き
		float idle = 0.0f;                  // 最後に足してからの秒（消える・足し合わせるかの判断に使う）
		Vector3 pos;
	};

	void Add(const Hit& h, bool onPlayer);
	void Place(Number& n);
	Number m_num[POOL];
};
