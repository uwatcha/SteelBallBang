// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// マグネティックフォース（MF）。鉄球の BP に付けるコンポーネント。

#include "MagneticForceComponent.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "BallLog.h"
#include "BallIronBox.h"
#include "BallAbilitySubsystem.h"
#include "MyPrimaryDataAsset.h"
#include "DrawDebugHelpers.h"
#include "Components/PrimitiveComponent.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/AudioComponent.h" // [Claude 12/6]
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "BallSparkComponent.h" // [Claude 12/19]

UMagneticForceComponent::UMagneticForceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 物理の計算の前に力をかける
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	AbilityType = EBallAbility::MagneticForce;
}

void UMagneticForceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (Cast<APawn>(GetOwner()) == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("MagneticForceComponent: 鉄球の Pawn に付けてください"));
	}
	if (TuningData == nullptr)
	{
		SB_LOG(LogTemp, Warning, TEXT("MagneticForceComponent: TuningData が空なので MF は効きません"));
	}

	// 雷の線を描くメッシュ。頂点はワールド座標で作るので、アタッチせずに原点に置いたままにする
	LightningComponent = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("MagneticLightning"));
	LightningComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LightningComponent->SetGenerateOverlapEvents(false);
	LightningComponent->SetCastShadow(false);
	LightningComponent->RegisterComponent();
	LightningComponent->SetWorldTransform(FTransform::Identity);
	if (FieldMaterial)
	{
		CoreMID = UMaterialInstanceDynamic::Create(FieldMaterial, this);
		GlowMID = UMaterialInstanceDynamic::Create(FieldMaterial, this);
		LightningComponent->SetMaterial(0, CoreMID);
		LightningComponent->SetMaterial(1, GlowMID);
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("MagneticForceComponent: Lightning Material が空です（雷が不透明の灰色になります）"));
	}
	Random.GenerateNewSeed();

	// [Claude 12/19] 小さい⚡。マテリアルは雷と同じもの
	SparkComponent = NewObject<UBallSparkComponent>(GetOwner(), TEXT("MagneticSpark"), RF_Transient);
	if (FieldMaterial)
	{
		SparkComponent->Material = FieldMaterial;
	}
	SparkComponent->RegisterComponent();
}

void UMagneticForceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Held.Reset();
	if (LoopAudio) // [Claude 12/6]
	{
		LoopAudio->Stop();
		LoopAudio = nullptr;
	}
	if (LightningComponent)
	{
		LightningComponent->DestroyComponent();
		LightningComponent = nullptr;
	}
	if (SparkComponent) // [Claude 12/19]
	{
		SparkComponent->DestroyComponent();
		SparkComponent = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UMagneticForceComponent::OnAbilityCompleted()
{
	// 離したら全て手放す。対象はそのまま物理で転がって止まる
	Held.Reset();

	// [Claude 12/6] 発動中の音をフェードアウトして、終わりの音を鳴らす
	if (LoopAudio)
	{
		LoopAudio->FadeOut(TuningData ? TuningData->MFLoopFadeOutTime : 0.2f, 0.f);
		LoopAudio = nullptr;
	}
	if (TuningData && TuningData->MFEndSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, TuningData->MFEndSound, GetOwner()->GetActorLocation(), TuningData->MFEndSoundVolume);
	}
}

// [Claude 12/6] 発動の音と、発動中に鳴らし続ける音
void UMagneticForceComponent::OnAbilityStarted()
{
	if (TuningData == nullptr) return;
	if (TuningData->MFStartSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, TuningData->MFStartSound, GetOwner()->GetActorLocation(), TuningData->MFStartSoundVolume);
	}
	if (LoopAudio)
	{
		LoopAudio->Stop();
		LoopAudio = nullptr;
	}
	if (TuningData->MFLoopSound)
	{
		LoopAudio = UGameplayStatics::SpawnSoundAttached(TuningData->MFLoopSound, GetOwner()->GetRootComponent(), NAME_None,
			FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/true, TuningData->MFLoopSoundVolume);
	}
}

UPrimitiveComponent* UMagneticForceComponent::GetBallBody() const
{
	return GetOwner() ? Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()) : nullptr;
}

void UMagneticForceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UPrimitiveComponent* Ball = GetBallBody();
	if (Ball == nullptr) return;
	const FVector BallLocation = Ball->GetComponentLocation();

	if (bIsActive && TuningData)
	{
		GrabTargetsInRange(BallLocation);
		PullTargets(Ball);
	}
	UpdateLightning(BallLocation, DeltaTime);

	// [Claude 12/19] 発動中は、球の中心からカメラから見て 360° のランダムな向きへ⚡を出す
	if (SparkComponent && TuningData)
	{
		SparkComponent->UpdateSparks(DeltaTime, TuningData->MFSpark, bIsActive, BallLocation,
			[this, &BallLocation](const FVector& CameraLocation, FVector& OutOrigin, FVector& OutDir)
			{
				const FVector View = (BallLocation - CameraLocation).GetSafeNormal();
				FVector A = FVector::CrossProduct(View, FVector::UpVector);
				if (!A.Normalize()) A = FVector::CrossProduct(View, FVector::ForwardVector).GetSafeNormal();
				const FVector B = FVector::CrossProduct(A, View);
				const float Angle = Random.FRandRange(0.f, 2.f * PI);
				OutOrigin = BallLocation;
				OutDir = A * FMath::Cos(Angle) + B * FMath::Sin(Angle);
				return true;
			});
	}

#if WITH_EDITOR
	if (bShowDebug && GEngine)
	{
		SB_SCREEN(FColor::Cyan,
			FString::Printf(TEXT("MF: %s  Held: %d"), !IsAbilityUsable() ? TEXT("LOCKED") : (bIsActive ? TEXT("ON") : TEXT("OFF")), Held.Num()));
	}
#endif
}

void UMagneticForceComponent::GrabTargetsInRange(const FVector& BallLocation)
{
	const float Range = FMath::Max(0.f, TuningData->MFRange);
	if (Range <= 0.f) return;

	// 物理で動く物（PhysicsBody など動的な物）だけを、球の範囲で探す。壁越しでもつかむ
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MagneticForce), false, GetOwner());
	GetWorld()->OverlapMultiByObjectType(
		Overlaps,
		BallLocation,
		FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects),
		FCollisionShape::MakeSphere(Range),
		Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Comp = Overlap.GetComponent();
		const AActor* Actor = Overlap.GetActor();
		if (Comp == nullptr || Actor == nullptr || Actor == GetOwner()) continue;
		if (!Actor->ActorHasTag(TuningData->MFTargetTag)) continue;
		// 射程は重なりで判定する: 対象のコリジョンが一部でも射程の球に入っていればつかむ（2026-12-03 に中心どうしの距離から変更）
		// 固定中の鉄箱は、ここで初めて物理で動くようにする
		if (ABallIronBox* Box = Cast<ABallIronBox>(const_cast<AActor*>(Actor)))
		{
			Box->UnlockByMagnet();
		}
		if (!Comp->IsSimulatingPhysics()) continue;
		Held.AddUnique(Comp);
	}
}

float UMagneticForceComponent::EvalPullRate(float Distance, float Hold, float Range, float Release) const
{
	if (Distance <= Hold) return 0.f;

	const FRuntimeFloatCurve& Curve = (Distance <= Range) ? TuningData->MFInRangeCurve : TuningData->MFOutOfRangeCurve;
	const float X = (Distance <= Range)
		? (Distance - Hold) / FMath::Max(Range - Hold, 1.f)
		: (Distance - Range) / FMath::Max(Release - Range, 1.f);
	const FRichCurve* Rich = Curve.GetRichCurveConst();
	const float Y = Curve.ExternalCurve ? Curve.ExternalCurve->GetFloatValue(X) : (Rich ? Rich->Eval(X) : 1.f);
	return FMath::Max(0.f, Y);
}

