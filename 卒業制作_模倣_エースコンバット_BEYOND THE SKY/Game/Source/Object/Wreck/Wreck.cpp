#include "stdafx.h"
#include "Wreck.h"
#include <cmath>
#include <algorithm>
#include <string>
#include "../PauseFlag.h"
#include "../ModelProfile.h"
#include "../Actor/ShipHull.h"
#include "../Terrain/GroundField.h"
#include "../../SoundManager/SoundManager.h"

namespace {
	const char* const OBJECT_NAME = "wreck";
	const char* const SHIP_MODEL = "Assets/modelData/ship.tkm";

	// 部品のモデルの名前と、機体の中心から見た部品の中心（m。モデルを作る道具 make_base_wreck.ps1 が出した値）
	struct PartDef { const char* name; float x, y, z; };
	const PartDef PARTS[] = {
		{ "nose",   -0.09f,  0.26f,  5.44f },
		{ "tail",    0.00f, -0.08f, -4.04f },
		{ "wing_r",  4.15f, -0.13f, -1.67f },
		{ "wing_l", -4.15f, -0.14f, -1.84f },
		{ "fin_r",   1.57f,  1.79f, -6.68f },
		{ "fin_l",  -1.57f,  1.79f, -6.68f },
		{ "shard",   0.00f,  0.00f,  0.00f },   // 小さな破片（何枚も出す）
	};

	// ---- 落ち方 ----
	const float GRAVITY = 16.0f;            // 落ちる加速（m/s²。本物の 9.8 より強くして、待たせない）
	const float FORWARD_DRAG = 0.10f;       // 1 秒に、前への速さがこの割合だけ落ちる
	const float FALL_SPEED_MAX = 190.0f;    // 落ちる速さの上限（m/s）
	const float ROLL_START = 60.0f;         // 翼がもげた直後の回る速さ（度/秒）
	const float ROLL_ACCEL = 130.0f;        // 1 秒ごとに、これだけ速く回るようになる
	const float ROLL_MAX = 330.0f;
	const float BURN_ROLL = 35.0f;          // 燃えて落ちるときの、ゆっくりした回り
	const float NOSE_FOLLOW = 0.9f;         // 機首が、落ちていく向きへ向く速さ
	const float BURN_TIME_MIN = 2.0f, BURN_TIME_MAX = 3.2f;   // 燃え始めてから、空中で爆発するまでの秒
	const float GROUND_MARGIN = 2.0f;       // 地面からこの高さで、落ちたことにする
	const float NEAR_GROUND_HEIGHT = 230.0f;   // JumpNearGround で移す高さ
	const float NEAR_GROUND_SLOW = 0.3f;    // そのとき、横の速さに掛ける
	const float LIFE_AFTER = 14.0f;         // 最期が決まってから、消えるまでの秒
	const float LIFE_MAX = 60.0f;           // どんなに高くても、この秒で片付ける

	// ---- 飛び散る部品 ----
	const float PIECE_GRAVITY = 14.0f;
	const float PIECE_DRAG = 0.35f;         // 軽いので、すぐ勢いを失って落ちる
	const float PIECE_FALL_MAX = 70.0f;
	const float SPIN_MIN = 120.0f, SPIN_MAX = 520.0f;

	// ---- 爆発の大きさ（ParticleSystem::Explosion の倍率。ミサイルの命中 = 1）----
	const float SCALE_WING = 1.0f;          // 翼がもげた瞬間
	const float SCALE_BLAST = 3.2f;         // 空中の大爆発
	const float SCALE_GROUND = 3.6f;        // 地面に落ちた
	const float SCALE_SHIP = 14.0f;         // 船の、とちゅうの爆発
	const float SCALE_SHIP_LAST = 24.0f;

	// ---- 船 ----
	const float SHIP_SIZE = shiphull::LENGTH / 526.0f;   // 下の数字を決めたとき（全長 526 m）から、何倍の大きさか
	const float SHIP_SINK_SPEED = 7.0f * SHIP_SIZE;      // 1 秒に沈む深さ
	const float SHIP_SINK_DELAY = 2.0f;     // 沈みはじめるまで
	const float SHIP_TILT_DEG = 26.0f;      // 横への傾き
	const float SHIP_PITCH_DEG = 9.0f;      // 船首の上がり
	const float SHIP_TILT_TIME = 9.0f;
	const float SHIP_BANG_INTERVAL = 0.9f;
	const float SHIP_BANG_TIME = 6.5f;      // この秒まで、爆発が続く
	const float SHIP_HALF_LENGTH = 200.0f * SHIP_SIZE;

