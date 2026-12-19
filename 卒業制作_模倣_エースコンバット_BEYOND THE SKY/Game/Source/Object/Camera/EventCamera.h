#pragma once

class Aircraft;
class Wreck;

/// <summary>
/// 演出のカメラ。誘導路を走る自機のカットと、落ちていく機体（Wreck）を映す。
/// 何も頼まれていない間は、カメラに触らない。使う間は PlayerCamera を止めておく（SetPaused）。
/// 機体より後に更新する番号（1）で NewGO する。先に更新すると、映す相手が 1 フレームぶん遅れてゆれる。
/// </summary>
/// <example>
/// m_playerCamera->SetPaused(true);
/// m_eventCamera->Chase(wreck);      // 残骸を追う
/// m_eventCamera->Stop();            // 終わり
/// </example>
class EventCamera : public IGameObject
{
public:
	/// <summary>1 カット。はじめ（From）から終わり（To）へ、seconds 秒でなめらかに動く。</summary>
	struct Shot
	{
		float seconds;
		bool  onPlane;               // true = カメラの位置は機体からのずれ（機首が +Z）。false = ワールドの位置
		Vector3 eyeFrom, eyeTo;
		Vector3 lookFrom, lookTo;    // 見る場所（機体からのずれ）
	};

	/// <summary>機体を映すカットを始める。</summary>
	void PlayShot(const Shot& shot, const Aircraft* target);
	/// <summary>残骸を、後ろの少し上から追う。爆発したら、離れて全体を見せる。</summary>
	void Chase(const Wreck* wreck);
	/// <summary>残骸が落ちる所の地面の近くに立って、落ちてくるのを見上げる。</summary>
	void WatchGround(const Wreck* wreck);
	void Stop();

	void Update() override;

private:
	enum class Mode { None, Shot, Chase, Ground };
	void UpdateShot(float dt);
	void UpdateChase(float dt);

	Mode  m_mode = Mode::None;
	Shot  m_shot = {};
	const Aircraft* m_plane = nullptr;
	const Wreck* m_wreck = nullptr;
	float m_time = 0.0f;
	float m_angle = 0.0f;         // 追うカメラの、まわりの角度（ラジアン）
	float m_distance = 0.0f;
	Vector3 m_eye = Vector3::Zero;
	Vector3 m_look = Vector3::Zero;
};
