#pragma once
#include <cmath>

// 時刻（0〜24）から、空の色・太陽の向き・光の色・環境光を決める。
// 「キーフレームの間を線形補間する」だけの、軽い計算。あとで雲の量や天候で色を変えるときも、
// ここに「天候による補正」を足していく。
namespace weather
{
	struct SkyState
	{
		Vector3 skyColor;     // 空の色（霧の色と同じにする）
		Vector3 lightDir;     // 光が進む向き（太陽 → 地面）
		Vector3 sunColor;     // 太陽（夜は月）の光の色
		Vector3 ambient;      // 環境光
	};

	namespace detail
	{
		struct Key { float hour; float r, g, b; };

		Vector3 Sample(const Key* keys, int n, float hour);
	}

	// 3枚のキューブマップ（昼・朝焼け/夕焼け・夜）を混ぜる割合（足して 1）
	struct SkyWeights { float day = 1.0f; float sunrise = 0.0f; float night = 0.0f; };

	SkyWeights EvaluateSkyWeights(float hour);

	SkyState EvaluateSky(float hour);
}
