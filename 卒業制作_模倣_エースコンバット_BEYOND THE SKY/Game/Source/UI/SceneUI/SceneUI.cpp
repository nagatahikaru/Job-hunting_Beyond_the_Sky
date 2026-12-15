#include "stdafx.h"
#include "SceneUI.h"

void SceneUI::Build()
{
	OnBuild();
	m_curtain = m_ui.AddScreen({ 0.0f, 0.0f, 0.0f, 1.0f });   // 黒幕：一番手前。黒から明るくなって始まる
	m_ui.FadeTo(m_curtain, 0.0f, FadeInTime(), ui::Ease::OutCubic);
}

void SceneUI::Update(float dt)
{
	OnUpdate(dt);
	m_ui.Update(dt);
	m_ui.Draw();
}

void SceneUI::FadeOut(float seconds)
{
	m_ui.FadeTo(m_curtain, 1.0f, seconds, ui::Ease::InCubic);
}

void SceneUI::HideContents(float seconds)
{
	// 点滅は濃さの倍率なので、元の濃さを 0 にすれば一緒に消える。あとから明るくなる予定の部品も、ここで上書きして消す
	m_ui.ForEach([&](ui::UIElement* e) {
		if (e != m_curtain) m_ui.FadeTo(e, 0.0f, seconds, ui::Ease::OutCubic);
	});
}
