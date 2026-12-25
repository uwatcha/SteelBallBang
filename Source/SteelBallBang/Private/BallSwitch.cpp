// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 鉄球や鉄箱（物理シミュレーション中のアクター）が乗ると押されるスイッチ。

#include "BallSwitch.h"
#include "BallSaveSubsystem.h" // [Claude 12/12]

#include "BallLog.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/CollisionProfile.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// エンジン標準の BasicShapeMaterial には "Color" というベクトルパラメータがある
	const FName SwitchColorParamName(TEXT("Color"));
}

ABallSwitch::ABallSwitch()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 見た目: 100x100x4cm の板（床から 2cm 出る）。当たり判定は付けない
	PlateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlateMesh"));
	PlateMesh->SetupAttachment(Root);
	PlateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateMesh->SetGenerateOverlapEvents(false);
	PlateMesh->SetRelativeScale3D(FVector(1.f, 1.f, 0.04f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		PlateMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		PlateMesh->SetMaterial(0, BasicMat.Object);
		LookMaterial = BasicMat.Object;
	}

	// 台形の土台（見た目だけ）
	BaseMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaseMesh->SetGenerateOverlapEvents(false);

	// 4辺の金具（見た目だけ。最初は隠す）
	static const TCHAR* ClampNames[] = { TEXT("ClampXPlus"), TEXT("ClampXMinus"), TEXT("ClampYPlus"), TEXT("ClampYMinus") };
	for (const TCHAR* ClampName : ClampNames)
	{
		UStaticMeshComponent* Clamp = CreateDefaultSubobject<UStaticMeshComponent>(ClampName);
		Clamp->SetupAttachment(Root);
		Clamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Clamp->SetGenerateOverlapEvents(false);
		Clamp->SetVisibility(false);
		if (CubeMesh.Succeeded())
		{
			Clamp->SetStaticMesh(CubeMesh.Object);
		}
		ClampMeshes.Add(Clamp);
	}

	// [Claude 12/25] Toggle のレバー（見た目だけ。最初は隠す。BuildLook で出し入れする）
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeverCylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeverSphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto MakeLeverPart = [this](const TCHAR* PartName, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetVisibility(false);
		if (Mesh)
		{
			Part->SetStaticMesh(Mesh);
		}
		return Part;
	};
	UStaticMesh* LeverCube = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;
	LeverBaseMesh = MakeLeverPart(TEXT("LeverBase"), Root, LeverCube);
	LeverHousingMesh = MakeLeverPart(TEXT("LeverHousing"), Root, LeverCube);
	LeverPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeverPivot"));
	LeverPivot->SetupAttachment(Root);
	LeverHandleMesh = MakeLeverPart(TEXT("LeverHandle"), LeverPivot, LeverCylinderMesh.Succeeded() ? LeverCylinderMesh.Object : nullptr);
	LeverKnobMesh = MakeLeverPart(TEXT("LeverKnob"), LeverPivot, LeverSphereMesh.Succeeded() ? LeverSphereMesh.Object : nullptr);

	// 押される範囲: 板の上に高さ 60cm の箱。中身の判定は Tick で問い合わせるので、箱自体の当たり判定はなし
	PressArea = CreateDefaultSubobject<UBoxComponent>(TEXT("PressArea"));
	PressArea->SetupAttachment(Root);
	PressArea->SetBoxExtent(FVector(50.f, 50.f, 30.f));
	PressArea->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	PressArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PressArea->SetGenerateOverlapEvents(false);
	PressArea->SetHiddenInGame(true);
}