void UMagneticForceComponent::PullTargets(UPrimitiveComponent* Ball)
{
	const float Hold = FMath::Max(0.f, TuningData->MFHoldDistance);
	const float Range = FMath::Max(Hold, TuningData->MFRange);
	const float Release = FMath::Max(Range, TuningData->MFReleaseDistance);
	const bool bHorizontal = TuningData->bMFHorizontalOnly;

	const FVector BallLocation = Ball->GetComponentLocation();
	const FVector BallVelocity = Ball->GetPhysicsLinearVelocity();

	for (int32 i = Held.Num() - 1; i >= 0; --i)
	{
		UPrimitiveComponent* Target = Held[i].Get();
		if (Target == nullptr || !Target->IsSimulatingPhysics())
		{
			Held.RemoveAt(i);
			continue;
		}

		FVector ToBall = BallLocation - Target->GetComponentLocation();
		FVector RelVelocity = Target->GetPhysicsLinearVelocity() - BallVelocity;
		if (bHorizontal)
		{
			ToBall.Z = 0.f;
			RelVelocity.Z = 0.f;
		}
		const float Distance = ToBall.Size();
		if (Distance > Release)
		{
			Held.RemoveAt(i);
			continue;
		}

		const float Rate = EvalPullRate(Distance, Hold, Range, Release);
		const FVector Dir = Distance > KINDA_SMALL_NUMBER ? ToBall / Distance : FVector::ZeroVector;
		// 引っ張る加速度 + 球との速さの差を打ち消すブレーキ
		const FVector Accel = Dir * TuningData->MFMaxPullAcceleration * Rate - RelVelocity * TuningData->MFPullDamping;
		// bAccelChange = true: 加速度として扱う（対象の重さに関係なく同じ動きになる）
		Target->AddForce(Accel, NAME_None, true);

#if WITH_EDITOR
		if (bShowDebug && BallDebug::IsScreenEnabled()) // [Claude 12/7] sbb.Debug 0 で線・文字も消す
		{
			const FColor LineColor = Distance <= Range ? FColor::Cyan : FColor::Orange;
			DrawDebugLine(GetWorld(), BallLocation, Target->GetComponentLocation(), LineColor, false, 0.f, 0, 3.f);
			DrawDebugString(GetWorld(), Target->GetComponentLocation() + FVector(0.f, 0.f, 80.f),
				FString::Printf(TEXT("%.0fcm x%.2f"), Distance, Rate), nullptr, LineColor, 0.f);
		}
#endif
	}
}

namespace
{
	// 雷の折れ目のずれの表の大きさ。円・直線・本数ごとに、表の違う場所を読む
	constexpr int32 MFJitterTableSize = 4096;
}

