// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）のエフェクト。チャージ・ソニックブーム・風の線を ProceduralMeshComponent で描く。

#include "SpeedBoosterFXComponent.h"

#include "BallLog.h"
#include "MyPrimaryDataAsset.h"
#include "SpeedBoosterComponent.h"
#include "SteelBallPawn.h"
#include "ProceduralMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Unity ビルドで他のファイルと名前がかぶらないように SBFX_ を付ける
	constexpr int32 SBFX_RingSegments = 40;
	constexpr int32 SBFX_WindSegments = 8;
	constexpr int32 SBFX_SectionCount = 3;

	// Dir に直角な2本の単位ベクトルを作る
	void SBFX_MakeBasis(const FVector& Dir, FVector& OutU, FVector& OutV)
	{
		OutU = FVector::CrossProduct(Dir, FVector::UpVector);
		if (!OutU.Normalize())
		{
			OutU = FVector::CrossProduct(Dir, FVector::ForwardVector).GetSafeNormal();
		}
		OutV = FVector::CrossProduct(OutU, Dir).GetSafeNormal();
	}

	// 出始めと消え際を細くする（0〜1 の t に対して 0→1→0）
	float SBFX_FadeInOut(float T, float In, float Out)
	{
		const float A = (In > 0.f) ? FMath::Clamp(T / In, 0.f, 1.f) : 1.f;
		const float B = (Out > 0.f) ? FMath::Clamp((1.f - T) / Out, 0.f, 1.f) : 1.f;
		return FMath::Min(A, B);
	}
}

USpeedBoosterFXComponent::USpeedBoosterFXComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 物理で球が動いたあとの位置に線を描く
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultMaterial(TEXT("/Game/Materials/M_MagneticField.M_MagneticField"));
	if (DefaultMaterial.Succeeded())
	{
		LineMaterial = DefaultMaterial.Object;
	}
}

void USpeedBoosterFXComponent::BeginPlay()
{
	Super::BeginPlay();

	SpeedBooster = GetOwner() ? GetOwner()->FindComponentByClass<USpeedBoosterComponent>() : nullptr;
	if (SpeedBooster)
	{
		SpeedBooster->OnRammingChanged.AddDynamic(this, &USpeedBoosterFXComponent::HandleRammingChanged);
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("SpeedBoosterFXComponent: 同じアクタに SpeedBoosterComponent がないので、エフェクトは出ません"));
	}

	// 頂点はワールド座標で作るので、アタッチせずに原点に置いたままにする（球は転がって回るため）
	MeshComponent = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("SpeedBoosterFXMesh"));
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetCastShadow(false);
	MeshComponent->RegisterComponent();
	MeshComponent->SetWorldTransform(FTransform::Identity);

	SectionMIDs.Reset();
	if (LineMaterial)
	{
		for (int32 I = 0; I < SBFX_SectionCount; ++I)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(LineMaterial, this);
			SectionMIDs.Add(MID);
			MeshComponent->SetMaterial(I, MID);
		}
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("SpeedBoosterFXComponent: Line Material が空です（線が不透明の灰色になります）"));
	}
	Random.GenerateNewSeed();
}

void USpeedBoosterFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SpeedBooster)
	{
		SpeedBooster->OnRammingChanged.RemoveDynamic(this, &USpeedBoosterFXComponent::HandleRammingChanged);
	}
	Streaks.Reset();
	Rings.Reset();
	if (MeshComponent)
	{
		MeshComponent->DestroyComponent();
		MeshComponent = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

const UMyPrimaryDataAsset* USpeedBoosterFXComponent::GetFXData() const
{
	if (TuningData) return TuningData;
	return SpeedBooster ? SpeedBooster->GetTuningData() : nullptr;
}

UPrimitiveComponent* USpeedBoosterFXComponent::GetBallBody() const
{
	return GetOwner() ? Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()) : nullptr;
}

float USpeedBoosterFXComponent::GetBallRadius() const
{
	const UPrimitiveComponent* Body = GetBallBody();
	const float Radius = Body ? Body->Bounds.SphereRadius : 0.f;
	return Radius > 1.f ? Radius : 50.f;
}

