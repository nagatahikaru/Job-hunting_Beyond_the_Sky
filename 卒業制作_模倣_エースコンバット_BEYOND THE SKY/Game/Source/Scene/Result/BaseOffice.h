#pragma once

/// <summary>
/// リザルトの後ろの 3D：基地の部屋（作戦空域から出て負けたとき）。
///   ・部屋（office.tkm）の机で、パイロット（pilot.tkm・pilot_head.tkm・pilot_arm.tkm）が反省文（office_paper.tkm）を書いている。
///     モデルは、どれも箱を組んだ自作のもの（make_result_scenes.ps1）。
///   ・右腕を小さく動かして書いている様子にし、頭はときどき少し傾ける。
///   ・カメラは、パイロットの斜め後ろ・肩の上から、机と紙が見える向きで、ゆっくり横へ揺れる。
///   ・光（向き・色・環境光・点光源）とカメラの近い・遠いは、来たときの値を覚えて、Cleanup で戻す（整備場と同じ）。
/// 作る・片付けるのは GameLoop の ResultScene（片付けは、DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
class BaseOffice : public IGameObject
{
public:
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>光とカメラを、来たときの値に戻す。DeleteGO の前に 1 回呼ぶ。</summary>
	void Cleanup();

private:
	void SetupLight();
	void UpdatePilot(float t);        // 書く腕と、頭の傾き
	void UpdateCamera(float t);

	ModelRender m_room;    // 部屋と家具
	ModelRender m_body;    // パイロットの体（座った形）
	ModelRender m_head;    // 頭（首の付け根が原点）
	ModelRender m_arm;     // 右腕とペン（肩が原点）
	ModelRender m_paper;   // 反省文の紙
	LightData m_savedLight;                // 来たときの光
	float m_savedNear = 0.0f;
	float m_savedFar = 0.0f;
	bool  m_saved = false;
	float m_time = 0.0f;                   // 場面が始まってからの秒
};
