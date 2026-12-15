#include "stdafx.h"
#include "TimeText.h"
#include <cwchar>

namespace {
	const int MAX_CENTI = 99 * 6000 + 59 * 100 + 99;   // 99:59.99（これより長い時間は、ここで止める）
}

void ui::FormatTime(float sec, wchar_t* buf, size_t count)
{
	int centi = static_cast<int>((sec > 0.0f ? sec : 0.0f) * 100.0f);   // 百分の一秒にそろえて、切り捨てる
	if (centi > MAX_CENTI) centi = MAX_CENTI;
	swprintf_s(buf, count, L"%02d:%02d.%02d", centi / 6000, (centi / 100) % 60, centi % 100);
}
