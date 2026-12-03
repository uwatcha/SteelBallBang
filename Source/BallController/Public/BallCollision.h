// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// プロジェクト独自の衝突チャンネルの名前。チャンネル自体はプロジェクト設定の「Collision」（Config/DefaultEngine.ini）で作る。

#pragma once

#include "Engine/EngineTypes.h"

// レンガの壁（ABallBrickWall）の Object Type。普段は全てを Block し、突進中の鉄球だけ Overlap にしてすり抜けさせる
#define ECC_Breakable ECC_GameTraceChannel1
