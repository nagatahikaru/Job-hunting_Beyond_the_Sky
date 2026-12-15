#include "stdafx.h"
#include "UIMotion.h"
#include "UIManager.h"
#include <cmath>

namespace ui {

float ApplyEase(Ease e, float t)
{
	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	switch (e) {
	case Ease::InCubic:    return t * t * t;
	case Ease::OutCubic:   { const float u = 1.0f - t; return 1.0f - u * u * u; }
	case Ease::InOutCubic: return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) / 2.0f;
	case Ease::OutBack:    { const float c1 = 1.70158f; const float c3 = c1 + 1.0f; const float u = t - 1.0f; return 1.0f + c3 * u * u * u + c1 * u * u; }
	default:               return t;
	}
}

void Tween::Start(float from, float to, float duration, Ease ease, float delay)
{
	m_from = from; m_to = to; m_duration = duration; m_ease = ease; m_delay = delay;
	m_elapsed = 0.0f;
	m_active = true;
}

bool Tween::Update(float dt, float& value)
{
	if (!m_active) return false;
	m_elapsed += dt;
	if (m_elapsed < m_delay) { value = m_from; return true; }     // 待ち時間のあいだは、始点のまま

	const float t = (m_duration > 0.0f) ? (m_elapsed - m_delay) / m_duration : 1.0f;
	if (t >= 1.0f) { value = m_to; m_active = false; return true; }
	value = m_from + (m_to - m_from) * ApplyEase(m_ease, t);
	return true;
}

// ---- UIMotion（親）----

UIMotion::Job& UIMotion::JobFor(UIElement* target)
{
	for (Job& j : m_jobs) {
		if (j.target == target) return j;
	}
	m_jobs.emplace_back();
	m_jobs.back().target = target;
	return m_jobs.back();
}

void UIMotion::Update(float dt)
{
	for (size_t i = 0; i < m_jobs.size();) {
		if (Step(m_jobs[i], dt)) ++i;
		else                     m_jobs.erase(m_jobs.begin() + i);
	}
}

bool UIMotion::IsAnimating() const
{
	for (const Job& j : m_jobs) {
		if (j.a.IsActive() || j.b.IsActive()) return true;
	}
	return false;
}

// ---- UIMover：位置 ----

void UIMover::To(UIElement* e, float x, float y, float duration, Ease ease, float delay)
{
	if (!e) return;
	Job& j = JobFor(e);
	j.a.Start(e->pos.x, x, duration, ease, delay);
	j.b.Start(e->pos.y, y, duration, ease, delay);
}

void UIMover::ToX(UIElement* e, float x, float duration, Ease ease, float delay)
{
	if (e) JobFor(e).a.Start(e->pos.x, x, duration, ease, delay);
}

void UIMover::ToY(UIElement* e, float y, float duration, Ease ease, float delay)
{
	if (e) JobFor(e).b.Start(e->pos.y, y, duration, ease, delay);
}

void UIMover::Up(UIElement* e, float distance, float duration, Ease ease, float delay)
{
	if (e) ToY(e, e->pos.y + distance, duration, ease, delay);
}

void UIMover::Down(UIElement* e, float distance, float duration, Ease ease, float delay)
{
	if (e) ToY(e, e->pos.y - distance, duration, ease, delay);
}

void UIMover::Left(UIElement* e, float distance, float duration, Ease ease, float delay)
{
	if (e) ToX(e, e->pos.x - distance, duration, ease, delay);
}

void UIMover::Right(UIElement* e, float distance, float duration, Ease ease, float delay)
{
	if (e) ToX(e, e->pos.x + distance, duration, ease, delay);
}

bool UIMover::Step(Job& job, float dt)
{
	const bool x = job.a.Update(dt, job.target->pos.x);
	const bool y = job.b.Update(dt, job.target->pos.y);
	return x || y;
}

// ---- UIRotator：回転 ----

void UIRotator::To(UIElement* e, float degrees, float duration, Ease ease, float delay)
{
	if (e) JobFor(e).a.Start(e->rotationDeg, degrees, duration, ease, delay);
}

void UIRotator::By(UIElement* e, float degrees, float duration, Ease ease, float delay)
{
	if (e) To(e, e->rotationDeg + degrees, duration, ease, delay);
}

void UIRotator::Spin(UIElement* e, float degreesPerSec)
{
	if (e) JobFor(e).p0 = degreesPerSec;
}

bool UIRotator::Step(Job& job, float dt)
{
	bool alive = job.a.Update(dt, job.target->rotationDeg);
	if (job.p0 != 0.0f) {
		job.target->rotationDeg += job.p0 * dt;
		alive = true;
	}
	return alive;
}

// ---- UIFader：不透明度 ----

void UIFader::To(UIElement* e, float alpha, float duration, Ease ease, float delay)
{
	if (e) JobFor(e).a.Start(e->color.w, alpha, duration, ease, delay);
}

bool UIFader::Step(Job& job, float dt)
{
	return job.a.Update(dt, job.target->color.w);
}

// ---- UIScaler：拡大率 ----

void UIScaler::To(UIElement* e, float scale, float duration, Ease ease, float delay)
{
	if (e) JobFor(e).a.Start(e->scale, scale, duration, ease, delay);
}

bool UIScaler::Step(Job& job, float dt)
{
	return job.a.Update(dt, job.target->scale);
}

// ---- UISizer：幅と高さ ----

void UISizer::To(UIElement* e, float width, float height, float duration, Ease ease, float delay)
{
	if (!e) return;
	Job& j = JobFor(e);
	j.a.Start(e->w, width, duration, ease, delay);
	j.b.Start(e->h, height, duration, ease, delay);
}

bool UISizer::Step(Job& job, float dt)
{
	const bool w = job.a.Update(dt, job.target->w);
	const bool h = job.b.Update(dt, job.target->h);
	return w || h;
}

// ---- UIBlinker：点滅 ----

void UIBlinker::Set(UIElement* e, float period, float minA, float maxA)
{
	if (!e) return;
	Job& j = JobFor(e);
	j.p0 = period; j.p1 = minA; j.p2 = maxA;
}

bool UIBlinker::Step(Job& job, float dt)
{
	if (job.p0 <= 0.0f) { job.target->blinkMul = 1.0f; return false; }   // 止める：元の濃さに戻して捨てる
	job.time += dt;
	const float s = 0.5f + 0.5f * std::sin(job.time * 6.2831853f / job.p0);
	job.target->blinkMul = job.p1 + (job.p2 - job.p1) * s;
	return true;
}

}   // namespace ui
