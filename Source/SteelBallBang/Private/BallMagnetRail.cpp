// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// MF で吸い付く金属レール（12/6）。見た目は2本の鉄パイプ（bTwinPipes）、当たり判定は見えない管1本。
// MF なしでも近づくと寄せて乗せ、あとは管の上を物理で転がる（補正は横向きだけ）。
// レールの周り（SafeZoneRadius 以内）は生存範囲（IsInsideSafeZone を GameMode が使う）。

#include "BallMagnetRail.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "BallLog.h"
#include "SteelBallPawn.h"
#include "MagneticForceComponent.h"
#include "SpeedBoosterComponent.h"
#include "MyPrimaryDataAsset.h"
#include "Components/SplineComponent.h"
#include "ProceduralMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "BallSparkComponent.h" // [Claude 12/19]

TWeakObjectPtr<ABallMagnetRail> ABallMagnetRail::ClingingRail;

namespace
{
	// 雷の折れ目のずれの表の大きさ（MagneticForceComponent と名前が重ならないようにする。Unity ビルド対策）
	constexpr int32 RailJitterTableSize = 509;
}

ABallMagnetRail::ABallMagnetRail()
{
	PrimaryActorTick.bCanEverTick = true;
	// 物理の計算の前に球の速度を書き換える
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);

	// [Claude 12/19] 管の頂点データは保存しない（bTransient）・コピーの文字データにも書き出さない（RF_TextExportTransient）。
	// 保存するとレール1本で 100MB 規模になり、読み込みのメモリ・パッケージの大きさ・エディタの複製（固まる）に響くため
	RailMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RailMesh"), true);
	RailMesh->SetFlags(RF_TextExportTransient);
	RailMesh->SetupAttachment(Spline);
	RailMesh->bUseComplexAsSimpleCollision = true;
	// [12/6] 球を物理で止めることはしない（見えない床は計算で支える）。接地の判定（Visibility）にだけ反応させる
	RailMesh->SetCollisionObjectType(ECC_WorldStatic);
	RailMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	RailMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultRailMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (DefaultRailMaterial.Succeeded())
	{
		RailMaterial = DefaultRailMaterial.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultLightningMaterial(TEXT("/Game/Materials/M_MagneticField.M_MagneticField"));
	if (DefaultLightningMaterial.Succeeded())
	{
		LightningMaterial = DefaultLightningMaterial.Object;
	}
}

void ABallMagnetRail::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (bUsePathSegments)
	{
		BuildSplineFromSegments();
	}
	SnapEndsToLinked();
	BuildSamples();
	BuildRailMesh();
}

void ABallMagnetRail::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// [Claude 12/19] 管のメッシュは保存しないので、読み込んだ直後でまだ空なら作る
	if (RailMesh && RailMesh->GetNumSections() == 0 && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		BuildSamples();
		BuildRailMesh();
	}
}

void ABallMagnetRail::BeginPlay()
{
	Super::BeginPlay();

	BuildSamples();
	// [Claude 12/15] 保存済みのメッシュではなく、今の設定（MeshSpacing など）で作り直す
	BuildRailMesh();

	if (TuningData == nullptr && bShowLightning)
	{
		SB_LOG(LogTemp, Warning, TEXT("BallMagnetRail %s: TuningData が空なので雷を描きません"), *GetName());
	}
	if (bTwinPipes && TuningData == nullptr)
	{
		// [12/6]
		SB_LOG(LogTemp, Warning, TEXT("BallMagnetRail %s: TuningData が空なので、見た目の2本のパイプの位置は球の半径を 50cm として決めています（Rail|Lightning の Tuning Data に鉄球と同じ DataAsset を入れてください）"), *GetName());
	}

	// 雷の線を描くメッシュ。頂点はワールド座標で作るので、アタッチせずに原点に置いたままにする
	LightningComponent = NewObject<UProceduralMeshComponent>(this, TEXT("RailLightning"));
	LightningComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LightningComponent->SetGenerateOverlapEvents(false);
	LightningComponent->SetCastShadow(false);
	LightningComponent->RegisterComponent();
	LightningComponent->SetWorldTransform(FTransform::Identity);
	if (LightningMaterial)
	{
		CoreMID = UMaterialInstanceDynamic::Create(LightningMaterial, this);
		GlowMID = UMaterialInstanceDynamic::Create(LightningMaterial, this);
		LightningComponent->SetMaterial(0, CoreMID);
		LightningComponent->SetMaterial(1, GlowMID);
	}
	Random.GenerateNewSeed();

	// [Claude 12/19] 小さい⚡。マテリアルは雷と同じもの
	SparkComponent = NewObject<UBallSparkComponent>(this, TEXT("RailSpark"), RF_Transient);
	if (LightningMaterial)
	{
		SparkComponent->Material = LightningMaterial;
	}
	SparkComponent->RegisterComponent();
}

void ABallMagnetRail::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ClingingRail.Get() == this)
	{
		ClingingRail.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ABallMagnetRail::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateCling(DeltaTime);
	UpdateLightning(DeltaTime);
	UpdateSparks(DeltaTime);
	DrawSafeZoneInEditor();
	DrawRailMarkers();
}

// ===== レールの向き =====

void ABallMagnetRail::BuildSamples()
{
	SamplePositions.Reset();
	SampleTangents.Reset();
	SampleNormals.Reset();
	if (Spline == nullptr) return;

	const float Length = Spline->GetSplineLength();
	const int32 Count = FMath::Clamp(FMath::CeilToInt(Length / FMath::Max(2.f, SampleSpacing)), 1, 10000) + 1;
	SampleStep = (Count > 1) ? Length / (Count - 1) : 0.f;

	FVector PrevTangent = FVector::ForwardVector;
	FVector Normal = FVector::UpVector;
	for (int32 I = 0; I < Count; ++I)
	{
		const float D = SampleStep * I;
		const FVector Position = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const FVector Tangent = Spline->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		if (I == 0)
		{
			// 始点の上方向はスプラインの上方向（平らに置けばワールドの上）
			Normal = Spline->GetUpVectorAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World);
		}
		else
		{
			// 前の点からの向きの変化と同じだけ上方向も回す（ループでも上方向がひっくり返らない）
			Normal = FQuat::FindBetweenNormals(PrevTangent, Tangent).RotateVector(Normal);
		}
		// レールの向きと直角にそろえる
		Normal = (Normal - Tangent * FVector::DotProduct(Normal, Tangent)).GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			Normal = FVector::CrossProduct(Tangent, FVector::RightVector).GetSafeNormal();
		}
		SamplePositions.Add(Position);
		SampleTangents.Add(Tangent);
		SampleNormals.Add(Normal);
		PrevTangent = Tangent;
	}
}

FVector ABallMagnetRail::GetBaseNormal(float Distance, const FVector& Tangent) const
{
	if (SampleNormals.Num() == 0) return FVector::UpVector;
	if (SampleNormals.Num() == 1 || SampleStep <= 0.f) return SampleNormals[0];
	const float F = FMath::Clamp(Distance / SampleStep, 0.f, static_cast<float>(SampleNormals.Num() - 1));
	const int32 I0 = FMath::Min(FMath::FloorToInt(F), SampleNormals.Num() - 2);
	const FVector N = FMath::Lerp(SampleNormals[I0], SampleNormals[I0 + 1], F - I0);
	FVector Result = (N - Tangent * FVector::DotProduct(N, Tangent)).GetSafeNormal();
	return Result.IsNearlyZero() ? SampleNormals[I0] : Result;
}

float ABallMagnetRail::GetTwistDegrees(float Distance) const
{
	const float Length = Spline ? Spline->GetSplineLength() : 0.f;
	const float Alpha = (Length > 0.f) ? Distance / Length : 0.f;
	return TwistCurve.GetRichCurveConst()->Eval(Alpha, 0.f);
}

