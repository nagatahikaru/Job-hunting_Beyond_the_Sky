#include "stdafx.h"
#include "GameDebugUi.h"
#include "imgui.h"
#include "../Object/ModelProfile.h"
#include "../Object/Actor/Aircraft.h"
#include "../SoundManager/SoundManager.h"

namespace debugui
{
    /// <summary>ライト（平行光・ポイント・スポット）の調整。</summary>
    void DrawLighting(LightData& light, SceneLight& sceneLight)
    {
        ImGui::Begin("Light");
        ImGui::SliderFloat3("Direction", &light.direction.x, -1.0f, 1.0f);
        sceneLight.SetDirection(Vector3(light.direction.x, light.direction.y, light.direction.z));
        ImGui::ColorEdit3("Color", &light.ligColor.x);
        sceneLight.SetColor(Vector3(light.ligColor.x, light.ligColor.y, light.ligColor.z));
        ImGui::ColorEdit3("Ambient", &light.ambientLight.x);
        sceneLight.SetAmbientLight(Vector3(light.ambientLight.x, light.ambientLight.y, light.ambientLight.z));
        ImGui::SliderFloat("Spec Pow", &light.specPow, 1.0f, 200.0f);
        sceneLight.SetSpecPow(light.specPow);
        ImGui::SliderFloat("Shadow Bias", &light.shadowBias, 0.000001f, 0.01f);
        sceneLight.SetShadowBias(light.shadowBias);
        ImGui::End();

        ImGui::Begin("PointLights");
        ImGui::SliderInt("Count", &light.numPtLights, 0, 4);
        sceneLight.SetNumPointLights(light.numPtLights);
        for (int i = 0; i < light.numPtLights; i++) {
            ImGui::PushID(i);                        // 同名ウィジェットの区別に必要
            if (ImGui::TreeNode("", "Light %d", i)) {
                ImGui::DragFloat3("Position", &light.ptLights[i].position.x, 5.0f);
                ImGui::ColorEdit3("Color", &light.ptLights[i].color.x);
                ImGui::DragFloat("Range", &light.ptLights[i].range, 5.0f, 0.0f, 2000.0f);
                ImGui::TreePop();
            }
            sceneLight.SetPointLight(i, light.ptLights[i]);
            ImGui::PopID();
        }
        ImGui::End();

        ImGui::Begin("SpotLights");
        ImGui::SliderInt("Count", &light.numSpLights, 0, 4);
        sceneLight.SetNumSpotLights(light.numSpLights);
        for (int i = 0; i < light.numSpLights; i++) {
            ImGui::PushID(i);
            if (ImGui::TreeNode("", "Light %d", i)) {
                ImGui::DragFloat3("Position", &light.spLights[i].position.x, 5.0f);
                ImGui::DragFloat3("Direction", &light.spLights[i].direction.x, 0.01f, -1.0f, 1.0f);
                ImGui::ColorEdit3("Color", &light.spLights[i].color.x);
                ImGui::DragFloat("Range", &light.spLights[i].range, 5.0f, 0.0f, 2000.0f);
                ImGui::DragFloat("Spot Angle", &light.spLights[i].spotAngle, 1.0f, 1.0f, 90.0f);
                ImGui::TreePop();
            }
            sceneLight.SetSpotLight(i, light.spLights[i]);
            ImGui::PopID();
        }
        ImGui::End();
    }

    void DrawPostEffects(BloomSettings& bloom, DofSettings& dof)
    {
        ImGui::Begin("Bloom");
        ImGui::Checkbox("Bloom", &bloom.isEnableBloom);
        ImGui::SliderFloat("Threshold", &bloom.bloomThreshold, 0.0f, 3.0f);
        ImGui::SliderFloat("Intensity", &bloom.bloomIntensity, 0.0f, 3.0f);
        ImGui::End();

        ImGui::Begin("DoF");
        ImGui::Checkbox("DoF", &dof.isEnable);
        ImGui::SliderFloat("FocusDistance", &dof.focusDistance, 0.0f, 3000.0f);
        ImGui::SliderFloat("FocusRange", &dof.focusRange, 10.0f, 2000.0f);
        ImGui::End();
    }

    /// <summary>全モデルの見た目の向き補正を、実行中に調整する（出た行を ModelProfile.h の表にコピーする）。</summary>
    void DrawModelProfiles()
    {
        ImGui::Begin("ModelProfiles");
        for (auto& kv : ModelProfiles::Get().Table()) {
            ImGui::PushID(kv.first.c_str());
            ImGui::Text("%s", kv.first.c_str());
            float v[3] = { kv.second.correctionDeg.x, kv.second.correctionDeg.y, kv.second.correctionDeg.z };
            if (ImGui::SliderFloat3("deg XYZ", v, -180.0f, 180.0f)) {
                kv.second.correctionDeg = Vector3(v[0], v[1], v[2]);
            }
            ImGui::Text("m_table[\"%s\"].correctionDeg = Vector3(%.0ff, %.0ff, %.0ff);",
                kv.first.c_str(), v[0], v[1], v[2]);
            ImGui::PopID();
            ImGui::Separator();
        }
        ImGui::End();
    }

    /// <summary>読み込めなかった音のファイルを表示する。</summary>
    void DrawSoundStatus()
    {
        ImGui::Begin("Sound");
        SoundManager& sm = SoundManager::Get();
        for (int i = 0; i < static_cast<int>(snd::Id::COUNT); i++) {
            const snd::Id id = static_cast<snd::Id>(i);
            if (!sm.IsLoaded(id)) ImGui::Text("missing: %s", sm.PathOf(id));
        }
        ImGui::End();
    }

    /// <summary>自機の武器の状態。player は nullptr でもよい。</summary>
    void DrawWeapon(const Aircraft* player)
    {
        ImGui::Begin("Weapon");
        if (player && Aircraft::Exists(player)) {
            const WeaponSystem& w = player->GetWeapon();
            ImGui::Text("Ammo: %d", w.GetAmmo());
            ImGui::ProgressBar(w.GetLockProgress());
            ImGui::Text(w.IsLocked() ? "LOCKED" : "-");
        }
        ImGui::End();
    }
}
