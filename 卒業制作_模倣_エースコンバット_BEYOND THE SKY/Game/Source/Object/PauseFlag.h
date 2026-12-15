#pragma once

/// <summary>
/// ポーズ中かどうかの旗。Game の流れ（Paused 状態）が立てて、動かしたくない物（機体・ミサイル・カメラ・天候）が見る。
/// 描画は止めない（画面は止まった絵のまま出る）。止めたい物の Update の先頭で IsPaused() を見て、true なら return する。
/// </summary>
namespace pauseflag
{
    /// <summary>旗そのもの（直接は触らず、Set / IsPaused を使う）。</summary>
    inline bool& Flag() { static bool f = false; return f; }
    /// <summary>ポーズ中なら true。</summary>
    inline bool IsPaused() { return Flag(); }
    /// <summary>ポーズの入り・出で呼ぶ。</summary>
    inline void Set(bool paused) { Flag() = paused; }
}
