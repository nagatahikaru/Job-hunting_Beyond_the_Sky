#include "stdafx.h"
#include "ParticleSystem.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>

void ParticleSystem::Init()
{
	InitLayer(m_smoke, "PSMainSmoke", AlphaBlendMode_Trans);
	InitLayer(m_glow, "PSMainGlow", AlphaBlendMode_Add);
	Slot() = this;
	m_inited = true;
}

void ParticleSystem::SetLighting(const Vector3& toSun, const Vector3& sunColor, const Vector3& ambient)
{
	m_toSun = toSun; m_sunColor = sunColor; m_ambient = ambient;
}

void ParticleSystem::Update(float dt)
{
	for (Particle& p : m_particles) {
		p.age += dt;
		p.vel = p.vel * (1.0f - (std::min)(p.desc.drag * dt, 1.0f));   // 空気抵抗
		p.vel.y += p.desc.buoyancy * dt;                                // 浮力
		p.pos += p.vel * dt;
		if (p.desc.windFactor > 0.0f) {                                 // 風で流される
			float wx, wy, wz;
			WindField::Get().VelocityAt(p.pos.x, p.pos.y, p.pos.z, wx, wy, wz);
			p.pos.x += wx * p.desc.windFactor * dt;
			p.pos.z += wz * p.desc.windFactor * dt;
		}
	}
	m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(),
		[](const Particle& p) { return p.age >= p.life; }), m_particles.end());
}

void ParticleSystem::Draw()
{
	if (!m_inited) return;
	const Vector3 cam = g_camera3D->GetPosition();
	DrawLayer(m_smoke, false, cam);
	DrawLayer(m_glow, true, cam);
}

void ParticleSystem::Emit(const ParticleDesc& desc, const Vector3& pos, int count, const Vector3& baseVel)
{
	if (!m_inited) return;
	for (int i = 0; i < count; i++) {
		if (m_particles.size() >= MAX_PARTICLES * 2) return;      // 多すぎるときは、新しい粒を出さない
		Particle p;
		p.desc = desc;
		p.life = Rand(desc.lifeMin, desc.lifeMax);
		p.pos = pos;
		if (desc.posJitter > 0.0f) p.pos = pos + RandDir() * Rand(0.0f, desc.posJitter);

		// 向き：direction と ランダムな向きを spread で混ぜる
		Vector3 dir = desc.direction * (1.0f - desc.spread) + RandDir() * desc.spread;
		const float len = dir.Length();
		dir = (len > 0.0001f) ? dir * (1.0f / len) : Vector3(0.0f, 1.0f, 0.0f);
		p.vel = dir * Rand(desc.speedMin, desc.speedMax) + baseVel;
		m_particles.push_back(p);
	}
}

void ParticleSystem::Explosion(const Vector3& pos, float scale)
{
	// 見本の大きさは、機体が大きかった（全長 1.1 km）ころのもの。機体を本物の大きさ（19 m）にしたので、爆発も小さくする
	// （そのまま 1/58 にすると遠くで見えないので、見やすさを残して 0.3 倍。ミサイルの命中で火の玉 約 5〜17 m）
	const float EXPLOSION_SCALE = 0.3f;
	scale *= EXPLOSION_SCALE;
	Emit(ParticlePresetFlash(scale), pos, 1);
	Emit(ParticlePresetFireball(scale), pos, 20);
	Emit(ParticlePresetSparks(scale), pos, 14);
	Emit(ParticlePresetBlackSmoke(scale), pos, 24);
}

ParticleDesc ParticleSystem::ParticlePresetFlash(float s)
{
	ParticleDesc d;  d.glow = true;
	d.lifeMin = d.lifeMax = 0.18f;
	d.radiusStart = 40.0f * s;  d.radiusEnd = 140.0f * s;
	d.colorStart = Vector4(6.0f, 5.0f, 3.5f, 1.0f);  d.colorEnd = Vector4(2.0f, 1.0f, 0.5f, 0.0f);
	return d;
}

ParticleDesc ParticleSystem::ParticlePresetFireball(float s)
{
	ParticleDesc d;  d.glow = true;
	d.lifeMin = 0.5f;  d.lifeMax = 1.0f;
	d.speedMin = 40.0f * s;  d.speedMax = 160.0f * s;
	d.radiusStart = 18.0f * s;  d.radiusEnd = 55.0f * s;
	d.colorStart = Vector4(3.0f, 1.6f, 0.5f, 1.0f);  d.colorEnd = Vector4(0.6f, 0.1f, 0.02f, 0.0f);
	d.drag = 2.5f;
	return d;
}

