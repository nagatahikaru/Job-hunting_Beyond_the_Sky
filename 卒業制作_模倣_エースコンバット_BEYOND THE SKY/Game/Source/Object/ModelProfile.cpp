#include "stdafx.h"
#include "ModelProfile.h"
#include "Actor/ShipHull.h"

Quaternion ModelProfile::Compose(const Quaternion& flight) const
{
    Quaternion qx, qy, qz;
    qx.SetRotationDeg(Vector3::AxisX, correctionDeg.x);
    qy.SetRotationDeg(Vector3::AxisY, correctionDeg.y);
    qz.SetRotationDeg(Vector3::AxisZ, correctionDeg.z);
    Quaternion r = qx;
    r.Multiply(qy);
    r.Multiply(qz);
    r.Multiply(flight);              // 最後に、飛行の向きを掛ける
    return r;
}

ModelProfiles& ModelProfiles::Get()
{
    static ModelProfiles inst;
    return inst;
}

std::string ModelProfiles::Normalize(std::string p)
{
    for (char& c : p) {
        if (c == '\\') c = '/';
        else if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    return p;
}

ModelProfiles::ModelProfiles()
{
    // ★ 新しいモデルを追加したら、ここに1行足す（ImGui の ModelProfiles ウィンドウで調整して、出た行をコピー）
    m_table["assets/modeldata/fighteraircraft.tkm"].correctionDeg = Vector3(-90.0f, 180.0f, 0.0f);
    m_table["assets/modeldata/fighter.tkm"].correctionDeg = Vector3(0.0f, 0.0f, 0.0f);
    m_table["assets/modeldata/missile.tkm"].correctionDeg = Vector3(90.0f, 0.0f, 0.0f);

    // 本物の大きさにする倍率（ゲームの 1 単位 = 1 m）。モデルの寸法は tkm の頂点の範囲から測った値
    m_table["assets/modeldata/fighteraircraft.tkm"].scale = 19.0f / 1106.0f;   // 全長 1106 → 19 m（F-15・F-22 くらい。翼の幅は 12.4 m になる）
    m_table["assets/modeldata/missile.tkm"].scale = 3.7f / 298.0f;             // 全長 298 → 3.7 m（中距離ミサイルくらい）
    m_table["assets/modeldata/ship.tkm"].scale = shiphull::SCALE;              // 全長は ShipHull.h の LENGTH で決める（当たり判定・間隔・演出も一緒に変わる）

    // 新しい戦闘機は、はじめから m 単位・機首が +Z で作ってあるので、向きも大きさも直さない（全長 19.7 m、翼の幅 13 m）
    m_table["assets/modeldata/fighter_ally.tkm"].correctionDeg = Vector3(0.0f, 0.0f, 0.0f);
    m_table["assets/modeldata/fighter_enemy.tkm"].correctionDeg = Vector3(0.0f, 0.0f, 0.0f);
    m_table["assets/modeldata/fighter_ally.tkm"].scale = 1.0f;
    m_table["assets/modeldata/fighter_enemy.tkm"].scale = 1.0f;
}