void ABallSwitch::BeginPlay()
{
	Super::BeginPlay();

	PlateMaterial = PlateMesh->CreateAndSetMaterialInstanceDynamic(0);

	// パッケージ版では配置済みアクターの OnConstruction が走らないので、ここでも作る
	BuildLook();

	// グループのメンバーを集める（同じ GroupName のスイッチ）
	GroupMembers.Reset();
	if (GroupName.IsNone())
	{
		GroupMembers.Add(this);
	}
	else
	{
		for (TActorIterator<ABallSwitch> It(GetWorld()); It; ++It)
		{
			if (It->GroupName == GroupName)
			{
				GroupMembers.Add(*It);
			}
		}
	}

	UpdateColor();

	if (Trigger == EBallSwitchTrigger::Hit)
	{
		PlateMesh->OnComponentHit.AddDynamic(this, &ABallSwitch::HandlePlateHit);
	}
}

void ABallSwitch::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Hit のときだけ、板に当たり判定を付けて、当たったことを知らせてもらう
	const bool bHit = (Trigger == EBallSwitchTrigger::Hit);
	if (bHit)
	{
		PlateMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	else
	{
		PlateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	PlateMesh->SetNotifyRigidBodyCollision(bHit);

	BuildLook();
}

void ABallSwitch::BuildLook()
{
	// [Claude 12/12] 板と押される範囲の広さを PlateSize に合わせる（Cube は 100cm。厚みと高さはそのまま）
	const FVector2D SizeRatio = PlateSize / 100.0;
	PlateMesh->SetRelativeScale3D(FVector(SizeRatio.X, SizeRatio.Y, PlateMesh->GetRelativeScale3D().Z));
	PressArea->SetRelativeScale3D(FVector(SizeRatio.X, SizeRatio.Y, 1.0));

	// 板の大きさ（メッシュの大きさ × スケール）
	const UStaticMesh* PlateStatic = PlateMesh->GetStaticMesh();
	const FVector MeshHalf = PlateStatic ? FVector(PlateStatic->GetBounds().BoxExtent) : FVector(50.f);
	FVector PlateHalf = MeshHalf * PlateMesh->GetRelativeScale3D();

	// 台座があるときは、板の厚みを決める（0 なら台座の高さと同じ）。台座なしなら今のスケールのまま
	if (BaseHeight > KINDA_SMALL_NUMBER && MeshHalf.Z > KINDA_SMALL_NUMBER)
	{
		const float Thickness = (PlateThickness > KINDA_SMALL_NUMBER) ? PlateThickness : BaseHeight;
		FVector PlateScale = PlateMesh->GetRelativeScale3D();
		PlateScale.Z = Thickness / (MeshHalf.Z * 2.f);
		PlateMesh->SetRelativeScale3D(PlateScale);
		PlateHalf.Z = Thickness * 0.5f;
	}

	// 板の高さ（X, Y はそのまま）。押されていないと縁より上に出て、押されると沈む。台座なしなら床に置く
	const float Depth = FMath::Clamp(RecessDepth, 0.f, BaseHeight);
	const float FloorZ = BaseHeight - Depth;
	const UWorld* LookWorld = GetWorld();
	const bool bLookPressed = (LookWorld && LookWorld->IsGameWorld()) ? bPressed : bPreviewPressedInEditor;
	FVector PlateLoc = PlateMesh->GetRelativeLocation();
	PlateLoc.Z = (BaseHeight > KINDA_SMALL_NUMBER)
		? BaseHeight + (bLookPressed ? PressedTopAboveRim : ReleasedTopAboveRim) - PlateHalf.Z
		: PlateHalf.Z;
	PlateMesh->SetRelativeLocation(PlateLoc);

	// ----- 台座（外側は台形、上面は縁があって凹み、凹みの中に板。板と壁の間は溝） -----
	BaseMesh->ClearAllMeshSections();
	if (BaseHeight > KINDA_SMALL_NUMBER)
	{
		const FVector C(PlateLoc.X, PlateLoc.Y, 0.f);
		// 四隅を反時計回り（上から見て）に並べた輪
		auto MakeRing = [&C](float HalfX, float HalfY, float Z, FVector* Out)
		{
			Out[0] = C + FVector(-HalfX, -HalfY, Z);
			Out[1] = C + FVector(HalfX, -HalfY, Z);
			Out[2] = C + FVector(HalfX, HalfY, Z);
			Out[3] = C + FVector(-HalfX, HalfY, Z);
		};
		// [Claude 12/12] 張り出す幅は、一辺 100cm の板を基準に cm で決める（板を大きくしても太らない）
		const float TopMargin = 50.f * (BaseTopScale - 1.f);
		const float BottomMargin = 50.f * (BaseBottomScale - 1.f);
		const float OuterTopX = PlateHalf.X + TopMargin;
		const float OuterTopY = PlateHalf.Y + TopMargin;
		// 凹みの底と縁での開口部（縁の外側より少し内側に収める）
		const float FloorX = FMath::Min(PlateHalf.X + GrooveWidth, OuterTopX - 0.5f);
		const float FloorY = FMath::Min(PlateHalf.Y + GrooveWidth, OuterTopY - 0.5f);
		const float OpenX = FMath::Min(FloorX + RecessBevel, OuterTopX - 0.5f);
		const float OpenY = FMath::Min(FloorY + RecessBevel, OuterTopY - 0.5f);

		FVector Bottom[4], OuterTop[4], Open[4], Floor[4];
		MakeRing(PlateHalf.X + BottomMargin, PlateHalf.Y + BottomMargin, 0.f, Bottom);
		MakeRing(OuterTopX, OuterTopY, BaseHeight, OuterTop);
		MakeRing(OpenX, OpenY, BaseHeight, Open);
		MakeRing(FloorX, FloorY, FloorZ, Floor);

		TArray<FVector> Verts;
		TArray<int32> Tris;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		// 面の向きは (P1-P0)x(P3-P0)
		auto AddQuad = [&](const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3)
		{
			const int32 First = Verts.Num();
			const FVector N = FVector::CrossProduct(P1 - P0, P3 - P0).GetSafeNormal();
			for (const FVector& P : { P0, P1, P2, P3 })
			{
				Verts.Add(P);
				Normals.Add(N);
				UVs.Add(FVector2D(P.X + P.Z, P.Y + P.Z) * 0.01f);
			}
			// 両面を張る
			Tris.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
			Tris.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
		};
		// 輪 A から輪 B へつなぐ帯
		auto AddBand = [&](const FVector* A, const FVector* B)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				const int32 j = (i + 1) % 4;
				AddQuad(A[i], A[j], B[j], B[i]);
			}
		};
		AddBand(Bottom, OuterTop);   // 外側の斜めの側面
		AddBand(OuterTop, Open);     // 縁の上面
		if (Depth > KINDA_SMALL_NUMBER)
		{
			AddBand(Open, Floor);    // 凹みの壁（内向き）
		}
		AddQuad(Floor[0], Floor[1], Floor[2], Floor[3]); // 凹みの底（溝の底）

		BaseMesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);

		if (LookMaterial && (BaseMaterialInst == nullptr || BaseMaterialInst->Parent != LookMaterial))
		{
			BaseMaterialInst = UMaterialInstanceDynamic::Create(LookMaterial, this);
		}
		if (BaseMaterialInst)
		{
			BaseMaterialInst->SetVectorParameterValue(SwitchColorParamName, BaseColor);
			BaseMesh->SetMaterial(0, BaseMaterialInst);
		}
	}

	// ----- 金具（4辺の中央。半分が板の上、半分が外。板の上面から ClampSize.Z 出て、板の厚みぶん下まで覆う） -----
	if (LookMaterial && (ClampMaterialInst == nullptr || ClampMaterialInst->Parent != LookMaterial))
	{
		ClampMaterialInst = UMaterialInstanceDynamic::Create(LookMaterial, this);
	}
	if (ClampMaterialInst)
	{
		ClampMaterialInst->SetVectorParameterValue(SwitchColorParamName, ClampColor);
	}

	// 金具は板の上面から ClampSize.Z 上まで。下端は、台座があれば板の底か凹みの底の高いほう（板が厚くても金具を長くしない）
	const float PlateTop = PlateLoc.Z + PlateHalf.Z;
	const float PlateBottom = PlateLoc.Z - PlateHalf.Z;
	const float ClampBottom = (BaseHeight > KINDA_SMALL_NUMBER) ? FMath::Max(PlateBottom, FloorZ) : PlateBottom;
	const float ClampTop = PlateTop + ClampSize.Z;
	const float ClampHeight = FMath::Max(ClampTop - ClampBottom, 0.1f);
	const float ClampCenterZ = (ClampTop + ClampBottom) * 0.5f;
	const FVector Offsets[4] = { FVector(PlateHalf.X, 0.f, 0.f), FVector(-PlateHalf.X, 0.f, 0.f), FVector(0.f, PlateHalf.Y, 0.f), FVector(0.f, -PlateHalf.Y, 0.f) };
	for (int32 i = 0; i < ClampMeshes.Num() && i < 4; ++i)
	{
		UStaticMeshComponent* Clamp = ClampMeshes[i];
		if (Clamp == nullptr) continue;
		const bool bAlongY = (i >= 2); // Y の辺の金具は 90度回す
		Clamp->SetRelativeLocation(FVector(PlateLoc.X, PlateLoc.Y, ClampCenterZ) + Offsets[i]);
		Clamp->SetRelativeRotation(FRotator(0.f, bAlongY ? 90.f : 0.f, 0.f));
		// Cube は 100cm なので 1/100
		Clamp->SetRelativeScale3D(FVector(ClampSize.X, ClampSize.Y, ClampHeight) * 0.01f);
		if (ClampMaterialInst)
		{
			Clamp->SetMaterial(0, ClampMaterialInst);
		}
	}

	UpdateClampVisibility();

	// [Claude 12/25] Toggle はレバーの見た目にする（板は隠すだけなので、Hit の当たり判定は残る）
	const bool bLever = UsesLeverLook();
	PlateMesh->SetVisibility(!bLever);
	BaseMesh->SetVisibility(!bLever);
	BuildLever(bLookPressed);
}

