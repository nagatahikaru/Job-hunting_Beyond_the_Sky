#pragma once
#include <vector>
#include "MissionTable.h"

/// <summary>
/// ミッションごとのベストタイム（クリアした時間の、いちばん速いもの）。GameSettings と同じく、ClearRecords::Get() でどこからでも使う。
/// 実行フォルダの clear_records.txt に保存する。1 行が 1 ミッション：「種類の番号 ミッションの番号 秒」。
/// 勝ったときだけ Submit する（負けた時間は記録しない）。
/// </summary>
/// <example>
/// float best;
/// if (ClearRecords::Get().Find(category, index, best)) { /* best 秒を出す */ }
/// const bool isNew = ClearRecords::Get().Submit(category, index, time);   // 速ければ書き換えて保存
/// </example>
class ClearRecords
{
public:
	/// <summary>記録の置き場（初めて呼んだときに、ファイルから読む）。</summary>
	static ClearRecords& Get();

	/// <summary>ベストタイムを探す。</summary>
	/// <returns>記録があれば true（sec に秒が入る）。</returns>
	bool Find(MissionCategory category, int index, float& sec) const;
	/// <summary>クリアした時間を出す。いまの記録より速ければ（または記録が無ければ）書き換えて、ファイルに保存する。</summary>
	/// <returns>記録を更新したら true。</returns>
	bool Submit(MissionCategory category, int index, float sec);

private:
	struct Entry
	{
		int category = 0;
		int index = 0;
		float sec = 0.0f;
	};

	void Load();
	void Save() const;
	Entry* FindEntry(MissionCategory category, int index);
	static const char* FILE_NAME() { return "clear_records.txt"; }

	std::vector<Entry> m_entries;
};
