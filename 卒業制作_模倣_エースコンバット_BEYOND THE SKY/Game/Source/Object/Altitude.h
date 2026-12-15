#pragma once

/// <summary>
/// 高さの基準（単位 m）。地面のモデル（ground.tkm）を高さ 0 m として決めている。
/// 実際の戦闘機の運用に合わせて、戦闘の主な場所を 1500〜12000 m にした。
/// 高さに関係する数字（機体の初期位置、AI の高度、雲、風）は、ここを見て決める。
/// </summary>
namespace altitude
{
	/// <summary>地面の高さ。</summary>
	constexpr float GROUND = 0.0f;

	/// <summary>戦闘してよい高さの下限。これより低いと、AI は強制的に上昇する（訓練の「ハードデッキ」に当たる）。</summary>
	constexpr float COMBAT_MIN = 1000.0f;   // 作業表 No.20：1500 → 1000（低い所の戦いも増やす）
	/// <summary>AI の巡航高度と、戦闘開始時の機体の高さ。</summary>
	constexpr float CRUISE = 6000.0f;
	/// <summary>戦闘してよい高さの上限。これより高いと、AI は強制的に降下する（実際の機体は 15000〜20000 m で性能が落ちる）。</summary>
	constexpr float COMBAT_MAX = 20400.0f;   // 12000 の 1.7 倍

	/// <summary>
	/// これより高いと、画面に ALTITUDE HIGH の警告を出す（空気が薄く、推力・旋回が目に見えて落ちてくる高さ）。
	/// 全開で水平に飛び続けられる限界（上昇限度）は、FlightModel の数値でおよそ 16400 m。
	/// 作業表 No.20 で、上も下も広げた（前は 警告 13000 m・上昇限度 約 15000 m）。仕組み（薄い空気・フレームアウト）はそのまま
	/// </summary>
	constexpr float WARN_HIGH = 14500.0f;

	/// <summary>
	/// 空気が薄くなる影響の基準の高さ。これより下は、性能が落ちない（ここより上ほど、推力・旋回が落ち、失速しやすい）。
	/// 6000 → 8000 にして、上昇限度を約 15000 → 約 16400 m に上げた（空気の濃さの比が同じになる高さが、そのぶん上がる）。
	/// </summary>
	constexpr float THIN_AIR_START = 8000.0f;
	/// <summary>これより高い所で失速するほど遅くなると、エンジンが止まりかける（フレームアウト）。</summary>
	constexpr float FLAMEOUT_ALT = 15500.0f;
	/// <summary>止まったエンジンは、これより低く降りるまで、かけ直せない（空気が濃くないと火が付かない）。</summary>
	constexpr float RELIGHT_ALT = 12500.0f;

	/// <summary>
	/// 雲の中で機体に氷が付く高さの範囲（この間の雲の中だけ、着氷が進む）。
	/// 現実では、0〜−20℃くらいの雲に、凍らずに残った水滴（過冷却水滴）が多く、機体に当たって凍る。
	/// </summary>
	constexpr float CLOUD_ICE_MIN = 6000.0f;
	constexpr float CLOUD_ICE_MAX = 8500.0f;
	// CLOUD_ICE_MAX より高い雲は、水滴が凍りきった氷の粒（氷晶）でできている。長くいると、氷の粒で機体が少しずつ傷む（WeatherStatus）
	/// <summary>地面（山・町・海）までの高さがこれより低いと、画面に薄赤と ALTITUDE LOW の警告を出す。</summary>
	constexpr float GROUND_WARN = 1800.0f;   // 下限を下げたので、警告も 2500 → 1800（低く飛ぶたびに出続けないように）
	/// <summary>地面までの高さがこれより低いと、PULL UP（引き起こせ）の警告に変わる。</summary>
	constexpr float GROUND_DANGER = 800.0f;  // 1200 → 800

	/// <summary>ランダムに置く雲の高さの範囲。</summary>
	constexpr float CLOUD_MIN = 3000.0f;
	constexpr float CLOUD_MAX = 9000.0f;
	/// <summary>嵐の上に置く雨雲の高さ。</summary>
	constexpr float STORM_CLOUD = 5000.0f;

	/// <summary>風がいちばん強くなる高さ（これより上は同じ強さ）。地面近くは 0.6 倍、この高さで 1.2 倍。</summary>
	constexpr float WIND_FULL = 12000.0f;
}
