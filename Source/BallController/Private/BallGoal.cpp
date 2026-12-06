// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゴールの穴とクリア演出。

#include "BallGoal.h"

#include "ABallGameMode.h"
#include "BallLog.h"
#include "SteelBallPawn.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ABallGoal::ABallGoal()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	GoalArea = CreateDefaultSubobject<UBoxComponent>(TEXT("GoalArea"));
	GoalArea->SetupAttachment(RootComponent);
	GoalArea->SetBoxExtent(FVector(150.0, 150.0, 100.0));
	GoalArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GoalArea->SetGenerateOverlapEvents(false);
	GoalArea->ShapeColor = FColor::Green;

	CannonPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CannonPivot"));
	CannonPivot->SetupAttachment(RootComponent);

	CannonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CannonMesh"));
	CannonMesh->SetupAttachment(CannonPivot);
	CannonMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CannonMesh->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded()) CannonMesh->SetStaticMesh(CylinderMesh.Object);

	static ConstructorHelpers::FObjectFinder<UTexture2D> TitleLogo(TEXT("/Game/UI/T_TitleLogo.T_TitleLogo"));
	if (TitleLogo.Succeeded()) Credits.Logo = TitleLogo.Object;

	CreditsWidgetClass = UBallCreditsWidget::StaticClass();
	TitleLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Lvl_Title.Lvl_Title")));
}

void ABallGoal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// エディタでは、せり上がりきった姿を見せる（角度や長さを確かめやすいように）
	UpdateCannonLayout(1.f);
}

void ABallGoal::BeginPlay()
{
	Super::BeginPlay();
	// ゲームが始まったら砲身は穴の下に隠しておく
	UpdateCannonLayout(0.f);
	CannonMesh->SetHiddenInGame(true);
}

void ABallGoal::UpdateCannonLayout(float RiseAlpha)
{
	// 砲身の向き: このアクターの X の方へ、水平から LaunchAngle 度上を向く（円柱の Z 軸をその向きに合わせる）
	const float Rad = FMath::DegreesToRadians(FMath::Clamp(LaunchAngle, 0.f, 90.f));
	const FVector LocalDir(FMath::Cos(Rad), 0.f, FMath::Sin(Rad));
	CannonPivot->SetRelativeRotation(FRotationMatrix::MakeFromZ(LocalDir).Rotator());
	CannonPivot->SetRelativeLocation(CannonOffset - FVector(0.f, 0.f, RiseDepth * (1.f - RiseAlpha)));

	// 標準の円柱は直径 100・高さ 100 で中心が原点なので、根元が CannonPivot に来るように半分ずらす
	CannonMesh->SetRelativeLocation(FVector(0.f, 0.f, BarrelLength * 0.5f));
	CannonMesh->SetRelativeScale3D(FVector(BarrelDiameter / 100.f, BarrelDiameter / 100.f, BarrelLength / 100.f));
}

FVector ABallGoal::GetMuzzleLocation() const
{
	return CannonPivot->GetComponentLocation() + CannonPivot->GetUpVector() * BarrelLength;
}

