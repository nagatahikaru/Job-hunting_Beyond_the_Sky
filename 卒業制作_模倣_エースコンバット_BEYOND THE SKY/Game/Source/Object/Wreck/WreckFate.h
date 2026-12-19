#pragma once

/// <summary>残骸の最期がどうなったか。自機のとき、リザルトの背景を選ぶのに使う。</summary>
enum class WreckFate
{
	None,       // まだ決まっていない
	Exploded,   // 空中で爆散した
	FellLand,   // 陸に落ちた
	FellSea,    // 海に落ちた
};