	const float SOUND_RANGE = 12000.0f;

	float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
	float Rand(float a, float b) { return a + (b - a) * Rand01(); }
	Vector3 RandDir()
	{
		const float z = Rand(-1.0f, 1.0f), a = Rand(0.0f, 6.2831853f);
		const float r = std::sqrt((std::max)(0.0f, 1.0f - z * z));
		return Vector3(r * std::cos(a), z, r * std::sin(a));
	}
	float GroundAt(const Vector3& p) { return GroundField::Get().HeightAt(p.x, p.z); }

	void NormalizeQuat(Quaternion& q)
	{
		const float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
		if (len > 0.00001f) { q.x /= len; q.y /= len; q.z /= len; q.w /= len; }
	}

	// 燃える機体の炎（光の粒。短く、後ろへ流れる）
	ParticleDesc FireDesc()
	{
		ParticleDesc d;
		d.glow = true;
		d.lifeMin = 0.25f; d.lifeMax = 0.55f;
		d.speedMin = 1.0f; d.speedMax = 7.0f;
		d.posJitter = 1.3f;
		d.radiusStart = 2.6f; d.radiusEnd = 0.8f;
		d.colorStart = Vector4(3.2f, 1.5f, 0.4f, 1.0f); d.colorEnd = Vector4(0.8f, 0.15f, 0.02f, 0.0f);
		return d;
	}
	// 太い黒煙の帯（落ちた道すじが、空に残る）
	ParticleDesc TrailDesc()
	{
		ParticleDesc d = ParticlePreset::DamageSmoke();
		d.lifeMin = 3.0f; d.lifeMax = 4.5f;
		d.radiusStart = 2.2f; d.radiusEnd = 12.0f;
		d.colorStart = Vector4(0.07f, 0.07f, 0.07f, 0.8f); d.colorEnd = Vector4(0.28f, 0.28f, 0.29f, 0.0f);
		return d;
	}
	// 破片の細い煙
	ParticleDesc PieceDesc()
	{
		ParticleDesc d = ParticlePreset::DamageSmoke();
		d.lifeMin = 1.2f; d.lifeMax = 1.9f;
		d.radiusStart = 0.7f; d.radiusEnd = 4.0f;
		return d;
	}
	// 海に落ちたときの水柱（s = 大きさの倍率）
	void EmitSplash(const Vector3& pos, float s)
	{
		ParticleSystem* ps = ParticleSystem::Get();
		if (ps == nullptr) return;
		ParticleDesc d;
		d.lifeMin = 1.4f; d.lifeMax = 2.6f;
		d.speedMin = 18.0f * s; d.speedMax = 62.0f * s;
		d.direction = Vector3(0.0f, 1.0f, 0.0f); d.spread = 0.22f;
		d.posJitter = 4.0f * s;
		d.radiusStart = 2.5f * s; d.radiusEnd = 10.0f * s;
		d.colorStart = Vector4(0.92f, 0.96f, 1.0f, 0.75f); d.colorEnd = Vector4(0.9f, 0.94f, 1.0f, 0.0f);
		d.drag = 0.5f; d.buoyancy = -26.0f;                   // 上がって、落ちてくる
		const Vector3 at(pos.x, 1.0f, pos.z);
		ps->Emit(d, at, static_cast<int>(34 + 8 * s));
		d.spread = 0.85f; d.speedMin = 8.0f * s; d.speedMax = 26.0f * s;   // 根元で横に広がる泡
		d.buoyancy = -8.0f;
		ps->Emit(d, at, 22);
	}
	// 爆発の輪：横に広がる白い輪（大爆発だと分かるように）
	void EmitRing(const Vector3& pos, float s)
	{
		ParticleSystem* ps = ParticleSystem::Get();
		if (ps == nullptr) return;
		ParticleDesc d;
		d.glow = true;
		d.lifeMin = 0.35f; d.lifeMax = 0.45f;
		d.speedMin = d.speedMax = 150.0f * s;
		d.spread = 0.0f;
		d.radiusStart = 2.5f * s; d.radiusEnd = 5.0f * s;
		d.colorStart = Vector4(1.6f, 1.2f, 0.8f, 0.6f); d.colorEnd = Vector4(0.5f, 0.3f, 0.2f, 0.0f);
		const int N = 30;
		for (int i = 0; i < N; i++) {
			const float a = 6.2831853f * static_cast<float>(i) / N;
			d.direction = Vector3(std::cos(a), 0.12f, std::sin(a));
			ps->Emit(d, pos, 1);
		}
	}
	void Bang(const Vector3& pos, float scale)
	{
		if (ParticleSystem* ps = ParticleSystem::Get()) ps->Explosion(pos, scale);
		SoundManager::Get().PlaySE3D(snd::Id::SeExplosion, pos, 1.0f, SOUND_RANGE);
	}
}

