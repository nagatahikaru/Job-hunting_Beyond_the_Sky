#include "stdafx.h"
#include "SoundManager.h"
#include <cmath>
#include <algorithm>
#include <fstream>
#include <string>

SoundManager& SoundManager::Get()
{
	SoundManager*& p = Instance();
	if (!p) {
		p = NewGO<SoundManager>(0, "soundManager");
		p->Setup();
	}
	return *p;
}

void SoundManager::PlayBgm(snd::Id id, float fadeSec)
{
	const int i = static_cast<int>(id);
	if (m_bgm && m_bgmId == id) return;
	StopBgm(fadeSec);
	if (!m_loaded[i]) return;
	SoundSource* s = NewGO<SoundSource>(0, "sound");
	s->Init(i, false);
	s->SetVolume(0.0f);
	s->Play(true);
	m_bgm = s;
	m_bgmId = id;
	m_bgmLevel = 0.0f;
	m_bgmFadeInRate = 1.0f / (std::max)(fadeSec, 0.01f);
}

void SoundManager::StopBgm(float fadeSec)
{
	if (!m_bgm) return;
	FadeOut f;
	f.src = m_bgm;
	f.id = m_bgmId;
	f.level = m_bgmLevel;
	f.rate = 1.0f / (std::max)(fadeSec, 0.01f);
	m_fading.push_back(f);
	m_bgm = nullptr;
}

void SoundManager::PlaySE(snd::Id id, float volume, float pitch)
{
	const int i = static_cast<int>(id);
	if (!m_loaded[i]) return;
	if (m_paused && !PauseAudible(id)) return;      // ポーズ中は、ポーズ用の音・選択音・決定音だけ鳴らす
	if (m_time - m_lastPlay[i] < MIN_INTERVAL) return;
	m_lastPlay[i] = m_time;
	SoundSource* s = NewGO<SoundSource>(0, "sound");
	s->Init(i, false);
	s->SetVolume(Gain(id) * volume);
	if (pitch != 1.0f) s->SetFrequencyRatio(pitch);
	s->Play(false);
	if (TableData()[i].category == snd::Category::Voice) {   // 無線の声：鳴っている間、BGM とループの音を下げる
		m_duckUntil = (std::max)(m_duckUntil, m_time + m_seconds[i]);
	}
}

void SoundManager::PlaySE3D(snd::Id id, const Vector3& pos, float volume, float maxDistance, float pitch)
{
	const float REF = 300.0f;    // この距離までは、減らさない
	const float d = (pos - m_listenerPos).Length();
	if (d >= maxDistance) return;
	float t = 1.0f;
	if (d > REF) {
		t = 1.0f - (d - REF) / (maxDistance - REF);
		t *= t;                  // 近いうちは大きく、遠くで急に小さくなる
	}
	if (t < 0.01f) return;
	PlaySE(id, volume * t, pitch);
}

void SoundManager::SetListener(const Vector3& pos, const Vector3& target)
{
	m_listenerPos = pos;
	Vector3 front = target - pos;
	if (front.Length() > 0.0001f) front.Normalize();
	else front = Vector3(0.0f, 0.0f, 1.0f);
	g_soundEngine->SetListenerPosition(pos);
	g_soundEngine->SetListenerFront(front);
	g_soundEngine->SetListenerUp(Vector3(0.0f, 1.0f, 0.0f));
}

void SoundManager::SetWeather(float wind01, float rain01)
{
	StartLoop(m_loops[LOOP_WIND], snd::Id::LoopWind);
	StartLoop(m_loops[LOOP_RAIN], snd::Id::LoopRain);
	m_loops[LOOP_WIND].target = 0.15f + 0.85f * Clamp01(wind01);
	m_loops[LOOP_RAIN].target = Clamp01(rain01);
}

