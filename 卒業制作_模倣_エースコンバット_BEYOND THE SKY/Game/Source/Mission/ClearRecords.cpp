#include "stdafx.h"
#include "ClearRecords.h"
#include <cstdio>

ClearRecords& ClearRecords::Get()
{
	static ClearRecords instance;
	static bool loaded = false;
	if (!loaded) { instance.Load(); loaded = true; }   // 初めての 1 回だけ読む
	return instance;
}

bool ClearRecords::Find(MissionCategory category, int index, float& sec) const
{
	for (const Entry& e : m_entries) {
		if (e.category == static_cast<int>(category) && e.index == index) { sec = e.sec; return true; }
	}
	return false;
}

bool ClearRecords::Submit(MissionCategory category, int index, float sec)
{
	Entry* e = FindEntry(category, index);
	if (e != nullptr && e->sec <= sec) return false;   // いまの記録のほうが速い（同じでも更新しない）
	if (e != nullptr) {
		e->sec = sec;
	}
	else {
		Entry n;
		n.category = static_cast<int>(category);
		n.index = index;
		n.sec = sec;
		m_entries.push_back(n);
	}
	Save();
	return true;
}

ClearRecords::Entry* ClearRecords::FindEntry(MissionCategory category, int index)
{
	for (Entry& e : m_entries) {
		if (e.category == static_cast<int>(category) && e.index == index) return &e;
	}
	return nullptr;
}

void ClearRecords::Load()
{
	FILE* fp = nullptr;
	if (fopen_s(&fp, FILE_NAME(), "r") != 0 || fp == nullptr) return;   // 無ければ、記録なし
	Entry e;
	while (fscanf_s(fp, "%d %d %f", &e.category, &e.index, &e.sec) == 3) {
		if (e.sec > 0.0f) m_entries.push_back(e);   // 壊れた行（0 以下の時間）は読み飛ばす
	}
	fclose(fp);
}

void ClearRecords::Save() const
{
	FILE* fp = nullptr;
	if (fopen_s(&fp, FILE_NAME(), "w") != 0 || fp == nullptr) return;
	for (const Entry& e : m_entries) fprintf(fp, "%d %d %.3f\n", e.category, e.index, e.sec);
	fclose(fp);
}
