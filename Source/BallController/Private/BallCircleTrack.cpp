// Author: Claude（円軌道レール。BallCircleTrack.h の説明を参照）
#include "BallCircleTrack.h"

#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/World.h"

ABallCircleTrack::ABallCircleTrack()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ABallCircleTrack::GatherMovers(TArray<AActor*>& Out) const
{
	Out.Reset();
	for (AActor* A : Movers)
	{
		if (IsValid(A) && A != this)
		{
			Out.AddUnique(A);
		}
	}
	if (MoverTag != NAME_None && GetWorld())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* A = *It;
			if (IsValid(A) && A != this && A->ActorHasTag(MoverTag))
			{
				Out.AddUnique(A);
			}
		}
	}
}

FVector ABallCircleTrack::GetPointOnCircle(float AngleDeg) const
{
	const float Rad = FMath::DegreesToRadians(AngleDeg);
	const FVector Local(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius, 0.f);
	return GetActorLocation() + GetActorQuat().RotateVector(Local);
}

void ABallCircleTrack::PlaceMovers(const TArray<AActor*>& InMovers)
{
	const int32 Num = InMovers.Num();
	if (Num == 0)
	{
		return;
	}
	const float Step = (Spacing == ECircleTrackSpacing::FixedInterval) ? SpacingDegrees : 360.f / Num;
	for (int32 i = 0; i < Num; ++i)
	{
		AActor* A = InMovers[i];
		if (!IsValid(A))
		{
			continue;
		}
		const FVector Target = GetPointOnCircle(StartAngle + ElapsedAngle + Step * i);
		A->SetActorLocation(Target, false, nullptr, ETeleportType::None);
	}
}

void ABallCircleTrack::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

#if WITH_EDITOR
	UWorld* World = GetWorld();
	if (World && !World->IsGameWorld())
	{
		ElapsedAngle = 0.f;
		TArray<AActor*> Found;
		GatherMovers(Found);
		for (AActor* A : Found)
		{
			USceneComponent* R = A->GetRootComponent();
			if (R && R->Mobility != EComponentMobility::Movable)
			{
				A->Modify();
				R->SetMobility(EComponentMobility::Movable);
			}
		}
		PlaceMovers(Found);
	}
#endif
}

void ABallCircleTrack::BeginPlay()
{
	Super::BeginPlay();

	TArray<AActor*> Found;
	GatherMovers(Found);
	ActiveMovers.Reset();
	for (AActor* A : Found)
	{
		USceneComponent* R = A->GetRootComponent();
		if (R && R->Mobility != EComponentMobility::Movable)
		{
			UE_LOG(LogTemp, Warning, TEXT("BallCircleTrack %s: %s is not Movable"), *GetName(), *A->GetName());
			continue;
		}
		ActiveMovers.Add(A);
	}

	ElapsedAngle = 0.f;
	bMoving = bAutoStart;
	TArray<AActor*> Current(ActiveMovers);
	PlaceMovers(Current);
}

void ABallCircleTrack::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!World->IsGameWorld())
	{
#if WITH_EDITOR
		if (bShowPathInEditor)
		{
			const FQuat Q = GetActorQuat();
			DrawDebugCircle(World, GetActorLocation(), Radius, 64, PathColor, false, -1.f, 0, 4.f, Q.GetAxisX(), Q.GetAxisY(), false);
		}
#endif
		return;
	}

	if (!bMoving)
	{
		return;
	}
	ElapsedAngle = FMath::Fmod(ElapsedAngle + DegreesPerSecond * DeltaSeconds, 360.f);

	TArray<AActor*> Current(ActiveMovers);
	PlaceMovers(Current);
}

bool ABallCircleTrack::ShouldTickIfViewportsOnly() const
{
	return bShowPathInEditor;
}
