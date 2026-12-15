#pragma once

/// <summary>
/// 攻略のコツ（作業表 No.13）。ロード画面（ブリーフィング）とポーズ画面に、1 つずつ出す。
/// コツを足すときは、Tips.cpp の表に 1 行足すだけ。
/// </summary>
/// <example>
/// ui::AddLabel(m_ui, tips::Random(), 0.0f, -380.0f, 0.7f, pale, true);
/// </example>
namespace tips
{
	/// <summary>表から 1 つ選んで返す（呼ぶたびに変わる。同じものが 2 回続かない）。</summary>
	const wchar_t* Random();
}
