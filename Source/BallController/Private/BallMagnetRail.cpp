// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// MF で吸い付く金属レール（12/6）。見た目は2本の鉄パイプ（bTwinPipes）、当たり判定は RailRadius の管1本。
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

	RailMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RailMesh"));
	RailMesh->SetupAttachment(Spline);
	RailMesh->bUseComplexAsSimpleCollision = true;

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
	BuildSamples();
	BuildRailMesh();
}

void ABallMagnetRail::BeginPlay()
{
	Super::BeginPlay();

	BuildSamples();

	if (TuningData == nullptr && bShowLightning)
	{
		SB_LOG(LogTemp, Warning, TEXT("BallMagnetRail %s: TuningData が空なので雷を描きません"), *GetName());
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
	DrawSafeZoneInEditor();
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
		// [12/6] 2本の鉄パイプ。球が吸い付いたとき（中心が RailRadius + 球の半径 + ClingGap の位置）に、
		// 2本のパイプにちょうど触れる高さにパイプを置く。パイプは「吸い付く側」と直角に並ぶので、ねじれと一緒に回る
		const float BallR = GetPipeBallRadius();
		const float Height = RailRadius + BallR + ClingGap;
		const float Half = PipeSpacing * 0.5f;
		const float Touch = BallR + PipeRadius;
		const float PipeHeight = Height - FMath::Sqrt(FMath::Max(0.f, Touch * Touch - Half * Half));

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
		BuildTube(0, PipeRadius, LeftOffsets, false, true);
		BuildTube(1, PipeRadius, RightOffsets, false, true);
		// 当たり判定は今までどおり RailRadius の管1本（見えない）
		if (bRailCollision)
		{
			BuildTube(2, RailRadius, TArray<FVector>(), true, false);
		}
	}
	RailMesh->SetCollisionEnabled(bRailCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

float ABallMagnetRail::GetPipeBallRadius() const
{
	return TuningData ? TuningData->BallDiameter * 0.5f : 50.f;
}

void ABallMagnetRail::BuildTube(int32 Section, float Radius, const TArray<FVector>& Offsets, bool bCollision, bool bVisible)
{
	const int32 Rings = SamplePositions.Num();
	if (Rings < 2) return;
	const bool bUseOffsets = Offsets.Num() == Rings;

	const int32 Sides = FMath::Clamp(RailSides, 3, 64);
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
		Centers[R] = SamplePositions[R] + (bUseOffsets ? Offsets[R] : FVector::ZeroVector);
	}
	for (int32 R = 0; R < Rings; ++R)
	{
		FVector T = bUseOffsets ? (Centers[FMath::Min(R + 1, Rings - 1)] - Centers[FMath::Max(R - 1, 0)]).GetSafeNormal() : SampleTangents[R];
		if (T.IsNearlyZero()) T = SampleTangents[R];
		FVector Up = SampleNormals[R] - T * FVector::DotProduct(SampleNormals[R], T);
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
			UVs.Add(FVector2D(static_cast<float>(S) / Sides, SampleStep * R / 100.f));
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
	if (bClinging) return true;
	if (!bSafeZone || SafeZoneRadius <= 0.f || Spline == nullptr) return false;
	const FVector Closest = Spline->FindLocationClosestToWorldLocation(WorldLocation, ESplineCoordinateSpace::World);
	return FVector::DistSquared(Closest, WorldLocation) <= FMath::Square(SafeZoneRadius);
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
#endif
}

// ===== 吸い付き =====

void ABallMagnetRail::Release()
{
	bClinging = false;
	if (ClingingRail.Get() == this)
	{
		ClingingRail.Reset();
	}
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

	const UMagneticForceComponent* MF = Ball->FindComponentByClass<UMagneticForceComponent>();
	if (MF == nullptr || !MF->IsMagnetActive())
	{
		Release();
		return;
	}
	// 他のレールに吸い付いている間は何もしない
	if (ClingingRail.IsValid() && ClingingRail.Get() != this)
	{
		bClinging = false;
		return;
	}

	const FVector BallLocation = Body->GetComponentLocation();
	const float Key = Spline->FindInputKeyClosestToWorldLocation(BallLocation);
	const float Distance = Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
	const float Length = Spline->GetSplineLength();
	const FVector Center = Spline->GetLocationAtSplineInputKey(Key, ESplineCoordinateSpace::World);
	const FVector Tangent = Spline->GetDirectionAtSplineInputKey(Key, ESplineCoordinateSpace::World);
	const FVector FromCenter = BallLocation - Center;

	// レールの端より外にいるか（端を過ぎたら離す）
	const bool bBeyondStart = Distance <= 1.f && FVector::DotProduct(FromCenter, Tangent) < -1.f;
	const bool bBeyondEnd = Distance >= Length - 1.f && FVector::DotProduct(FromCenter, Tangent) > 1.f;
	if (bBeyondStart || bBeyondEnd)
	{
		Release();
		return;
	}

	if (!bClinging)
	{
		if (FromCenter.Size() > CaptureRadius) return;
		bClinging = true;
		ClingingRail = this;
	}

	const FVector Normal = GetClingNormal(Distance, Tangent);
	const float BallRadius = Body->Bounds.SphereRadius;
	const FVector Target = Center + Normal * (RailRadius + BallRadius + ClingGap);

	// 速度はレールの向きの分だけ残す（重力のうちレールに沿う分も残るので、ループの上りでは遅くなる）
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	float AlongSpeed = FVector::DotProduct(Velocity, Tangent);

	// SB を押していれば、レールに沿って加速する（SB 本体は空中では加速しないので、ここで代わりに加速する）
	float BoostTarget = 0.f;
	if (const USpeedBoosterComponent* SB = Ball->FindComponentByClass<USpeedBoosterComponent>())
	{
		const UMyPrimaryDataAsset* Data = SB->GetTuningData();
		if (SB->IsAbilityActive() && Data)
		{
			BoostTarget = Data->MaxSpeed * Data->SBMaxSpeedRate * BoostMaxSpeedRate;
			const float Sign = (AlongSpeed >= 0.f) ? 1.f : -1.f;
			if (FMath::Abs(AlongSpeed) < BoostTarget)
			{
				const float NewSpeed = FMath::Abs(AlongSpeed) + Data->SBAcceleration * BoostAccelerationRate * DeltaTime;
				AlongSpeed = Sign * FMath::Min(NewSpeed, BoostTarget);
			}
		}
	}

	// 吸い付く位置へ寄せる（レールの向きの成分は除く）
	FVector Offset = Target - BallLocation;
	Offset -= Tangent * FVector::DotProduct(Offset, Tangent);
	const FVector SnapVelocity = (Offset * SnapRate).GetClampedToMaxSize(MaxSnapSpeed);

	const FVector NewVelocity = Tangent * AlongSpeed + SnapVelocity;
	Body->SetPhysicsLinearVelocity(NewVelocity);
	// 転がって見えるように、レールの面の上を転がる回転にそろえる
	if (BallRadius > 0.f)
	{
		Body->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(Normal, Tangent * AlongSpeed) / BallRadius);
	}

#if WITH_EDITOR
	if (bShowDebug)
	{
		SB_SCREEN(FColor::Cyan, FString::Printf(TEXT("MagnetRail %s: CLING  Dist %.0f / %.0f  Speed %.0f  Twist %.0f  Boost %.0f"),
			*GetName(), Distance, Length, AlongSpeed, GetTwistDegrees(Distance), BoostTarget));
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
	float PipeHeight = 0.f;
	if (bTwinPipes)
	{
		const float BallR = GetPipeBallRadius();
		const float Touch = BallR + PipeRadius;
		const float Half = PipeSpacing * 0.5f;
		PipeHeight = RailRadius + BallR + ClingGap - FMath::Sqrt(FMath::Max(0.f, Touch * Touch - Half * Half));
	}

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

	const float Boost = bClinging ? ClingLightningBoost : 1.f;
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