FVector ABallMagnetRail::GetClingNormal(float Distance, const FVector& Tangent) const
{
	return GetBaseNormal(Distance, Tangent).RotateAngleAxis(GetTwistDegrees(Distance), Tangent);
}

// ===== 管の見た目 =====

void ABallMagnetRail::BuildRailMesh()
{
	if (RailMesh == nullptr) return;
	RailMesh->ClearAllMeshSections();
	const int32 Rings = SamplePositions.Num();
	if (Rings < 2) return;

	if (!bTwinPipes)
	{
		// 太い管1本（見た目と当たり判定が同じ）
		BuildTube(0, RailRadius, TArray<FVector>(), bRailCollision, true);
	}
	else
	{
		// [12/6] 2本の鉄パイプ。高さは GetPipeCenterHeight（球の中心が RailRadius + 球の半径 の所で2本に触れる高さ）。
		// パイプは「吸い付く側」と直角に並ぶので、ねじれと一緒に回る
		const float Half = PipeSpacing * 0.5f;
		const float PipeHeight = GetPipeCenterHeight();

		TArray<FVector> LeftOffsets;
		TArray<FVector> RightOffsets;
		LeftOffsets.SetNum(Rings);
		RightOffsets.SetNum(Rings);
		for (int32 R = 0; R < Rings; ++R)
		{
			const FVector& T = SampleTangents[R];
			const FVector N = GetClingNormal(SampleStep * R, T);
			const FVector Side = FVector::CrossProduct(T, N).GetSafeNormal();
			LeftOffsets[R] = N * PipeHeight - Side * Half;
			RightOffsets[R] = N * PipeHeight + Side * Half;
		}
		// パイプは見た目だけ。接地の判定用に、RailRadius の見えない管1本（セクション 2。見えなくても当たり判定は残る）
		BuildTube(0, PipeRadius, LeftOffsets, false, true);
		BuildTube(1, PipeRadius, RightOffsets, false, true);
		if (bRailCollision)
		{
			BuildTube(2, RailRadius, TArray<FVector>(), true, false);
		}
	}
	// [12/6] 当たり判定は接地の判定（Visibility）のためだけ。球や物は物理では止めない
	RailMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	RailMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RailMesh->SetCollisionEnabled(bRailCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

float ABallMagnetRail::GetPipeBallRadius() const
{
	return TuningData ? TuningData->BallDiameter * 0.5f : 50.f;
}

// [12/6] パイプの中心の、レールの中心からの高さ（吸い付く側の向き）。メッシュと雷はこの値だけを使う
float ABallMagnetRail::GetPipeCenterHeight() const
{
	const float BallR = GetPipeBallRadius();
	const float Half = PipeSpacing * 0.5f;
	const float Touch = BallR + PipeRadius;
	return RailRadius + BallR - FMath::Sqrt(FMath::Max(0.f, Touch * Touch - Half * Half));
}

// [12/6] 吸い付いている・乗っているときの、球の中心の「レールの中心からの高さ」。
// 当たり判定はどちらでも RailRadius の管1本なので、その上に乗る高さ + ClingGap
float ABallMagnetRail::GetClingHeight(float BallRadius) const
{
	return RailRadius + BallRadius + ClingGap;
}

void ABallMagnetRail::BuildTube(int32 Section, float Radius, const TArray<FVector>& Offsets, bool bCollision, bool bVisible)
{
	const int32 NumSamples = SamplePositions.Num();
	if (NumSamples < 2) return;
	const bool bUseOffsets = Offsets.Num() == NumSamples;

	// [Claude 12/15] 軽量化: 管の輪は MeshSpacing ごと（向きの計算の SampleSpacing より粗くてよい）。
	// 使うサンプルの番号を間引いて選ぶ（最後のサンプルは必ず入れる）
	const int32 Stride = FMath::Max(1, FMath::RoundToInt(MeshSpacing / FMath::Max(1.f, SampleStep)));
	TArray<int32> RingSample;
	for (int32 I = 0; I < NumSamples - 1; I += Stride) RingSample.Add(I);
	RingSample.Add(NumSamples - 1);
	const int32 Rings = RingSample.Num();

	// [Claude 12/15] 見えない当たり判定の管は、角を少なくしてよい（接地の判定にだけ使う）
	const int32 Sides = FMath::Clamp(bVisible ? RailSides : CollisionSides, 3, 64);
	const FTransform& ToWorld = RailMesh->GetComponentTransform();

	// 管の中心の道筋と、その向き・上方向
	TArray<FVector> Centers;
	TArray<FVector> Tangents;
	TArray<FVector> Ups;
	Centers.SetNum(Rings);
	Tangents.SetNum(Rings);
	Ups.SetNum(Rings);
	for (int32 R = 0; R < Rings; ++R)
	{
		const int32 I = RingSample[R];
		Centers[R] = SamplePositions[I] + (bUseOffsets ? Offsets[I] : FVector::ZeroVector);
	}
	for (int32 R = 0; R < Rings; ++R)
	{
		const int32 I = RingSample[R];
		FVector T = bUseOffsets ? (Centers[FMath::Min(R + 1, Rings - 1)] - Centers[FMath::Max(R - 1, 0)]).GetSafeNormal() : SampleTangents[I];
		if (T.IsNearlyZero()) T = SampleTangents[I];
		FVector Up = SampleNormals[I] - T * FVector::DotProduct(SampleNormals[I], T);
		Up = Up.GetSafeNormal();
		if (Up.IsNearlyZero()) Up = FVector::CrossProduct(T, FVector::RightVector).GetSafeNormal();
		Tangents[R] = T;
		Ups[R] = Up;
	}

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	Vertices.Reserve(Rings * (Sides + 1) + 2 * (Sides + 1));

	for (int32 R = 0; R < Rings; ++R)
	{
		for (int32 S = 0; S <= Sides; ++S)
		{
			const FVector Dir = Ups[R].RotateAngleAxis(360.f * S / Sides, Tangents[R]);
			Vertices.Add(ToWorld.InverseTransformPosition(Centers[R] + Dir * Radius));
			Normals.Add(ToWorld.InverseTransformVectorNoScale(Dir));
			UVs.Add(FVector2D(static_cast<float>(S) / Sides, SampleStep * RingSample[R] / 100.f));
		}
	}
	for (int32 R = 0; R < Rings - 1; ++R)
	{
		for (int32 S = 0; S < Sides; ++S)
		{
			const int32 A = R * (Sides + 1) + S;
			const int32 B = A + Sides + 1;
			Triangles.Append({ A, A + 1, B,  A + 1, B + 1, B });
		}
	}
	// 両端のふた
	for (int32 End = 0; End < 2; ++End)
	{
		const int32 R = (End == 0) ? 0 : Rings - 1;
		const FVector Out = (End == 0) ? -Tangents[R] : Tangents[R];
		const int32 Center = Vertices.Num();
		Vertices.Add(ToWorld.InverseTransformPosition(Centers[R]));
		Normals.Add(ToWorld.InverseTransformVectorNoScale(Out));
		UVs.Add(FVector2D(0.5f, 0.5f));
		const int32 First = Vertices.Num();
		for (int32 S = 0; S < Sides; ++S)
		{
			const FVector Dir = Ups[R].RotateAngleAxis(360.f * S / Sides, Tangents[R]);
			Vertices.Add(ToWorld.InverseTransformPosition(Centers[R] + Dir * Radius));
			Normals.Add(ToWorld.InverseTransformVectorNoScale(Out));
			UVs.Add(FVector2D(0.5f, 0.5f));
		}
		for (int32 S = 0; S < Sides; ++S)
		{
			const int32 A = First + S;
			const int32 B = First + (S + 1) % Sides;
			if (End == 0) Triangles.Append({ Center, A, B });
			else Triangles.Append({ Center, B, A });
		}
	}

	RailMesh->CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, UVs,
		TArray<FLinearColor>(), TArray<FProcMeshTangent>(), bCollision);
	RailMesh->SetMeshSectionVisible(Section, bVisible);
	if (RailMaterial)
	{
		RailMesh->SetMaterial(Section, RailMaterial);
	}
}

// ===== 生存範囲 =====

bool ABallMagnetRail::IsInsideSafeZone(const FVector& WorldLocation) const
{
	if (State != ERailState::None) return true;
	if (!bSafeZone || SafeZoneRadius <= 0.f || Spline == nullptr) return false;
	const FVector Closest = Spline->FindLocationClosestToWorldLocation(WorldLocation, ESplineCoordinateSpace::World);
	if (FVector::DistSquared(Closest, WorldLocation) <= FMath::Square(SafeZoneRadius)) return true;
	// [12/6] 端から伸ばした部分（線分から SafeZoneRadius 以内）
	for (const ERailEnd End : { ERailEnd::Start, ERailEnd::End })
	{
		FVector From, To;
		GetSafeZoneExtension(End, From, To);
		if (From != To && FMath::PointDistToSegment(WorldLocation, From, To) <= SafeZoneRadius) return true;
	}
	return false;
}

void ABallMagnetRail::GetSafeZoneExtension(ERailEnd End, FVector& OutFrom, FVector& OutTo) const
{
	FVector Outward;
	GetEndFrame(this, End, OutFrom, Outward);
	// その端に次のレールをつないでいれば、伸ばさない（つないだレールの生存範囲が続く）
	const bool bLinked = (End == ERailEnd::End) ? (NextRail != nullptr && NextRail != this) : (PrevRail != nullptr && PrevRail != this);
	const float Extension = bLinked ? 0.f : ((End == ERailEnd::End) ? SafeZoneEndExtension : SafeZoneStartExtension);
	OutTo = OutFrom + Outward * FMath::Max(0.f, Extension);
}

void ABallMagnetRail::DrawSafeZoneInEditor() const
{
#if WITH_EDITOR
	// 選んでいるレールの生存範囲を、レールに沿った輪で描く（エディタのビューポートだけ）
	UWorld* World = GetWorld();
	if (World == nullptr || World->IsGameWorld() || !IsSelected() || !bSafeZone || SafeZoneRadius <= 0.f) return;
	if (SamplePositions.Num() < 2) return;
	const int32 Every = FMath::Max(1, FMath::RoundToInt(300.f / FMath::Max(1.f, SampleStep)));
	for (int32 R = 0; R < SamplePositions.Num(); R += Every)
	{
		const FVector& T = SampleTangents[R];
		const FVector& N = SampleNormals[R];
		DrawDebugCircle(World, SamplePositions[R], SafeZoneRadius, 32, FColor::Cyan, false, -1.f, 0, 2.f,
			N, FVector::CrossProduct(T, N), false);
	}
	const int32 Last = SamplePositions.Num() - 1;
	DrawDebugSphere(World, SamplePositions[0], SafeZoneRadius, 16, FColor::Cyan, false, -1.f, 0, 1.f);
	DrawDebugSphere(World, SamplePositions[Last], SafeZoneRadius, 16, FColor::Cyan, false, -1.f, 0, 1.f);
	// [12/6] 端から伸ばした部分を、線と輪と先端の球で描く
	for (const ERailEnd End : { ERailEnd::Start, ERailEnd::End })
	{
		FVector From, To;
		GetSafeZoneExtension(End, From, To);
		if (From == To)
		{
			// [12/6] 長さを入れたのに伸びていないときは、つないでいるためだと分かるように文字を出す
			const bool bIsEnd = (End == ERailEnd::End);
			const ABallMagnetRail* Linked = bIsEnd ? NextRail.Get() : PrevRail.Get();
			if (Linked && (bIsEnd ? SafeZoneEndExtension : SafeZoneStartExtension) > 0.f)
			{
				DrawDebugString(World, From + FVector(0.f, 0.f, SafeZoneRadius),
					FString::Printf(TEXT("%s に %s がつながっているので、生存範囲を伸ばしません"), bIsEnd ? TEXT("終点") : TEXT("始点"), *Linked->GetActorLabel()),
					nullptr, FColor::Yellow, 0.f, true, 1.4f);
			}
			continue;
		}
		const FVector Dir = (To - From).GetSafeNormal();
		FVector Y, Z;
		Dir.FindBestAxisVectors(Y, Z);
		const float Length = FVector::Dist(From, To);
		const int32 Rings = FMath::Max(1, FMath::CeilToInt(Length / 300.f));
		for (int32 I = 1; I <= Rings; ++I)
		{
			DrawDebugCircle(World, From + Dir * (Length * I / Rings), SafeZoneRadius, 32, FColor::Cyan, false, -1.f, 0, 2.f, Y, Z, false);
		}
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector Side = (K < 2 ? Y : Z) * ((K % 2 == 0) ? SafeZoneRadius : -SafeZoneRadius);
			DrawDebugLine(World, From + Side, To + Side, FColor::Cyan, false, -1.f, 0, 2.f);
		}
		DrawDebugSphere(World, To, SafeZoneRadius, 16, FColor::Cyan, false, -1.f, 0, 1.f);
	}
#endif
}