// ---- 使い回し ----

Wreck* Wreck::Spawn(Look look, WreckKind kind, const Vector3& pos, const Quaternion& rot, const Vector3& velocity)
{
	Wreck* found = nullptr;
	QueryGOs<Wreck>(OBJECT_NAME, [&](Wreck* w) {
		if (w->m_inUse || w->m_look != look) return true;
		found = w;
		return false;
	});
	if (found == nullptr) {          // 足りなければ、その場で作る（演出が出ない機体を作らない）
		found = NewGO<Wreck>(0, OBJECT_NAME);
		found->m_look = look;
	}
	found->Begin(kind, pos, rot, velocity);
	return found;
}

void Wreck::Prewarm(Look look, int count)
{
	for (int i = 0; i < count; i++) {
		Wreck* w = NewGO<Wreck>(0, OBJECT_NAME);
		w->m_look = look;
	}
}

void Wreck::DeleteAll()
{
	QueryGOs<Wreck>(OBJECT_NAME, [](Wreck* w) { DeleteGO(w); return true; });
}

bool Wreck::Start()
{
	InitModels();
	return true;
}

void Wreck::InitModels()
{
	if (m_look == Look::Ship) {
		m_ship.Init(SHIP_MODEL, nullptr, 0, enModelUpAxisY, false, false);
		const float s = ModelProfiles::Get().Find(SHIP_MODEL)->scale;
		m_ship.SetScale(Vector3(s, s, s));
		ApplyModels();
		return;
	}
	const std::string base = std::string("Assets/modelData/wreck_") + (m_look == Look::Ally ? "ally_" : "enemy_");
	for (int i = 0; i < PART_COUNT; i++) {
		const PartDef& d = PARTS[(std::min)(i, static_cast<int>(SHARD))];
		Piece& p = m_piece[i];
		p.model.Init((base + d.name + ".tkm").c_str(), nullptr, 0, enModelUpAxisY, false, false);
		if (i >= SHARD) {                        // 破片は、大きさを少しずつ変える
			const float s = 0.7f + 0.35f * static_cast<float>(i - SHARD);
			p.model.SetScale(Vector3(s, s, s));
		}
	}
	ApplyModels();
}

