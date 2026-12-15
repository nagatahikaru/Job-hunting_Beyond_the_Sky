#pragma once

class Aircraft;

/// <summary>
/// 飛んでいる状況に合わせて、音を切り替える（紹介動画でシーンごとに付けた音を、ゲームの中で状況から決める）。
///   BGM   ：敵が近くにいない（巡回中）→ 静かな曲（タイトル曲）／ 敵が近い・狙われている → 戦闘曲
///           ／ エンジンが止まった（フレームアウト）→ 不穏な曲（再始動したら戻る）
///   風の音：天候の風 ＋ 機首を強く引いたときの空気の流れ ＋ 雲の中のざわめき。空気が薄い高い所では弱くなる
///   海の音：海の上を低く飛ぶと、波のざわめき（雨のループ音を使う）
///   エンジン：速さで高さが変わる。フレームアウト中は止まる
///   失速  ：STALL の間、低い警告音をくり返す（ミサイル警報の音より低くして、聞き分けられるように）
/// 音を鳴らす部品は SoundManager。ここは「いま何を鳴らすか」を決めるだけ。
/// </summary>
/// <example>
/// // Game::OnBattleStart で
/// FlightSound::Begin();
/// // Game::UpdateSound の最後で（天候・エンジンの設定を、状況に合わせて上書きする）
/// FlightSound::Update(m_player, wind01, rain01, dt);
/// </example>
class FlightSound
{
public:
	/// <summary>戦闘の始まり。状態を初期化して、静かな曲を流す。</summary>
	static void Begin();

	/// <summary>毎フレーム呼ぶ。</summary>
	/// <param name="player">プレイヤーの機体（nullptr・撃墜後なら、エンジン音を止めるだけ）。</param>
	/// <param name="wind01">天候の風の強さ（0〜1）。</param>
	/// <param name="rain01">天候の雨の強さ（0〜1）。</param>
	/// <param name="dt">経過秒。</param>
	static void Update(const Aircraft* player, float wind01, float rain01, float dt);

	/// <summary>BGM の場面。</summary>
	enum class Phase { Calm, Combat, Crisis };
	/// <summary>いまの BGM の場面（デバッグ表示用）。</summary>
	static Phase CurrentPhase();
};
