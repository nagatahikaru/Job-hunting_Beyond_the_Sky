#include "stdafx.h"
#include "AeroEffects.h"
#include "../Object/Actor/Aircraft.h"
#include <algorithm>

namespace {
	// ---- 出す場所（機体の中心からのずれ、m。機体は全長 19 m・翼の幅 12.4 m）----
	const float WINGTIP_SIDE = 6.2f;      // 翼端：左右
	const float WINGTIP_BACK = 3.4f;      // 翼端：後ろ（翼の後ろの縁のあたり）
	const float WING_ROOT_SIDE = 2.9f;    // 翼の上の雲：左右（翼の付け根と翼端の間）
	const float WING_ROOT_BACK = 2.1f;    // 翼の上の雲：後ろ
	const float WING_UP = 0.5f;           // 翼の上の雲：翼より少し上
	const float CONE_FORWARD = 1.0f;      // 機体を包む輪：中心より少し前

	// ---- いつ・どれだけ出すか（速さは m/s）----
	const float TRAIL_SPEED_MIN = 240.0f;    // これより遅いと、翼端の筋は出ない
	const float TRAIL_SPEED_FULL = 560.0f;   // これより速いと、いちばん出やすい
	const float TRAIL_PULL_GAIN = 1.3f;      // 引き具合 → 濃さ
	const float HUMID_ALT = 8000.0f;         // これより低いほど、空気が湿っていて、筋が出やすい
	const float HUMID_BONUS = 0.25f;         // 低空でいちばん足される濃さ
	const float CLOUD_BONUS = 0.4f;          // 雲の中で足される濃さ（雲の濃さ 1 のとき）
	const float TRAIL_MIN = 0.12f;           // これより薄いときは、出さない
	const float TRAIL_RATE = 90.0f;          // 濃さ 1 のときの、1 秒あたりの粒の数（片側）
	const float TRAIL_ALPHA = 0.55f;         // 濃さ 1 のときの、粒の濃さ
	const float FADE_SPEED = 8.0f;           // 濃さを、なめらかに変える速さ

	const float VAPOR_PULL_MIN = 0.8f;       // 翼の上の雲：これより強く引いたとき（急旋回中）
	const float VAPOR_RATE = 45.0f;
	const float VAPOR_ALPHA = 0.35f;
	const float VAPOR_FOLLOW = 0.9f;         // 翼の上の雲は、機体と一緒に少し進む（翼に付いて見える）

	const float CONE_SPEED_MIN = 580.0f;     // 機体を包む輪：これより速いとき（最高は 640）
	const float CONE_SPEED_MAX = 640.0f;
	const float CONE_RATE = 40.0f;
	const float CONE_ALPHA = 0.22f;

	// エンジンの炎（作業表 No.46）：全開（スロットル 85% 以上で出はじめ、100% でいちばん強い）
	const float BURNER_BACK = 9.3f;          // 噴射口：中心から後ろ（尾の端は約 9.4 m）
	const float BURNER_SIDE = 0.8f;          // 噴射口：左右（エンジン 2 つ）
	const float BURNER_UP = 0.1f;
	const float BURNER_THROTTLE = 0.85f;     // これより上で炎を出す
	const float BURNER_RATE = 160.0f;        // いちばん強いときの、1 秒あたりの粒の数（片側）
	const float BURNER_FOLLOW = 8.0f;        // 強さを変える速さ

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	// 炎の粒：機体と一緒に進みながら、少しだけ後ろへ伸びて、すぐ消える（噴射口に付いた短い炎に見える）
	ParticleDesc BurnerDesc()
	{
		ParticleDesc d;  d.glow = true;
		d.lifeMin = 0.05f; d.lifeMax = 0.09f;
		d.speedMin = 40.0f; d.speedMax = 70.0f;   // 機体から見て後ろへ（毎フレーム、向きを入れる）
		d.spread = 0.05f;
		d.radiusStart = 0.75f; d.radiusEnd = 0.25f;
		d.colorStart = Vector4(3.0f, 1.7f, 0.7f, 0.9f); d.colorEnd = Vector4(1.4f, 0.35f, 0.05f, 0.0f);
		return d;
	}
}

void AeroEffects::Init()
{
	for (int i = 0; i < 2; i++) {
		m_tipTrail[i].desc = ParticlePreset::WingtipVapor();
		m_wingVapor[i].desc = ParticlePreset::WingVapor();
	}
	m_shockCone.desc = ParticlePreset::ShockCone();
	for (int i = 0; i < 2; i++) m_burner[i].desc = BurnerDesc();
	Reset();
}