void Wreck::Begin(WreckKind kind, const Vector3& pos, const Quaternion& rot, const Vector3& velocity)
{
	m_kind = kind;
	m_inUse = true;
	m_broken = false;
	m_pos = pos; m_vel = velocity; m_rot = rot;
	m_age = 0.0f; m_fateTime = 0.0f; m_limit = 0.0f; m_nextBang = 0.0f;
	m_fate = WreckFate::None;
	m_rollSide = (Rand01() < 0.5f) ? 1.0f : -1.0f;
	m_rollRate = 0.0f;
	m_blastAt = 0.0f;
	m_fire.desc = FireDesc();   m_fire.rate = 55.0f;   m_fire.Reset();
	m_smoke.desc = TrailDesc(); m_smoke.rate = 26.0f;  m_smoke.Reset();

	for (int i = 0; i < PART_COUNT; i++) {
		const PartDef& d = PARTS[(std::min)(i, static_cast<int>(SHARD))];
		Piece& p = m_piece[i];
		p.pivot = Vector3(d.x, d.y, d.z);
		if (i >= SHARD) p.pivot = Vector3(Rand(-2.0f, 2.0f), Rand(-0.3f, 0.5f), Rand(-6.0f, 4.0f));
		p.attached = true;
		p.visible = i < SHARD;                   // 破片は、爆発するまで見せない
		p.landed = false;
		p.rot = rot; p.pos = pos; p.vel = Vector3::Zero;
		p.smokeTime = 0.0f;
		p.smoke.desc = PieceDesc(); p.smoke.rate = 13.0f; p.smoke.Reset();
	}

	Vector3 right = Vector3::AxisX, up = Vector3::AxisY;
	rot.Apply(right); rot.Apply(up);
	switch (kind) {
	case WreckKind::WingLost: {
		// 片方の翼が、外と上へ飛んでいく。機体は、翼が無くなった側へ回り始める
		const int wing = (m_rollSide > 0.0f) ? WING_R : WING_L;
		Detach(wing, velocity * 0.72f + right * (m_rollSide * 22.0f) + up * 14.0f, Rand(260.0f, 480.0f), 5.0f);
		Detach(SHARD, velocity * 0.6f + RandDir() * 25.0f, 400.0f, 1.5f);
		Detach(SHARD + 1, velocity * 0.65f + RandDir() * 25.0f, 400.0f, 1.5f);
		m_rollRate = ROLL_START;
		Bang(m_piece[wing].pos, SCALE_WING);
		break;
	}
	case WreckKind::Blast:
		BlowUp(SCALE_BLAST, 42.0f, 6.0f);
		SetFate(WreckFate::Exploded);
		break;
	case WreckKind::Burn:
		m_blastAt = Rand(BURN_TIME_MIN, BURN_TIME_MAX);
		m_rollRate = BURN_ROLL;
		Bang(pos, SCALE_WING);
		break;
	case WreckKind::Crash:
		HitGround();
		break;
	case WreckKind::Ship:
		Bang(pos + Vector3(0.0f, 25.0f * SHIP_SIZE, 0.0f), SCALE_SHIP_LAST);
		break;
	}
}

// ---- 毎フレーム ----

void Wreck::Update()
{
	if (!m_inUse || pauseflag::IsPaused()) return;
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_age += dt;
	if (m_fate != WreckFate::None) m_fateTime += dt;

	if (m_kind == WreckKind::Ship) UpdateShip(dt);
	else {
		if (!m_broken) UpdateFall(dt);
		UpdatePieces(dt);
	}
	ApplyModels();
	if (m_fateTime > LIFE_AFTER || m_age > LIFE_MAX) m_inUse = false;   // 消さずに待機へ
}

void Wreck::UpdateFall(float dt)
{
	// 速さ：前への勢いは少しずつ失い、下へ落ちていく
	const float keep = 1.0f - (std::min)(1.0f, FORWARD_DRAG * dt);
	m_vel.x *= keep; m_vel.z *= keep;
	m_vel.y = (std::max)(m_vel.y - GRAVITY * dt, -FALL_SPEED_MAX);
	m_pos += m_vel * dt;

	// 向き：機首が、落ちていく向きへ少しずつ向く ＋ 機首を軸に回る
	Vector3 fwd = Vector3::AxisZ;
	m_rot.Apply(fwd);
	Vector3 want = m_vel;
	if (want.Length() > 1.0f) {
		want.Normalize();
		Vector3 axis;
		axis.Cross(fwd, want);
		const float s = axis.Length();
		if (s > 0.001f) {
			axis = axis * (1.0f / s);
			Quaternion turn;
			turn.SetRotation(axis, std::asin((std::min)(1.0f, s)) * (std::min)(1.0f, NOSE_FOLLOW * dt));
			m_rot.Multiply(turn);
		}
	}
	if (m_kind == WreckKind::WingLost) m_rollRate = (std::min)(ROLL_MAX, m_rollRate + ROLL_ACCEL * dt);
	Quaternion roll;
	m_rot.Apply(fwd = Vector3::AxisZ);
	roll.SetRotationDeg(fwd, -m_rollRate * m_rollSide * dt);   // 翼が無くなった側が、下がる
	m_rot.Multiply(roll);
	NormalizeQuat(m_rot);

	// 火と煙：もげた翼の付け根（燃えているだけなら、胴体の後ろ）から
	Vector3 at = (m_kind == WreckKind::WingLost) ? Vector3(m_rollSide * 2.0f, 0.0f, -1.5f) : Vector3(0.0f, 0.3f, -4.0f);
	m_rot.Apply(at);
	m_fire.Update(m_pos + at, dt, m_vel * 0.85f);
	m_smoke.Update(m_pos + at, dt, m_vel * 0.12f);

	if (m_pos.y <= GroundAt(m_pos) + GROUND_MARGIN) { HitGround(); return; }
	const bool timeUp = m_limit > 0.0f && m_age >= m_limit;
	if ((m_blastAt > 0.0f && m_age >= m_blastAt) || timeUp) {
		BlowUp(SCALE_BLAST, 42.0f, 6.0f);
		SetFate(WreckFate::Exploded);
	}
}

