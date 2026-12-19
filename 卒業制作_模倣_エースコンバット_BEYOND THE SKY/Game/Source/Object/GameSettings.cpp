#include "stdafx.h"
#include "GameSettings.h"
#include <cstdio>
#include <cstring>

GameSettings& GameSettings::Get()
{
	static GameSettings instance;
	return instance;
}

void GameSettings::Load()
{
	FILE* fp = nullptr;
	if (fopen_s(&fp, FILE_NAME(), "r") != 0 || fp == nullptr) return;   // 無ければ、初期値のまま

	// 1 行 = 「名前=値」。知らない名前の行は読み飛ばす（項目が増えても、古いファイルを読める）
	char key[64];
	int value = 0;
	while (fscanf_s(fp, " %63[^=]=%d", key, static_cast<unsigned>(sizeof(key)), &value) == 2) {
		if (strcmp(key, "showControlGuide") == 0)       showControlGuide = (value != 0);
		else if (strcmp(key, "showDamageNumbers") == 0) showDamageNumbers = (value != 0);
		else if (strcmp(key, "showButtonIcons") == 0)   showButtonIcons = (value != 0);
		else if (strcmp(key, "takeoffScene") == 0)      takeoffScene = (value != 0);
		else if (strcmp(key, "specialWeapon") == 0)     specialWeapon = (value >= 1 && value <= 3) ? value : 1;
		else if (strcmp(key, "difficulty") == 0)        difficulty = (value == DIFFICULTY_EASY) ? DIFFICULTY_EASY : DIFFICULTY_HARD;
		else if (strcmp(key, "language") == 0)          language = (value == LANGUAGE_EN) ? LANGUAGE_EN : LANGUAGE_JA;
		else if (strcmp(key, "credits") == 0)          credits = (value > 0) ? value : 0;
		else if (strncmp(key, "upgrade", 7) == 0) {
			const int i = key[7] - '0';
			if (i >= 0 && i < UPGRADE_COUNT) upgrade[i] = (value < 0) ? 0 : (value > UPGRADE_MAX ? UPGRADE_MAX : value);
		}
	}
	fclose(fp);
}

void GameSettings::Save() const
{
	FILE* fp = nullptr;
	if (fopen_s(&fp, FILE_NAME(), "w") != 0 || fp == nullptr) return;
	fprintf(fp, "showControlGuide=%d\n", showControlGuide ? 1 : 0);
	fprintf(fp, "showDamageNumbers=%d\n", showDamageNumbers ? 1 : 0);
	fprintf(fp, "difficulty=%d\n", difficulty);
	fprintf(fp, "showButtonIcons=%d\n", showButtonIcons ? 1 : 0);
	fprintf(fp, "takeoffScene=%d\n", takeoffScene ? 1 : 0);
	fprintf(fp, "specialWeapon=%d\n", specialWeapon);
	fprintf(fp, "language=%d\n", language);
	fprintf(fp, "credits=%d\n", credits);
	for (int i = 0; i < UPGRADE_COUNT; i++) fprintf(fp, "upgrade%d=%d\n", i, upgrade[i]);
	fclose(fp);
}
