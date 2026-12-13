// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 生存範囲だけを置く箱のアクター（12/6）。

#include "BallSafeZone.h"

#include "Components/BoxComponent.h"

ABallSafeZone::ABallSafeZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(500.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetGenerateOverlapEvents(false);
	Box->SetHiddenInGame(true);
	Box->ShapeColor = FColor::Cyan;
	Box->SetLineThickness(4.f);
}

bool ABallSafeZone::IsInsideSafeZone(const FVector& WorldLocation) const
{
	if (Box == nullptr) return false;
	const FVector Local = Box->GetComponentTransform().InverseTransformPositionNoScale(WorldLocation);
	const FVector Extent = Box->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}