// ===== 吸い付き =====

void ABallMagnetRail::Release()
{
	State = ERailState::None;
	bHasTrackedDistance = false;
	if (ClingingRail.Get() == this)
	{
		ClingingRail.Reset();
	}
}

float ABallMagnetRail::ApplyBoost(const ASteelBallPawn* Ball, float DeltaTime, float& AlongSpeed) const
{
	// SB を押していれば、レールに沿って加速する（SB 本体は空中では加速しないので、ここで代わりに加速する）
	const USpeedBoosterComponent* SB = Ball ? Ball->FindComponentByClass<USpeedBoosterComponent>() : nullptr;
	const UMyPrimaryDataAsset* Data = SB ? SB->GetTuningData() : nullptr;
	if (SB == nullptr || Data == nullptr || !SB->IsAbilityActive()) return 0.f;

	const float BoostTarget = Data->MaxSpeed * Data->SBMaxSpeedRate * BoostMaxSpeedRate;
	const float Sign = (AlongSpeed >= 0.f) ? 1.f : -1.f;
	if (FMath::Abs(AlongSpeed) < BoostTarget)
	{
		const float NewSpeed = FMath::Abs(AlongSpeed) + Data->SBAcceleration * BoostAccelerationRate * DeltaTime;
		AlongSpeed = Sign * FMath::Min(NewSpeed, BoostTarget);
	}
	return BoostTarget;
}

// [12/6] つないだレールから乗り移ってきた。MF で吸い付いていて、このレールも吸い付けるなら吸い付いたまま、そうでなければ乗っている状態にする
void ABallMagnetRail::TakeOverRide(ERailState FromState, float NewDistance, float NewTravelSign, float AlongSpeedInNewFrame, bool bMagnetActive)
{
	if (Spline == nullptr) return;
	if (FromState == ERailState::Magnet && bAllowMagnetCling && bMagnetActive)
	{
		State = ERailState::Magnet;
	}
	else if (bAutoRide)
	{
		State = ERailState::Riding;
	}
	else
	{
		Release();
		return;
	}
	TrackedDistance = FMath::Clamp(NewDistance, 0.f, Spline->GetSplineLength());
	TrackedTangent = Spline->GetDirectionAtDistanceAlongSpline(TrackedDistance, ESplineCoordinateSpace::World);
	bHasTrackedDistance = true;
	TravelSign = NewTravelSign;
	LastAlongSpeed = AlongSpeedInNewFrame;
	ClingingRail = this;
}

