#pragma once

class Aircraft;

// パイロットが決める「操縦入力」。値は -1〜1
struct FlightInput
{
    float pitch = 0.0f;   // +: 機首を下げる側（スティック上）
    float roll = 0.0f;
    float yaw = 0.0f;
    float throttle = 0.0f;   // +: 加速、-: 減速
    bool  fire = false;      // ミサイル（押した瞬間）
    bool  gun = false;       // 機関砲（押している間、撃ち続ける）
    bool  sharpTurn = false; // 急旋回（押している間）。機首の上げ下げとロールが速くなる代わりに、引くほど速度が落ちる
    bool  switchWeapon = false; // ミサイルの種類を切り替える（押した瞬間）
    bool  switchTarget = false; // 狙う相手を切り替える（押した瞬間）
    bool  flare = false;        // フレアを撒く（押した瞬間）。自分を追うミサイルを、ある確率でそらす
};

// 入力を決める人。機体は、これを持ち替えるだけで、自機にも AI にもなる
class IPilot
{
public:
    virtual ~IPilot()
    {
    }
    IPilot() {}
    virtual FlightInput Decide(const Aircraft& self, float dt) = 0;
};