void SoundManager::SetEngine(bool active, float speed01, float boost01)
{
	Loop& e = m_loops[LOOP_ENGINE];
	if (active) StartLoop(e, snd::Id::LoopEngine);
	const float boost = Clamp01(boost01);
	e.target = active ? (std::min)(1.0f, 0.4f + 0.6f * Clamp01(speed01) + 0.25f * boost) : 0.0f;   // 全開の間は、ひときわ大きく
	e.freq = 0.8f + 0.6f * Clamp01(speed01) + 0.15f * boost;                                         // 少し高く（うなりが上がる）
}

void SoundManager::SetLockState(float progress, bool locked)
{
	if (locked) {
		if (!m_wasLocked) {
			PlaySE(snd::Id::SeLockDone);
			m_nextBeep = m_time + 0.3f;
		}
		else if (m_time >= m_nextBeep) {
			PlaySE(snd::Id::SeLockBeep);
			m_nextBeep = m_time + 0.15f;
		}
	}
	else if (progress > 0.0f && m_time >= m_nextBeep) {
		PlaySE(snd::Id::SeLockTone);
		m_nextBeep = m_time + 0.5f - 0.3f * Clamp01(progress);   // 進むほど、間隔が短い
	}
	m_wasLocked = locked;
}

void SoundManager::SetIcingStage(int stage)
{
	if (stage > m_icingStage) PlaySE(snd::Id::SeWarning);
	m_icingStage = stage;
}

void SoundManager::SetPaused(bool paused)
{
	m_paused = paused;
	if (paused) {
		// すでに鳴っている音を、いったん 0 にする（BGM・ループ音は、Update が毎フレーム Gain で決め直す）
		QueryGOs<SoundSource>("sound", [](SoundSource* s) {
			s->SetVolume(0.0f);
			return true;
		});
	}
}

void SoundManager::StopLoops()
{
	for (Loop& l : m_loops) {
		if (l.src) { l.src->Stop(); DeleteGO(l.src); l.src = nullptr; }
		l.level = 0.0f;
		l.target = 0.0f;
	}
}

void SoundManager::ResetState()
{
	m_wasLocked = false;
	m_icingStage = 0;
	m_nextBeep = 0.0f;
}

void SoundManager::SaveSettings() const
{
	std::ofstream f(SETTINGS_FILE_NAME());
	if (!f.good()) return;
	f << m_master << " " << m_catVolume[0] << " " << m_catVolume[1] << " " << m_catVolume[2] << "\n";
}

void SoundManager::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	const float duckTarget = (m_time < m_duckUntil) ? DUCK_LEVEL : 1.0f;
	if (m_duck < duckTarget) m_duck = (std::min)(duckTarget, m_duck + DUCK_SPEED * dt);
	else                     m_duck = (std::max)(duckTarget, m_duck - DUCK_SPEED * dt);

	// 流れているBGM：フェードイン
	if (m_bgm) {
		m_bgmLevel = (std::min)(1.0f, m_bgmLevel + m_bgmFadeInRate * dt);
		m_bgm->SetVolume(Gain(m_bgmId) * m_bgmLevel * m_duck);
	}
	// フェードアウト中のBGM：音量を下げて、0 になったら消す
	for (size_t k = 0; k < m_fading.size();) {
		FadeOut& f = m_fading[k];
		f.level -= f.rate * dt;
		if (f.level <= 0.0f) {
			f.src->Stop();
			DeleteGO(f.src);
			m_fading.erase(m_fading.begin() + k);
		}
		else {
			f.src->SetVolume(Gain(f.id) * f.level * m_duck);
			++k;
		}
	}
	// ループ音：目標の音量へ、なめらかに近づける
	for (Loop& l : m_loops) {
		if (!l.src) continue;
		const float step = 1.5f * dt;
		if (l.level < l.target) l.level = (std::min)(l.target, l.level + step);
		else                    l.level = (std::max)(l.target, l.level - step);
		l.src->SetVolume(Gain(l.id) * l.level * m_duck);
		l.src->SetFrequencyRatio(l.freq);
	}
}

