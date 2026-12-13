// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 白黒のスタートライン。長さ・幅・1マスの大きさからマス数を計算し、デカールの大きさとマテリアルに渡す。

#include "BallStartLine.h"

#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ABallStartLine::ABallStartLine()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
	Decal->SetupAttachment(RootComponent);
	// デカールはローカル X の向きへ投影する → 下向き（Pitch -90）。
	// このときデカールのローカル Z = アクターの X（UV の U = 長さ方向）、ローカル Y = アクターの Y（V = 幅方向）
	Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	// アクターのスケールはマス数の計算に使い、デカールの大きさは cm で直接決める
	Decal->SetUsingAbsoluteScale(true);
	Decal->SetFadeScreenSize(0.f);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CheckerMat(TEXT("/Game/Textures/Decal/M_CheckerDecal.M_CheckerDecal"));
	if (CheckerMat.Succeeded())
	{
		CheckerMaterial = CheckerMat.Object;
	}
}

void ABallStartLine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const FVector Scale = GetActorScale3D().GetAbs();
	const float Square = FMath::Max(SquareSize, 1.f);
	float WorldLength = FMath::Max(Length * Scale.X, 1.f);
	float WorldWidth = FMath::Max(Width * Scale.Y, 1.f);

	if (bSnapToWholeSquares)
	{
		Columns = FMath::Max(1.f, FMath::RoundToFloat(WorldLength / Square));
		Rows = FMath::Max(1.f, FMath::RoundToFloat(WorldWidth / Square));
		WorldLength = Columns * Square;
		WorldWidth = Rows * Square;
	}
	else
	{
		Columns = WorldLength / Square;
		Rows = WorldWidth / Square;
	}

	// DecalSize は半分の大きさ（ローカル X = 深さ、Y = 幅、Z = 長さ）
	Decal->DecalSize = FVector(FMath::Max(ProjectionDepth, 1.f) * 0.5f, WorldWidth * 0.5f, WorldLength * 0.5f);
	Decal->SetWorldScale3D(FVector::OneVector);
	Decal->MarkRenderStateDirty();

	Decal->SetDecalMaterial(CheckerMaterial);
	if (CheckerMaterial)
	{
		if (UMaterialInstanceDynamic* MID = Decal->CreateDynamicMaterialInstance())
		{
			MID->SetScalarParameterValue(TEXT("Columns"), Columns);
			MID->SetScalarParameterValue(TEXT("Rows"), Rows);
			MID->SetVectorParameterValue(TEXT("ColorA"), ColorA);
			MID->SetVectorParameterValue(TEXT("ColorB"), ColorB);
			MID->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		}
	}
}
