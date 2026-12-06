// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 生存範囲だけを置く箱のアクター（12/6）。部屋の外でも、この箱の中にいる間は死なない。
// 当たり判定はなく、ゲーム中は見えない。判定は GameMode の IsInsideAnySafeZone が IsInsideSafeZone で計算する。
// 大きさは Box の Box Extent かアクターのスケールで変える（回転も効く）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallSafeZone.generated.h"

class UBoxComponent;

UCLASS()
class BALLCONTROLLER_API ABallSafeZone : public AActor
{
	GENERATED_BODY()

public:
	ABallSafeZone();

	// WorldLocation がこの箱の中にあるか
	bool IsInsideSafeZone(const FVector& WorldLocation) const;

protected:
	// 生存範囲の箱（エディタでだけ水色の線で見える）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SafeZone")
	TObjectPtr<UBoxComponent> Box;
};
