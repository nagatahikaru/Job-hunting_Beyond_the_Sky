#include "stdafx.h"
#include "FrameProfiler.h"
#include <cstdio>

namespace {
	const bool ENABLED = false;                         // 計測するときだけ true にする（false の間は何も測らず、ログも出さない）
	const double REPORT_SEC = 1.0;                      // 何秒ごとに 1 行出すか
	const char* const LOG_FILE = "profile_log.txt";     // 実行フォルダに書く（起動するたびに書き直す）

	// 区間の名前（FrameProfiler.h の prof::Id と同じ順番）
	const char* const NAMES[] = {
		"Update", "Render", "Engine", "ImGui", "Present",
		"Particles", "Sound", "Terrain", "Hud", "Minimap", "OtherUI",
		"Visual", "Clouds", "Aircraft", "Missile",
		"EngShadow", "EngOpaque", "EngTrans", "EngPost", "EngUI",
		"UiHud", "UiMinimap", "UiGuide", "UiAltimeter", "UiTimer", "UiRadio", "UiTutorial",
	};
	const int COUNT = static_cast<int>(prof::Id::Count);
	static_assert(sizeof(NAMES) / sizeof(NAMES[0]) == static_cast<size_t>(prof::Id::Count), "NAMES と prof::Id の数がそろっていない");

	long long s_total[COUNT] = {};   // 区間ごとの、今の 1 秒ぶんの合計
	long long s_reportStart = 0;     // 今の 1 秒を数え始めた時刻（0 = まだ）
	int s_frames = 0;                // 今の 1 秒のフレーム数
	bool s_firstWrite = true;        // 起動して最初の書き込みか（最初はファイルを作り直す）
	long long s_draws[5] = {};       // 描いた数の合計（影・不透明・半透明・半透明のインスタンス・UI）
	const int UI_FIRST = static_cast<int>(prof::Id::UiHud);                // UI の区間の始まり（UI は表の最後にまとめて置く）
	const int UI_COUNT = static_cast<int>(prof::Id::Count) - UI_FIRST;     // UI の区間の数
	long long s_ui[UI_COUNT][4] = {};   // UI ごとの合計（文字の部品・字（影は 5 倍）・四角と画像・まとめ描き）

	double TicksPerSec()
	{
		static long long freq = 0;
		if (freq == 0) {
			LARGE_INTEGER f;
			QueryPerformanceFrequency(&f);
			freq = f.QuadPart;
		}
		return static_cast<double>(freq);
	}

	// 1 秒ぶんを、重い順に 1 行にして出す
	void Report(double sec)
	{
		int order[COUNT];
		for (int i = 0; i < COUNT; i++) order[i] = i;
		for (int i = 1; i < COUNT; i++) {           // 時間の長い順に並べる（数が少ないので、挿入ソート）
			const int v = order[i];
			int j = i - 1;
			while (j >= 0 && s_total[order[j]] < s_total[v]) { order[j + 1] = order[j]; j--; }
			order[j + 1] = v;
		}

		char line[1536];
		int n = sprintf_s(line, "[Prof] FPS %.1f  frame %.1fms |", s_frames / sec, sec * 1000.0 / s_frames);
		for (int k = 0; k < COUNT && n > 0; k++) {
			const int i = order[k];
			if (s_total[i] == 0) continue;           // 今の画面で通らなかった区間は出さない
			const double ms = s_total[i] * 1000.0 / TicksPerSec() / s_frames;   // 1 フレームあたりの平均
			const int w = _snprintf_s(line + n, sizeof(line) - n, _TRUNCATE, " %s %.2f", NAMES[i], ms);
			n = (w < 0) ? -1 : n + w;
		}
		strcat_s(line, "\n");
		const double f = static_cast<double>(s_frames);
		const size_t len = strlen(line);
		_snprintf_s(line + len, sizeof(line) - len, _TRUNCATE, "[Prof] draws: shadow %.0f  opaque %.0f  trans %.0f (inst %.0f)  ui %.0f\n",
			s_draws[0] / f, s_draws[1] / f, s_draws[2] / f, s_draws[3] / f, s_draws[4] / f);   // 1 フレームあたりの平均
		{   // UI ごとの、描いた数の平均（その 1 秒に描いた UI だけ）
			size_t at = strlen(line);
			_snprintf_s(line + at, sizeof(line) - at, _TRUNCATE, "[Prof] ui:");
			for (int u = 0; u < UI_COUNT; u++) {
				if (s_total[UI_FIRST + u] == 0) continue;
				at = strlen(line);
				_snprintf_s(line + at, sizeof(line) - at, _TRUNCATE, " | %s txt %.0f ch %.0f rect %.0f batch %.0f",
					NAMES[UI_FIRST + u] + 2, s_ui[u][0] / f, s_ui[u][1] / f, s_ui[u][2] / f, s_ui[u][3] / f);   // + 2 で「Ui」を外す
			}
			at = strlen(line);
			_snprintf_s(line + at, sizeof(line) - at, _TRUNCATE, "\n");
		}

		OutputDebugStringA(line);
		FILE* fp = nullptr;
		if (fopen_s(&fp, LOG_FILE, s_firstWrite ? "w" : "a") == 0 && fp != nullptr) {
			fputs(line, fp);
			fclose(fp);
		}
		s_firstWrite = false;
	}
}

long long prof::Now()
{
	if (!ENABLED) return 0;
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return t.QuadPart;
}

void prof::Add(Id id, long long ticks)
{
	if (!ENABLED) return;
	s_total[static_cast<int>(id)] += ticks;
}

void prof::EndFrame()
{
	if (!ENABLED) return;
	const long long now = Now();
	if (s_reportStart == 0) {                        // 最初の 1 回：数え始める（それまでの分は捨てる）
		for (long long& t : s_total) t = 0;
		for (long long& d : s_draws) d = 0;
		for (auto& r : s_ui) for (long long& v : r) v = 0;
		s_reportStart = now;
		return;
	}
	s_frames++;
	const double sec = (now - s_reportStart) / TicksPerSec();
	if (sec < REPORT_SEC) return;

	Report(sec);
	for (long long& t : s_total) t = 0;
	for (long long& d : s_draws) d = 0;
	for (auto& r : s_ui) for (long long& v : r) v = 0;
	s_frames = 0;
	s_reportStart = now;
}

void prof::AddRenderStats()
{
	if (!ENABLED) return;
	const RenderStats& s = RenderingEngine::GetInstance().GetStats();
	Add(Id::EngShadow, s.ticks[RenderStats::Shadow]);
	Add(Id::EngOpaque, s.ticks[RenderStats::Opaque]);
	Add(Id::EngTrans, s.ticks[RenderStats::Trans]);
	Add(Id::EngPost, s.ticks[RenderStats::Post]);
	Add(Id::EngUI, s.ticks[RenderStats::UI]);
	s_draws[0] += s.shadowCasters;
	s_draws[1] += s.models;
	s_draws[2] += s.transModels;
	s_draws[3] += s.transInstances;
	s_draws[4] += s.uiDraws;
}

void prof::AddUICounts(Id id, long long ticks, int texts, int chars, int others, int batches)
{
	if (!ENABLED) return;
	const int u = static_cast<int>(id) - UI_FIRST;
	if (u < 0 || u >= UI_COUNT) return;   // UI の区間でなければ、数えない
	Add(id, ticks);
	s_ui[u][0] += texts;
	s_ui[u][1] += chars;
	s_ui[u][2] += others;
	s_ui[u][3] += batches;
}