const SoundManager::Entry* SoundManager::TableData()
{
	using snd::Category;
	static const Entry t[] = {
		{ "Assets/sound/bgm_title.wav",   Category::Bgm,     0.8f },   // BgmTitle
		{ "Assets/sound/bgm_battle.wav",  Category::Bgm,     0.8f },   // BgmBattle
		{ "Assets/sound/bgm_win.wav",     Category::Bgm,     0.9f },   // BgmWin
		{ "Assets/sound/bgm_lose.wav",    Category::Bgm,     0.9f },   // BgmLose
		{ "Assets/sound/bgm_menu.wav",    Category::Bgm,     1.0f },   // BgmMenu（元の音が少し小さいので、補正は 1.0）
		{ "Assets/sound/bgm_briefing.wav",Category::Bgm,     0.7f },   // BgmBriefing
		{ "Assets/sound/bgm_sortie.wav",  Category::Bgm,     0.85f },  // BgmSortie
		{ "Assets/sound/bgm_crisis.wav",  Category::Bgm,     0.75f },  // BgmCrisis
		{ "Assets/sound/bgm_settings.wav",Category::Bgm,     0.8f },   // BgmSettings（音量調節。Tools/make_bgm.ps1 で作った静かな曲）
		{ "Assets/sound/se_decide.wav",   Category::Se,      0.8f },   // SeDecide
		{ "Assets/sound/se_launch.wav",   Category::Se,      0.9f },   // SeMissileLaunch
		{ "Assets/sound/se_explosion.wav",Category::Se,      1.0f },   // SeExplosion
		{ "Assets/sound/se_hit.wav",      Category::Se,      0.9f },   // SeHit
		{ "Assets/sound/se_lock_tone.wav",Category::Se,      0.6f },   // SeLockTone
		{ "Assets/sound/se_lock_beep.wav",Category::Se,      0.6f },   // SeLockBeep
		{ "Assets/sound/se_lock_done.wav",Category::Se,      0.8f },   // SeLockDone
		{ "Assets/sound/se_warning.wav",  Category::Se,      0.8f },   // SeWarning
		{ "Assets/sound/se_thunder.wav",  Category::Se,      1.0f },   // SeThunder
		{ "Assets/sound/se_pause.wav",    Category::Se,      0.8f },   // SePause
		{ "Assets/sound/se_cursor.wav",   Category::Se,      0.7f },   // SeCursor
		{ "Assets/sound/se_gun.wav",      Category::Se,      0.55f },  // SeGun（自作の合成音。速く何度も鳴るので、少し小さめ）
		{ "Assets/sound/amb_wind.wav",    Category::Se,      0.8f },   // LoopWind（風・雨・エンジンは、効果音の音量で変わる）
		{ "Assets/sound/amb_rain.wav",    Category::Se,      0.8f },   // LoopRain
		{ "Assets/sound/amb_engine.wav",  Category::Se,      0.6f },   // LoopEngine
		{ "Assets/sound/voice_start.wav",      Category::Voice, 1.6f },   // VoiceStart
		{ "Assets/sound/voice_contact.wav",    Category::Voice, 1.6f },   // VoiceContact
		{ "Assets/sound/voice_lastone.wav",    Category::Voice, 1.6f },   // VoiceLastOne
		{ "Assets/sound/voice_timelow.wav",    Category::Voice, 1.6f },   // VoiceTimeLow
		{ "Assets/sound/voice_complete.wav",   Category::Voice, 1.6f },   // VoiceComplete
		{ "Assets/sound/voice_lowhp_cmd.wav",  Category::Voice, 1.6f },   // VoiceLowHpCmd
		{ "Assets/sound/voice_missile_cmd.wav",Category::Voice, 1.6f },   // VoiceMissileCmd
		{ "Assets/sound/voice_missile.wav",    Category::Voice, 1.6f },   // VoiceMissile
		{ "Assets/sound/voice_hit.wav",        Category::Voice, 1.6f },   // VoiceHit
		{ "Assets/sound/voice_kill.wav",       Category::Voice, 1.6f },   // VoiceKill
		{ "Assets/sound/voice_allykill.wav",   Category::Voice, 1.6f },   // VoiceAllyKill
		{ "Assets/sound/voice_engage.wav",     Category::Voice, 1.6f },   // VoiceEngage
		{ "Assets/sound/voice_lowhp.wav",      Category::Voice, 1.6f },   // VoiceLowHp
		{ "Assets/sound/voice_area_warn.wav",  Category::Voice, 1.6f },   // VoiceAreaWarn
		{ "Assets/sound/voice_area_out.wav",   Category::Voice, 1.6f },   // VoiceAreaOut
		{ "Assets/sound/voice_area_fail.wav",  Category::Voice, 1.6f },   // VoiceAreaFail
		{ "Assets/sound/voice_tower_taxi.wav",  Category::Voice, 1.6f },   // VoiceTowerTaxi
		{ "Assets/sound/voice_tower_clear.wav", Category::Voice, 1.6f },   // VoiceTowerClear
		{ "Assets/sound/voice_tower_rotate.wav",Category::Voice, 1.6f },   // VoiceTowerRotate
		{ "Assets/sound/voice_tower_go.wav",    Category::Voice, 1.6f },   // VoiceTowerGo
		{ "Assets/sound/voice_tower_home.wav",  Category::Voice, 1.6f },   // VoiceTowerHome
		{ "Assets/sound/voice_last_down.wav",   Category::Voice, 1.6f },   // VoiceLastDown
	};
	return t;
}

