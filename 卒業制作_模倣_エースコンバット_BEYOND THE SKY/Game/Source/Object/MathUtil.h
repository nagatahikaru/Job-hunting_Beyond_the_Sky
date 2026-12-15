#pragma once

namespace util {
	//値を指定した範囲にクランプする
	//指定値＝v, 下限値＝lo, 上限値＝hi
	inline float ClampFloat(float v, float lo, float hi)
	{
		// lo <= v <= hi のときは v を返す
		// v < lo のときは lo を返す
		// v > hi のときは hi を返す
		//？は三項演算子で、条件式 ? 式1 : 式2 の形で使われます。条件式が true の場合は式1が評価され、false の場合は式2が評価されます。
		//:は三項演算子の else 部分を示す記号で、条件式が false の場合に評価される式を指定します。
		return v < lo ? lo : (v > hi ? hi : v);
	}
}