FVector USpeedBoosterFXComponent::GetCameraLocation(const FVector& Fallback) const
{
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (PC->PlayerCameraManager)
			{
				return PC->PlayerCameraManager->GetCameraLocation();
			}
		}
	}
	return Fallback + FVector(0.f, 0.f, 1000.f);
}

void USpeedBoosterFXComponent::HandleRammingChanged(bool bIsRamming)
{
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;
	if (bIsRamming && FX->bSBFXEnableSonicBoom)
	{
		PlaySonicBoom();
	}
}

void USpeedBoosterFXComponent::PlaySonicBoom()
{
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;
	const UPrimitiveComponent* Body = GetBallBody();
	if (Body == nullptr) return;
	const FVector D = LastMoveDir;
	const FVector Origin = Body->GetComponentLocation() + D * FX->SBFXBoomForwardOffset;
	const float Radius = GetBallRadius();
	FVector U, V;
	SBFX_MakeBasis(D, U, V);

	// 衝撃の輪: その場に残り、進行方向に直角な面で広がる
	for (int32 I = 0; I < FX->SBFXBoomRingCount; ++I)
	{
		FRing Ring;
		Ring.Group = EFXGroup::Boom;
		Ring.bFollowBall = false;
		Ring.FollowRate = FX->SBFXBoomFollowRate;
		Ring.bFaceCamera = false;
		Ring.Origin = Origin;
		Ring.Normal = D;
		Ring.Velocity = -D * FX->SBFXBoomRingBackSpeed;
		Ring.StartRadius = Radius * 1.2f;
		Ring.EndRadius = FMath::Max(Radius * 1.5f, FX->SBFXBoomRingMaxRadius * (1.f - 0.2f * I));
		Ring.Width = FX->SBFXBoomRingWidth * (1.f - 0.3f * I);
		Ring.Life = FX->SBFXBoomRingLife;
		Ring.Delay = FX->SBFXBoomRingDelay * I;
		Rings.Add(Ring);
	}

	// 後ろ向きに飛び散るトゲ
	const float Back = FMath::DegreesToRadians(FX->SBFXBoomSpikeBackAngle);
	for (int32 I = 0; I < FX->SBFXBoomSpikeCount; ++I)
	{
		const float Angle = 2.f * PI * (I + Random.FRandRange(-0.35f, 0.35f)) / FMath::Max(1, FX->SBFXBoomSpikeCount);
		const FVector Radial = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
		const FVector Dir = (Radial * FMath::Cos(Back) - D * FMath::Sin(Back)).GetSafeNormal();
		FStreak Spike;
		Spike.Group = EFXGroup::Boom;
		Spike.bFollowBall = false;
		Spike.FollowRate = FX->SBFXBoomFollowRate;
		Spike.bSpike = true;
		Spike.Origin = Origin;
		Spike.Offset = Dir * Radius * 1.2f;
		Spike.Dir = Dir;
		Spike.Length = Random.FRandRange(FX->SBFXBoomSpikeLength.X, FMath::Max(FX->SBFXBoomSpikeLength.X, FX->SBFXBoomSpikeLength.Y));
		Spike.Width = FX->SBFXBoomSpikeWidth * Random.FRandRange(0.6f, 1.f);
		Spike.Life = FX->SBFXBoomSpikeLife * Random.FRandRange(0.8f, 1.1f);
		Streaks.Add(Spike);
	}
}

void USpeedBoosterFXComponent::SpawnChargeLine(float Radius)
{
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;
	// まわりのランダムな方向から、球に向かって集まる線
	FVector Out = Random.GetUnitVector();
	Out.Z *= FX->SBFXChargeVerticalSpread;
	if (!Out.Normalize()) Out = FVector::ForwardVector;
	const float Outer = FMath::Max(FX->SBFXChargeOuterRadius, Radius * 1.5f);

	FStreak Line;
	Line.Group = EFXGroup::Charge;
	Line.bFollowBall = true;
	Line.Offset = Out * Outer;
	Line.Life = FX->SBFXChargeLineLife;
	Line.Velocity = -Out * (Outer - Radius * 1.1f) / FX->SBFXChargeLineLife;
	Line.Dir = -Out; // 頭が球の側、尾は外側に伸びる
	Line.Length = Random.FRandRange(FX->SBFXChargeLineLength.X, FMath::Max(FX->SBFXChargeLineLength.X, FX->SBFXChargeLineLength.Y));
	Line.Width = FX->SBFXChargeLineWidth;
	Streaks.Add(Line);
}