void SoundManager::Setup()
{
	for (int i = 0; i < static_cast<int>(snd::Id::COUNT); i++) {
		m_lastPlay[i] = -1.0f;
		m_loaded[i] = false;
		m_seconds[i] = 0.0f;
		const char* path = TableData()[i].path;
		std::ifstream f(path, std::ios::binary);
		if (!f.good()) {
			std::string msg = std::string("[Sound] not found: ") + path + "\n";
			OutputDebugStringA(msg.c_str());
			continue;
		}
		{
			// 長さ（秒）：(ファイルの大きさ − ヘッダ) ÷ 1 秒のバイト数。ヘッダの細かい違いは、声の長さには十分小さい
			unsigned int byteRate = 0;
			f.seekg(28);
			f.read(reinterpret_cast<char*>(&byteRate), 4);
			f.seekg(0, std::ios::end);
			const std::streamoff size = f.tellg();
			if (byteRate > 0 && size > 44) m_seconds[i] = static_cast<float>(size - 44) / static_cast<float>(byteRate);
		}
		f.close();
		g_soundEngine->ResistWaveFileBank(i, path);
		m_loaded[i] = (g_soundEngine->GetWaveFileBank().FindWaveFile(i) != nullptr);
	}
	LoadSettings();
}

void SoundManager::LoadSettings()
{
	std::ifstream f(SETTINGS_FILE_NAME());
	float v[4];
	if (f >> v[0] >> v[1] >> v[2] >> v[3]) {
		m_master = Clamp01(v[0]);
		for (int i = 0; i < 3; i++) m_catVolume[i] = Clamp01(v[i + 1]);
	}
}

float SoundManager::Gain(snd::Id id) const
{
	if (m_paused && !PauseAudible(id)) return 0.0f;      // ポーズ中は、ポーズ用の音以外を消す
	const Entry& e = TableData()[static_cast<int>(id)];
	return m_master * m_catVolume[static_cast<int>(e.category)] * e.baseVolume;
}

void SoundManager::StartLoop(Loop& l, snd::Id id)
{
	const int i = static_cast<int>(id);
	if (l.src || !m_loaded[i]) return;
	SoundSource* s = NewGO<SoundSource>(0, "sound");
	s->Init(i, false);
	s->SetVolume(0.0f);
	s->Play(true);
	l.src = s;
	l.id = id;
	l.level = 0.0f;
}