// [Claude 12/25] レバーの見た目。土台 → 付け根の箱 → その上の支点から棒と玉。どれも Cube/Cylinder/Sphere（100cm）を伸ばして作る
void ABallSwitch::BuildLever(bool bLookPressed)
{
	const bool bLever = UsesLeverLook();
	for (UStaticMeshComponent* Part : { LeverBaseMesh.Get(), LeverHousingMesh.Get(), LeverHandleMesh.Get(), LeverKnobMesh.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(bLever);
		}
	}
	if (!bLever || !LeverBaseMesh || !LeverHousingMesh || !LeverPivot || !LeverHandleMesh || !LeverKnobMesh)
	{
		return;
	}

	const FVector Center(PlateMesh->GetRelativeLocation().X, PlateMesh->GetRelativeLocation().Y, 0.f);
	const FVector BaseSize = LeverBaseSize.ComponentMax(FVector(1.f));
	const FVector HousingSize = LeverHousingSize.ComponentMax(FVector(1.f));

	LeverBaseMesh->SetRelativeLocation(Center + FVector(0.f, 0.f, BaseSize.Z * 0.5f));
	LeverBaseMesh->SetRelativeScale3D(BaseSize * 0.01f);

	LeverHousingMesh->SetRelativeLocation(Center + FVector(0.f, 0.f, BaseSize.Z + HousingSize.Z * 0.5f));
	LeverHousingMesh->SetRelativeScale3D(HousingSize * 0.01f);

	// 支点は付け根の箱の上面。棒は支点から上に伸び、玉は棒の先
	LeverPivot->SetRelativeLocation(Center + FVector(0.f, 0.f, BaseSize.Z + HousingSize.Z));
	LeverHandleMesh->SetRelativeLocation(FVector(0.f, 0.f, LeverHandleLength * 0.5f));
	LeverHandleMesh->SetRelativeScale3D(FVector(LeverHandleDiameter, LeverHandleDiameter, LeverHandleLength) * 0.01f);
	LeverKnobMesh->SetRelativeLocation(FVector(0.f, 0.f, LeverHandleLength));
	LeverKnobMesh->SetRelativeScale3D(FVector(LeverKnobDiameter * 0.01f));

	// 倒れる向き: OFF は -X（画面の左）、ON は +X（画面の右）（Pitch が正だと上向きの棒は -X に倒れる）
	LeverPitchTarget = bLookPressed ? -LeverTiltAngle : LeverTiltAngle;
	const UWorld* World = GetWorld();
	const bool bGame = World && World->IsGameWorld();
	if (!bGame || !bLeverPitchReady || bRestoring || LeverSwingSpeed <= 0.f)
	{
		LeverPitchNow = LeverPitchTarget;
		bLeverPitchReady = bGame;
	}
	float CameraYaw = 0.f;
	LeverYawNow = (bGame && bLeverFaceCamera && ComputeCameraLeverYaw(CameraYaw)) ? CameraYaw : LeverYaw;
	ApplyLeverRotation();

	// 色
	auto Paint = [this](UStaticMeshComponent* Part, TObjectPtr<UMaterialInstanceDynamic>& Inst, const FLinearColor& Color)
	{
		if (LookMaterial && (Inst == nullptr || Inst->Parent != LookMaterial))
		{
			Inst = UMaterialInstanceDynamic::Create(LookMaterial, this);
		}
		if (Inst)
		{
			Inst->SetVectorParameterValue(SwitchColorParamName, Color);
			Part->SetMaterial(0, Inst);
		}
	};
	Paint(LeverBaseMesh, LeverBaseMaterialInst, LeverBaseColor);
	Paint(LeverHousingMesh, LeverHousingMaterialInst, LeverHousingColor);
	Paint(LeverHandleMesh, LeverHandleMaterialInst, LeverHandleColor);
	const FLinearColor StateColor = bActive ? ColorActive : (bLookPressed ? ColorWaitingGroup : ColorReleased);
	Paint(LeverKnobMesh, LeverKnobMaterialInst, bLeverKnobShowsState ? StateColor : LeverKnobColor);
}

