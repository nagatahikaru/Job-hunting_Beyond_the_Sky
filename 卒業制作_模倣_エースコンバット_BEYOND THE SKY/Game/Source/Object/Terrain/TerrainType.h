#pragma once

/// 地形の種類（どのモデルを地面にするか）
enum class TerrainType
{
	Sea,            // 海だけ
	Mountain,       // 山岳（まわりは海）
	City,           // 市街地（まわりは海）
	MountainCity,   // 山の谷に市街地がある（まわりは海）
	Coast,          // 大陸の海岸（作業表 No.43）：出撃は海岸の上、前に浜・丘・山が続く（後ろが海）。coastline.tkm
	Inland,         // 内陸（作業表 No.43）：海の無い広い陸（山・谷・平地。まわりを山なみが囲む）。inland.tkm
};
