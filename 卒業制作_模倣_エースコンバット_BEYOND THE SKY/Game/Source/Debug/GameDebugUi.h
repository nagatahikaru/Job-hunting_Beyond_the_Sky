#pragma once

class Aircraft;

/// <summary>
/// 開発用の ImGui ウィンドウ群。Game から切り出したもの（Game は流れの管理だけにする）。
/// 値を持たず、渡されたものを表示・編集するだけ。中身は GameDebugUi.cpp。
/// </summary>
namespace debugui
{
    /// <summary>ライト（平行光・ポイント・スポット）の調整。</summary>
    void DrawLighting(LightData& light, SceneLight& sceneLight);

    /// <summary>ブルームと被写界深度。</summary>
    void DrawPostEffects(BloomSettings& bloom, DofSettings& dof);

    /// <summary>全モデルの見た目の向き補正を、実行中に調整する（出た行を ModelProfile.cpp の表にコピーする）。</summary>
    void DrawModelProfiles();

    /// <summary>読み込めなかった音のファイルを表示する。</summary>
    void DrawSoundStatus();

    /// <summary>自機の武器の状態。player は nullptr でもよい。</summary>
    void DrawWeapon(const Aircraft* player);
}
