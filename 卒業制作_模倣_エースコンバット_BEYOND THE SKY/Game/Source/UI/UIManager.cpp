#include "stdafx.h"
#include "UIManager.h"
#include <cmath>
#include <cstdio>

namespace ui {

void UIRect::Init()
{
	SpriteInitData init;
	init.m_ddsFilePath[0] = "Assets/modelData/preset/WhiteMap.DDS";   // 白の絵（NullAlbedoMap は赤みがかっていて、色が赤にかたよった）
	init.m_fxFilePath = "Assets/shader/sprite.fx";
	init.m_width = BASE;
	init.m_height = BASE;
	init.m_alphaBlendMode = AlphaBlendMode_Trans;
	m_sprite.Init(init);
}

UIRect* UIManager::AddRect(float x, float y, float width, float height, const Vector4& color)
{
	auto e = std::make_unique<UIRect>();
	e->Init();
	e->pos = { x, y }; e->w = width; e->h = height; e->color = color;
	UIRect* p = e.get();
	m_elements->push_back(std::move(e));
	return p;
}

UIRect* UIManager::AddScreen(const Vector4& color)
{
	return AddRect(0.0f, 0.0f, static_cast<float>(FRAME_BUFFER_W), static_cast<float>(FRAME_BUFFER_H), color);
}

UIImage* UIManager::AddImage(const char* path, float x, float y, float width, float height, const Vector4& color)
{
	auto e = std::make_unique<UIImage>();
	e->Init(path, width, height);
	e->pos = { x, y }; e->color = color;
	UIImage* p = e.get();
	m_elements->push_back(std::move(e));
	return p;
}

void UIManager::Update(float dt)
{
	m_mover.Update(dt);
	m_rotator.Update(dt);
	m_fader.Update(dt);
	m_scaler.Update(dt);
	m_sizer.Update(dt);
	m_blinker.Update(dt);
}

void UIManager::Clear()
{
	// 動きは部品を指しているので、部品より先に捨てる
	m_mover.Clear(); m_rotator.Clear(); m_fader.Clear();
	m_scaler.Clear(); m_sizer.Clear(); m_blinker.Clear();
	m_elements->clear();
}

UIText* UIManager::AddText(const wchar_t* text, float x, float y, float scale, const Vector4& color)
{
	auto e = std::make_unique<UIText>();
	e->SetText(text);
	e->pos = { x, y }; e->scale = scale; e->color = color;
	UIText* p = e.get();
	m_elements->push_back(std::move(e));
	return p;
}

void UIManager::Draw()
{
	std::shared_ptr<ElementList> list = m_elements;   // 描くのはあとなので、部品の入れ物を一緒に持たせる
	const int profId = m_profId;   // 計測の名前（FPS の調査。-1 なら測らない）
	const bool textOnTop = m_textOnTop;   // 文字を最後にまとめて描くか（SetTextOnTop）
	RenderingEngine::GetInstance().AddUIDraw([list, profId, textOnTop](RenderContext& rc) {
		const long long start = (profId >= 0) ? prof::Now() : 0;
		int texts = 0, chars = 0, others = 0, batches = 0;   // 描いた数（計測用）
		if (textOnTop) {
			// 四角・画像を追加した順に描いてから、見えている文字だけを 1 回のまとめ描きで描く。
			// まとめ描き（Begin / End）は 1 回ごとに重いので、回数を UI ごとに 1 回にする（FPS の調査で分かった）
			for (auto& e : *list) {
				if (e->AsText()) continue;
				if (e->IsShown()) others++;
				e->Draw(rc);
			}
			UIText* batch = nullptr;
			for (auto& e : *list) {
				UIText* t = e->AsText();
				if (t == nullptr || !t->IsShown()) continue;   // 見えている文字が無ければ、まとめ描き自体をしない
				if (!batch) { batch = t; batch->BeginBatch(rc); batches++; }
				texts++;
				chars += t->Length() * (t->HasShadow() ? 5 : 1);
				t->DrawInBatch(rc);
			}
			if (batch) batch->EndBatch(rc);
		}
		else {
			// 追加した順に重なる（あとのものが手前）。文字が続くあいだは、Begin / End を 1 回にまとめる
			UIText* batch = nullptr;
			for (auto& e : *list) {
				if (UIText* t = e->AsText()) {
					if (!batch) { batch = t; batch->BeginBatch(rc); batches++; }
					if (t->IsShown()) { texts++; chars += t->Length() * (t->HasShadow() ? 5 : 1); }
					t->DrawInBatch(rc);
				}
				else {
					if (batch) { batch->EndBatch(rc); batch = nullptr; }
					if (e->IsShown()) others++;
					e->Draw(rc);
				}
			}
			if (batch) batch->EndBatch(rc);
		}
		if (profId >= 0) prof::AddUICounts(static_cast<prof::Id>(profId), prof::Now() - start, texts, chars, others, batches);
	});
}

bool UIManager::IsAnyAnimating() const
{
	return m_mover.IsAnimating() || m_rotator.IsAnimating() || m_fader.IsAnimating()
		|| m_scaler.IsAnimating() || m_sizer.IsAnimating();
}

void UIRect::Draw(RenderContext& rc)
{
	if (!visible) return;
	const float a = color.w * blinkMul;
	if (a <= 0.001f) return;

	m_sprite.SetMulColor({ color.x, color.y, color.z, a });
	Quaternion rot;
	rot.SetRotationDeg(Vector3::AxisZ, rotationDeg);
	m_sprite.Update(Vector3(pos.x, pos.y, 0.0f), rot, Vector3(w / BASE * scale, h / BASE * scale, 1.0f));
	m_sprite.Draw(rc);
}

// DDS の先頭から、画像の幅と高さを読む（読めなければ 0 のまま）
static void ReadDdsSize(const char* path, float& width, float& height)
{
	FILE* fp = nullptr;
	if (fopen_s(&fp, path, "rb") != 0 || !fp) return;
	unsigned char head[20] = {};
	if (fread(head, 1, sizeof(head), fp) == sizeof(head) && head[0] == 'D' && head[1] == 'D' && head[2] == 'S') {
		height = static_cast<float>(head[12] | (head[13] << 8) | (head[14] << 16));
		width  = static_cast<float>(head[16] | (head[17] << 8) | (head[18] << 16));
	}
	fclose(fp);
}

void UIImage::Init(const char* path, float width, float height)
{
	if (width <= 0.0f || height <= 0.0f) ReadDdsSize(path, width, height);   // 大きさ省略：画像そのままの大きさ
	w = width; h = height;
	m_baseW = width > 1.0f ? width : 1.0f;
	m_baseH = height > 1.0f ? height : 1.0f;
	SpriteInitData init;
	init.m_ddsFilePath[0] = path;
	init.m_fxFilePath = "Assets/shader/sprite.fx";
	init.m_width = static_cast<UINT>(m_baseW);
	init.m_height = static_cast<UINT>(m_baseH);
	init.m_alphaBlendMode = AlphaBlendMode_Trans;
	m_sprite.Init(init);
}

void UIImage::Draw(RenderContext& rc)
{
	if (!visible) return;
	const float a = color.w * blinkMul;
	if (a <= 0.001f) return;

	m_sprite.SetMulColor({ color.x, color.y, color.z, a });
	Quaternion rot;
	rot.SetRotationDeg(Vector3::AxisZ, rotationDeg);
	m_sprite.Update(Vector3(pos.x, pos.y, 0.0f), rot, Vector3(w / m_baseW * scale, h / m_baseH * scale, 1.0f));
	m_sprite.Draw(rc);
}

void UIText::Draw(RenderContext& rc)
{
	m_font.Begin(rc);
	DrawInBatch(rc);
	m_font.End(rc);
}

namespace {
	const float CHAR_W = 21.9f;   // 半角 1 文字の幅（scale 1.0 のとき）。全角（日本語）はちょうど 2 倍（myfile.spritefont の字の送り幅で確かめた：半角 22、全角 44）
	const float HALF_H = 34.0f;   // 基準から、文字の見た目の中心までの下がり（scale 1.0 のとき）