void Wreck::HitGround()
{
	const float ground = GroundAt(m_pos);
	const bool sea = ground <= 0.0f;
	m_pos.y = ground + GROUND_MARGIN;
	if (sea) EmitSplash(m_pos, 1.6f);
	m_vel = m_vel * 0.12f;
	m_vel.y = 0.0f;
	BlowUp(sea ? SCALE_GROUND * 0.7f : SCALE_GROUND, sea ? 16.0f : 24.0f, sea ? 18.0f : 26.0f);
	SetFate(sea ? WreckFate::FellSea : WreckFate::FellLand);
}

void Wreck::BlowUp(float scale, float scatter, float upward)
{
	m_broken = true;
	Bang(m_pos, scale);
	EmitRing(m_pos, scale * 0.3f);
	for (int i = 0; i < PART_COUNT; i++) {
		if (!m_piece[i].attached) continue;
		// 中心から、その部品のある側へ飛ばす（ばらばらに見えて、向きに理由がある）
		Vector3 out = m_piece[i].pivot;
		m_rot.Apply(out);
		if (out.Length() > 0.01f) out.Normalize();
		Vector3 v = m_vel * Rand(0.5f, 0.85f) + (out * 0.6f + RandDir() * 0.7f) * (scatter * Rand(0.6f, 1.3f));
		v.y += upward * Rand(0.4f, 1.2f);
		Detach(i, v, Rand(SPIN_MIN, SPIN_MAX), Rand(2.0f, 4.5f));
	}
	m_vel = m_vel * 0.1f;   // ここから先、カメラが見る点は、ほぼその場に残る
}

void Wreck::Detach(int part, const Vector3& vel, float spinDeg, float smokeTime)
{
	Piece& p = m_piece[part];
	Vector3 at = p.pivot;
	m_rot.Apply(at);
	p.attached = false;
	p.visible = true;
	p.pos = m_pos + at;
	p.rot = m_rot;
	p.vel = vel;
	p.spinAxis = RandDir();
	p.spinDeg = spinDeg;
	p.smokeTime = smokeTime;
	p.smoke.Reset();
}

void Wreck::UpdatePieces(float dt)
{
	if (m_broken) m_pos += m_vel * dt;
	for (Piece& p : m_piece) {
		if (p.attached || !p.visible || p.landed) continue;
		const float keep = 1.0f - (std::min)(1.0f, PIECE_DRAG * dt);
		p.vel = p.vel * keep;
		p.vel.y = (std::max)(p.vel.y - PIECE_GRAVITY * dt, -PIECE_FALL_MAX);
		p.pos += p.vel * dt;
		Quaternion spin;
		spin.SetRotationDeg(p.spinAxis, p.spinDeg * dt);
		p.rot.Multiply(spin);
		NormalizeQuat(p.rot);
		if (p.smokeTime > 0.0f) { p.smokeTime -= dt; p.smoke.Update(p.pos, dt); }

		const float ground = GroundAt(p.pos);
		if (p.pos.y > ground) continue;
		if (ground <= 0.0f) {                    // 海：小さな水しぶきを上げて沈む
			EmitSplash(p.pos, 0.35f);
			p.visible = false;
		}
		else {                                   // 陸：そこに残る
			p.pos.y = ground + 0.3f;
			p.landed = true;
		}
	}
}

