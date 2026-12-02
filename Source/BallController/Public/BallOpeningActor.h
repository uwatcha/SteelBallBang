// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 部屋（ABallRoom）の壁の穴（Openings）に置ける物の共通の親クラス。扉（ABallDoor）とレンガの壁（ABallBrickWall）がこれを継承する。
// 部屋が穴の位置・向きにアクターを動かし、FitSize で穴の大きさを伝える。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallOpeningActor.generated.h"

UCLASS(Abstract)
class BALLCONTROLLER_API ABallOpeningActor : public AActor
{
	GENERATED_BODY()

public:
	// 大きさ (cm) を指定する。足元（アクターの位置）から上に立つ。BallRoom が穴に合わせるときに呼ぶ
	// Width = 壁に沿った幅（ローカル Y）、Height = 高さ、Thickness = 厚さ（ローカル X）
	virtual void FitSize(float Width, float Height, float Thickness) {}

	// true なら、床ぎわの穴の下の壁（床の厚さぶん）を部屋が作らない（沈む扉が入る場所）
	virtual bool NeedsSpaceBelow() const { return false; }
};
