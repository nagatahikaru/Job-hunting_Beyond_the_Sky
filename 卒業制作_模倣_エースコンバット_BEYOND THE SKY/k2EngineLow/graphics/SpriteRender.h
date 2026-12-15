//K2EngineLow/graphics/SpriteRender.h(新規ファイル)
#pragma once

namespace nsK2EngineLow {
	class SpriteRender
	{
	public:
		//初期化。Step1-1で書いたSpriteInitDataの設定をここに隠す。
		void Init(const char* dddsFilePath, float width, float height);

		//　座標・回転・拡大は「覚えるだけ」。反映はUpdateでやる。
		void SetPosition(const Vector3& position) { m_position = position; };
		void SetRotation(const Quaternion& rotation) { m_rotation = rotation; };
		void SetScale(const Vector3& scale) { m_scale = scale; };

		void Update();					//覚えた値をm_spriteに反映する。
		void Draw(RenderContext& rc);	//描写

	private:
		Sprite m_sprite;								//仕事を投げる先

		Vector3 m_position = Vector3::Zero;				//位置
		Vector3 m_scale = Vector3::One;					//拡大

		Quaternion m_rotation = Quaternion::Identity;	//回転

	};
}
