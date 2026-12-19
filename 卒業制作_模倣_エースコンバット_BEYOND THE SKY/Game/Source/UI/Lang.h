#pragma once
#include "../Object/GameSettings.h"

/// <summary>
/// 言語の切り替え（作業表 No.23）。日本語と英語を、使う所に 2 つ並べて書き、いまの言語のほうを使う。
///   例：text->SetText(lang::T(L"BACK TO STAGE", L"戦闘に戻る"));
/// 表にまとめず、その場に並べるのは、どの英語にどの日本語が対応しているかを、読む人がすぐ分かるようにするため。
/// ゲーム名・計器の略語（SPD・ALT・LOCK など）・武器名（MSL など）・ボタン名は、どちらの言語でも英語のまま使い、ここを通さない。
/// 言語は GameSettings::language に入っていて、ポーズメニューとタイトルの VOLUME で切り替える。
/// </summary>
namespace lang
{
	/// <summary>いまの言語が日本語か。</summary>
	inline bool IsJa() { return GameSettings::Get().language == GameSettings::LANGUAGE_JA; }

	/// <summary>いまの言語のほうの文字を返す（en = 英語、ja = 日本語）。</summary>
	inline const wchar_t* T(const wchar_t* en, const wchar_t* ja) { return IsJa() ? ja : en; }
}