void USpeedBoosterFXComponent::SpawnWindLine(const FVector& BallLocation, float Radius)
{
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;
	// 球の先端の近くで生まれ、球の表面に沿って横へ回り込み、そのあとまっすぐ後ろへ流れる線
	const FVector D = LastMoveDir;
	FVector U, V;
	SBFX_MakeBasis(D, U, V);
	const float Angle = Random.FRandRange(0.f, 2.f * PI);
	const float PathRadius = Radius * Random.FRandRange(FX->SBFXWindRadiusRate.X, FMath::Max(FX->SBFXWindRadiusRate.X, FX->SBFXWindRadiusRate.Y));
	const float StartAngle = FMath::DegreesToRadians(FMath::Clamp(FX->SBFXWindStartAngle, 0.f, 89.f));

	FStreak Line;
	Line.Group = EFXGroup::Wind;
	Line.bFollowBall = true;
	Line.Dir = D;
	Line.Radial = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
	Line.AxisRadius = PathRadius;
	Line.StartAngle = StartAngle;
	Line.Length = Random.FRandRange(FX->SBFXWindLineLength.X, FMath::Max(FX->SBFXWindLineLength.X, FX->SBFXWindLineLength.Y));
	Line.Width = FX->SBFXWindLineWidth * Random.FRandRange(0.6f, 1.f);
	// 道すじの長さ = 球に沿った弧（先端近く〜真横）＋ 後ろへの直線。尾が終点に着くまで生きる
	const float ArcLength = PathRadius * (0.5f * PI - StartAngle);
	Line.Life = (ArcLength + FX->SBFXWindEndBehind + Line.Length) / FMath::Max(1.f, FX->SBFXWindStreamSpeed);
	Streaks.Add(Line);
}

void USpeedBoosterFXComponent::UpdateParticles(float DeltaTime, const FVector& BallLocation, float Radius)
{
	const FVector BallDelta = bHasPrevBallLocation ? (BallLocation - PrevBallLocation) : FVector::ZeroVector;
	PrevBallLocation = BallLocation;
	bHasPrevBallLocation = true;
	for (int32 I = Streaks.Num() - 1; I >= 0; --I)
	{
		FStreak& S = Streaks[I];
		if (S.bFollowBall) S.Origin = BallLocation;
		else S.Origin += BallDelta * S.FollowRate;
		if (S.Delay > 0.f) { S.Delay -= DeltaTime; continue; }
		S.Age += DeltaTime;
		S.Offset += S.Velocity * DeltaTime;
		if (S.Age >= S.Life) Streaks.RemoveAtSwap(I);
	}
	for (int32 I = Rings.Num() - 1; I >= 0; --I)
	{
		FRing& R = Rings[I];
		if (R.bFollowBall) R.Origin = BallLocation;
		else R.Origin += BallDelta * R.FollowRate;
		if (R.Delay > 0.f) { R.Delay -= DeltaTime; continue; }
		R.Age += DeltaTime;
		R.Origin += R.Velocity * DeltaTime;
		if (R.Age >= R.Life) Rings.RemoveAtSwap(I);
	}
}

void USpeedBoosterFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;

	UPrimitiveComponent* Body = GetBallBody();
	if (Body == nullptr || MeshComponent == nullptr) return;
	const FVector BallLocation = Body->GetComponentLocation();
	const float Radius = GetBallRadius();

	// 死んでいる間は全て消す
	const ASteelBallPawn* Ball = Cast<ASteelBallPawn>(GetOwner());
	if (Ball && Ball->IsDead())
	{
		Streaks.Reset();
		Rings.Reset();
		ChargeRingTimer = 0.f;
		bHasPrevBallLocation = false; // リスポーンで瞬間移動しても、残りが飛ばないように
		BuildMesh(BallLocation, Radius);
		return;
	}

	// 進む向き（止まりかけのときは最後の向きのまま）
	const FVector Velocity = Body->IsSimulatingPhysics() ? Body->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	if (Velocity.SizeSquared() > FMath::Square(50.f))
	{
		LastMoveDir = Velocity.GetSafeNormal();
	}

	const bool bActive = SpeedBooster && SpeedBooster->IsAbilityActive();
	const bool bRamming = SpeedBooster && SpeedBooster->IsRamming();

	// チャージ（押しているが、まだ突進中でない）
	if (FX->bSBFXEnableCharge && bActive && !bRamming)
	{
		const float Progress = SpeedBooster->GetRamProgress();
		ChargeSpawnCarry += FMath::Lerp(FX->SBFXChargeLineRateMin, FX->SBFXChargeLineRateMax, Progress) * DeltaTime;
		while (ChargeSpawnCarry >= 1.f)
		{
			ChargeSpawnCarry -= 1.f;
			SpawnChargeLine(Radius);
		}

		const float Interval = FMath::Lerp(FX->SBFXChargeRingInterval.X, FX->SBFXChargeRingInterval.Y, Progress);
		if (Interval > 0.f)
		{
			ChargeRingTimer -= DeltaTime;
			if (ChargeRingTimer <= 0.f)
			{
				ChargeRingTimer = Interval;
				FRing Ring;
				Ring.Group = EFXGroup::Charge;
				Ring.bFollowBall = true;
				Ring.bFaceCamera = true;
				Ring.StartRadius = FMath::Max(FX->SBFXChargeRingStartRadius, Radius * 1.5f);
				Ring.EndRadius = Radius * 1.05f;
				Ring.Width = FX->SBFXChargeRingWidth;
				Ring.Life = FX->SBFXChargeRingLife;
				Rings.Add(Ring);
			}
		}
	}
	else
	{
		ChargeSpawnCarry = 0.f;
		ChargeRingTimer = 0.f;
	}

	// 風（突進中）
	if (FX->bSBFXEnableWind && bRamming)
	{
		WindSpawnCarry += FX->SBFXWindLineRate * DeltaTime;
		while (WindSpawnCarry >= 1.f)
		{
			WindSpawnCarry -= 1.f;
			SpawnWindLine(BallLocation, Radius);
		}
	}
	else
	{
		WindSpawnCarry = 0.f;
	}

	UpdateParticles(DeltaTime, BallLocation, Radius);
	BuildMesh(BallLocation, Radius);
}

