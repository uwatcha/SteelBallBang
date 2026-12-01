// Author: Claude（動く物の「ここを通ったら始動」の共通処理。BallStartTrigger.h の説明を参照）
#include "BallStartTrigger.h"

#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AActor* BallStartTrigger::Resolve(UWorld* World, AActor* Ref, FName Tag)
{
	if (IsValid(Ref))
	{
		return Ref;
	}
	if (World && !Tag.IsNone())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (IsValid(*It) && It->ActorHasTag(Tag))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

bool BallStartTrigger::IsPlayerInside(const AActor* Trigger)
{
	if (!IsValid(Trigger))
	{
		return false;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(Trigger, 0);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return false;
	}
	const USceneComponent* PawnRoot = Pawn->GetRootComponent();
	if (!PawnRoot)
	{
		return false;
	}
	// 鉄球は球なので、見た目の大きさ（Bounds の球の半径）の球で判定する
	const FCollisionShape BallShape = FCollisionShape::MakeSphere(PawnRoot->Bounds.SphereRadius);
	const FVector BallLocation = PawnRoot->GetComponentLocation();

	TInlineComponentArray<UPrimitiveComponent*> Prims(Trigger);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (Prim && Prim->IsQueryCollisionEnabled() && Prim->OverlapComponent(BallLocation, FQuat::Identity, BallShape))
		{
			return true;
		}
	}
	return false;
}