void ABallMagnetRail::GetEndFrame(const ABallMagnetRail* Rail, ERailEnd End, FVector& OutLocation, FVector& OutOutwardDir)
{
	const USplineComponent* S = Rail->Spline;
	const int32 Last = S->GetNumberOfSplinePoints() - 1;
	if (End == ERailEnd::Start)
	{
		OutLocation = S->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
		OutOutwardDir = -S->GetDirectionAtSplinePoint(0, ESplineCoordinateSpace::World);
	}
	else
	{
		OutLocation = S->GetLocationAtSplinePoint(Last, ESplineCoordinateSpace::World);
		OutOutwardDir = S->GetDirectionAtSplinePoint(Last, ESplineCoordinateSpace::World);
	}
}

// [12/6] 部品の並びから、スプラインの点と接線を作る（亀の絵のように、位置と向きを持って進む）。
// カーブは点の間の角度 d ごとに点を置き、接線の長さを 4·R·tan(d/4) にする（3次曲線でほぼ正確な円弧になる）。
void ABallMagnetRail::BuildSplineFromSegments()
{
	if (Spline == nullptr || Segments.Num() == 0) return;

	struct FRailPathPoint
	{
		FVector Position;
		FVector Arrive;
		FVector Leave;
	};
	TArray<FRailPathPoint> Points;
	FVector Position = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	FVector Right = FVector::RightVector;
	Points.Add({ Position, FVector::ZeroVector, FVector::ZeroVector });

	// 前の点から次の点へ、出る接線と入る接線を決めて点を足す
	auto AddPoint = [&Points](const FVector& NewPosition, const FVector& LeaveOfPrev, const FVector& ArriveOfNew)
	{
		Points.Last().Leave = LeaveOfPrev;
		Points.Add({ NewPosition, ArriveOfNew, ArriveOfNew });
	};

	const float RideHeight = RailRadius + GetPipeBallRadius();
	for (const FRailPathSegment& Segment : Segments)
	{
		if (Segment.Type == ERailPathSegmentType::Straight)
		{
			// [12/6] 傾斜: 進む向きを Up の側へ Slope 度起こす
			const float SlopeRad = FMath::DegreesToRadians(FMath::Clamp(Segment.Slope, -80.f, 80.f));
			const FVector Step = (Forward * FMath::Cos(SlopeRad) + Up * FMath::Sin(SlopeRad)) * FMath::Max(1.f, Segment.Length);
			Position += Step;
			AddPoint(Position, Step, Step);
			continue;
		}

		const float Radius = FMath::Max(1.f, Segment.Radius);
		const float TotalAngle = FMath::DegreesToRadians(FMath::Clamp(Segment.Angle, 1.f, 1440.f));
		FVector RotAxis, CenterDir, OffsetAxis;
		switch (Segment.Direction)
		{
		case ERailTurnDirection::Left:  RotAxis = -Up;    CenterDir = -Right; OffsetAxis = Up;    break;
		case ERailTurnDirection::Right: RotAxis = Up;     CenterDir = Right;  OffsetAxis = Up;    break;
		case ERailTurnDirection::Up:    RotAxis = -Right; CenterDir = Up;     OffsetAxis = Right; break;
		default:                        RotAxis = Right;  CenterDir = -Up;    OffsetAxis = Right; break;
		}
		if (Segment.Direction == ERailTurnDirection::Up && Radius < RideHeight * 2.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: 宙返りの半径 %.0f が小さすぎます（球が乗る高さ %.0f の2倍以上にしてください）"), *GetName(), Radius, RideHeight);
		}

		const int32 Steps = FMath::Clamp(FMath::CeilToInt(FMath::RadiansToDegrees(TotalAngle) / FMath::Max(5.f, PathMaxStepAngle)), 1, 300);
		const float StepAngle = TotalAngle / Steps;
		const float ArcTangentLength = 4.f * Radius * FMath::Tan(StepAngle / 4.f);
		const float TotalOffset = Segment.Pitch * FMath::RadiansToDegrees(TotalAngle) / 360.f;
		const FVector Start = Position;
		const FVector Center = Start + CenterDir * Radius;

		// [12/6] 傾斜。左・右: 弧の長さ × tan(傾斜) だけ一定の割合で上る（入口・出口も同じ傾き）。
		// 上・下: カーブ全体を始点のまわりに傾斜の角度だけ起こす（入口・出口の向きが、同じ傾斜の直線とそろう）
		const float SlopeRad = FMath::DegreesToRadians(FMath::Clamp(Segment.Slope, -80.f, 80.f));
		const bool bHorizontalTurn = (Segment.Direction == ERailTurnDirection::Left || Segment.Direction == ERailTurnDirection::Right);
		const float TotalRise = bHorizontalTurn ? Radius * TotalAngle * FMath::Tan(SlopeRad) : 0.f;
		const FQuat SlopeRotation = bHorizontalTurn ? FQuat::Identity : FQuat(-Right, SlopeRad);

		// t (0〜1) での位置と、点1区間あたりの接線（ずれは 3t²−2t³ でなめらかに増える。傾斜の上りは一定）
		auto TangentAt = [&](float T, const FQuat& Rotation)
		{
			const float OffsetSlope = 6.f * T * (1.f - T);
			return SlopeRotation.RotateVector(Rotation.RotateVector(Forward) * ArcTangentLength)
				+ OffsetAxis * (TotalOffset * OffsetSlope / Steps) + Up * (TotalRise / Steps);
		};
		FQuat Rotation = FQuat::Identity;
		for (int32 K = 1; K <= Steps; ++K)
		{
			const float T0 = float(K - 1) / Steps;
			const float T1 = float(K) / Steps;
			const FQuat PrevRotation = Rotation;
			Rotation = FQuat(RotAxis, StepAngle * K);
			const float Smooth = T1 * T1 * (3.f - 2.f * T1);
			const FVector ArcPosition = Center + Rotation.RotateVector(Start - Center);
			const FVector NewPosition = Start + SlopeRotation.RotateVector(ArcPosition - Start)
				+ OffsetAxis * (TotalOffset * Smooth) + Up * (TotalRise * T1);
			AddPoint(NewPosition, TangentAt(T0, PrevRotation), TangentAt(T1, Rotation));
		}
		Position = Points.Last().Position;
		Forward = Rotation.RotateVector(Forward);
		Up = Rotation.RotateVector(Up);
		Right = Rotation.RotateVector(Right);
	}
	Points[0].Arrive = Points[0].Leave;

	Spline->SetClosedLoop(false, false);
	Spline->ClearSplinePoints(false);
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		Spline->AddSplinePoint(Points[I].Position, ESplineCoordinateSpace::Local, false);
		Spline->SetSplinePointType(I, ESplinePointType::CurveCustomTangent, false);
		Spline->SetTangentsAtSplinePoint(I, Points[I].Arrive, Points[I].Leave, ESplineCoordinateSpace::Local, false);
	}
	Spline->UpdateSpline();
#if WITH_EDITORONLY_DATA
	// 作り直しのたびに、エディタが前の点で上書きしないように。オフに戻したときも、この形が残る
	Spline->bSplineHasBeenEdited = true;
#endif
}