bool ABallGoal::IsBallInGoalArea(const AActor* InBall) const
{
	if (!InBall || !GoalArea) return false;
	const FVector Local = GoalArea->GetComponentTransform().InverseTransformPosition(InBall->GetActorLocation());
	const FVector Extent = GoalArea->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

void ABallGoal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Phase == EPhase::Waiting)
	{
		const ASteelBallPawn* Player = Cast<ASteelBallPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
		if (Player && !Player->IsDead() && IsBallInGoalArea(Player))
		{
			StartClear();
		}
		return;
	}

	PhaseTime += DeltaSeconds;

	switch (Phase)
	{
	case EPhase::Rising:
	{
		if (PhaseTime >= RiseStartDelay && !bCannonShown)
		{
			bCannonShown = true;
			CannonMesh->SetHiddenInGame(false);
			if (CannonRiseSound) UGameplayStatics::PlaySoundAtLocation(this, CannonRiseSound, CannonPivot->GetComponentLocation(), SoundVolume);
		}
		const float Alpha = FMath::Clamp((PhaseTime - RiseStartDelay) / FMath::Max(RiseTime, 0.01f), 0.f, 1.f);
		UpdateCannonLayout(FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f));
		LookTarget = GetMuzzleLocation();
		if (PhaseTime >= RiseStartDelay + RiseTime + LaunchDelay)
		{
			Launch();
		}
		break;
	}
	case EPhase::Flying:
	{
		// 放物線: 位置 = 発射位置 + 初速 * t + 重力 * t² / 2
		const float T = PhaseTime;
		const FVector Gravity(0.f, 0.f, FlightGravityZ);
		const FVector Location = LaunchStart + LaunchVelocity * T + 0.5f * Gravity * T * T;
		const float VelocityZ = LaunchVelocity.Z + FlightGravityZ * T;
		if (ASteelBallPawn* B = Ball.Get())
		{
			B->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
		}
		LookTarget = Location;

		const bool bHighEnough = Location.Z - LaunchStart.Z >= ExplodeHeight;
		const bool bAtTop = VelocityZ <= 0.f;
		if (bHighEnough || bAtTop || T > 30.f)
		{
			Explode(Location);
		}
		break;
	}
	case EPhase::Fireworks:
	case EPhase::Fading:
	{
		if (!bCreditsShown && PhaseTime >= CreditsDelay)
		{
			ShowCredits();
		}
		if (FireworkInterval > 0.f)
		{
			while (PhaseTime >= NextFireworkTime)
			{
				const FVector Spread = FireworkSpread.GetAbs();
				SpawnFirework(ExplodeLocation + FMath::RandPointInBox(FBox(-Spread, Spread)), FireworkScale);
				if (FireworkSound) UGameplayStatics::PlaySound2D(this, FireworkSound, FireworkSoundVolume);
				NextFireworkTime += FireworkInterval;
			}
		}
		break;
	}
	default:
		break;
	}

	UpdateCamera(DeltaSeconds, false);
}

void ABallGoal::StartClear()
{
	if (bCleared) return;
	bCleared = true;
	Phase = EPhase::Rising;
	PhaseTime = 0.f;

	// 打ち上げた鉄球が部屋の外に出ても死なないように、GameMode の判定を止める
	if (ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>())
	{
		GameMode->SetOutOfBoundsCheckEnabled(false);
	}

	// 鉄球を止めて隠す（砲身の中に入った扱い）。物理を切るので、操作や能力の力も効かなくなる
	ASteelBallPawn* B = Cast<ASteelBallPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	Ball = B;
	if (B)
	{
		if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(B->GetRootComponent()))
		{
			Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			Body->SetSimulatePhysics(false);
		}
		B->SetActorHiddenInGame(true);
	}

	// 演出用のカメラ。なければ Fallback Camera Offset の位置に出す
	ActiveCamera = ClearCamera;
	if (!ActiveCamera)
	{
		const FVector CameraLocation = GetActorTransform().TransformPosition(FallbackCameraOffset);
		ActiveCamera = GetWorld()->SpawnActor<ACameraActor>(CameraLocation, FRotator::ZeroRotator);
		if (ActiveCamera && ActiveCamera->GetCameraComponent())
		{
			ActiveCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		}
	}
	LookTarget = GetMuzzleLocation();
	UpdateCamera(0.f, true);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (ActiveCamera) PC->SetViewTargetWithBlend(ActiveCamera, CameraBlendTime, VTBlend_Cubic);
	}

	if (ClearSound) UGameplayStatics::PlaySound2D(this, ClearSound, SoundVolume);
}