// [Claude 12/25] 土台・付け根は向きだけ、棒と玉は「倒してから向きを回す」（FRotator は Pitch の後に Yaw がかかる）
void ABallSwitch::ApplyLeverRotation()
{
	if (!LeverBaseMesh || !LeverHousingMesh || !LeverPivot) return;
	LeverBaseMesh->SetRelativeRotation(FRotator(0.f, LeverYawNow, 0.f));
	LeverHousingMesh->SetRelativeRotation(FRotator(0.f, LeverYawNow, 0.f));
	LeverPivot->SetRelativeRotation(FRotator(LeverPitchNow, LeverYawNow, 0.f));
}

// [Claude 12/25] カメラの右の向きを、アクターの床の面（XY）に写して、その向きをレバーの X にする
bool ABallSwitch::ComputeCameraLeverYaw(float& OutYaw) const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Cam == nullptr) return false;
	const FVector RightWorld = FRotationMatrix(Cam->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	FVector RightLocal = GetActorTransform().InverseTransformVectorNoScale(RightWorld);
	RightLocal.Z = 0.f;
	if (RightLocal.SizeSquared() < 0.01f) return false; // カメラの右がスイッチの真上・真下を向いている
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(RightLocal.Y, RightLocal.X));
	return true;
}

void ABallSwitch::UpdateClampVisibility()
{
	const UWorld* World = GetWorld();
	const bool bGame = World && World->IsGameWorld();
	// [Claude 12/25] レバーの見た目のときは金具を出さない
	const bool bShow = bShowClampsWhenLocked && !UsesLeverLook()
		&& (bGame ? (Mode == EBallSwitchMode::Once && bPressed) : bPreviewClampsInEditor);
	for (UStaticMeshComponent* Clamp : ClampMeshes)
	{
		if (Clamp)
		{
			Clamp->SetVisibility(bShow);
		}
	}
}