#if WITH_EDITOR
// [12/6] Segments に部品を足したとき（＋ボタン・挿入）だけ、一つ前の部品の Slope を新しい部品に入れる。
// ほかの部品の値や、すでにある値は書き換えない（複製は元の値がそのまま写るので何もしない）
void ABallMagnetRail::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	if (PropertyChangedEvent.ChangeType == EPropertyChangeType::ArrayAdd
		&& PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ABallMagnetRail, Segments))
	{
		const int32 Index = PropertyChangedEvent.GetArrayIndex(GET_MEMBER_NAME_CHECKED(ABallMagnetRail, Segments).ToString());
		if (Segments.IsValidIndex(Index) && Index > 0)
		{
			Segments[Index].Slope = Segments[Index - 1].Slope;
		}
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

// [12/6] 端の点を、つないだ相手の端の位置に合わせ、相手から続く向きにそろえる
void ABallMagnetRail::SnapEndsToLinked()
{
	if (!bSnapToLinked || Spline == nullptr || Spline->GetNumberOfSplinePoints() < 2) return;
	const int32 Last = Spline->GetNumberOfSplinePoints() - 1;
	if (NextRail && NextRail != this && NextRail->Spline && NextRail->Spline->GetNumberOfSplinePoints() >= 2)
	{
		FVector Location, Outward;
		GetEndFrame(NextRail, NextRailEnd, Location, Outward);
		const float TangentLength = Spline->GetTangentAtSplinePoint(Last, ESplineCoordinateSpace::World).Size();
		Spline->SetLocationAtSplinePoint(Last, Location, ESplineCoordinateSpace::World, false);
		// 終点では、相手の中へ入っていく向き
		Spline->SetTangentAtSplinePoint(Last, -Outward * TangentLength, ESplineCoordinateSpace::World, true);
	}
	if (PrevRail && PrevRail != this && PrevRail->Spline && PrevRail->Spline->GetNumberOfSplinePoints() >= 2)
	{
		FVector Location, Outward;
		GetEndFrame(PrevRail, PrevRailEnd, Location, Outward);
		const float TangentLength = Spline->GetTangentAtSplinePoint(0, ESplineCoordinateSpace::World).Size();
		Spline->SetLocationAtSplinePoint(0, Location, ESplineCoordinateSpace::World, false);
		// 始点では、相手から出てくる向き
		Spline->SetTangentAtSplinePoint(0, Outward * TangentLength, ESplineCoordinateSpace::World, true);
	}
}

// [12/6] LastDistance の前後 Window (cm) の中だけで、球に一番近いレールの位置（始点からの距離）を探す。
// 宙返りの入口と出口が近くても、今乗っている所から飛ばないようにするため
float ABallMagnetRail::FindTrackedDistance(const FVector& WorldLocation, float LastDistance, float Window) const
{
	const float Length = Spline->GetSplineLength();
	const float Lo = FMath::Clamp(LastDistance - Window, 0.f, Length);
	const float Hi = FMath::Clamp(LastDistance + Window, 0.f, Length);
	constexpr float CoarseStep = 10.f;
	float Best = LastDistance;
	float BestDist = TNumericLimits<float>::Max();
	for (float D = Lo; D <= Hi + KINDA_SMALL_NUMBER; D += CoarseStep)
	{
		const float Dd = FVector::DistSquared(Spline->GetLocationAtDistanceAlongSpline(FMath::Min(D, Hi), ESplineCoordinateSpace::World), WorldLocation);
		if (Dd < BestDist) { BestDist = Dd; Best = FMath::Min(D, Hi); }
	}
	// 細かく詰める
	float Step = CoarseStep * 0.5f;
	for (int32 I = 0; I < 6; ++I, Step *= 0.5f)
	{
		for (const float Sign : { -1.f, 1.f })
		{
			const float D = FMath::Clamp(Best + Sign * Step, Lo, Hi);
			const float Dd = FVector::DistSquared(Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World), WorldLocation);
			if (Dd < BestDist) { BestDist = Dd; Best = D; }
		}
	}
	return Best;
}