void ABallGoal::Launch()
{
	const FVector Direction = CannonPivot->GetUpVector();
	float BallRadius = 50.f;
	ASteelBallPawn* B = Ball.Get();
	if (B && B->GetRootComponent())
	{
		BallRadius = B->GetRootComponent()->Bounds.SphereRadius;
	}

	// 砲口のすぐ先から、砲身の向きに発射する
	LaunchStart = GetMuzzleLocation() + Direction * BallRadius;
	LaunchVelocity = Direction * LaunchSpeed;
	if (B)
	{
		B->SetActorLocation(LaunchStart, false, nullptr, ETeleportType::TeleportPhysics);
		B->SetActorHiddenInGame(false);
	}
	if (LaunchSound) UGameplayStatics::PlaySoundAtLocation(this, LaunchSound, GetMuzzleLocation(), SoundVolume);

	Phase = EPhase::Flying;
	PhaseTime = 0.f;
	LookTarget = LaunchStart;
}

void ABallGoal::Explode(const FVector& Location)
{
	ExplodeLocation = Location;
	if (ASteelBallPawn* B = Ball.Get())
	{
		B->SetActorHiddenInGame(true);
	}
	SpawnFirework(Location, ExplodeScale);
	if (ExplodeSound) UGameplayStatics::PlaySound2D(this, ExplodeSound, SoundVolume);
	if (ClearBGM) UGameplayStatics::PlaySound2D(this, ClearBGM, BGMVolume);

	Phase = EPhase::Fireworks;
	PhaseTime = 0.f;
	NextFireworkTime = FireworkInterval;
	LookTarget = ExplodeLocation;
}

void ABallGoal::SpawnFirework(const FVector& Location, float Scale)
{
	if (FireworkSystems.Num() == 0) return;
	UNiagaraSystem* System = FireworkSystems[FMath::RandRange(0, FireworkSystems.Num() - 1)];
	if (!System) return;
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Location, FRotator::ZeroRotator, FVector(Scale));
}

void ABallGoal::ShowCredits()
{
	bCreditsShown = true;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		HandleCreditsFinished();
		return;
	}

	if (bRemoveOtherWidgets)
	{
		UWidgetLayoutLibrary::RemoveAllWidgets(this);
	}

	TSubclassOf<UBallCreditsWidget> WidgetClass = CreditsWidgetClass ? CreditsWidgetClass : TSubclassOf<UBallCreditsWidget>(UBallCreditsWidget::StaticClass());
	CreditsWidget = CreateWidget<UBallCreditsWidget>(PC, WidgetClass);
	if (!CreditsWidget)
	{
		HandleCreditsFinished();
		return;
	}
	CreditsWidget->SetCreditsData(Credits);
	CreditsWidget->OnFinished.AddUObject(this, &ABallGoal::HandleCreditsFinished);
	CreditsWidget->AddToViewport(CreditsZOrder);
}

void ABallGoal::HandleCreditsFinished()
{
	if (Phase == EPhase::Fading) return;
	Phase = EPhase::Fading;

	// 暗転（UE 標準のカメラフェード。BGM も一緒に小さくする）。暗転しきったらタイトルを開く
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeTime, FadeColor, true, true);
		}
	}
	GetWorldTimerManager().SetTimer(OpenLevelTimer, this, &ABallGoal::OpenTitleLevel, FMath::Max(FadeTime, 0.01f), false);
}

void ABallGoal::OpenTitleLevel()
{
	if (TitleLevel.IsNull())
	{
		SB_LOG(LogTemp, Warning, TEXT("BallGoal: Title Level が設定されていません"));
		return;
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, TitleLevel);
}

void ABallGoal::UpdateCamera(float DeltaSeconds, bool bSnap)
{
	if (!ActiveCamera) return;
	const FVector CameraLocation = ActiveCamera->GetActorLocation();
	const FVector ToTarget = LookTarget + LookAtOffset - CameraLocation;
	if (ToTarget.IsNearlyZero()) return;

	const FRotator Desired = ToTarget.Rotation();
	const FRotator NewRotation = (bSnap || CameraTrackSpeed <= 0.f)
		? Desired
		: FMath::RInterpTo(ActiveCamera->GetActorRotation(), Desired, DeltaSeconds, CameraTrackSpeed);
	ActiveCamera->SetActorRotation(NewRotation);
}