void ABallSwitch::HandlePlateHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (OtherComp == nullptr || !OtherComp->IsSimulatingPhysics() || OtherComp->GetMass() < MinMassKg) return;
	if (OtherComp->GetPhysicsLinearVelocity().Size() < MinHitSpeed) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Mode == EBallSwitchMode::Toggle || Mode == EBallSwitchMode::Reset)
	{
		// [Claude 12/4] 当たり続けている間は Hit が毎フレーム来るので、前の Hit から間が空いたときだけ切り替える
		const bool bNewTouch = Now - LastHitTime > ToggleCooldown;
		LastHitTime = Now;
		if (bNewTouch)
		{
			HandleTouchBegin();
		}
		return;
	}
	LastHitTime = Now;
	SetPressed(true);
}

// [Claude 12/4] Toggle / Reset のスイッチに物が乗った・当たった瞬間
void ABallSwitch::HandleTouchBegin()
{
	if (Mode == EBallSwitchMode::Toggle)
	{
		SetPressed(!bPressed);
		return;
	}
	if (Mode == EBallSwitchMode::Reset)
	{
		SB_LOG(LogTemp, Log, TEXT("%s: Puzzle %s をリセット"), *GetName(), *PuzzleName.ToString());
		for (TActorIterator<ABallSwitch> It(GetWorld()); It; ++It)
		{
			if (It->Mode == EBallSwitchMode::Toggle && It->PuzzleName == PuzzleName)
			{
				It->SetPressed(false);
			}
		}
	}
}

