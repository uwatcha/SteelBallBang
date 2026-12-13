// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゴールの穴とクリア演出。

#include "BallGoal.h"

#include "ABallGameMode.h"
#include "BallLog.h"
#include "SteelBallPawn.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "ReticleWidget.h"
#include "BallCursorComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// 大砲の部品。砲身側は CannonPivot に付けて傾け、土台側は Root に付けて水平のままにする
	auto MakeCannonPart = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		if (Mesh) Part->SetStaticMesh(Mesh);
		return Part;
	};
	CannonMesh = MakeCannonPart(TEXT("CannonMesh"), CannonPivot, CylinderMesh.Object);
	CannonBodyMesh = MakeCannonPart(TEXT("CannonBodyMesh"), CannonPivot, SphereMesh.Object);
	CannonMuzzleMesh = MakeCannonPart(TEXT("CannonMuzzleMesh"), CannonPivot, CylinderMesh.Object);
	CannonRimMesh = MakeCannonPart(TEXT("CannonRimMesh"), CannonPivot, CylinderMesh.Object);
	CannonBoreMesh = MakeCannonPart(TEXT("CannonBoreMesh"), CannonPivot, CylinderMesh.Object);
	CannonBaseRingMesh = MakeCannonPart(TEXT("CannonBaseRingMesh"), RootComponent, CylinderMesh.Object);
	CannonFootPlateMesh = MakeCannonPart(TEXT("CannonFootPlateMesh"), RootComponent, CylinderMesh.Object);
	CannonArmLeftMesh = MakeCannonPart(TEXT("CannonArmLeftMesh"), RootComponent, CubeMesh.Object);
	CannonArmRightMesh = MakeCannonPart(TEXT("CannonArmRightMesh"), RootComponent, CubeMesh.Object);
	CannonHubLeftMesh = MakeCannonPart(TEXT("CannonHubLeftMesh"), RootComponent, CylinderMesh.Object);
	CannonHubRightMesh = MakeCannonPart(TEXT("CannonHubRightMesh"), RootComponent, CylinderMesh.Object);

	// 旗（標準の円柱・三角形の Procedural Mesh・Text Render）
	FlagPoleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlagPoleMesh"));
	FlagPoleMesh->SetupAttachment(RootComponent);
	FlagPoleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlagPoleMesh->SetGenerateOverlapEvents(false);
	FlagPoleMesh->SetCastShadow(false);
	FlagPennantMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FlagPennantMesh"));
	FlagPennantMesh->SetupAttachment(RootComponent);
	FlagPennantMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlagPennantMesh->SetGenerateOverlapEvents(false);
	FlagPennantMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		FlagBaseMaterial = ShapeMaterial.Object;
		CannonBaseMaterial = ShapeMaterial.Object;
	}
	FlagTextFront = CreateDefaultSubobject<UTextRenderComponent>(TEXT("FlagTextFront"));
	FlagTextFront->SetupAttachment(RootComponent);
	FlagTextBack = CreateDefaultSubobject<UTextRenderComponent>(TEXT("FlagTextBack"));
	FlagTextBack->SetupAttachment(RootComponent);
	for (UTextRenderComponent* T : { FlagTextFront.Get(), FlagTextBack.Get() })
	{
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->SetCastShadow(false);
	}
	if (CylinderMesh.Succeeded()) FlagPoleMesh->SetStaticMesh(CylinderMesh.Object);

	static ConstructorHelpers::FObjectFinder<UTexture2D> TitleLogo(TEXT("/Game/UI/T_TitleLogo.T_TitleLogo"));
	if (TitleLogo.Succeeded()) Credits.Logo = TitleLogo.Object;

	CreditsWidgetClass = UBallCreditsWidget::StaticClass();
	TitleLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Lvl_Title.Lvl_Title")));
}

void ABallGoal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// エディタでも、ふだんは穴の中で待つ姿を見せる（Preview Launch Angle がオンなら、せり上がって傾いた姿）
	UpdateCannonLayout(bPreviewLaunchAngle ? 1.f : 0.f, bPreviewLaunchAngle ? 1.f : 0.f);
	UpdateCannonColors();
	UpdateFlagLayout();
}