void AeroEffects::Reset()
{
	for (int i = 0; i < 2; i++) { m_tipTrail[i].Reset(); m_wingVapor[i].Reset(); }
	m_shockCone.Reset();
	for (int i = 0; i < 2; i++) m_burner[i].Reset();
	m_intensity = 0.0f;
	m_burnerLevel = 0.0f;
}

void AeroEffects::Update(const Aircraft& a, float pull, bool sharpTurn, float dt)
{
	const Vector3 pos = a.GetPosition();
	const Vector3 fwd = a.GetForward();
	const Vector3 right = a.GetRight();
	const Vector3 up = a.GetUp();
	const float speed = a.GetSpeed();

	// 1) 翼端の白い筋：引くほど・速いほど・湿っているほど濃い
	const float speedFactor = Clamp01((speed - TRAIL_SPEED_MIN) / (TRAIL_SPEED_FULL - TRAIL_SPEED_MIN));
	const float humid = HUMID_BONUS * Clamp01(1.0f - pos.y / HUMID_ALT) + CLOUD_BONUS * a.GetWeather().density;
	const float target = Clamp01(pull * TRAIL_PULL_GAIN * speedFactor + (pull > 0.2f ? humid * speedFactor : 0.0f));
	m_intensity += (target - m_intensity) * (std::min)(1.0f, FADE_SPEED * dt);

	for (int i = 0; i < 2; i++) {
		const float side = (i == 0) ? 1.0f : -1.0f;
		const Vector3 tip = pos + right * (WINGTIP_SIDE * side) - fwd * WINGTIP_BACK;
		if (m_intensity > TRAIL_MIN) {
			m_tipTrail[i].desc.colorStart.w = TRAIL_ALPHA * m_intensity;   // 粒は出た瞬間の設定をコピーするので、毎フレーム変えてよい
			m_tipTrail[i].rate = TRAIL_RATE * m_intensity;
			m_tipTrail[i].Update(tip, dt);                                 // 空中に置いていく（機体の速度を足さない）＝筋になる
		}
		else {
			m_tipTrail[i].Reset();
		}
	}

	// 2) 翼の上の白い雲：急旋回で強く引いたときだけ
	const float vapor = sharpTurn ? Clamp01((pull - VAPOR_PULL_MIN) / (1.8f - VAPOR_PULL_MIN)) * speedFactor : 0.0f;
	for (int i = 0; i < 2; i++) {
		const float side = (i == 0) ? 1.0f : -1.0f;
		const Vector3 wing = pos + right * (WING_ROOT_SIDE * side) - fwd * WING_ROOT_BACK + up * WING_UP;
		if (vapor > 0.05f) {
			m_wingVapor[i].desc.colorStart.w = VAPOR_ALPHA * vapor;
			m_wingVapor[i].rate = VAPOR_RATE * vapor;
			m_wingVapor[i].Update(wing, dt, fwd * (speed * VAPOR_FOLLOW));   // 機体と一緒に進む＝翼に付いて見える
		}
		else {
			m_wingVapor[i].Reset();
		}
	}

	// 3) 機体を包む白い輪：最高速度の近く
	const float cone = Clamp01((speed - CONE_SPEED_MIN) / (CONE_SPEED_MAX - CONE_SPEED_MIN));
	if (cone > 0.05f) {
		m_shockCone.desc.colorStart.w = CONE_ALPHA * cone;
		m_shockCone.rate = CONE_RATE * cone;
		m_shockCone.Update(pos + fwd * CONE_FORWARD, dt, fwd * speed);
	}
	else {
		m_shockCone.Reset();
	}

	// 4) エンジンの炎：全開の間だけ（エンジンが止まっていれば出さない）
	const float throttle = a.GetThrottle() * a.GetEngine().Output();
	const float burnerTarget = Clamp01((throttle - BURNER_THROTTLE) / (1.0f - BURNER_THROTTLE));
	m_burnerLevel += (burnerTarget - m_burnerLevel) * (std::min)(1.0f, BURNER_FOLLOW * dt);
	for (int i = 0; i < 2; i++) {
		const float side = (i == 0) ? 1.0f : -1.0f;
		const Vector3 nozzle = pos - fwd * BURNER_BACK + right * (BURNER_SIDE * side) + up * BURNER_UP;
		if (m_burnerLevel > 0.05f) {
			m_burner[i].desc.direction = fwd * -1.0f;                  // 後ろへ伸びる
			m_burner[i].desc.colorStart.w = 0.9f * m_burnerLevel;
			m_burner[i].rate = BURNER_RATE * m_burnerLevel;
			m_burner[i].Update(nozzle, dt, fwd * speed);              // 機体と一緒に進む＝噴射口に付いて見える
		}
		else {
			m_burner[i].Reset();
		}
	}
}