void ABallSwitch::SetPressed(bool bNewPressed)
{
	if (bNewPressed == bPressed) return;
	bPressed = bNewPressed;
	SB_LOG(LogTemp, Log, TEXT("%s pressed=%d (Group=%s)"), *GetName(), bPressed, *GroupName.ToString());
	RefreshGroup();
	PlayPressedSound(bPressed); // [Claude 12/6]
	OnPressedChanged.Broadcast(this, bPressed); // [Claude 12/4]
	if (!bRestoring) UBallSaveSubsystem::AutoSave(this); // [Claude 12/12]
}

// [Claude 12/12]
bool ABallSwitch::BallSave(FBallSavedActor& Out) const
{
	if (Mode != EBallSwitchMode::Once && Mode != EBallSwitchMode::Toggle) return false;
	Out.bFlag = bPressed;
	return true;
}

// [Claude 12/12]
void ABallSwitch::BallLoad(const FBallSavedActor& In)
{
	bRestoring = true;
	SetPressed(In.bFlag);
	bRestoring = false;
}

// [Claude 12/6]
void ABallSwitch::PlayPressedSound(bool bNowPressed)
{
	if (bRestoring) return;
	if (USoundBase* Sound = bNowPressed ? OnSound : OffSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), bNowPressed ? OnSoundVolume : OffSoundVolume);
	}
}

