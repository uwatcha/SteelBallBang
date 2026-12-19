// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）

#include "BallSparkComponent.h"
#include "ProceduralMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace BallSparkShape
{
	// ⚡の形（6角形。12/19 ユーザーの画像から読み取った形）。X = 横、Y = 長さの向き（0 = 下のとがった先、1 = 上のとがった先）
	static const FVector2D Points[] = {
		FVector2D(0.1576f, 1.0000f),  // 上の先
		FVector2D(-0.2773f, 0.4349f), // 左の角
		FVector2D(-0.0534f, 0.4349f), // 中の段（左）
		FVector2D(-0.1576f, 0.0000f), // 下の先
		FVector2D(0.2773f, 0.5625f),  // 右の角
		FVector2D(0.0534f, 0.5625f),  // 中の段（右）
	};
	static const int32 Triangles[] = { 0, 1, 5,  1, 2, 5,  2, 3, 4,  2, 4, 5 };
}

UBallSparkComponent::UBallSparkComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 使う側の Tick から UpdateSparks を呼ぶ

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultMaterial(TEXT("/Game/Materials/M_MagneticField.M_MagneticField"));
	if (DefaultMaterial.Succeeded())
	{
		Material = DefaultMaterial.Object;
	}
	Random.GenerateNewSeed();
}

void UBallSparkComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Sparks.Reset();
	if (Mesh)
	{
		Mesh->DestroyComponent();
		Mesh = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UBallSparkComponent::EnsureMesh()
{
	if (Mesh || GetOwner() == nullptr) return;

	// 頂点はワールド座標で作るので、アタッチせずに原点に置いたままにする。保存しない（Transient）
	Mesh = NewObject<UProceduralMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	// 半透明どうしでは一番手前に描く（地面などに隠れないかはマテリアルの Disable Depth Test で決まる）
	Mesh->SetTranslucentSortPriority(MAX_int16);
	Mesh->RegisterComponent();
	Mesh->SetWorldTransform(FTransform::Identity);
}

void UBallSparkComponent::UpdateMaterial(const FBallSparkSettings& Settings)
{
	// DataAsset にマテリアルがあればそれを、なければ Material を使う（プレイ中に変えても作り直す）
	UMaterialInterface* Wanted = Settings.Material ? Settings.Material.Get() : Material.Get();
	if (Mesh == nullptr || Wanted == nullptr) return;
	if (MID && MID->Parent == Wanted) return;
	MID = UMaterialInstanceDynamic::Create(Wanted, this);
	Mesh->SetMaterial(0, MID);
}

void UBallSparkComponent::UpdateSparks(float DeltaTime, const FBallSparkSettings& Settings, bool bEmit, const FVector& Anchor, FMakeSpawn MakeSpawn)
{
	// 寿命の過ぎた⚡を消す
	for (int32 I = Sparks.Num() - 1; I >= 0; --I)
	{
		Sparks[I].Age += DeltaTime;
		if (Sparks[I].Age >= Sparks[I].Life)
		{
			Sparks.RemoveAtSwap(I);
		}
	}

	FVector CameraLocation = Anchor + FVector(0.f, 0.f, 1000.f);
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CameraLocation = Camera->GetCameraLocation();
	}

	if (bEmit && Settings.bEnabled)
	{
		SpawnTimer -= DeltaTime;
		int32 Guard = 0; // 止まっていた後などに一度に大量に出さない
		while (SpawnTimer <= 0.f && Guard++ < 8)
		{
			const float R = Settings.IntervalRandomness;
			SpawnTimer += FMath::Max(0.005f, Settings.Interval * Random.FRandRange(1.f - R, 1.f + R));
			for (int32 C = 0; C < Settings.CountPerSpawn && Sparks.Num() < Settings.MaxSparks; ++C)
			{
				FVector Origin, Dir;
				if (!MakeSpawn(CameraLocation, Origin, Dir) || !Dir.Normalize()) continue;
				if (Settings.AngleRandom > 0.f)
				{
					// カメラから見た面の上で傾ける（視線の向きを軸に回す）
					const FVector ViewAxis = (Origin - CameraLocation).GetSafeNormal();
					if (!ViewAxis.IsNearlyZero())
					{
						Dir = Dir.RotateAngleAxis(Random.FRandRange(-Settings.AngleRandom, Settings.AngleRandom), ViewAxis);
					}
				}
				FSpark& S = Sparks.AddDefaulted_GetRef();
				S.Offset = Origin - Anchor;
				S.Dir = Dir;
				S.Start = Settings.StartDistance + Random.FRandRange(0.f, Settings.StartDistanceRandom);
				S.Life = FMath::Max(0.01f, Settings.Lifetime * Random.FRandRange(1.f - Settings.LifetimeRandomness, 1.f + Settings.LifetimeRandomness));
				S.Size = FMath::Max(0.1f, Settings.Size * Random.FRandRange(1.f - Settings.SizeRandomness, 1.f + Settings.SizeRandomness));
			}
		}
		if (Guard >= 8) SpawnTimer = FMath::Max(SpawnTimer, 0.f);
	}
	else
	{
		SpawnTimer = 0.f; // 次に出し始めたら、すぐ1つ目を出す
	}

	if (Sparks.Num() == 0)
	{
		if (Mesh && Mesh->GetNumSections() > 0)
		{
			Mesh->ClearAllMeshSections();
		}
		return;
	}
	EnsureMesh();
	if (Mesh == nullptr) return;
	UpdateMaterial(Settings);

	// 板の向きはカメラの位置で決まるので、ここで作る
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	const int32 NumPoints = UE_ARRAY_COUNT(BallSparkShape::Points);
	const int32 NumTriIndices = UE_ARRAY_COUNT(BallSparkShape::Triangles);
	Vertices.Reserve(Sparks.Num() * NumPoints);
	Triangles.Reserve(Sparks.Num() * NumTriIndices * 2);
	for (const FSpark& S : Sparks)
	{
		const float T = S.Age / S.Life;
		const FVector Base = Anchor + S.Offset + S.Dir * (S.Start + Settings.TravelDistance * T);
		const FVector ToCamera = (CameraLocation - Base).GetSafeNormal();
		// ⚡の長い向き = 外向きを画面の面に倒したもの。横 = それと直角で画面の面の上
		FVector Up = S.Dir - ToCamera * FVector::DotProduct(S.Dir, ToCamera);
		if (!Up.Normalize()) continue; // 外向きがカメラの方を向いていて、形が見えない
		const FVector Right = FVector::CrossProduct(Up, ToCamera);

		const int32 First = Vertices.Num();
		for (const FVector2D& P : BallSparkShape::Points)
		{
			// Y: 0 = とがった先。外に向けるときは、とがった先が外（Base から遠い側）になるようにする
			const float Along = Settings.bPointOutward ? (1.f - P.Y) : P.Y;
			Vertices.Add(Base + Up * (Along * S.Size) + Right * (P.X * S.Size * Settings.WidthScale));
		}
		for (int32 I = 0; I < NumTriIndices; I += 3)
		{
			const int32 A = First + BallSparkShape::Triangles[I];
			const int32 B = First + BallSparkShape::Triangles[I + 1];
			const int32 C = First + BallSparkShape::Triangles[I + 2];
			// 裏からも見えるように、両方の向きの三角形を入れる
			Triangles.Append({ A, B, C,  A, C, B });
		}
	}
	Mesh->CreateMeshSection_LinearColor(0, Vertices, Triangles,
		TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Settings.Color);
		MID->SetScalarParameterValue(TEXT("Opacity"), Settings.Opacity);
	}
}
