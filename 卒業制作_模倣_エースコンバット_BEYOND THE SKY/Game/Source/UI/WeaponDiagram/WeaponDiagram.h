#pragma once
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 武装の図解（作業表 No.37）。画面の右下（ミサイルの残りの文字の左）に、上から見た機体の絵を四角で描き、
///   ・翼の下のミサイル（最大 4 発ぶん）：いまのミサイルの残りの数だけ、その種類の色で光らせる（空なら暗い）
///   ・機首の機関砲、尾のフレア：残りがあれば光らせる
/// 文字（「MLM 16」など）と同じ内容を、絵でもひと目で分かるようにする。
/// Hud が持ち、Hud::Update の中で呼ぶ。
/// </summary>
class WeaponDiagram
{
public:
	/// <summary>絵の部品を作る。Hud::Init の中で 1 回。cx, cy は絵の真ん中（画面の中心が 0）。</summary>
	void Init(ui::UIManager& ui, float cx, float cy);
	/// <summary>残りの数に合わせて、光らせる。</summary>
	void Update(const Aircraft* p, bool show);
	/// <summary>絵の真ん中を動かす（武器の表の行の数が変わったとき、表のすぐ上に付いていくように）。</summary>
	void SetCenter(float cx, float cy);

private:
	static constexpr int MISSILE_SLOTS = 4;   // 翼の下に描くミサイルの数
	static constexpr int PART_COUNT = 5 + MISSILE_SLOTS + 2;   // 部品の数（機体・ミサイル・機関砲・フレア）

	float m_cx = 0.0f, m_cy = 0.0f;           // いまの絵の真ん中
	ui::UIRect* m_parts[PART_COUNT] = {};     // 全部の部品（動かすときに使う）

	ui::UIRect* m_body[5] = {};               // 機体の絵（胴体・主翼・尾翼・左右の垂直尾翼の代わりの小さな四角）
	ui::UIRect* m_missile[MISSILE_SLOTS] = {};
	ui::UIRect* m_gun = nullptr;
	ui::UIRect* m_flare = nullptr;
};