void ABallSwitch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Once で一度押されたら、もう調べる必要はない
	if (Mode == EBallSwitchMode::Once && bPressed)
	{
		SetActorTickEnabled(false);
		return;
	}

	// [Claude 12/25] レバーを倒れたい角度へ少しずつ回し、カメラの向きに合わせて画面の左右に倒れるようにする
	if (UsesLeverLook() && LeverPivot)
	{
		bool bChanged = false;
		if (!FMath::IsNearlyEqual(LeverPitchNow, LeverPitchTarget))
		{
			LeverPitchNow = FMath::FInterpConstantTo(LeverPitchNow, LeverPitchTarget, DeltaSeconds, LeverSwingSpeed);
			bChanged = true;
		}
		float CameraYaw = 0.f;
		if (bLeverFaceCamera && ComputeCameraLeverYaw(CameraYaw) && FMath::Abs(FMath::FindDeltaAngleDegrees(LeverYawNow, CameraYaw)) > 0.1f)
		{
			LeverYawNow = CameraYaw;
			bChanged = true;
		}
		if (bChanged)
		{
			ApplyLeverRotation();
		}
	}

	if (Mode == EBallSwitchMode::Toggle || Mode == EBallSwitchMode::Reset)
	{
		// [Claude 12/4] Hit は HandlePlateHit で処理する。Press は乗った瞬間だけ処理する
		if (Trigger == EBallSwitchTrigger::Press)
		{
			const bool bNowTouching = CheckPressedNow();
			if (bNowTouching && !bTouching)
			{
				HandleTouchBegin();
			}
			bTouching = bNowTouching;
			// Reset は、乗っている間だけ板を沈めて見せる
			if (Mode == EBallSwitchMode::Reset && bPressed != bTouching)
			{
				bPressed = bTouching;
				UpdateColor();
				PlayPressedSound(bPressed); // [Claude 12/6]
				OnPressedChanged.Broadcast(this, bPressed); // [Claude 12/4]
			}
		}
		return;
	}

	if (Trigger == EBallSwitchTrigger::Hit)
	{
		// Hit の Keep は、当たってから HitKeepSeconds たったら戻る（押すのは HandlePlateHit）
		if (Mode == EBallSwitchMode::Keep && bPressed && GetWorld()->GetTimeSeconds() - LastHitTime > HitKeepSeconds)
		{
			SetPressed(false);
		}
		return;
	}

	SetPressed(CheckPressedNow());
}

bool ABallSwitch::CheckPressedNow() const
{
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BallSwitch), false, this);

	GetWorld()->OverlapMultiByObjectType(
		Overlaps,
		PressArea->GetComponentLocation(),
		PressArea->GetComponentQuat(),
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects),
		FCollisionShape::MakeBox(PressArea->GetScaledBoxExtent()),
		Params);

	for (const FOverlapResult& Result : Overlaps)
	{
		const UPrimitiveComponent* Comp = Result.GetComponent();
		// 押せるのは物理シミュレーション中のもの（鉄球・鉄箱）だけ
		if (Comp && Comp->IsSimulatingPhysics() && Comp->GetMass() >= MinMassKg)
		{
			return true;
		}
	}
	return false;
}

void ABallSwitch::RefreshGroup()
{
	bool bAllPressed = true;
	for (const TWeakObjectPtr<ABallSwitch>& Member : GroupMembers)
	{
		if (Member.IsValid() && !Member->bPressed)
		{
			bAllPressed = false;
			break;
		}
	}

	for (const TWeakObjectPtr<ABallSwitch>& Member : GroupMembers)
	{
		if (Member.IsValid())
		{
			Member->ApplyGroupState(bAllPressed);
		}
	}
}

void ABallSwitch::ApplyGroupState(bool bGroupAllPressed)
{
	const bool bWasActive = bActive;
	bActive = bGroupAllPressed;
	UpdateColor();

	if (bActive != bWasActive)
	{
		SB_LOG(LogTemp, Log, TEXT("%s active=%d"), *GetName(), bActive);
		OnActiveChanged.Broadcast(this, bActive);
	}
}

void ABallSwitch::UpdateColor()
{
	BuildLook(); // 板の高さと金具を、押された状態に合わせる（最後に UpdateClampVisibility も呼ぶ）

	if (PlateMaterial == nullptr)
	{
		return;
	}

	const FLinearColor& Color = bActive ? ColorActive : (bPressed ? ColorWaitingGroup : ColorReleased);
	PlateMaterial->SetVectorParameterValue(SwitchColorParamName, Color);
}