void ABallMagnetRail::UpdateCling(float DeltaTime)
{
	ASteelBallPawn* Ball = Cast<ASteelBallPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	UPrimitiveComponent* Body = Ball ? Cast<UPrimitiveComponent>(Ball->GetRootComponent()) : nullptr;
	if (Body == nullptr || !Body->IsSimulatingPhysics() || Ball->IsDead() || Spline == nullptr || DeltaTime <= 0.f)
	{
		Release();
		return;
	}
	// 他のレールに吸い付いている・乗っている間は何もしない
	if (ClingingRail.IsValid() && ClingingRail.Get() != this)
	{
		State = ERailState::None;
		bHasTrackedDistance = false;
		return;
	}

	// [12/6] MF は、このレールが吸い付ける設定（bAllowMagnetCling）のときだけ使う
	const UMagneticForceComponent* MF = Ball->FindComponentByClass<UMagneticForceComponent>();
	const bool bMagnet = bAllowMagnetCling && MF != nullptr && MF->IsMagnetActive();

	const FVector BallLocation = Body->GetComponentLocation();
	const FVector Velocity0 = Body->GetPhysicsLinearVelocity();
	const float Length = Spline->GetSplineLength();
	// [12/6] 乗っている間は、前のフレームの位置の近くだけを探す（宙返りの入口と出口が近くても飛ばない）。乗っていないときはレール全体から探す
	float Distance;
	if (State != ERailState::None && bHasTrackedDistance)
	{
		const float Window = Velocity0.Size() * DeltaTime + 3.f * SampleStep + 100.f;
		Distance = FindTrackedDistance(BallLocation, TrackedDistance, Window);
	}
	else
	{
		const float Key = Spline->FindInputKeyClosestToWorldLocation(BallLocation);
		Distance = Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
	}
	Distance = FMath::Clamp(Distance, 0.f, Length);
	const FVector Center = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	const FVector Tangent = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	const FVector FromCenter = BallLocation - Center;

	// レールの端より外にいるか（端を過ぎたら離す）
	const bool bBeyondStart = Distance <= 1.f && FVector::DotProduct(FromCenter, Tangent) < -1.f;
	const bool bBeyondEnd = Distance >= Length - 1.f && FVector::DotProduct(FromCenter, Tangent) > 1.f;
	if (bBeyondStart || bBeyondEnd)
	{
		// [12/6] 端から外へ向かっているときだけ離す（つないだレールから乗り移ってきた直後は、端の少し外にいても内へ向かっている）
		const float VAlong = FVector::DotProduct(Velocity0, Tangent);
		const bool bMovingOut = bBeyondEnd ? (VAlong > 0.f) : (VAlong < 0.f);
		// [12/6] その端につないだレールがあれば、降りずに乗り移る
		ABallMagnetRail* Linked = bBeyondEnd ? NextRail.Get() : PrevRail.Get();
		if (State != ERailState::None && State != ERailState::Assist && bMovingOut && Linked && Linked != this && Linked->Spline)
		{
			const ERailEnd LinkedEnd = bBeyondEnd ? NextRailEnd : PrevRailEnd;
			const float NewDistance = (LinkedEnd == ERailEnd::Start) ? 0.f : Linked->Spline->GetSplineLength();
			const FVector NewTangent = Linked->Spline->GetDirectionAtDistanceAlongSpline(NewDistance, ESplineCoordinateSpace::World);
			const float NewSign = (FVector::DotProduct(Tangent * TravelSign, NewTangent) >= 0.f) ? 1.f : -1.f;
			const ERailState FromState = State;
			State = ERailState::None;
			bHasTrackedDistance = false;
			Linked->TakeOverRide(FromState, NewDistance, NewSign, FVector::DotProduct(Velocity0, NewTangent), MF != nullptr && MF->IsMagnetActive());
			return;
		}
		if (bMovingOut || State == ERailState::None)
		{
			Release();
			return;
		}
	}

	const FVector Normal = GetClingNormal(Distance, Tangent);
	const FVector Side = FVector::CrossProduct(Tangent, Normal).GetSafeNormal();
	const float BallRadius = Body->Bounds.SphereRadius;
	const FVector Target = Center + Normal * GetClingHeight(BallRadius);
	// [12/6] 見えない床（レールの中心から吸い付く側へ FloorHeight の所にある、レールに沿った面）に対する球の位置
	const float FloorHeight = RailRadius + BallRadius;            // 球が床に乗ったときの、レールの中心から球の中心までの高さ
	const float Height = FVector::DotProduct(FromCenter, Normal);  // 球の中心の高さ（吸い付く側が +）
	const float LateralOffset = FVector::DotProduct(FromCenter, Side);
	const float Gap = FVector::Distance(Target, BallLocation);
	const float DistanceFromRail = FromCenter.Size();
	// レールの中心から見て、球が「吸い付く側」の円すいの中にいるか
	const bool bInBoardCone = FVector::DotProduct(FromCenter.GetSafeNormal(), Normal) >= FMath::Cos(FMath::DegreesToRadians(RideBoardAngle));
	// [12/6] 乗る面が上を向いているか（MF なしで寄せてよい所か）。宙返りの横・てっぺんでは false
	const bool bFloorFacesUp = Normal.Z >= FMath::Cos(FMath::DegreesToRadians(RideBoardMaxFloorAngle));

	// ===== 状態を決める =====
	const ERailState Prev = State;
	if (bMagnet)
	{
		// MF で吸い付く（乗っている途中に MF を押したときも吸い付きに変わる）
		if (State == ERailState::None && DistanceFromRail > CaptureRadius) return;
		State = ERailState::Magnet;
	}
	else
	{
		if (State == ERailState::Magnet)
		{
			// MF を離した: 吸い付く側にいて近ければ、そのまま見えない床の上を転がる。そうでなければ離れて、その勢いのまま飛ぶ
			State = (bAutoRide && Gap <= RideBreakDistance && bInBoardCone) ? ERailState::Riding : ERailState::None;
		}
		else if (State == ERailState::None)
		{
			// 接地していても、レールに触れている（レールの上で接地している）なら乗せる
			const bool bTouchingRail = DistanceFromRail <= FloorHeight + RideArriveDistance * 2.f;
			const bool bCanBoard = bAutoRide && DistanceFromRail <= RideCaptureRadius && bInBoardCone && bFloorFacesUp
				&& (!bBoardOnlyInAir || bTouchingRail || !Ball->IsGrounded());
			if (bCanBoard) State = ERailState::Assist;
		}
		else if (State == ERailState::Assist)
		{
			if (!bAutoRide || Gap > RideCaptureRadius * 1.5f || !bFloorFacesUp) State = ERailState::None;
			else if (Gap < RideArriveDistance) State = ERailState::Riding;
		}
		else if (State == ERailState::Riding)
		{
			// 床から離れた（宙返りのてっぺんで遅かったなど）、レールの中心より下側に回った、横に大きくずれた、なら降りる
			if (!bAutoRide || Height > FloorHeight + RideBreakDistance || Height <= 0.f || FMath::Abs(LateralOffset) > BallRadius)
			{
				State = ERailState::None;
			}
		}
	}

	if (State == ERailState::None)
	{
		if (Prev != ERailState::None) Release();
		return;
	}
	ClingingRail = this;
	const bool bEnteredRiding = (State == ERailState::Riding && Prev != ERailState::Riding);
	// [12/6] 乗り続けているか（前のフレームも Riding か Magnet で、位置を覚えている）
	const bool bContinuing = bHasTrackedDistance && (Prev == ERailState::Riding || Prev == ERailState::Magnet);

	// 床の上（または少しだけ上）にいるか
	const float FloorEpsilon = FMath::Max(2.f, ClingGap) + 2.f;
	const bool bOnFloor = Height <= FloorHeight + FloorEpsilon;

	FVector Velocity = Velocity0;
	// [12/6] 床に乗っている間は、前のフレームからのレールの向きの変化だけ速度を回す（カーブや宙返りでも速さが減らない）。
	// 床から離れて浮いている間は回さない（放物線で飛ぶ）
	if (State == ERailState::Riding && bOnFloor && bHasTrackedDistance && !bEnteredRiding)
	{
		Velocity = FQuat::FindBetweenNormals(TrackedTangent, Tangent).RotateVector(Velocity);
	}

	float AlongSpeed = FVector::DotProduct(Velocity, Tangent);
	const bool bHeld = (State == ERailState::Riding || State == ERailState::Magnet);
	if (bHeld && bNoReverse)
	{
		if (bContinuing)
		{
			// [12/6] 引き返せない: 操作の力は無視し、前のフレームの速さに重力のレールに沿う分だけ足す
			const float GravityZ = TuningData ? TuningData->GravityZ : GetWorld()->GetGravityZ();
			AlongSpeed = LastAlongSpeed + FVector::DotProduct(FVector(0.f, 0.f, GravityZ), Tangent) * DeltaTime;
		}
		else
		{
			// 乗った瞬間の進む向きを覚える（ほぼ止まっていれば、下り坂の向き）
			TravelSign = (FMath::Abs(AlongSpeed) > 1.f) ? FMath::Sign(AlongSpeed) : (Tangent.Z > 0.f ? -1.f : 1.f);
		}
	}
	const float BoostTarget = ApplyBoost(Ball, DeltaTime, AlongSpeed);
	if (bHeld && bNoReverse && AlongSpeed * TravelSign < 0.f)
	{
		// 乗ったときと逆向きの速さは消す
		AlongSpeed = 0.f;
	}
	// [12/6] 引き返せるレールでは、乗っている間は鉄球を接地中にする（レールの上でも、坂でも、操作の力が効く）
	if (!bNoReverse && (State == ERailState::Magnet || (State == ERailState::Riding && Height <= FloorHeight + FMath::Max(2.f, ClingGap) + 2.f)))
	{
		Ball->SetRailRiding();
	}
	float LateralSpeed = 0.f;
	float NormalSpeed = FVector::DotProduct(Velocity, Normal);

	if (State == ERailState::Riding)
	{
		// [12/6] 見えない床: 物理の当たり判定は使わず、計算で支える。補正するのは、
		//   横: 横の勢いは 0 にし、ずれていればレールの真上へ戻す速さだけ（RideCenteringRate）
		//   上下: 床にめり込んだら外へ押し戻し、床の上では床に向かう速さだけ消す。床から引き付けることはしない（浮いたら自由）
		//   前後: そのまま（SB の加速だけ）
		LateralSpeed = FMath::Clamp(-LateralOffset * RideCenteringRate, -RideCenteringMaxSpeed, RideCenteringMaxSpeed);
		if (Height < FloorHeight)
		{
			NormalSpeed = FMath::Max(NormalSpeed, FMath::Min((FloorHeight - Height) / DeltaTime, MaxSnapSpeed));
		}
		else if (bOnFloor)
		{
			NormalSpeed = FMath::Max(NormalSpeed, 0.f);
		}
		Body->SetPhysicsLinearVelocity(Tangent * AlongSpeed + Normal * NormalSpeed + Side * LateralSpeed);
		// 当たり判定がないので、床の上では転がって見えるように回転をそろえる
		if (bOnFloor && BallRadius > 0.f)
		{
			Body->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(Normal, Tangent * AlongSpeed) / BallRadius);
		}
	}
	else
	{
		// Magnet / Assist: 速度はレールの向きの分だけ残し（重力のうちレールに沿う分も残るので、ループの上りでは遅くなる）、
		// 吸い付く位置へ寄せる（レールの向きの成分は除く）
		FVector Offset = Target - BallLocation;
		Offset -= Tangent * FVector::DotProduct(Offset, Tangent);
		const FVector SnapVelocity = (Offset * SnapRate).GetClampedToMaxSize(MaxSnapSpeed);
		Body->SetPhysicsLinearVelocity(Tangent * AlongSpeed + SnapVelocity);
		// 転がって見えるように、レールの面の上を転がる回転にそろえる
		if (BallRadius > 0.f)
		{
			Body->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(Normal, Tangent * AlongSpeed) / BallRadius);
		}
	}

	LastAlongSpeed = AlongSpeed;
	TrackedDistance = Distance;
	TrackedTangent = Tangent;
	bHasTrackedDistance = true;

