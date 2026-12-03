// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// カメラと鉄球の間にある壁などを、鉄球の周りだけ透かすためのコンポーネント。

#include "CameraOcclusionFadeComponent.h"

#include "BallLog.h"
#include "MyPrimaryDataAsset.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName OcclusionBallPositionName(TEXT("BallPosition"));
	const FName OcclusionHoleRadiusName(TEXT("HoleRadius"));
	const FName OcclusionHoleSoftnessName(TEXT("HoleSoftness"));
	const FName OcclusionHoleOpacityName(TEXT("HoleOpacity"));
	const FName OcclusionHoleMinHeightName(TEXT("HoleMinHeight"));
	const FName OcclusionHoleParamsName(TEXT("HoleParams"));
}

UCameraOcclusionFadeComponent::UCameraOcclusionFadeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 鉄球が動いたあとの位置を書き込む
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> MPC(TEXT("/Game/LevelPrototyping/Materials/MPC_CameraOcclusion.MPC_CameraOcclusion"));
	if (MPC.Succeeded())
	{
		OcclusionCollection = MPC.Object;
	}
}

void UCameraOcclusionFadeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (TuningData == nullptr)
	{
		SB_LOG(LogTemp, Warning, TEXT("CameraOcclusionFadeComponent: TuningData が空なので何もしません"));
		return;
	}
	if (OcclusionCollection == nullptr)
	{
		SB_LOG(LogTemp, Warning, TEXT("CameraOcclusionFadeComponent: Occlusion Collection（MPC）が空なので透かせません"));
	}

	// UE 標準の「SpringArm の Do Collision Test」をオフにする = 物にめり込んでもカメラが寄らない
	if (TuningData->bCameraOcclusionFade)
	{
		if (USpringArmComponent* SpringArm = GetOwner()->FindComponentByClass<USpringArmComponent>())
		{
			SpringArm->bDoCollisionTest = false;
		}
	}
}

void UCameraOcclusionFadeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 鉄球が消えたら（死んで復活するときなど）穴を閉じる。次の鉄球がすぐ書き込み直す
	WriteDisabled();
	Super::EndPlay(EndPlayReason);
}

void UCameraOcclusionFadeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (OcclusionCollection == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (TuningData == nullptr || !TuningData->bCameraOcclusionFade)
	{
		WriteDisabled();
		return;
	}

	UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(OcclusionCollection);
	if (Instance == nullptr)
	{
		return;
	}
	// 値は毎フレーム入れ直す（プレイ中に DataAsset を変えてもすぐ効く）
	Instance->SetVectorParameterValue(OcclusionBallPositionName, FLinearColor(FVector(GetOwner()->GetActorLocation())));
	Instance->SetScalarParameterValue(OcclusionHoleRadiusName, TuningData->CameraOcclusionHoleRadius);
	Instance->SetScalarParameterValue(OcclusionHoleSoftnessName, TuningData->CameraOcclusionHoleSoftness);
	Instance->SetScalarParameterValue(OcclusionHoleOpacityName, TuningData->CameraOcclusionOpacity);
	Instance->SetScalarParameterValue(OcclusionHoleMinHeightName, TuningData->CameraOcclusionMinHeight);
	// 同じ4つの値をベクトル1つにまとめたもの（マテリアル関数 MF_CameraOcclusion はこちらを読む）
	Instance->SetVectorParameterValue(OcclusionHoleParamsName, FLinearColor(
		TuningData->CameraOcclusionHoleRadius,
		TuningData->CameraOcclusionHoleSoftness,
		TuningData->CameraOcclusionOpacity,
		TuningData->CameraOcclusionMinHeight));
}

void UCameraOcclusionFadeComponent::WriteDisabled() const
{
	if (OcclusionCollection == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(OcclusionCollection))
	{
		Instance->SetScalarParameterValue(OcclusionHoleOpacityName, 1.f);
		// 半径 0・不透明度 1 = 穴なし
		Instance->SetVectorParameterValue(OcclusionHoleParamsName, FLinearColor(0.f, 1.f, 1.f, 0.f));
	}
}
