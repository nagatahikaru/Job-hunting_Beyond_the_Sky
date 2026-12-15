#pragma once
#include <map>
#include <string>
#include <algorithm>

/// <summary>
/// モデル1種類ぶんの「見た目の向きの補正」。
/// 3D ソフトで作ったモデルの向き（機首の方向・上方向）が、ゲームの前提（機首 +Z・上 +Y）と
/// ずれているときに、その差を打ち消す回転（度）を持つ。
/// </summary>
struct ModelProfile
{
    Vector3 correctionDeg = Vector3::Zero;   // X → Y → Z の順に掛ける補正（度）
    /// <summary>
    /// モデルの大きさの倍率。ゲームの 1 単位 = 1 m なので、本物の大きさ ÷ モデルの寸法 にする。
    /// 例：戦闘機のモデルは全長 1106 なので、全長 19 m にするには 19 / 1106。
    /// </summary>
    float scale = 1.0f;

    /// <summary>補正を掛けた、モデルに設定する回転を返す。</summary>
    /// <param name="flight">飛行の向き（機体なら m_rot、ミサイルなら進行方向から作った回転）</param>
    Quaternion Compose(const Quaternion& flight) const;
};

/// <summary>
/// モデルのパスから ModelProfile を引く共有テーブル。機体もミサイルも同じ表を使う。
/// 表に無いモデルは補正なし(0,0,0)で自動登録される。
/// </summary>
class ModelProfiles
{
public:
    static ModelProfiles& Get();

    /// <summary>パスに対応するプロファイルを返す。ポインタは常に有効（std::map は要素が動かない）。</summary>
    ModelProfile* Find(const std::string& path) { return &m_table[Normalize(path)]; }

    /// <summary>ImGui 用：全エントリへのアクセス。</summary>
    std::map<std::string, ModelProfile>& Table() { return m_table; }

    /// <summary>大文字小文字と区切り文字の違いを吸収する（Enemy.tkm と enemy.tkm を同じ物として扱う）。</summary>
    static std::string Normalize(std::string p);

private:
    ModelProfiles();

    std::map<std::string, ModelProfile> m_table;
};