#if WITH_EDITOR
	if (bShowDebug && BallDebug::IsScreenEnabled()) // [Claude 12/7] sbb.Debug 0 で線・文字も消す
	{
		const TCHAR* StateName = (State == ERailState::Magnet) ? TEXT("MAGNET") : (State == ERailState::Assist) ? TEXT("ASSIST") : TEXT("RIDE");
		SB_SCREEN(FColor::Cyan, FString::Printf(TEXT("MagnetRail %s: %s  Dist %.0f / %.0f  Speed %.0f  Gap %.0f  Twist %.0f  Boost %.0f  BallR %.1f  PipeBallR %.1f  Side %.0f  SideSpeed %.0f"),
			*GetName(), StateName, Distance, Length, AlongSpeed, Gap, GetTwistDegrees(Distance), BoostTarget, BallRadius, GetPipeBallRadius(), LateralOffset, LateralSpeed));
		SB_SCREEN(FColor::Cyan, FString::Printf(TEXT("RailFloor h %.1f / H0 %.1f  %s  vN %.0f  vS %.0f  TrackedDist %.0f  NoReverse %s  Prev %s  Next %s"),
			Height, FloorHeight, bOnFloor ? TEXT("ON FLOOR") : TEXT("AIR"), NormalSpeed, LateralSpeed, Distance,
			bNoReverse ? TEXT("ON") : TEXT("OFF"), PrevRail ? *PrevRail->GetName() : TEXT("-"), NextRail ? *NextRail->GetName() : TEXT("-")));
		DrawRideDebug(Ball, Body, Distance, Tangent, AlongSpeed, Gap, LateralOffset, DeltaTime);
	}
	else
	{
		StuckTime = 0.f;
	}
#endif
}

// [12/6] 引っかかる原因を調べるための表示（bShowDebug のときだけ）
void ABallMagnetRail::DrawRideDebug(const ASteelBallPawn* Ball, const UPrimitiveComponent* Body, float Distance, const FVector& Tangent,
	float AlongSpeed, float Gap, float LateralOffset, float DeltaTime)
{
#if WITH_EDITOR
	UWorld* World = GetWorld();
	if (World == nullptr || Body == nullptr || Spline == nullptr) return;

	const FVector BallLocation = Body->GetComponentLocation();
	const float BallRadius = Body->Bounds.SphereRadius;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MagnetRailDebugSweep), false, Ball);
	// [12/6] レールは物理では球を止めないので、接地の判定と同じ Visibility で調べる
	FCollisionResponseParams Responses = FCollisionResponseParams::DefaultResponseParam;
	const ECollisionChannel Channel = ECC_Visibility;
	// 自分の当たり判定で始めからめり込まないように、少しだけ小さい球で調べる
	const FCollisionShape Shape = FCollisionShape::MakeSphere(FMath::Max(1.f, BallRadius - 2.f));

	auto Describe = [this](const FHitResult& Hit) -> FString
	{
		const AActor* HitActor = Hit.GetActor();
		const UPrimitiveComponent* HitComp = Hit.GetComponent();
		const bool bThisRail = (HitComp != nullptr && HitComp == RailMesh);
		return FString::Printf(TEXT("%s/%s%s  ImpactNormal(%.2f, %.2f, %.2f)  Dist %.1f%s"),
			HitActor ? *HitActor->GetName() : TEXT("?"), HitComp ? *HitComp->GetName() : TEXT("?"),
			bThisRail ? TEXT(" [このレールの管]") : TEXT(""),
			Hit.ImpactNormal.X, Hit.ImpactNormal.Y, Hit.ImpactNormal.Z, Hit.Distance,
			Hit.bStartPenetrating ? TEXT("  (始めからめり込み)") : TEXT(""));
	};

	// 進む向きをふさいでいる物（速さがほぼ 0 なら、前後の両方を調べる）
	FString BlockedText;
	const float SweepLength = FMath::Max(50.f, BallRadius * 0.3f);
	TArray<float> Signs;
	if (FMath::Abs(AlongSpeed) < 10.f) { Signs = { 1.f, -1.f }; }
	else { Signs = { AlongSpeed > 0.f ? 1.f : -1.f }; }
	FHitResult FirstBlock;
	bool bAnyBlock = false;
	for (float Sign : Signs)
	{
		FHitResult Hit;
		const FVector End = BallLocation + Tangent * Sign * SweepLength;
		const bool bHit = World->SweepSingleByChannel(Hit, BallLocation, End, FQuat::Identity, Channel, Shape, Params, Responses);
		BlockedText += FString::Printf(TEXT("  [%s] "), Sign > 0.f ? TEXT("前") : TEXT("後"));
		BlockedText += bHit ? Describe(Hit) : FString(TEXT("none"));
		if (bHit)
		{
			DrawDebugLine(World, Hit.ImpactPoint, Hit.ImpactPoint + Hit.ImpactNormal * 150.f, FColor::Red, false, -1.f, 0, 4.f);
			DrawDebugPoint(World, Hit.ImpactPoint, 16.f, FColor::Red, false, -1.f);
			if (!bAnyBlock) { FirstBlock = Hit; bAnyBlock = true; }
		}
	}
	SB_SCREEN(FColor::Orange, FString::Printf(TEXT("RailDebug BlockedBy:%s"), *BlockedText));

	// 球の下にある物
	FHitResult Under;
	const bool bUnder = World->SweepSingleByChannel(Under, BallLocation, BallLocation - FVector(0.f, 0.f, 30.f), FQuat::Identity, Channel, Shape, Params, Responses);
	if (bUnder)
	{
		DrawDebugLine(World, Under.ImpactPoint, Under.ImpactPoint + Under.ImpactNormal * 150.f, FColor::Yellow, false, -1.f, 0, 4.f);
	}
	SB_SCREEN(FColor::Orange, FString::Printf(TEXT("RailDebug Under: %s"), bUnder ? *Describe(Under) : TEXT("none")));

	// レールの傾き（上りが +）と、曲がり具合（100cm で向きが何度変わるか）
	const float Length = Spline->GetSplineLength();
	const FVector T0 = Spline->GetDirectionAtDistanceAlongSpline(FMath::Clamp(Distance - 50.f, 0.f, Length), ESplineCoordinateSpace::World);
	const FVector T1 = Spline->GetDirectionAtDistanceAlongSpline(FMath::Clamp(Distance + 50.f, 0.f, Length), ESplineCoordinateSpace::World);
	const float Pitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Tangent.Z, -1.f, 1.f)));
	const float Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(T0, T1), -1.f, 1.f)));
	SB_SCREEN(FColor::Orange, FString::Printf(TEXT("RailDebug Pitch %.1f deg  Turn %.1f deg/100cm"), Pitch, Turn));

	// 引っかかっている（レールに沿った速さが 100 未満のまま 0.5 秒）間は、1秒に1回ログに出す
	if (FMath::Abs(AlongSpeed) < 100.f)
	{
		const float Prev = StuckTime;
		StuckTime += DeltaTime;
		if (StuckTime >= 0.5f && FMath::FloorToInt(Prev - 0.5f) != FMath::FloorToInt(StuckTime - 0.5f))
		{
			SB_LOG(LogTemp, Warning, TEXT("BallMagnetRail %s: 引っかかり Dist %.0f  Speed %.0f  Pitch %.1f  Turn %.1f  Side %.0f  Gap %.0f  BlockedBy:%s  Under: %s"),
				*GetName(), Distance, AlongSpeed, Pitch, Turn, LateralOffset, Gap, *BlockedText, bUnder ? *Describe(Under) : TEXT("none"));
		}
	}
	else
	{
		StuckTime = 0.f;
	}
#endif
}

