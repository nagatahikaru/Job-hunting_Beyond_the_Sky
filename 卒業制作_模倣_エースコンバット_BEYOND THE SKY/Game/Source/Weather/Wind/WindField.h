#pragma once
#include <cmath>

/// <summary>
/// 風。「ある位置・ある時刻の風の速度」を答えるのが仕事。
/// 基本の風（向きと強さ）に、高さによる強弱と、時間・場所でゆっくり変わる突風が乗る。
/// 機体・ミサイル・煙は風で流され、雲は基本の風で流れる。
/// </summary>
// 風。「ある位置・ある時刻の風の速度」を答えるのが仕事。
//  - 基本の風：向き（headingDeg）と強さ（speed）。高いところほど強い
//  - 突風：時間と場所でゆっくり強弱が変わる（sin を重ねたもの。乱数を使わないので毎回同じ動き）
// 使われ方：機体は風で流される（Aircraft）、雲は風で流れる（Game から CloudField::Drift）
class WindField
{
public:
	/// <summary>風の唯一のインスタンスを取得する（どこからでも WindField::Get() で使える）。</summary>
	static WindField& Get();

	// ---- 調整できる値（ImGui から触る）----
	/// <summary>基本の風の強さ（1 秒あたりの移動量）。0 = 無風。ImGui の Wind Speed で調整できる。</summary>
	float speed = 0.0f;         // 基本の風の強さ（m/s ≒ ゲーム内の 1 秒あたりの移動量）
	/// <summary>風が吹いていく向き（度）。0 = +Z 方向、90 = +X 方向。</summary>
	float headingDeg = 0.0f;    // 風が吹いていく向き（0 = +Z、90 = +X）
	/// <summary>突風の強さ（0〜1）。基本の風に対する、強弱の割合。0 = 一定の風。</summary>
	float gust = 0.3f;          // 突風の強さ（0〜1。基本の風に対する割合）

	/// <summary>時間を進める（突風の変化に使う）。毎フレーム 1 回、Game が呼ぶ。</summary>
	/// <param name="dt">経過秒。</param>
	void Update(float dt) { m_time += dt; }

	// 基本の風の向き（水平。突風・高さの影響なし）。雲を流すのに使う
	/// <summary>基本の風の速度（水平だけ。突風・高さの影響なし）。雲を流すのに使う。</summary>
	/// <param name="outX">風の X 方向の速さ（出力）。</param>
	/// <param name="outZ">風の Z 方向の速さ（出力）。</param>
	void BaseVelocity(float& outX, float& outZ) const;

	// 位置 (x, y, z) での風の速度。突風と高さの影響あり
	/// <summary>ある位置での風の速度。高いほど強く（地面近く 0.6 倍 → 高度 12000 m で 1.2 倍）、突風は場所ごとにずれる。</summary>
	/// <param name="x">位置の X。</param>
	/// <param name="y">位置の Y（高さ）。</param>
	/// <param name="z">位置の Z。</param>
	/// <param name="outX">風の X 方向の速さ（出力）。</param>
	/// <param name="outY">風の上下方向の速さ（出力。小さな乱れ）。</param>
	/// <param name="outZ">風の Z 方向の速さ（出力）。</param>
	/// <example>
	/// float wx, wy, wz;
	/// WindField::Get().VelocityAt(pos.x, pos.y, pos.z, wx, wy, wz);
	/// pos.x += wx * dt;  pos.z += wz * dt;
	/// </example>
	void VelocityAt(float x, float y, float z, float& outX, float& outY, float& outZ) const;

private:
	WindField() {}
	float m_time = 0.0f;
};