ParticleDesc ParticleSystem::ParticlePresetSparks(float s)
{
	ParticleDesc d;  d.glow = true;
	d.lifeMin = 0.4f;  d.lifeMax = 0.9f;
	d.speedMin = 150.0f * s;  d.speedMax = 350.0f * s;
	d.radiusStart = 4.0f * s;  d.radiusEnd = 1.5f * s;
	d.colorStart = Vector4(4.0f, 2.5f, 1.0f, 1.0f);  d.colorEnd = Vector4(1.0f, 0.3f, 0.0f, 0.0f);
	d.drag = 0.8f;
	return d;
}

ParticleDesc ParticleSystem::ParticlePresetBlackSmoke(float s)
{
	ParticleDesc d;
	d.lifeMin = 1.8f;  d.lifeMax = 3.2f;
	d.speedMin = 20.0f * s;  d.speedMax = 90.0f * s;
	d.radiusStart = 20.0f * s;  d.radiusEnd = 85.0f * s;
	d.colorStart = Vector4(0.12f, 0.11f, 0.10f, 0.8f);  d.colorEnd = Vector4(0.35f, 0.35f, 0.37f, 0.0f);
	d.drag = 1.2f;  d.buoyancy = 25.0f;  d.windFactor = 0.8f;
	return d;
}

void ParticleSystem::InitLayer(Layer& layer, const char* psEntry, AlphaBlendMode blend)
{
	layer.sb.Init(sizeof(GpuParticle), MAX_PARTICLES, layer.gpu.data());
	ModelInitData init;
	init.m_tkmFilePath = "Assets/modelData/preset/sky.tkm";           // 球（形だけ借りる）
	init.m_fxFilePath = "Assets/shader/particle.fx";
	init.m_vsEntryPointFunc = "VSMainParticle";
	init.m_vsSkinEntryPointFunc = "VSMainParticle";
	init.m_psEntryPointFunc = psEntry;
	init.m_expandConstantBuffer = &layer.cb;
	init.m_expandConstantBufferSize = sizeof(Cb);
	init.m_expandShaderResoruceView[0] = &layer.sb;                    // t10
	init.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	init.m_modelUpAxis = enModelUpAxisY;
	init.m_cullMode = D3D12_CULL_MODE_NONE;
	init.m_alphaBlendMode = blend;
	init.m_isDepthWrite = false;
	layer.model.Init(init);
}

void ParticleSystem::DrawLayer(Layer& layer, bool glow, const Vector3& cam)
{
	m_work.clear();
	for (int i = 0; i < static_cast<int>(m_particles.size()); i++) {
		if (m_particles[i].desc.glow != glow) continue;
		const Vector3 d = m_particles[i].pos - cam;
		m_work.push_back({ d.x * d.x + d.y * d.y + d.z * d.z, i });
	}
	if (!glow) {
		std::sort(m_work.begin(), m_work.end(), [](const Item& a, const Item& b) { return a.d2 > b.d2; });
	}

	const int maxCount = MAX_PARTICLES;      // static constexpr を参照渡しにしない（C++14 のリンクエラー対策）
	const int n = (std::min)(static_cast<int>(m_work.size()), maxCount);
	for (int k = 0; k < n; k++) {
		const Particle& p = m_particles[m_work[k].idx];
		const float t = (p.life > 0.0f) ? (p.age / p.life) : 1.0f;     // 0（出た瞬間）→ 1（消える）
		const float r = p.desc.radiusStart + (p.desc.radiusEnd - p.desc.radiusStart) * t;
		GpuParticle& g = layer.gpu[k];
		g.posSize[0] = p.pos.x; g.posSize[1] = p.pos.y; g.posSize[2] = p.pos.z; g.posSize[3] = r;
		g.color[0] = p.desc.colorStart.x + (p.desc.colorEnd.x - p.desc.colorStart.x) * t;
		g.color[1] = p.desc.colorStart.y + (p.desc.colorEnd.y - p.desc.colorStart.y) * t;
		g.color[2] = p.desc.colorStart.z + (p.desc.colorEnd.z - p.desc.colorStart.z) * t;
		g.color[3] = p.desc.colorStart.w + (p.desc.colorEnd.w - p.desc.colorStart.w) * t;
	}
	layer.count = n;
	if (n == 0) return;

	layer.cb.camPos[0] = cam.x;          layer.cb.camPos[1] = cam.y;          layer.cb.camPos[2] = cam.z;
	layer.cb.toSun[0] = m_toSun.x;       layer.cb.toSun[1] = m_toSun.y;       layer.cb.toSun[2] = m_toSun.z;
	layer.cb.sunColor[0] = m_sunColor.x; layer.cb.sunColor[1] = m_sunColor.y; layer.cb.sunColor[2] = m_sunColor.z;
	layer.cb.ambient[0] = m_ambient.x;   layer.cb.ambient[1] = m_ambient.y;   layer.cb.ambient[2] = m_ambient.z;
	layer.sb.Update(layer.gpu.data());
	layer.model.UpdateWorldMatrix(Vector3::Zero, Quaternion::Identity, Vector3::One);
	RenderingEngine::GetInstance().AddTransparentModel(layer.model, n);
}