	// 全角（日本語・全角の記号）か。全角は、半角 2 つぶんの幅で描かれる
	bool IsWide(wchar_t c)
	{
		return (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3)
			|| (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60)
			|| (c >= 0xFFE0 && c <= 0xFFE6);
	}

	// 半角何文字ぶんの幅か（全角は 2 と数える）
	float Cells(const std::wstring& s)
	{
		float n = 0.0f;
		for (wchar_t c : s) n += IsWide(c) ? 2.0f : 1.0f;
		return n;
	}
}

float UIText::DrawScale() const
{
	if (maxWidth <= 0.0f) return scale;
	const float full = Cells(m_text) * CHAR_W * scale;
	return (full > maxWidth && full > 0.0f) ? scale * (maxWidth / full) : scale;
}

float UIText::Width() const
{
	return Cells(m_text) * CHAR_W * DrawScale();
}

void UIText::DrawInBatch(RenderContext& rc)
{
	if (!visible) return;
	const float a = color.w * blinkMul;
	if (a <= 0.001f) return;

	// エンジンの文字は「左上が基準」。文字の数（全角は 2 つぶん）から幅を求めて、pos が pivot の位置になるようにずらす。
	// 前は全角も 1 文字と数えていたので、日本語を中央にそろえると右へずれて、枠からはみ出していた
	const float s = DrawScale();
	const float width = Cells(m_text) * CHAR_W * s;
	// 回すとき：エンジンの文字は左上の角を中心に、四角（スプライト）と逆の向きに回る。
	// 角の位置を pos のまわりに回しておき、角度の符号も逆にして渡すと、四角と同じ向き（プラスで左回り）に、pos を中心に回る
	const float rad = rotationDeg * 3.14159265f / 180.0f;
	const float ox = -width * m_pivot.x;                 // pos から見た、左上の角（回す前）
	const float oy = HALF_H * 2.0f * s * m_pivot.y;
	const float dx = pos.x + ox * std::cos(rad) - oy * std::sin(rad);
	const float dy = pos.y + ox * std::sin(rad) + oy * std::cos(rad);

	// 文字の座標は UI_SPACE（スプライトとは別のものさし）なので、比率で合わせる
	const float k = static_cast<float>(UI_SPACE_WIDTH) / static_cast<float>(FRAME_BUFFER_W);
	m_font.Draw(m_text.c_str(), Vector2(dx * k, dy * k),
		Vector4(color.x, color.y, color.z, a), -rad, s, Vector2(0.0f, 0.0f));
}

void UIText::SetShadow(bool on, float offset, const Vector4& c)
{
	m_hasShadow = on;
	m_font.SetShadowParam(on, offset, c);
}

void SetLabel(UIText* t, const wchar_t* s, float x, float y, float scale, bool center)
{
	t->SetText(s);
	t->scale = scale;
	t->pos = { x, y };
	t->SetPivot(center ? 0.5f : 0.0f, 0.5f);
}

UIText* AddLabel(UIManager& ui, const wchar_t* s, float x, float y, float scale, const Vector4& color, bool center)
{
	UIText* t = ui.AddText(L"", 0.0f, 0.0f, scale, color);
	SetLabel(t, s, x, y, scale, center);
	return t;
}

}   // namespace ui
