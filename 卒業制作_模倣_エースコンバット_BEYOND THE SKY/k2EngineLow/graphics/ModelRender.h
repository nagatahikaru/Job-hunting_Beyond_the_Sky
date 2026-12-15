//K2EngineLow/graphics/ModelRender.h(新規ファイル)
#pragma once

namespace nsK2EngineLow {
	class ModelRender
	{
	public:
		//初期化。Step1-1で書いたModelInitDataの設定をここに隠す。
		void Init(const char* tkmFilePath,
			 AnimationClip* animationClips=nullptr,
			const int numAnimationClips=0,
			const EnModelUpAxis enModelUpAxis= EnModelUpAxis::enModelUpAxisY,
			const bool castShadow=false,
			const bool receiveShadow=false);

		//　座標・回転・拡大は「覚えるだけ」。反映はUpdateでやる。
		void SetPosition(const Vector3& position) { m_position = position; };
		void SetRotation(const Quaternion& rotation) { m_rotation = rotation; };
		void SetScale(const Vector3& scale) { m_scale = scale; };

		void Update()//覚えた値をm_modelに反映する。
		{
			m_model.UpdateWorldMatrix(m_position, m_rotation, m_scale);
			if(m_castShadow)
			{
				m_shadowModel.UpdateWorldMatrix(m_position, m_rotation, m_scale);
			}

			if (m_skeleton.IsInited())
			{
				m_skeleton.Update(m_model.GetWorldMatrix());
			}

			if (m_isAnimated) {
				m_animation.Progress(g_gameTime->GetFrameDeltaTime() * m_animationSpeed);
			}
		}

		// アニメーションを再生する（clipNo は Init で渡した配列の番号）
		void PlayAnimation(const int clipNo,const float interpolateTime = 0.0f)
		{
			m_animation.Play(clipNo, interpolateTime);
		}

		void SetAnimationSpeed(const float speed) {m_animationSpeed = speed;}

		void Draw(RenderContext& rc)//描写
		{
			
			RenderingEngine::GetInstance().AddModel(m_model);
			if(m_castShadow)
			{
				RenderingEngine::GetInstance().AddShadowCaster(m_shadowModel);
			}
		}

	private:
		Model m_model;

		Vector3 m_position = Vector3::Zero;				//位置
		Vector3 m_scale = Vector3::One;					//拡大

		Quaternion m_rotation = Quaternion::Identity;	//回転
		Model m_shadowModel;

		Skeleton m_skeleton;			// 骨
		Animation m_animation;			// 再生の管理人

		float m_animationSpeed = 1.0f;

		bool m_isAnimated = false;		//クリップを渡されたか
		bool m_castShadow = false;		//影を落とすかどうか
		bool m_receiveShadow = false;	//影を受けるかどうか
	};
}