void USpeedBoosterFXComponent::BuildMesh(const FVector& BallLocation, float Radius)
{
	const UMyPrimaryDataAsset* FX = GetFXData();
	if (FX == nullptr) return;
	const FVector CameraLocation = GetCameraLocation(BallLocation);

	TArray<FVector> Vertices[SBFX_SectionCount];
	TArray<int32> Triangles[SBFX_SectionCount];

	for (const FStreak& S : Streaks)
	{
		if (S.Delay > 0.f) continue;
		const int32 Section = static_cast<int32>(S.Group);
		const float T = FMath::Clamp(S.Age / FMath::Max(S.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const FVector Head = S.Origin + S.Offset;

		if (S.bSpike)
		{
			// 先が勢いよく伸び、少し遅れて根元が追いかけて消える
			const float HeadT = 1.f - FMath::Square(1.f - FMath::Clamp(T / 0.5f, 0.f, 1.f));
			const float TailT = FMath::Square(FMath::Clamp((T - 0.3f) / 0.7f, 0.f, 1.f));
			const FVector Base = S.Origin + S.Offset + S.Dir * (S.Length * TailT);
			const FVector Tip = S.Origin + S.Offset + S.Dir * (S.Length * HeadT);
			if ((Tip - Base).SizeSquared() > 1.f)
			{
				AppendStroke(Base, Tip, S.Width * (1.f - TailT), 0.f, CameraLocation, Vertices[Section], Triangles[Section]);
			}
			continue;
		}

		if (S.Group == EFXGroup::Wind)
		{
			// 道すじ: 球の中心から PathRadius の球面に沿って、先端近く（StartAngle）から真横（90°）まで回り込み、そこから内側へ絞りながら後ろへ
			const float PathRadius = S.AxisRadius;
			const float ArcLength = PathRadius * (0.5f * PI - S.StartAngle);
			const float PathEnd = ArcLength + FX->SBFXWindEndBehind;
			auto PathPoint = [&](float Dist) -> FVector
			{
				if (Dist <= ArcLength)
				{
					const float Theta = S.StartAngle + Dist / FMath::Max(PathRadius, 1.f);
					return S.Origin + (S.Dir * FMath::Cos(Theta) + S.Radial * FMath::Sin(Theta)) * PathRadius;
				}
				// 真横を過ぎたら、なめらかに内側へ絞りながら後ろへ流れる
				const float Back = Dist - ArcLength;
				const float NarrowT = FMath::SmoothStep(0.f, 1.f, Back / FMath::Max(FX->SBFXWindNarrowDistance, 1.f));
				// 絞り終わりに向けて、だんだん FX->SBFXWindTailAngle の向きに傾ける
				const float Slope = FMath::Tan(FMath::DegreesToRadians(FX->SBFXWindTailAngle));
				const float R = FMath::Max(0.f, PathRadius * FMath::Lerp(1.f, FX->SBFXWindTailRadiusRate, NarrowT) + Slope * Back * NarrowT);
				return S.Origin + S.Radial * R - S.Dir * Back;
			};
			// 頭（先に進んでいる端）と尾の、道すじの上の位置
			const float HeadDist = FMath::Min(FX->SBFXWindStreamSpeed * S.Age, PathEnd);
			const float TailDist = FMath::Max(0.f, FX->SBFXWindStreamSpeed * S.Age - S.Length);
			if (HeadDist - TailDist < 1.f) continue;
			const float Fade = SBFX_FadeInOut(T, 0.1f, 0.25f);
			if (Fade <= 0.f) continue;
			FVector Prev = FVector::ZeroVector;
			float PrevWidth = 0.f;
			for (int32 K = 0; K <= SBFX_WindSegments; ++K)
			{
				const float A = static_cast<float>(K) / SBFX_WindSegments;
				const FVector P = PathPoint(FMath::Lerp(TailDist, HeadDist, A));
				// 真ん中が太く、両端がとがる
				const float W = S.Width * Fade * FMath::Sin(PI * A);
				if (K > 0)
				{
					AppendStroke(Prev, P, PrevWidth, W, CameraLocation, Vertices[Section], Triangles[Section]);
				}
				Prev = P;
				PrevWidth = W;
			}
			continue;
		}

		// チャージの線: 頭（球の側）が太く、外側の尾がとがる
		const float Fade = FMath::Sin(PI * T);
		const FVector Tail = Head - S.Dir * S.Length;
		AppendStroke(Head, Tail, S.Width * Fade, 0.f, CameraLocation, Vertices[Section], Triangles[Section]);
	}

	for (const FRing& R : Rings)
	{
		if (R.Delay > 0.f) continue;
		const int32 Section = static_cast<int32>(R.Group);
		const float T = FMath::Clamp(R.Age / FMath::Max(R.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		float Ease, Width;
		if (R.Group == EFXGroup::Boom)
		{
			// 一気に広がって、細くなって消える
			Ease = 1.f - FMath::Square(1.f - T);
			Width = R.Width * (1.f - T);
		}
		else
		{
			// だんだん速く縮み、球に近づくほど太くなる
			Ease = T * T;
			Width = R.Width * (0.3f + 0.7f * T) * SBFX_FadeInOut(T, 0.2f, 0.1f);
		}
		if (Width <= 0.f) continue;
		const float RingRadius = FMath::Lerp(R.StartRadius, R.EndRadius, Ease);
		const FVector Normal = R.bFaceCamera ? (CameraLocation - R.Origin).GetSafeNormal() : R.Normal;
		FVector U, V;
		SBFX_MakeBasis(Normal.IsNearlyZero() ? FVector::UpVector : Normal, U, V);
		TArray<FVector> Points;
		Points.Reserve(SBFX_RingSegments);
		for (int32 K = 0; K < SBFX_RingSegments; ++K)
		{
			const float Angle = 2.f * PI * K / SBFX_RingSegments;
			Points.Add(R.Origin + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * RingRadius);
		}
		AppendLoop(Points, Width, CameraLocation, Vertices[Section], Triangles[Section]);
	}

	const FLinearColor Colors[SBFX_SectionCount] = { FX->SBFXChargeColor, FX->SBFXBoomColor, FX->SBFXWindColor };
	const float Opacities[SBFX_SectionCount] = { FX->SBFXChargeOpacity, FX->SBFXBoomOpacity, FX->SBFXWindOpacity };
	for (int32 Section = 0; Section < SBFX_SectionCount; ++Section)
	{
		if (Triangles[Section].Num() == 0)
		{
			if (Section < MeshComponent->GetNumSections()) MeshComponent->ClearMeshSection(Section);
			continue;
		}
		MeshComponent->CreateMeshSection_LinearColor(Section, Vertices[Section], Triangles[Section],
			TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (SectionMIDs.IsValidIndex(Section) && SectionMIDs[Section])
		{
			SectionMIDs[Section]->SetVectorParameterValue(TEXT("Color"), Colors[Section]);
			SectionMIDs[Section]->SetScalarParameterValue(TEXT("Opacity"), Opacities[Section]);
		}
	}
}

void USpeedBoosterFXComponent::AppendStroke(const FVector& A, const FVector& B, float WA, float WB, const FVector& CameraLocation,
	TArray<FVector>& OutVertices, TArray<int32>& OutTriangles)
{
	const FVector Tangent = (B - A).GetSafeNormal();
	if (Tangent.IsNearlyZero()) return;
	const FVector Mid = (A + B) * 0.5f;
	FVector Side = FVector::CrossProduct(Tangent, (CameraLocation - Mid).GetSafeNormal());
	if (!Side.Normalize()) Side = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();

	const int32 First = OutVertices.Num();
	OutVertices.Add(A - Side * (WA * 0.5f));
	OutVertices.Add(A + Side * (WA * 0.5f));
	OutVertices.Add(B - Side * (WB * 0.5f));
	OutVertices.Add(B + Side * (WB * 0.5f));
	// 裏からも見えるように、両方の向きの三角形を入れる
	OutTriangles.Append({ First, First + 2, First + 1,  First + 1, First + 2, First + 3 });
	OutTriangles.Append({ First, First + 1, First + 2,  First + 1, First + 3, First + 2 });
}

void USpeedBoosterFXComponent::AppendLoop(const TArray<FVector>& Points, float Width, const FVector& CameraLocation,
	TArray<FVector>& OutVertices, TArray<int32>& OutTriangles)
{
	const int32 Num = Points.Num();
	if (Num < 3) return;
	const int32 First = OutVertices.Num();
	const float HalfWidth = Width * 0.5f;
	for (int32 I = 0; I < Num; ++I)
	{
		const FVector Tangent = (Points[(I + 1) % Num] - Points[(I + Num - 1) % Num]).GetSafeNormal();
		FVector Side = FVector::CrossProduct(Tangent, (CameraLocation - Points[I]).GetSafeNormal());
		if (!Side.Normalize()) Side = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		OutVertices.Add(Points[I] - Side * HalfWidth);
		OutVertices.Add(Points[I] + Side * HalfWidth);
	}
	for (int32 I = 0; I < Num; ++I)
	{
		const int32 A0 = First + I * 2;
		const int32 B0 = First + ((I + 1) % Num) * 2;
		OutTriangles.Append({ A0, B0, A0 + 1,  A0 + 1, B0, B0 + 1 });
		OutTriangles.Append({ A0, A0 + 1, B0,  A0 + 1, B0 + 1, B0 });
	}
}