void ABallGoal::UpdateFlagLayout()
{
	if (!FlagPoleMesh || !FlagPennantMesh || !FlagTextFront || !FlagTextBack) return;
	const double S = FlagScale;
	const double PoleH = PoleHeight * S;
	const double PoleD = PoleDiameter * S;
	const double W = FlagWidth * S;
	const double H = FlagHeight * S;

	FlagPoleMesh->SetRelativeLocation(FlagOffset + FVector(0.0, 0.0, PoleH * 0.5));
	FlagPoleMesh->SetRelativeScale3D(FVector(PoleD / 100.0, PoleD / 100.0, PoleH / 100.0));

	// 三角の旗。竿の上端・竿に沿った下・先端の3点（FlagOffset が基準）
	const FVector Top(0.0, PoleD * 0.5, PoleH);
	const FVector Bottom(0.0, PoleD * 0.5, PoleH - H);
	const FVector Tip(0.0, PoleD * 0.5 + W, PoleH - H * 0.5);
	// 表（+X 向き）と裏（-X 向き）で頂点を分けて、両側から見えるようにする
	const TArray<FVector> Vertices = { Top, Bottom, Tip, Top, Bottom, Tip };
	const TArray<int32> Triangles = { 0, 2, 1, 3, 4, 5 };
	const FVector Front = FVector::ForwardVector;
	const TArray<FVector> Normals = { Front, Front, Front, -Front, -Front, -Front };
	FlagPennantMesh->SetRelativeLocation(FlagOffset);
	FlagPennantMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);

	// 文字は三角の重心に置き、はみ出ない大きさにする
	const FVector TextCenter = FlagOffset + FVector(0.0, PoleD * 0.5 + W / 3.0, PoleH - H * 0.5);
	const float TextSize = FlagTextScale * FMath::Min(H * 0.4, W / 3.5);
	const double Face = FMath::Max(1.0, S);
	FlagTextFront->SetRelativeLocationAndRotation(TextCenter + FVector(Face, 0.0, 0.0), FRotator::ZeroRotator);
	FlagTextBack->SetRelativeLocationAndRotation(TextCenter - FVector(Face, 0.0, 0.0), FRotator(0.0, 180.0, 0.0));
	for (UTextRenderComponent* T : { FlagTextFront.Get(), FlagTextBack.Get() })
	{
		T->SetText(FlagString);
		T->SetWorldSize(TextSize);
		T->SetTextRenderColor(FlagTextColor);
	}

	// 色は Flag Base Material（標準は BasicShapeMaterial）の Color パラメータ。
	// 標準の円柱の既定マテリアルには Color がないので、親を必ず指定して作る
	if (FlagBaseMaterial)
	{
		const TPair<UMeshComponent*, FLinearColor> Parts[] = { { FlagPoleMesh.Get(), PoleColor }, { FlagPennantMesh.Get(), FlagColor } };
		for (const TPair<UMeshComponent*, FLinearColor>& Part : Parts)
		{
			UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Part.Key->GetMaterial(0));
			if (!M || M->Parent != FlagBaseMaterial)
			{
				M = UMaterialInstanceDynamic::Create(FlagBaseMaterial, this);
				Part.Key->SetMaterial(0, M);
			}
			M->SetVectorParameterValue(TEXT("Color"), Part.Value);
		}
	}

	SetFlagVisible(bShowFlag);
}

void ABallGoal::SetFlagVisible(bool bVisible)
{
	for (UPrimitiveComponent* P : { (UPrimitiveComponent*)FlagPoleMesh.Get(), (UPrimitiveComponent*)FlagPennantMesh.Get(), (UPrimitiveComponent*)FlagTextFront.Get(), (UPrimitiveComponent*)FlagTextBack.Get() })
	{
		if (P) P->SetVisibility(bVisible);
	}
}

void ABallGoal::BeginPlay()
{
	Super::BeginPlay();
	// ゲームが始まったら大砲は穴の中で真上を向いて待つ
	UpdateCannonLayout(0.f, 0.f);
	UpdateCannonColors();
	UpdateFlagLayout();
}

