#pragma once
#include "../../Object/ModelProfile.h"
#include "../../Effect/ParticleSystem.h"

class VisualManager;

/// <summary>
/// タイトルの後ろの空。機体 1 機・雲・海・空を出し、カメラの表（TitleBackground.cpp の SHOTS）どおりに見せる。
/// 機体は動かさず、雲と海を後ろへ流して、飛んでいるように見せる。
/// ミッション選択へ移るときは、BeginDeparture で、機体が加速して飛び去り、カメラが真後ろへ回り込んで見送る。
/// 作る・片付けるのは、GameLoop のタイトルの状態（片付けは、DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
class TitleBackground : public IGameObject
{
public:
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>タイトル用に作った空の実体と、雲のデータを片付ける。DeleteGO の前に 1 回呼ぶ。</summary>
	void Cleanup();

	/// <summary>飛び去る演出を始める（タイトルで A を押したとき）。</summary>
	void BeginDeparture();

private:
	void SetupSky();                  // 光・雲・空
	void SetupModels();               // 機体・海
	void UpdateScenery(float dt);     // 雲と海を後ろへ流し、機体を傾ける
	void UpdateCamera(float dt);      // カメラの表を進める
	void UpdateDeparture(float dt);   // 飛び去る機体と、後ろへ回り込むカメラ
	void SetupFlame();                // ジェットの炎の出し方
	void UpdateFlame(const Vector3& planePos, const Quaternion& rot, const Vector3& velocity, float dt);   // ノズルから炎を吹かせる

	VisualManager* m_visual = nullptr;
	ModelRender m_plane;
	ModelRender m_sea;
	const ModelProfile* m_profile = nullptr;   // 機体の見た目の向きの補正
	float m_time = 0.0f;                       // 機体の傾き用の秒
	float m_seaZ = 0.0f;                       // 海を流した量
	int   m_shot = 0;                          // いまのカメラの番号
	float m_shotTime = 0.0f;                   // いまのカメラの秒
	float m_planeScale = 1.0f;                 // 機体を、タイトル用の大きさ（全長 約 1.1 km）にする倍率
	Vector3 m_camOffset = Vector3::Zero;       // いまのカメラの位置（機体からのずれ）
	Vector3 m_lookOffset = Vector3::Zero;      // いま見ている場所（機体からのずれ）
	bool  m_departing = false;                 // 飛び去る演出の最中か
	float m_departTime = 0.0f;                 // 演出が始まってからの秒
	float m_camAngle0 = 0.0f;                  // 演出を始めたときの、機体のまわりのカメラの角度（ラジアン。0 = 前、π = 後ろ）
	float m_camRadius0 = 0.0f;                 // 演出を始めたときの、機体からの水平の距離
	float m_camHeight0 = 0.0f;                 // 演出を始めたときの、機体からの高さ
	ParticleSystem m_particles;                // タイトルだけの粒（ジェットの炎）
	ParticleEmitter m_flame[2];                // 左右のノズルの、橙の炎
	ParticleEmitter m_core[2];                 // 左右のノズルの、青白い芯
};