// [12/6] レールに沿った距離の目盛り・スプラインの点・見えない当たり判定の管を描く（bShowDebug のとき。選んでいるか、球が近いときだけ）
void ABallMagnetRail::DrawRailMarkers() const
{
#if WITH_EDITOR
	UWorld* World = GetWorld();
	if (!bShowDebug || World == nullptr || Spline == nullptr || !BallDebug::IsScreenEnabled()) return;
	bool bDraw = IsSelected();
	if (!bDraw)
	{
		if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector P = Pawn->GetActorLocation();
			bDraw = FVector::Dist(Spline->FindLocationClosestToWorldLocation(P, ESplineCoordinateSpace::World), P) <= 2000.f;
		}
	}
	if (!bDraw) return;

	const float Length = Spline->GetSplineLength();
	for (float D = 0.f; D <= Length; D += 100.f)
	{
		const FVector P = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const FVector T = Spline->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const FVector N = GetBaseNormal(D, T);
		DrawDebugPoint(World, P, 6.f, FColor::White, false, -1.f);
		DrawDebugString(World, P + N * (RailRadius + 20.f), FString::Printf(TEXT("%.0f"), D), nullptr, FColor::White, 0.f, false, 1.f);
		// 見えない当たり判定の管
		DrawDebugCircle(World, P, RailRadius, 16, FColor::Green, false, -1.f, 0, 1.5f, N, FVector::CrossProduct(T, N), false);
	}
	const int32 NumPoints = Spline->GetNumberOfSplinePoints();
	for (int32 I = 0; I < NumPoints; ++I)
	{
		const FVector P = Spline->GetLocationAtSplinePoint(I, ESplineCoordinateSpace::World);
		const float D = Spline->GetDistanceAlongSplineAtSplinePoint(I);
		DrawDebugPoint(World, P, 20.f, FColor::Magenta, false, -1.f);
		DrawDebugString(World, P + FVector(0.f, 0.f, RailRadius + 60.f),
			FString::Printf(TEXT("点 %d  Dist %.0f  (%.0f, %.0f, %.0f)"), I, D, P.X, P.Y, P.Z), nullptr, FColor::Magenta, 0.f, false, 1.2f);
	}
#endif
}

// ===== 雷 =====

void ABallMagnetRail::UpdateLightning(float DeltaTime)
{
	if (LightningComponent == nullptr) return;
	if (!bShowLightning || TuningData == nullptr || Spline == nullptr || Spline->GetSplineLength() <= 0.f)
	{
		if (LightningComponent->GetNumSections() > 0)
		{
			LightningComponent->ClearAllMeshSections();
		}
		return;
	}

	// 折れ目のずれを一定間隔で作り直す（バチバチ動いて見える）
	JitterTimer -= DeltaTime;
	if (JitterTable.Num() != RailJitterTableSize || JitterTimer <= 0.f)
	{
		JitterTimer = TuningData->MFLightningRefreshInterval;
		JitterTable.SetNumUninitialized(RailJitterTableSize);
		for (FVector2D& J : JitterTable)
		{
			J = FVector2D(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f));
		}
	}

	const float Length = Spline->GetSplineLength();
	const float SegmentLength = FMath::Max(5.f, TuningData->MFLightningSegmentLength);
	const float Jitter = TuningData->MFLightningJitter;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Length / SegmentLength), 2, 4000);
	const int32 Strands = FMath::Clamp(LightningStrands, 1, 8);
	const float Radius = (bTwinPipes ? PipeRadius : RailRadius) + LightningOffset;
	// [12/6] 2本のパイプのときは、雷を左右のパイプに交互に巻き付ける
	const float PipeHeight = bTwinPipes ? GetPipeCenterHeight() : 0.f;

	FVector CameraLocation = GetActorLocation() + FVector(0.f, 0.f, 1000.f);
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CameraLocation = Camera->GetCameraLocation();
	}

	TArray<TArray<FVector>> Lines;
	for (int32 S = 0; S < Strands; ++S)
	{
		TArray<FVector>& Points = Lines.AddDefaulted_GetRef();
		Points.Reserve(Steps + 1);
		const int32 Base = S * 131;
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float D = Length * K / Steps;
			FVector Center = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			const FVector Tangent = Spline->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			const FVector ClingNormal = GetClingNormal(D, Tangent);
			if (bTwinPipes)
			{
				const FVector PipeSide = FVector::CrossProduct(Tangent, ClingNormal).GetSafeNormal();
				Center += ClingNormal * PipeHeight + PipeSide * ((S % 2 == 0) ? -0.5f : 0.5f) * PipeSpacing;
			}
			const float Angle = 360.f * S / Strands + LightningSpiral * D / 100.f;
			const FVector Radial = ClingNormal.RotateAngleAxis(Angle, Tangent);
			const FVector Side = FVector::CrossProduct(Tangent, Radial);
			const FVector2D J = JitterTable[(Base + K) % RailJitterTableSize];
			Points.Add(Center + Radial * (Radius + J.X * Jitter * 0.5f) + Side * (J.Y * Jitter));
		}
	}

	const float Boost = (State == ERailState::Magnet) ? ClingLightningBoost : 1.f;
	auto BuildSection = [&](int32 Section, float Width, UMaterialInstanceDynamic* MID, float Opacity)
	{
		if (Width <= 0.f || Opacity <= 0.f)
		{
			LightningComponent->ClearMeshSection(Section);
			return;
		}
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		for (const TArray<FVector>& Points : Lines)
		{
			UMagneticForceComponent::AppendRibbon(Points, false, CameraLocation, Width, Vertices, Triangles);
		}
		LightningComponent->CreateMeshSection_LinearColor(Section, Vertices, Triangles,
			TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("Color"), TuningData->MFLightningColor);
			MID->SetScalarParameterValue(TEXT("Opacity"), FMath::Min(1.f, Opacity));
		}
	};
	BuildSection(0, TuningData->MFLightningWidth * Boost, CoreMID, TuningData->MFLightningOpacity * Boost);
	BuildSection(1, TuningData->MFLightningGlowWidth * Boost, GlowMID, TuningData->MFLightningGlowOpacity * Boost);
}

// [Claude 12/19] 小さい⚡（MF で吸い付けるレールだけ）。レール上のランダムな位置で、カメラから見てレールの横（管と重ならない縁の外）から、
// レールと直角の外向きに出す
void ABallMagnetRail::UpdateSparks(float DeltaTime)
{
	if (SparkComponent == nullptr || TuningData == nullptr || Spline == nullptr) return;
	const float Length = Spline->GetSplineLength();
	// カメラから見た管の縁までの、中心線からの距離（2本のパイプなら、外側のパイプの外の縁）
	const float EdgeRadius = bTwinPipes ? (PipeSpacing * 0.5f + PipeRadius) : RailRadius;
	const float PipeHeight = bTwinPipes ? GetPipeCenterHeight() : 0.f;

	SparkComponent->UpdateSparks(DeltaTime, TuningData->RailSpark, bShowSparks && bAllowMagnetCling && Length > 0.f, FVector::ZeroVector,
		[this, Length, EdgeRadius, PipeHeight](const FVector& CameraLocation, FVector& OutOrigin, FVector& OutDir)
		{
			const float D = Random.FRandRange(0.f, Length);
			const FVector Tangent = Spline->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			FVector Center = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			if (bTwinPipes)
			{
				Center += GetClingNormal(D, Tangent) * PipeHeight;
			}
			// カメラから見て、レールと直角の横向き
			FVector Side = FVector::CrossProduct(Tangent, (CameraLocation - Center).GetSafeNormal());
			if (!Side.Normalize()) return false; // レールをまっすぐ正面から見ている
			if (Random.FRand() < 0.5f) Side = -Side;
			OutOrigin = Center + Side * EdgeRadius;
			OutDir = Side;
			return true;
		});
}
