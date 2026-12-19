#pragma once

/// <summary>
/// 海の波の、傾きと高さ。sea.fx の SampleWaves と同じ波の表・同じ式を、C++ で計算する。
/// 海のモデルは平らな板で、波は光の当たり方だけで見せている。浮かぶ物を、見えている波に合わせて揺らすのに使う。
/// （sea.fx の波の表を変えたら、SeaWave.cpp も同じに変える）
/// </summary>
namespace seawave
{
	struct Sample
	{
		float slopeX = 0.0f, slopeZ = 0.0f;   // 傾き（x・z に 1 m 進むと上がる高さ）
		float bob = 0.0f;                     // 上下（m）。板は平らなので、短い波（110 m 以下）の分だけ
	};
	/// <param name="x">ワールドの x。</param>
	/// <param name="z">ワールドの z。</param>
	/// <param name="time">波の時間（SceneLight の LightData::time）。</param>
	Sample At(float x, float z, float time);
}