void Wreck::UpdateShip(float dt)
{
	// 爆発が、船のあちこちで続く
	m_nextBang -= dt;
	if (m_age < SHIP_BANG_TIME && m_nextBang <= 0.0f) {
		m_nextBang = SHIP_BANG_INTERVAL * Rand(0.6f, 1.3f);
		Vector3 at(Rand(-12.0f, 12.0f) * SHIP_SIZE, Rand(15.0f, 45.0f) * SHIP_SIZE, Rand(-SHIP_HALF_LENGTH, SHIP_HALF_LENGTH));
		m_rot.Apply(at);
		Bang(m_pos + at, SCALE_SHIP * Rand(0.7f, 1.2f));
	}
	if (m_age > SHIP_SINK_DELAY) m_pos.y -= SHIP_SINK_SPEED * dt;
	m_vel = Vector3::Zero;
	// 黒煙：大きな船なので、太く
	m_smoke.desc.radiusStart = 14.0f * SHIP_SIZE; m_smoke.desc.radiusEnd = 70.0f * SHIP_SIZE;
	m_smoke.desc.buoyancy = 14.0f; m_smoke.desc.lifeMin = 4.0f; m_smoke.desc.lifeMax = 6.5f;
	m_smoke.rate = 16.0f;
	m_smoke.Update(Vector3(m_pos.x, (std::max)(m_pos.y, 0.0f) + 20.0f * SHIP_SIZE, m_pos.z), dt);
	if (m_age > SHIP_BANG_TIME) SetFate(WreckFate::FellSea);
}

WreckFate Wreck::PredictFate() const
{
	if (m_fate != WreckFate::None) return m_fate;
	if (m_kind == WreckKind::Blast || m_kind == WreckKind::Burn) return WreckFate::Exploded;
	return GroundAt(m_pos) <= 0.0f ? WreckFate::FellSea : WreckFate::FellLand;
}

void Wreck::JumpNearGround()
{
	if (m_broken || m_kind == WreckKind::Ship) return;
	const float y = GroundAt(m_pos) + NEAR_GROUND_HEIGHT;
	if (m_pos.y <= y) return;
	m_pos.y = y;
	m_vel.x *= NEAR_GROUND_SLOW; m_vel.z *= NEAR_GROUND_SLOW;   // 横の勢いが残ると、カメラの前で落ちない
	m_vel.y = (std::min)(m_vel.y, -FALL_SPEED_MAX * 0.6f);
	m_fire.Reset(); m_smoke.Reset();   // 移す前の場所から、煙の線を引かないように
}

// ---- 描画 ----

void Wreck::ApplyModels()
{
	if (m_look == Look::Ship) {
		const float t = (std::min)(1.0f, m_age / SHIP_TILT_TIME);
		Quaternion tilt, pitch;
		tilt.SetRotationDeg(Vector3::AxisZ, SHIP_TILT_DEG * m_rollSide * t * t);
		pitch.SetRotationDeg(Vector3::AxisX, -SHIP_PITCH_DEG * t);
		Quaternion q = pitch;
		q.Multiply(tilt);
		q.Multiply(m_rot);
		m_ship.SetPosition(m_pos);
		m_ship.SetRotation(ModelProfiles::Get().Find(SHIP_MODEL)->Compose(q));
		m_ship.Update();
		return;
	}
	for (Piece& p : m_piece) {
		if (p.attached) {
			Vector3 at = p.pivot;
			m_rot.Apply(at);
			p.pos = m_pos + at;
			p.rot = m_rot;
		}
		p.model.SetPosition(p.pos);
		p.model.SetRotation(p.rot);
		p.model.Update();
	}
}

void Wreck::Render(RenderContext& rc)
{
	if (!m_inUse) return;
	if (m_look == Look::Ship) { m_ship.Draw(rc); return; }
	for (Piece& p : m_piece) if (p.visible) p.model.Draw(rc);
}