void ABallGoal::UpdateCannonLayout(float RiseAlpha, float TiltAlpha, FRotator ShakeOffset)
{
	// 砲身の向き: このアクターの Z（真上）から X の方へ倒す。TiltAlpha 0＝真上（90 度）、1＝LaunchAngle
	const float Angle = FMath::Lerp(90.f, FMath::Clamp(LaunchAngle, 0.f, 90.f), FMath::Clamp(TiltAlpha, 0.f, 1.f));
	const FQuat Base = FRotator(Angle - 90.f, 0.f, 0.f).Quaternion();
	// Ground は土台の底。回転軸はそこから PivotHeight 上
	const double K = GetCannonScale();
	const double Pivot = PivotHeight * K;
	// 待っているときに砲口が原点より StoredMuzzleDepth 下になるように下げる
	const double Drop = FMath::Max(0.0, CannonOffset.Z + Pivot + BarrelLength + StoredMuzzleDepth);
	const FVector Ground = CannonOffset - FVector(0.0, 0.0, Drop * (1.f - RiseAlpha));
	CannonPivot->SetRelativeRotation(Base * ShakeOffset.Quaternion());
	CannonPivot->SetRelativeLocation(Ground + FVector(0.0, 0.0, Pivot));

	// 標準の円柱・球・立方体は大きさ 100 で中心が原点
	auto Place = [](UStaticMeshComponent* Part, const FVector& Location, const FVector& Size)
	{
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Size / 100.0);
	};

	// 砲身側（Z が砲身の向き）。先端から 縁 → 太い砲口 → 筒 の順
	const double Rim = FMath::Min<double>(RimLength * K, BarrelLength);
	const double Muzzle = FMath::Min<double>(MuzzleLength * K, BarrelLength - Rim);
	const double Tube = BarrelLength - Rim - Muzzle;
	const double Bore = FMath::Max(1.0, 2.0 * (RimRadius - RimThickness) * K);
	Place(CannonBodyMesh, FVector::ZeroVector, FVector(BodyDiameter * K));
	Place(CannonMesh, FVector(0.0, 0.0, Tube * 0.5), FVector(BarrelDiameter, BarrelDiameter, Tube));
	Place(CannonMuzzleMesh, FVector(0.0, 0.0, Tube + Muzzle * 0.5), FVector(MuzzleDiameter * K, MuzzleDiameter * K, Muzzle));
	Place(CannonRimMesh, FVector(0.0, 0.0, BarrelLength - Rim * 0.5), FVector(2.0 * RimRadius * K, 2.0 * RimRadius * K, Rim));
	// 穴は黒い薄い円板を先端にほんの少し出して表す
	Place(CannonBoreMesh, FVector(0.0, 0.0, BarrelLength), FVector(Bore, Bore, 1.0));
	// 土台側（傾かない）
	const double BaseH = BaseHeight * K;
	const double PlateH = FootPlateHeight * K;
	const double Thick = BracketThickness * K;
	Place(CannonBaseRingMesh, Ground + FVector(0.0, 0.0, BaseH * 0.5), FVector(BaseDiameter * K, BaseDiameter * K, BaseH));
	Place(CannonFootPlateMesh, Ground + FVector(0.0, 0.0, BaseH + PlateH * 0.5), FVector(FootPlateSize.X * K, FootPlateSize.Y * K, PlateH));
	const double ArmBottom = BaseH + PlateH;
	const double ArmHeight = FMath::Max<double>(1.0, Pivot - ArmBottom);
	const double ArmY = (BodyDiameter + BracketThickness) * 0.5 * K;
	const double HubSize = BracketWidth * 0.8 * K;
	UStaticMeshComponent* Arms[] = { CannonArmLeftMesh, CannonArmRightMesh };
	UStaticMeshComponent* Hubs[] = { CannonHubLeftMesh, CannonHubRightMesh };
	for (int32 i = 0; i < 2; ++i)
	{
		const double Side = i == 0 ? -1.0 : 1.0;
		Place(Arms[i], Ground + FVector(0.0, Side * ArmY, ArmBottom + ArmHeight * 0.5), FVector(BracketWidth * K, Thick, ArmHeight));
		// 留め具は円柱を横倒しにして、腕の上端の外側に付ける
		Place(Hubs[i], Ground + FVector(0.0, Side * (ArmY + Thick * 0.5), Pivot), FVector(HubSize, HubSize, Thick));
		Hubs[i]->SetRelativeRotation(FRotator(0.0, 0.0, 90.0));
	}
}

TArray<UStaticMeshComponent*> ABallGoal::GetCannonParts() const
{
	return { CannonMesh, CannonBodyMesh, CannonMuzzleMesh, CannonRimMesh, CannonBoreMesh, CannonBaseRingMesh,
		CannonFootPlateMesh, CannonArmLeftMesh, CannonArmRightMesh, CannonHubLeftMesh, CannonHubRightMesh };
}

