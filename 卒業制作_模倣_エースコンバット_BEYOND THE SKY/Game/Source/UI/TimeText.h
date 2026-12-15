#pragma once
#include <cstddef>

namespace ui
{
	/// <summary>秒を「分:秒.百分の一秒」（例 01:23.45）の文字にする。99:59.99 で止まる。HUD・リザルト・ミッション選択で使う。</summary>
	/// <param name="sec">秒。負の値は 0 として扱う。</param>
	/// <param name="buf">書き込む先。</param>
	/// <param name="count">buf の文字数。</param>
	void FormatTime(float sec, wchar_t* buf, size_t count);
}
