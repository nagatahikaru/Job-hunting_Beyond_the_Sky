#pragma once

/// <summary>リザルトの 3D の場面のカメラ。左に戦果の枠が出るので、見せたい物が画面の右寄りに来るように向ける。</summary>
namespace resultview
{
	constexpr float SIDE = 0.40f;   // 見る点を、距離のこの割合だけ左へずらす（画角 60 度で、画面の中心から右へ 約 370 px）

	inline void LookAt(const Vector3& eye, const Vector3& subject)
	{
		Vector3 dir = subject - eye;
		Vector3 right(dir.z, 0.0f, -dir.x);   // 水平の右（上 × 前）
		if (right.Length() > 0.001f) right.Normalize();
		g_camera3D->SetPosition(eye);
		g_camera3D->SetTarget(subject - right * (dir.Length() * SIDE));
		g_camera3D->SetUp(Vector3::AxisY);
		g_camera3D->Update();
	}
}
