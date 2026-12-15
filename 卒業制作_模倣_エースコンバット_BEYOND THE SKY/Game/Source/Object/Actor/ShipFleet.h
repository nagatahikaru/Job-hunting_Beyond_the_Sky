#pragma once
#include <vector>

class Aircraft;

/// <summary>
/// 敵の艦隊（作業表 No.42）。演習のように、単縦陣（先頭の後ろに一列）でジグザグに走らせる。
///   先頭：基準の針路から、左右へ一定の角度を、一定の時間ごとに切り替えて走る（之字運動）。海域の外や陸が近いと、海域の真ん中へ向け直す。
///   後続：先頭が通った跡を、自分の順番 × 間隔だけさかのぼった点を「持ち場」にして、そこを追いかける（先頭が曲がった所で、順に曲がる）。
/// ゲームオブジェクトにはしない（終わるときに、船と一緒に片付けなくてよいように）。船（Aircraft）が毎フレーム呼ぶ。
/// 船を指すときは、毎回 Aircraft::Exists で、まだいるかを確かめる（沈んだ船は飛ばす。先頭が沈んだら、次の船が先頭）。
/// </summary>
namespace fleet
{
	/// <summary>艦隊を作り直す（SpawnShips で 1 回）。ships は先頭から順に。center は演習の海域の真ん中。</summary>
	void Reset(const std::vector<Aircraft*>& ships, float centerX, float centerZ);

	/// <summary>毎フレーム、どの船からでも呼んでよい。先頭の船から呼ばれたときだけ、針路を決めて、通った跡を記録する。</summary>
	void Update(const Aircraft* caller, float dt);

	/// <summary>この船が、いまの先頭か（艦隊に入っていなければ false）。</summary>
	bool IsLeader(const Aircraft* ship);

	/// <summary>先頭が向かう針路（Y 軸まわりの角度。ラジアン。0 = +Z、プラス = 右回り）。</summary>
	float LeaderYaw();

	/// <summary>
	/// 後続の船の持ち場（先頭の跡を、生きている順番 × 間隔だけさかのぼった点）と、そこから少し先の、舵を向ける点。
	/// 先頭・艦隊に入っていない船なら false。
	/// </summary>
	bool SlotPoint(const Aircraft* ship, float& slotX, float& slotZ, float& aimX, float& aimZ);
}
