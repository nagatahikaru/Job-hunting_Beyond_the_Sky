#pragma once
#include "ParticleSystem.h"

class Aircraft;

/// <summary>
/// 機体が空気を切り裂いて飛んでいる感じを出すエフェクト（空気の流れ）。機体ごとに 1 つ持つ。
///   1. 翼端の白い筋：機首を引くほど（翼に力がかかるほど）濃く、長く出る。速いほど出やすい。湿った空気（低空・雲の中）でも出やすい
///   2. 翼の上に湧く白い雲：急旋回で強く引いたときだけ、翼の上に一瞬ふわっと出る
///   3. 機体を包む白い輪：最高速度の近くで、機体のまわりに一瞬できる
///   4. エンジンの炎：RT で全開（100%）にしている間、2 つの噴射口から炎を出す
/// 出す場所は、戦闘機のモデル（FighterAircraft.tkm）の寸法から決めている（翼幅 ±362、翼端は中心から後ろへ 100〜220）。
/// </summary>
class AeroEffects
{
public:
	/// <summary>出し方の設定を入れる。機体の Start で 1 回。</summary>
	void Init();

	/// <summary>毎フレーム呼ぶ。pull = いまの機首の引き具合（0〜。急旋回なら 1 を超える）。</summary>
	void Update(const Aircraft& a, float pull, bool sharpTurn, float dt);

	/// <summary>出すのをやめる（撃墜・ポーズの後など、前の位置を忘れる）。</summary>
	void Reset();

	/// <summary>いまの濃さ（0〜1。デバッグ表示用）。</summary>
	float GetIntensity() const { return m_intensity; }

private:
	ParticleEmitter m_tipTrail[2];    // 翼端の筋（右・左）
	ParticleEmitter m_wingVapor[2];   // 翼の上の雲（右・左）
	ParticleEmitter m_shockCone;      // 機体を包む輪
	ParticleEmitter m_burner[2];      // 全開のときの、エンジンの炎（右・左。作業表 No.46）
	float m_burnerLevel = 0.0f;       // 炎の強さ（なめらかに変える）
	float m_intensity = 0.0f;         // 翼端の筋の濃さ（なめらかに変える）
};
