// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// スイッチ（ABallSwitch）と連動し、条件を満たすと下に沈んで通れるようになる扉。

#include "BallDoor.h"

#include "BallLog.h"
#include "BallSaveSubsystem.h" // [Claude 12/12]
#include "BallSwitch.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// エンジン標準の BasicShapeMaterial には "Color" というベクトルパラメータがある
	const FName DoorColorParamName(TEXT("Color"));
}

ABallDoor::ABallDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 本体: 幅 400 x 厚さ 50 x 高さ 300cm の板。Root（足元）から上に立つ
	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(Root);
	DoorMesh->SetMobility(EComponentMobility::Movable);
	DoorMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	DoorMesh->SetRelativeScale3D(FVector(0.5f, 4.f, 3.f));
	DoorMesh->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		DoorMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		BaseMaterial = BasicMat.Object;
		DoorMesh->SetMaterial(0, BasicMat.Object);
	}
}

void ABallDoor::BeginPlay()
{
	Super::BeginPlay();

	ApplyColor();

	ClosedLocation = DoorMesh->GetComponentLocation();
	// 0 なら扉の高さぶんちょうど沈める（沈みきると扉の上面が床と同じ高さになり、そのまま床として乗れる）
	ActualOpenDistance = OpenDistance > 0.f ? OpenDistance : DoorMesh->Bounds.BoxExtent.Z * 2.f;

	// 直接入れたスイッチと、グループ名で見つけたスイッチをまとめる
	LinkedSwitches.Reset();
	for (ABallSwitch* Switch : Switches)
	{
		if (Switch)
		{
			LinkedSwitches.AddUnique(Switch);
		}
	}
	// [Claude 12/4] MoreSwitchGroupNames も同じように探す
	TArray<FName> GroupNames = MoreSwitchGroupNames;
	GroupNames.Add(SwitchGroupName);
	GroupNames.Remove(NAME_None);
	if (GroupNames.Num() > 0)
	{
		for (TActorIterator<ABallSwitch> It(GetWorld()); It; ++It)
		{
			if (GroupNames.Contains(It->GetGroupName()))
			{
				LinkedSwitches.AddUnique(*It);
			}
		}
	}

	for (ABallSwitch* Switch : LinkedSwitches)
	{
		Switch->OnActiveChanged.AddDynamic(this, &ABallDoor::HandleSwitchChanged);
		Switch->OnPressedChanged.AddDynamic(this, &ABallDoor::HandleSwitchChanged); // [Claude 12/4]
	}

	if (LinkedSwitches.Num() == 0)
	{
		SB_LOG(LogTemp, Warning, TEXT("%s: 連動するスイッチがないので開きません（Switches か Switch Group Name を設定）"), *GetName());
	}

	EvaluateSwitches();

	// [Claude 12/6] スイッチからの線
	if (bShowSwitchLines && LinkedSwitches.Num() > 0)
	{
		SwitchLines = NewObject<ULineBatchComponent>(this, TEXT("SwitchLines"));
		SwitchLines->bCalculateAccurateBounds = true;
		SwitchLines->SetupAttachment(Root);
		SwitchLines->RegisterComponent();
		DrawSwitchLines();
	}

	// [Claude 12/4] Start Open の扉は、最初から開いた位置に置く（沈む動きを見せない）
	if (bStartOpen && bOpenRequested)
	{
		CurrentOffset = ActualOpenDistance;
		DoorMesh->SetWorldLocation(ClosedLocation - FVector::UpVector * CurrentOffset, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ABallDoor::FitSize(float Width, float Height, float Thickness)
{
	// エンジン標準の Cube は 100cm 角で中心が原点
	DoorMesh->SetRelativeScale3D(FVector(Thickness, Width, Height) / 100.f);
	DoorMesh->SetRelativeLocation(FVector(0.f, 0.f, Height * 0.5f));
}

void ABallDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyColor();
}

void ABallDoor::ApplyColor()
{
	// メッシュのマテリアル欄ではなく BaseMaterial から作る。
	// （「インスタンス変更をBPに適用」で欄が WorldGridMaterial になっても、ここで元に戻る）
	if (DoorMaterial == nullptr || DoorMaterial->Parent != BaseMaterial)
	{
		DoorMaterial = BaseMaterial ? UMaterialInstanceDynamic::Create(BaseMaterial, this) : nullptr;
	}
	if (DoorMaterial && DoorMesh->GetMaterial(0) != DoorMaterial)
	{
		DoorMesh->SetMaterial(0, DoorMaterial);
	}
	if (DoorMaterial)
	{
		DoorMaterial->SetVectorParameterValue(DoorColorParamName, DoorColor);
	}
}

void ABallDoor::HandleSwitchChanged(ABallSwitch* Switch, bool bActive)
{
	EvaluateSwitches();
	DrawSwitchLines();
}

void ABallDoor::DrawSwitchLines()
{
	if (SwitchLines == nullptr)
	{
		return;
	}
	SwitchLines->Flush();
	const FVector Up = FVector::UpVector * SwitchLineHeight;
	const FVector DoorEnd = GetActorLocation() + Up; // 扉の足元
	const uint8 Depth = bSwitchLineOnTop ? SDPG_Foreground : SDPG_World;
	for (const ABallSwitch* Switch : LinkedSwitches)
	{
		if (Switch == nullptr)
		{
			continue;
		}
		const bool bOn = SwitchCheck == EBallDoorSwitchCheck::EachSwitchPressed ? Switch->IsPressed() : Switch->IsActive();
		// 寿命 0 = Flush するまで消えない
		SwitchLines->DrawLine(Switch->GetActorLocation() + Up, DoorEnd, bOn ? SwitchLineActiveColor : SwitchLineColor, Depth, SwitchLineThickness, 0.f);
	}
}

void ABallDoor::EvaluateSwitches()
{
	int32 ValidCount = 0;
	int32 ActiveCount = 0;
	for (const ABallSwitch* Switch : LinkedSwitches)
	{
		if (Switch)
		{
			++ValidCount;
			// [Claude 12/4] Each Switch Pressed なら、グループの状態ではなくスイッチ単体を見る
			const bool bOn = SwitchCheck == EBallDoorSwitchCheck::EachSwitchPressed ? Switch->IsPressed() : Switch->IsActive();
			if (bOn)
			{
				++ActiveCount;
			}
		}
	}

	bool bShouldOpen = ValidCount > 0 && (bRequireAllSwitches ? ActiveCount == ValidCount : ActiveCount > 0);
	if (bOpenWhenOddCount)
	{
		bShouldOpen = (ActiveCount % 2) == 1; // [Claude 12/4]
	}
	if (bStartOpen)
	{
		bShouldOpen = !bShouldOpen; // [Claude 12/4]
	}
	if (bShouldOpen != bOpenRequested)
	{
		bOpenRequested = bShouldOpen;
		OpenRequestedTime = 0.f;
		SB_LOG(LogTemp, Log, TEXT("%s open=%d"), *GetName(), bOpenRequested);
	}
}

// [Claude 12/12]
void ABallDoor::SetOpenRequested(bool bOpen)
{
	if (bOpen != bOpenRequested)
	{
		bOpenRequested = bOpen;
		OpenRequestedTime = 0.f;
		SB_LOG(LogTemp, Log, TEXT("%s open=%d (SetOpenRequested)"), *GetName(), bOpenRequested);
		bSetByCall = true; // [Claude 12/12]
		UBallSaveSubsystem::AutoSave(this);
	}
}

// [Claude 12/12]
bool ABallDoor::BallSave(FBallSavedActor& Out) const
{
	if (!bSetByCall) return false;
	Out.bFlag = bOpenRequested;
	return true;
}

// [Claude 12/12] 動く様子や音を出さずに、保存した位置に置く
void ABallDoor::BallLoad(const FBallSavedActor& In)
{
	bSetByCall = true;
	bOpenRequested = In.bFlag;
	OpenRequestedTime = OpenDelay;
	CurrentOffset = bOpenRequested ? ActualOpenDistance : 0.f;
	DoorMesh->SetWorldLocation(ClosedLocation - FVector::UpVector * CurrentOffset, false, nullptr, ETeleportType::TeleportPhysics);
}

void ABallDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	float Target = 0.f;
	float Speed = CloseSpeed;
	if (bOpenRequested)
	{
		OpenRequestedTime += DeltaSeconds;
		if (OpenRequestedTime >= OpenDelay)
		{
			Target = ActualOpenDistance;
			Speed = OpenSpeed;
		}
		else
		{
			// 待ち時間中は今の位置で止めておく
			Target = CurrentOffset;
		}
	}

	if (FMath::IsNearlyEqual(CurrentOffset, Target))
	{
		MoveDirection = 0; // [Claude 12/6]
		return;
	}

	// [Claude 12/6] 動き出した瞬間・向きが変わった瞬間に、開く/閉じる音を鳴らす
	const int32 NewDirection = Target > CurrentOffset ? 1 : -1;
	if (NewDirection != MoveDirection)
	{
		MoveDirection = NewDirection;
		USoundBase* Sound = NewDirection > 0 ? OpenSound : CloseSound;
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, DoorMesh->GetComponentLocation(), NewDirection > 0 ? OpenSoundVolume : CloseSoundVolume);
		}
	}

	CurrentOffset = FMath::FInterpConstantTo(CurrentOffset, Target, DeltaSeconds, Speed);
	// 当たり判定はメッシュと一緒に動く（切らない）。沈みきった扉の上面は床の代わりになる
	DoorMesh->SetWorldLocation(ClosedLocation - FVector::UpVector * CurrentOffset, false, nullptr, ETeleportType::TeleportPhysics);
}
