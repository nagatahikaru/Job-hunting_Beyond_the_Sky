#include "stdafx.h"
#include "DamageNumbers.h"
#include "../Lang.h"
#include <cstdio>
#include "../../Object/Actor/Aircraft.h"

std::vector<DamageNumbers::Hit> DamageNumbers::s_hits;

namespace {
	const float LIFE = 1.2f;          // 最後に当たってから、消えるまでの秒
	const float FADE = 0.35f;         // 消える前の、薄くなっていく秒
	const float MERGE_TIME = 0.5f;    // この秒の間に同じ相手へ当たった分は、1 つの数字に足す（機関砲）
	const float RISE = 60.0f;         // 出てから 1 秒で、上へ動く量（画面の点）
	const float POP_TIME = 0.15f;     // 当たった直後に、少し大きくなる秒
	const float OFFSET_Y = 70.0f;     // 機体の中心より、少し上に出す
	const float SCALE = 0.9f;
	const float KILL_SCALE = 1.15f;
	const size_t MAX_PENDING = 64;    // ためておく記録の上限（取り出されないときに増え続けないように）

	const Vector4 COLOR_DEALT(1.0f, 1.0f, 1.0f, 1.0f);      // 当てた：白
	const Vector4 COLOR_KILL(1.0f, 0.6f, 0.15f, 1.0f);      // 撃墜：オレンジ
	const Vector4 COLOR_TAKEN(1.0f, 0.25f, 0.2f, 1.0f);     // 当てられた：赤
}

void DamageNumbers::Report(const Aircraft& victim, float damage, const Aircraft* attacker)
{
	if (attacker == nullptr || damage <= 0.0f) return;   // 地形・高い雲などは出さない
	if (s_hits.size() >= MAX_PENDING) return;
	s_hits.push_back({ &victim, attacker, damage, victim.GetPosition(), victim.IsDead() });
}

void DamageNumbers::Init(ui::UIManager& ui)
{
	s_hits.clear();   // 前のステージの記録を捨てる
	for (Number& n : m_num) {
		n = Number();
		n.text = ui.AddText(L"", 0.0f, 0.0f, SCALE, COLOR_DEALT);
		n.text->SetPivot(0.5f, 0.5f);
		n.text->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));
		n.text->visible = false;
	}
}

void DamageNumbers::Update(const Aircraft* player, bool show, float dt)
{
	if (!show || player == nullptr) {
		s_hits.clear();
		for (Number& n : m_num) { n.age = -1.0f; n.text->visible = false; }
		return;
	}

	// 1) ためた記録を、数字にする（自分が当てた分と、自分が当てられた分だけ）
	for (const Hit& h : s_hits) {
		if (h.attacker == player && h.victim != player) Add(h, false);
		else if (h.victim == player)                    Add(h, true);
	}
	s_hits.clear();

	// 2) 数字を動かす
	for (Number& n : m_num) {
		if (n.age < 0.0f) continue;
		n.age += dt;
		n.idle += dt;
		if (n.idle > LIFE) { n.age = -1.0f; n.text->visible = false; continue; }
		if (!n.onPlayer && Aircraft::Exists(n.victim) && !n.victim->IsDead()) n.pos = n.victim->GetPosition();   // 機体に付いていく
		Place(n);
	}
}

void DamageNumbers::Add(const Hit& h, bool onPlayer)
{
	// 同じ相手に続けて当たったなら、その数字に足す
	for (Number& n : m_num) {
		if (n.age >= 0.0f && n.victim == h.victim && n.onPlayer == onPlayer && !n.killed && n.idle < MERGE_TIME) {
			n.total += h.damage;
			n.idle = 0.0f;
			n.killed = h.killed;
			n.pos = h.pos;
			return;
		}
	}

	// 空きを探す（無ければ、いちばん古い数字を使い回す）
	Number* slot = &m_num[0];
	for (Number& n : m_num) {
		if (n.age < 0.0f) { slot = &n; break; }
		if (n.age > slot->age) slot = &n;
	}
	slot->victim = h.victim;
	slot->onPlayer = onPlayer;
	slot->killed = h.killed;
	slot->total = h.damage;
	slot->age = 0.0f;
	slot->idle = 0.0f;
	slot->pos = h.pos;
}

void DamageNumbers::Place(Number& n)
{
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const float rise = RISE * (n.age < 1.0f ? n.age : 1.0f);

	float sx, sy;
	if (n.onPlayer) {
		sx = -W * 0.42f + 150.0f;      // 耐久バー（左下）の真ん中の上
		sy = -H * 0.42f + 40.0f + rise;
	}
	else {
		// ワールド座標 → 画面座標（Hud のロックの枠と同じ求め方）
		Vector4 c(n.pos.x, n.pos.y, n.pos.z, 1.0f);
		g_camera3D->GetViewProjectionMatrix().Apply(c);
		if (c.w <= 0.001f) { n.text->visible = false; return; }   // 後ろにいる
		sx = c.x / c.w * W * 0.5f;
		sy = c.y / c.w * H * 0.5f + OFFSET_Y + rise;
		if (sx < -W * 0.5f || sx > W * 0.5f || sy < -H * 0.5f || sy > H * 0.5f) { n.text->visible = false; return; }   // 画面の外
	}

	wchar_t buf[32];
	const int value = static_cast<int>(n.total + 0.5f);
	if (n.onPlayer)    swprintf_s(buf, L"-%d", value);
	else if (n.killed) swprintf_s(buf, lang::T(L"%d DESTROYED", L"%d 撃墜"), value);
	else               swprintf_s(buf, L"%d", value);
	n.text->SetText(buf);

	Vector4 col = n.onPlayer ? COLOR_TAKEN : (n.killed ? COLOR_KILL : COLOR_DEALT);
	const float left = LIFE - n.idle;
	col.w = left < FADE ? left / FADE : 1.0f;       // 最後の FADE 秒で薄くなる
	n.text->color = col;

	const float pop = n.idle < POP_TIME ? 1.0f + 0.4f * (1.0f - n.idle / POP_TIME) : 1.0f;   // 当たった直後は少し大きい
	n.text->scale = (n.killed ? KILL_SCALE : SCALE) * pop;
	n.text->pos = { sx, sy };
	n.text->visible = true;
}