void ABallGoal::UpdateSwallow()
{
	if (bSwallowed) return;
	ASteelBallPawn* B = Ball.Get();
	const float Alpha = FMath::Clamp(PhaseTime / FMath::Max(SwallowTime, 0.01f), 0.f, 1.f);
	if (B)
	{
		// 砲口の真上を通って筒の中へ入る曲線（2次ベジェ）。だんだん速くする
		const FVector Up = CannonPivot->GetUpVector();
		const FVector Muzzle = GetMuzzleLocation();
		const float Radius = B->GetRootComponent()->Bounds.SphereRadius;
		const FVector End = Muzzle - Up * Radius * 3.f;
		const FVector Above = Muzzle + Up * (FMath::Max(0.0, FVector::DotProduct(SwallowStart - Muzzle, Up)) + Radius * 2.f);
		const float T = Alpha * Alpha;
		const FVector Location = FMath::Lerp(FMath::Lerp(SwallowStart, Above, T), FMath::Lerp(Above, End, T), T);
		B->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (Alpha < 1.f) return;

	bSwallowed = true;
	if (B) B->SetActorHiddenInGame(true);
	LookTarget = GetMuzzleLocation();
	UpdateCamera(0.f, true);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (ActiveCamera) PC->SetViewTargetWithBlend(ActiveCamera, CameraBlendTime, VTBlend_Cubic);
	}
}

void ABallGoal::UpdateCannonColors()
{
	if (!CannonBaseMaterial) return;
	// GetCannonParts と同じ順
	const FLinearColor Colors[] = { BarrelColor, BarrelColor, BarrelColor, RimColor, BoreColor, BaseColor,
		BracketColor, BracketColor, BracketColor, RimColor, RimColor };
	const TArray<UStaticMeshComponent*> Parts = GetCannonParts();
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Parts[i]->GetMaterial(0));
		if (!M || M->Parent != CannonBaseMaterial)
		{
			M = UMaterialInstanceDynamic::Create(CannonBaseMaterial, this);
			Parts[i]->SetMaterial(0, M);
		}
		M->SetVectorParameterValue(TEXT("Color"), Colors[i]);
	}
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
	UpdateNight(DeltaSeconds);

	switch (Phase)
	{
	case EPhase::Rising:
	{
		UpdateSwallow();
		// せり上がりは、鉄球を吸い込み終わってから
		const float RiseStart = FMath::Max(RiseStartDelay, SwallowTime);
		if (PhaseTime >= RiseStart && !bCannonShown)
		{
			bCannonShown = true;
			if (CannonRiseSound) UGameplayStatics::PlaySoundAtLocation(this, CannonRiseSound, CannonPivot->GetComponentLocation(), SoundVolume);
		}
		// 時刻: せり上がり切る → 待つ → 傾く → 傾き切る → 待つ → 発射。傾くのはせり上がり切ってから
		const float RiseEnd = RiseStart + RiseTime;
		const float TiltStart = RiseEnd + AfterRiseWait;
		const float TiltEnd = TiltStart + TiltTime;
		const float Alpha = FMath::Clamp((PhaseTime - RiseStart) / FMath::Max(RiseTime, 0.01f), 0.f, 1.f);
		const float TiltAlpha = TiltTime > 0.f ? FMath::Clamp((PhaseTime - TiltStart) / TiltTime, 0.f, 1.f) : (PhaseTime >= TiltStart ? 1.f : 0.f);

		// ガチャン: せり上がり切った瞬間と、傾き切った瞬間に震えを始める
		if (!bRiseShakeDone && PhaseTime >= RiseEnd) { bRiseShakeDone = true; ShakeTime = 0.f; }
		if (!bTiltShakeDone && PhaseTime >= TiltEnd) { bTiltShakeDone = true; ShakeTime = 0.f; }
		FRotator Shake = FRotator::ZeroRotator;
		if (ShakeTime >= 0.f)
		{
			ShakeTime += DeltaSeconds;
			if (ShakeTime >= ShakeDuration)
			{
				ShakeTime = -1.f;
			}
			else
			{
				// だんだん弱くなる正弦の揺れ（ピッチとロールをずらして、ガタガタ感を出す）
				const float Phase01 = ShakeTime / ShakeDuration;
				const float Amp = ShakeAngle * (1.f - Phase01);
				const float W = 2.f * PI * ShakeCycles * Phase01;
				Shake = FRotator(Amp * FMath::Sin(W), 0.f, Amp * FMath::Cos(W * 1.3f));
			}
		}
		UpdateCannonLayout(FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f), FMath::InterpEaseInOut(0.f, 1.f, TiltAlpha, 2.f), Shake);
		LookTarget = GetMuzzleLocation();
		if (PhaseTime >= TiltEnd + LaunchDelay)
		{
			// 発射の向きがぶれないよう、震えを止めて向きを元に戻してから撃つ
			ShakeTime = -1.f;
			UpdateCannonLayout(1.f, 1.f);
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
	SetFlagVisible(false); // 旗はゴールに入ったら消える
	Phase = EPhase::Rising;
	PhaseTime = 0.f;

	// ゴールに入った時点でレティクルを消す
	TArray<UUserWidget*> Reticles;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Reticles, UReticleWidget::StaticClass(), false);
	for (UUserWidget* Reticle : Reticles)
	{
		Reticle->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (UBallCursorComponent* Cursor = PC->FindComponentByClass<UBallCursorComponent>())
		{
			Cursor->SetCursorHidden(true);
		}
	}

	// 打ち上げた鉄球が部屋の外に出ても死なないように、GameMode の判定を止める
	if (ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>())
	{
		GameMode->SetOutOfBoundsCheckEnabled(false);
	}

	// 鉄球を止める（このあと UpdateSwallow で砲口へ吸い込んでから隠す）。物理を切るので、操作や能力の力も効かなくなる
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
		SwallowStart = B->GetActorLocation();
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
	// カメラの切り替えは、鉄球を吸い込み終わってから（UpdateSwallow）
	LookTarget = GetMuzzleLocation();
	UpdateCamera(0.f, true);

	if (ClearSound) UGameplayStatics::PlaySound2D(this, ClearSound, SoundVolume);
	PrepareNight();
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
	SpawnFirework(Location, ExplodeScale, FirstFireworkSystem);
	if (ExplodeSound) UGameplayStatics::PlaySound2D(this, ExplodeSound, SoundVolume);
	if (ClearBGM) UGameplayStatics::PlaySound2D(this, ClearBGM, BGMVolume);

	Phase = EPhase::Fireworks;
	PhaseTime = 0.f;
	NextFireworkTime = FireworkInterval;
	LookTarget = ExplodeLocation;
}