Vector3 ParticleSystem::RandDir()
{
	// 球の表面に一様な向き
	const float z = Rand(-1.0f, 1.0f);
	const float a = Rand(0.0f, 6.2831853f);
	const float r = std::sqrt((std::max)(0.0f, 1.0f - z * z));
	return Vector3(r * std::cos(a), z, r * std::sin(a));
}

void ParticleEmitter::Update(const Vector3& pos, float dt, const Vector3& baseVel)
{
	ParticleSystem* ps = ParticleSystem::Get();
	if (ps != nullptr) {
		m_acc += rate * dt;
		const int n = static_cast<int>(m_acc);
		m_acc -= static_cast<float>(n);
		for (int i = 0; i < n; i++) {
			const float t = static_cast<float>(i + 1) / static_cast<float>(n);   // 前の位置 → 今の位置の、どのあたりか
			const Vector3 p = m_hasPrev ? (m_prev + (pos - m_prev) * t) : pos;
			ps->Emit(desc, p, 1, baseVel);
		}
	}
	m_prev = pos;
	m_hasPrev = true;
}

namespace ParticlePreset
{
	// ここから下の大きさは m（機体は全長 19 m、ミサイルは 3.7 m）。遠くからも見えるよう、本物より少し太めにしてある
	ParticleDesc MissileSmoke()
	{
		ParticleDesc d;
		d.lifeMin = d.lifeMax = 2.2f;
		d.speedMin = 0.0f;  d.speedMax = 1.0f;
		d.radiusStart = 1.5f;  d.radiusEnd = 6.0f;
		d.colorStart = Vector4(0.85f, 0.85f, 0.88f, 0.45f);  d.colorEnd = Vector4(0.7f, 0.7f, 0.75f, 0.0f);
		d.drag = 0.8f;  d.windFactor = 1.0f;
		return d;
	}

	ParticleDesc MissileFlame()
	{
		ParticleDesc d;  d.glow = true;
		d.lifeMin = d.lifeMax = 0.12f;
		d.radiusStart = 1.5f;  d.radiusEnd = 0.5f;
		d.colorStart = Vector4(4.0f, 2.2f, 0.8f, 1.0f);  d.colorEnd = Vector4(1.0f, 0.3f, 0.1f, 0.0f);
		return d;
	}

	ParticleDesc DamageSmoke()
	{
		ParticleDesc d;
		d.lifeMin = d.lifeMax = 1.8f;
		d.speedMin = 0.0f;  d.speedMax = 1.5f;
		d.radiusStart = 1.5f;  d.radiusEnd = 7.0f;
		d.colorStart = Vector4(0.10f, 0.10f, 0.10f, 0.55f);  d.colorEnd = Vector4(0.30f, 0.30f, 0.30f, 0.0f);
		d.drag = 1.0f;  d.buoyancy = 2.0f;  d.windFactor = 1.0f;
		return d;
	}

	ParticleDesc WingtipVapor()
	{
		ParticleDesc d;
		d.lifeMin = 0.6f;  d.lifeMax = 0.9f;
		d.speedMin = 0.0f;  d.speedMax = 0.5f;
		d.radiusStart = 0.3f;  d.radiusEnd = 1.0f;            // 細く出て、少し広がって消える
		d.colorStart = Vector4(0.95f, 0.97f, 1.0f, 0.55f);  d.colorEnd = Vector4(0.9f, 0.92f, 0.95f, 0.0f);
		d.drag = 0.5f;  d.windFactor = 0.3f;
		return d;
	}

	ParticleDesc WingVapor()
	{
		ParticleDesc d;
		d.lifeMin = 0.18f;  d.lifeMax = 0.32f;
		d.speedMin = 0.0f;  d.speedMax = 1.0f;
		d.posJitter = 1.0f;                                   // 翼の上に、ばらけて湧く
		d.radiusStart = 0.8f;  d.radiusEnd = 2.0f;
		d.colorStart = Vector4(1.0f, 1.0f, 1.0f, 0.35f);  d.colorEnd = Vector4(0.95f, 0.97f, 1.0f, 0.0f);
		d.drag = 3.0f;
		return d;
	}

	ParticleDesc ShockCone()
	{
		ParticleDesc d;
		d.lifeMin = 0.10f;  d.lifeMax = 0.18f;
		d.speedMin = 3.0f;  d.speedMax = 6.0f;                // 機体のまわりへ、輪のように広がる
		d.spread = 1.0f;
		d.posJitter = 0.7f;
		d.radiusStart = 0.9f;  d.radiusEnd = 2.4f;
		d.colorStart = Vector4(1.0f, 1.0f, 1.0f, 0.22f);  d.colorEnd = Vector4(1.0f, 1.0f, 1.0f, 0.0f);
		d.drag = 2.0f;
		return d;
	}
}