void UMagneticForceComponent::UpdateLightning(const FVector& BallLocation, float DeltaTime)
{
	if (LightningComponent == nullptr) return;

	const bool bShow = bIsActive && TuningData && TuningData->MFRange > 0.f;
	if (!bShow)
	{
		if (LightningComponent->GetNumSections() > 0)
		{
			LightningComponent->ClearAllMeshSections();
		}
		return;
	}

	// 折れ目のずれを一定間隔で作り直す（バチバチ動いて見える）
	JitterTimer -= DeltaTime;
	if (JitterTable.Num() != MFJitterTableSize || JitterTimer <= 0.f)
	{
		JitterTimer = TuningData->MFLightningRefreshInterval;
		JitterTable.SetNumUninitialized(MFJitterTableSize);
		for (FVector2D& J : JitterTable)
		{
			J = FVector2D(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f));
		}
	}
	auto GetJitter = [this](int32 Index) { return JitterTable[Index % MFJitterTableSize]; };

	const float Range = TuningData->MFRange;
	const float Jitter = TuningData->MFLightningJitter;
	const float SegmentLength = FMath::Max(5.f, TuningData->MFLightningSegmentLength);
	const int32 Strands = FMath::Clamp(TuningData->MFLightningStrands, 1, 5);

	// カメラの位置（帯をカメラの方へ向けるため）
	FVector CameraLocation = BallLocation + FVector(0.f, 0.f, 1000.f);
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (PC->PlayerCameraManager)
			{
				CameraLocation = PC->PlayerCameraManager->GetCameraLocation();
			}
		}
	}

	// 折れ線を全て作る
	TArray<TArray<FVector>> ClosedLines; // 円
	TArray<TArray<FVector>> OpenLines;   // 直線

	const int32 RingPoints = FMath::Clamp(FMath::CeilToInt(2.f * PI * Range / SegmentLength), 12, 1024);
	for (int32 S = 0; S < Strands; ++S)
	{
		TArray<FVector>& Points = ClosedLines.AddDefaulted_GetRef();
		Points.Reserve(RingPoints);
		const int32 Base = S * 1031;
		for (int32 K = 0; K < RingPoints; ++K)
		{
			const float Angle = 2.f * PI * K / RingPoints;
			const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const FVector2D J = GetJitter(Base + K);
			Points.Add(BallLocation + Radial * (Range + J.X * Jitter) + FVector(0.f, 0.f, J.Y * Jitter));
		}
	}

	for (int32 T = 0; T < Held.Num(); ++T)
	{
		const UPrimitiveComponent* Target = Held[T].Get();
		if (Target == nullptr) continue;
		const FVector End = Target->GetComponentLocation();
		const FVector Line = End - BallLocation;
		const float Length = Line.Size();
		if (Length < 1.f) continue;
		const FVector Dir = Line / Length;
		FVector Side = FVector::CrossProduct(Dir, FVector::UpVector);
		if (!Side.Normalize()) Side = FVector::RightVector;
		const FVector Up = FVector::CrossProduct(Side, Dir);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Length / SegmentLength), 2, 512);

		for (int32 S = 0; S < Strands; ++S)
		{
			TArray<FVector>& Points = OpenLines.AddDefaulted_GetRef();
			Points.Reserve(Steps + 1);
			const int32 Base = 2063 + T * 97 + S * 311;
			for (int32 K = 0; K <= Steps; ++K)
			{
				const float A = static_cast<float>(K) / Steps;
				// 両端は球と対象にくっつけ、真ん中ほど大きくずらす
				const float Envelope = FMath::Sin(PI * A);
				const FVector2D J = GetJitter(Base + K);
				Points.Add(BallLocation + Line * A + (Side * J.X + Up * J.Y) * Jitter * Envelope);
			}
		}
	}

	// 芯（セクション 0）と外側の光（セクション 1）を作る
	auto BuildSection = [&](int32 Section, float Width, UMaterialInstanceDynamic* MID, float Opacity)
	{
		if (Width <= 0.f || Opacity <= 0.f)
		{
			LightningComponent->ClearMeshSection(Section);
			return;
		}
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		for (const TArray<FVector>& Points : ClosedLines) AppendRibbon(Points, true, CameraLocation, Width, Vertices, Triangles);
		for (const TArray<FVector>& Points : OpenLines) AppendRibbon(Points, false, CameraLocation, Width, Vertices, Triangles);
		LightningComponent->CreateMeshSection_LinearColor(Section, Vertices, Triangles,
			TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("Color"), TuningData->MFLightningColor);
			MID->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		}
	};
	BuildSection(0, TuningData->MFLightningWidth, CoreMID, TuningData->MFLightningOpacity);
	BuildSection(1, TuningData->MFLightningGlowWidth, GlowMID, TuningData->MFLightningGlowOpacity);
}

void UMagneticForceComponent::AppendRibbon(const TArray<FVector>& Points, bool bClosed, const FVector& CameraLocation, float Width,
	TArray<FVector>& OutVertices, TArray<int32>& OutTriangles)
{
	const int32 Num = Points.Num();
	if (Num < 2) return;

	const int32 First = OutVertices.Num();
	const float HalfWidth = Width * 0.5f;
	for (int32 I = 0; I < Num; ++I)
	{
		const FVector& Prev = (I > 0) ? Points[I - 1] : (bClosed ? Points[Num - 1] : Points[I]);
		const FVector& Next = (I < Num - 1) ? Points[I + 1] : (bClosed ? Points[0] : Points[I]);
		const FVector Tangent = (Next - Prev).GetSafeNormal();
		const FVector ToCamera = (CameraLocation - Points[I]).GetSafeNormal();
		FVector Side = FVector::CrossProduct(Tangent, ToCamera);
		if (!Side.Normalize()) Side = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		OutVertices.Add(Points[I] - Side * HalfWidth);
		OutVertices.Add(Points[I] + Side * HalfWidth);
	}

	const int32 Segments = bClosed ? Num : Num - 1;
	for (int32 I = 0; I < Segments; ++I)
	{
		const int32 A0 = First + I * 2;
		const int32 B0 = First + ((I + 1) % Num) * 2;
		// 裏からも見えるように、両方の向きの三角形を入れる
		OutTriangles.Append({ A0, B0, A0 + 1,  A0 + 1, B0, B0 + 1 });
		OutTriangles.Append({ A0, A0 + 1, B0,  A0 + 1, B0 + 1, B0 });
	}
}