void ABallGoal::SpawnFirework(const FVector& Location, float Scale, UNiagaraSystem* Override)
{
	UNiagaraSystem* System = Override;
	if (!System)
	{
		if (FireworkSystems.Num() == 0) return;
		System = FireworkSystems[FMath::RandRange(0, FireworkSystems.Num() - 1)];
	}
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

void ABallGoal::PrepareNight()
{
	if (!bNightSky) return;
	UWorld* World = GetWorld();
	if (!SunLight)
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			ULightComponent* L = It->GetLightComponent();
			if (!SunLight) SunLight = *It;
			if (Cast<UDirectionalLightComponent>(L) && Cast<UDirectionalLightComponent>(L)->IsUsedAsAtmosphereSunLight())
			{
				SunLight = *It;
				break;
			}
		}
	}
	if (!SkyLightActor)
	{
		for (TActorIterator<ASkyLight> It(World); It; ++It) { SkyLightActor = *It; break; }
	}
	if (SunLight)
	{
		InitialSunRotation = SunLight->GetActorRotation();
		InitialSunIntensity = SunLight->GetLightComponent()->Intensity;
		if (SunLight->GetRootComponent()->Mobility != EComponentMobility::Movable)
		{
			SB_LOG(LogTemp, Warning, TEXT("BallGoal: 太陽の Mobility が Movable ではないため夜になりません"));
		}
	}
	if (SkyLightActor)
	{
		InitialSkyLightIntensity = SkyLightActor->GetLightComponent()->Intensity;
	}
	bNightReady = true;
}

void ABallGoal::UpdateNight(float DeltaSeconds)
{
	if (!bNightSky || !bNightReady) return;
	NightTime += DeltaSeconds;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(NightTime / FMath::Max(NightTransitionTime, 0.01f), 0.f, 1.f));

	if (SunLight && SunLight->GetRootComponent()->Mobility == EComponentMobility::Movable)
	{
		FRotator R = InitialSunRotation;
		R.Pitch = FMath::Lerp(InitialSunRotation.Pitch, NightSunPitch, Alpha);
		SunLight->SetActorRotation(R);
		SunLight->GetLightComponent()->SetIntensity(FMath::Lerp(InitialSunIntensity, InitialSunIntensity * NightSunIntensityScale, Alpha));
	}
	if (SkyLightActor && SkyLightActor->GetRootComponent()->Mobility == EComponentMobility::Movable)
	{
		USkyLightComponent* SL = SkyLightActor->GetLightComponent();
		SL->SetIntensity(FMath::Lerp(InitialSkyLightIntensity, InitialSkyLightIntensity * NightSkyLightScale, Alpha));
		// 空の色が変わるので Sky Light を作り直す（重いので間引く。夜になりきったら止める）
		SkyRecaptureTimer += DeltaSeconds;
		if (SkyRecaptureTimer >= SkyRecaptureInterval && NightTime <= NightTransitionTime + SkyRecaptureInterval)
		{
			SkyRecaptureTimer = 0.f;
			SL->RecaptureSky();
		}
	}
}
