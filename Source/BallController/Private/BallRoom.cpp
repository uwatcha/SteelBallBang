// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 床と4枚の壁（と天井）を数値から自動で組み立てる部屋。

#include "BallRoom.h"

#include "BallOpeningActor.h"
#include "BallCheckpoint.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"

#include "Components/BoxComponent.h"
#include "Components/ChildActorComponent.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "UDynamicMesh.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName RoomColorParamName(TEXT("Color"));

	// エンジン標準の Cube は 100cm 角で中心が原点
	constexpr float CubeSize = 100.f;

	// 面の外向きの向き（部屋のローカル座標）
	FVector RoomSideDir(ERoomSide Side)
	{
		switch (Side)
		{
		case ERoomSide::PlusX:  return FVector( 1.f, 0.f, 0.f);
		case ERoomSide::MinusX: return FVector(-1.f, 0.f, 0.f);
		case ERoomSide::PlusY:  return FVector(0.f,  1.f, 0.f);
		case ERoomSide::MinusY: return FVector(0.f, -1.f, 0.f);
		}
		return FVector::ForwardVector;
	}

	// 外向きの向き（部屋のローカル座標、XY の軸に近いもの）から面を選ぶ
	ERoomSide RoomSideFromDir(const FVector& Dir)
	{
		if (FMath::Abs(Dir.X) >= FMath::Abs(Dir.Y))
		{
			return Dir.X >= 0.f ? ERoomSide::PlusX : ERoomSide::MinusX;
		}
		return Dir.Y >= 0.f ? ERoomSide::PlusY : ERoomSide::MinusY;
	}

	// いま作り直しの連鎖の途中にある部屋（つながりが輪になっていても無限に作り直さないため）
	TSet<const ABallRoom*> RoomsBeingLinked;

	UInstancedStaticMeshComponent* MakeBoxes(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* ISM = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Parent);
		ISM->SetMobility(EComponentMobility::Static);
		ISM->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (Mesh)
		{
			ISM->SetStaticMesh(Mesh);
		}
		return ISM;
	}
}

ABallRoom::ABallRoom()
{
	// 選んでいる坂の部屋の生存範囲を、エディタで線で描く
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cube = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;

	FloorBoxes = MakeBoxes(this, Root, TEXT("FloorBoxes"), Cube);
	WallBoxes = MakeBoxes(this, Root, TEXT("WallBoxes"), Cube);

	// [12/6 Claude] 透明の壁。当たり判定の設定は Rebuild の SetupInvisibleWallComponent で行う
	InvisibleWallBoxes = MakeBoxes(this, Root, TEXT("InvisibleWallBoxes"), Cube);
	InvisibleWallBoxes->SetCastShadow(false);
	InvisibleWallBoxes->SetCanEverAffectNavigation(false);
	InvisibleWallBoxes->SetHiddenInGame(true);
	InvisibleWallBoxes->SetVisibility(false);

	FloorMesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("FloorMesh"));
	FloorMesh->SetupAttachment(Root);
	FloorMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	CheckpointActor = CreateDefaultSubobject<UChildActorComponent>(TEXT("CheckpointActor"));
	CheckpointActor->SetupAttachment(Root);
	// PlayerStart は静的（Static）なので、付ける側も静的にしないと子アクターを部屋に付けられない
	CheckpointActor->SetMobility(EComponentMobility::Static);

	SafeArea = CreateDefaultSubobject<UBoxComponent>(TEXT("SafeArea"));
	SafeArea->SetupAttachment(Root);
	SafeArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SafeArea->SetGenerateOverlapEvents(false);
	SafeArea->SetHiddenInGame(true);
	SafeArea->ShapeColor = FColor::Cyan;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		BaseMaterial = BasicMat.Object;
	}
}

void ABallRoom::PostActorCreated()
{
	Super::PostActorCreated();
	// 新しく置いた部屋は、最初から新しい仕様（壁が Room Size の内側）
	RoomLayoutVersion = 1;
}

void ABallRoom::PostLoad()
{
	Super::PostLoad();
#if WITH_EDITOR
	// 古い仕様（壁が境界線の上に立つ）で保存された部屋は、外側の大きさが変わらないように Room Size を壁の厚さぶん（100）大きくする
	if (RoomLayoutVersion < 1 && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && !IsTemplate())
	{
		UWorld* World = GetWorld();
		if (World == nullptr || !World->IsGameWorld())
		{
			RoomSize += FVector2D(100.f, 100.f);
			RoomLayoutVersion = 1;
			bRoomLayoutMigrated = true;
			UE_LOG(LogTemp, Display, TEXT("BallRoom %s: Room Size を +100 しました（壁を内側に入れる仕様変更）"), *GetName());
		}
	}
#endif
}

void ABallRoom::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
#if WITH_EDITOR
	if (bRoomLayoutMigrated)
	{
		bRoomLayoutMigrated = false;
		MarkPackageDirty();
	}
#endif
	// 位置と、消す壁を先に決めてから組み立てる（扉もこの部屋の新しい位置に合わせる）
	RoomsBeingLinked.Add(this);
	ApplyLink();
	Rebuild();
	UpdateLinkedRooms();
	RoomsBeingLinked.Remove(this);
}

bool& ABallRoom::WallFlag(ERoomSide Side)
{
	switch (Side)
	{
	case ERoomSide::PlusX:  return bWallPlusX;
	case ERoomSide::MinusX: return bWallMinusX;
	case ERoomSide::PlusY:  return bWallPlusY;
	case ERoomSide::MinusY: return bWallMinusY;
	}
	return bWallPlusX;
}

void ABallRoom::ApplyLink()
{
	UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		return;
	}

	// つなげられるか（相手がいて、自分自身でなく、つながりが輪になっていない）
	bool bCanLink = (LinkTo != nullptr);
	if (LinkTo == this)
	{
		UE_LOG(LogTemp, Warning, TEXT("BallRoom %s: Link To に自分自身は入れられません"), *GetName());
		bCanLink = false;
	}
	else if (bCanLink)
	{
		// つながりをたどって自分に戻ってくるなら（輪になっているなら）、位置を決められないので何もしない
		const ABallRoom* Room = LinkTo;
		for (int32 Step = 0; Room != nullptr && Step < 256; ++Step)
		{
			if (Room == this)
			{
				UE_LOG(LogTemp, Warning, TEXT("BallRoom %s: Link To のつながりが輪になっています。どこかの Link To を空にしてください"), *GetName());
				bCanLink = false;
				break;
			}
			Room = Room->LinkTo;
		}
	}

	// 相手の部屋のどの辺にくっつくかと、この部屋の向き（相手から見た回転）、相手の方を向いているこの部屋の面
	const FVector Dir = RoomSideDir(LinkSide);
	const float RelYaw = 90.f * static_cast<float>(static_cast<uint8>(LinkYaw));
	const FQuat RelRot = FRotator(0.f, RelYaw, 0.f).Quaternion();
	const ERoomSide MySide = RoomSideFromDir(RelRot.UnrotateVector(-Dir));

	// ---- 重なる側の自分の壁の自動オン・オフ ----
	// 相手から離して置く（Link Gap > 0）ときは壁が重ならないので消さない
	const bool bWantHide = bCanLink && bLinkHideMyWall && LinkGap <= KINDA_SMALL_NUMBER;
	// 前に自動で消した壁が、もう消す必要がない（面が変わった・つながりを外した・オプションをオフにした）なら元に戻す
	if (bLinkHidWall && (!bWantHide || LinkHiddenSide != MySide))
	{
		WallFlag(LinkHiddenSide) = true;
		bLinkHidWall = false;
	}
	// 消したい面の壁がオンなら消して覚えておく。自分でオフにしていた壁は覚えない（あとで勝手にオンにしないため）
	if (bWantHide && !bLinkHidWall && WallFlag(MySide))
	{
		WallFlag(MySide) = false;
		bLinkHidWall = true;
		LinkHiddenSide = MySide;
	}

	if (!bCanLink)
	{
		return;
	}

	// ---- 位置と向き（相手の部屋のローカル座標で計算する） ----
	const ABallRoom* Base = LinkTo;
	if (!Base->GetActorScale3D().Equals(FVector::OneVector))
	{
		UE_LOG(LogTemp, Warning, TEXT("BallRoom %s: Link To の部屋 %s の Scale が 1 ではありません。部屋の大きさは Scale ではなく Room Size で変えてください"), *GetName(), *Base->GetName());
	}
	// 相手の部屋の中心と、くっつく辺の上の点
	const FVector BaseCenter = Base->GetCenterOffset();
	const bool bBaseSideX = (LinkSide == ERoomSide::PlusX || LinkSide == ERoomSide::MinusX);
	const float BaseHalf = bBaseSideX ? Base->RoomSize.X * 0.5f : Base->RoomSize.Y * 0.5f;
	// LinkOffset は、+X/-X の辺なら相手の +Y 方向、+Y/-Y の辺なら相手の +X 方向に測る
	const FVector Tangent = bBaseSideX ? FVector(0.f, 1.f, 0.f) : FVector(1.f, 0.f, 0.f);
	const FVector EdgeXY = Dir * BaseHalf + Tangent * LinkOffset;
	// 辺の上の、相手の床の上面の高さ
	const float BaseEdgeZ = BaseCenter.Z + Base->GetFloorZ(EdgeXY.X);

	const FVector MySideDir = RoomSideDir(MySide);
	const float MyHalf = (MySide == ERoomSide::PlusX || MySide == ERoomSide::MinusX) ? RoomSize.X * 0.5f : RoomSize.Y * 0.5f;
	// この部屋の、くっつく辺の真ん中での床の上面の高さ（この部屋の中心から見て）
	const float MyEdgeZ = GetFloorZ(MySideDir.X * MyHalf);

	// この部屋の中心: 辺から外向きに、Link Gap + この部屋の大きさの半分だけ離れた所。床の高さを辺でそろえる
	const float Gap = FMath::Max(LinkGap, 0.f);
	FVector MyCenter = BaseCenter + EdgeXY + Dir * (Gap + MyHalf);
	MyCenter.Z = BaseEdgeZ - MyEdgeZ;
	// アクターの位置 = 部屋の中心 - 中心のずれ（坂の部屋は始点）
	const FVector MyActorLocal = MyCenter - RelRot.RotateVector(GetCenterOffset());

	const FTransform BaseTM(Base->GetActorQuat(), Base->GetActorLocation());
	const FVector NewLoc = BaseTM.TransformPositionNoScale(MyActorLocal);
	const FQuat NewRot = Base->GetActorQuat() * RelRot;
	if (!GetActorLocation().Equals(NewLoc, 0.01f) || !GetActorQuat().Equals(NewRot, 1.e-5f) || !GetActorScale3D().Equals(FVector::OneVector))
	{
		SetActorTransform(FTransform(NewRot, NewLoc, FVector::OneVector));
#if WITH_EDITOR
		MarkPackageDirty();
#endif
	}
}

void ABallRoom::UpdateLinkedRooms()
{
#if WITH_EDITOR
	UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		return;
	}
	for (TActorIterator<ABallRoom> It(World); It; ++It)
	{
		ABallRoom* Room = *It;
		if (Room == this || Room->LinkTo != this || RoomsBeingLinked.Contains(Room) || Room->IsTemplate())
		{
			continue;
		}
		// 付いてくる部屋の OnConstruction の中で、位置合わせとその先の部屋の連鎖が行われる
		Room->RerunConstructionScripts();
	}
#endif
}

void ABallRoom::Rebuild()
{
	FloorBoxes->ClearInstances();
	WallBoxes->ClearInstances();
	InvisibleWallBoxes->ClearInstances();
	InvisibleWallBoxes->SetRelativeLocation(GetCenterOffset());

	// 坂の部屋などは、部屋の中心をアクターの位置からずらす
	FloorBoxes->SetRelativeLocation(GetCenterOffset());
	WallBoxes->SetRelativeLocation(GetCenterOffset());
	FloorMesh->SetRelativeLocation(GetCenterOffset());
	FloorMesh->GetDynamicMesh()->Reset();

	// 床の穴があるときは、床を FloorMesh に作ってから穴をくり抜く
	bFloorToMesh = bFloor && FloorHoles.Num() > 0;
	if (bFloor)
	{
		BuildFloor();
	}
	if (bFloorToMesh)
	{
		CutFloorHoles();
	}
	// 当たり判定はメッシュの形そのもの（穴のふちも正確に当たる）
	FloorMesh->SetComplexAsSimpleCollisionEnabled(true, true);
	if (bCeiling)
	{
		BuildCeiling();
	}

	if (bWallPlusX)  { BuildWall(ERoomSide::PlusX); }
	if (bWallMinusX) { BuildWall(ERoomSide::MinusX); }
	if (bWallPlusY)  { BuildWall(ERoomSide::PlusY); }
	if (bWallMinusY) { BuildWall(ERoomSide::MinusY); }

	// [12/6 Claude] 透明の壁（壁のある面だけ）
	SetupInvisibleWallComponent(InvisibleWallBoxes);
	if (bInvisibleWalls && !bCeiling && SafeZoneTopMargin > KINDA_SMALL_NUMBER)
	{
		bBuildingInvisibleWall = true;
		if (bWallPlusX)  { BuildInvisibleWall(ERoomSide::PlusX); }
		if (bWallMinusX) { BuildInvisibleWall(ERoomSide::MinusX); }
		if (bWallPlusY)  { BuildInvisibleWall(ERoomSide::PlusY); }
		if (bWallMinusY) { BuildInvisibleWall(ERoomSide::MinusY); }
		bBuildingInvisibleWall = false;
	}

	ApplyColor(FloorBoxes, FloorColor, FloorMaterial);
	ApplyColor(WallBoxes, WallColor, WallMaterial);
	FloorMesh->SetMaterial(0, FloorBoxes->GetMaterial(0));

	FitDoors();
	ApplyCheckpoint();
	ApplySafeArea();
}

void ABallRoom::BeginPlay()
{
	Super::BeginPlay();
	// ゲーム開始時に子アクターが作り直されることがあるので、名前と範囲をもう一度渡す
	// （ゲーム中は静的なコンポーネントを動かせないので、位置は変えずに値だけ渡す）
	ApplyCheckpoint();
}

void ABallRoom::GetFloorZRange(float& OutMin, float& OutMax) const
{
	const float Z0 = GetFloorZ(-RoomSize.X * 0.5f);
	const float Z1 = GetFloorZ(RoomSize.X * 0.5f);
	OutMin = FMath::Min(Z0, Z1);
	OutMax = FMath::Max(Z0, Z1);
}

void ABallRoom::GetSafeZoneBox(FVector& OutCenter, FVector& OutHalfExtent) const
{
	float MinZ, MaxZ;
	GetFloorZRange(MinZ, MaxZ);
	const float Bottom = MinZ - GetWallBottomDepth() - SafeZoneDepth;
	const float Top = MaxZ + WallHeight + SafeZoneTopMargin;
	OutCenter = GetCenterOffset() + FVector(0.f, 0.f, (Bottom + Top) * 0.5f);
	OutHalfExtent = FVector(RoomSize.X * 0.5f + SafeZoneMargin, RoomSize.Y * 0.5f + SafeZoneMargin, (Top - Bottom) * 0.5f);
}

void ABallRoom::GetSafeZoneZRange(float LocalX, float& OutBottom, float& OutTop) const
{
	// 床の範囲の外（横に広げた部分）は、端の床の高さのまま（GetFloorZ が端の高さに揃える）
	const float FloorZ = GetFloorZ(LocalX);
	OutBottom = FloorZ - GetWallBottomDepth() - SafeZoneDepth;
	OutTop = FloorZ + WallHeight + SafeZoneTopMargin;
}

bool ABallRoom::IsFloorSloped() const
{
	float MinZ, MaxZ;
	GetFloorZRange(MinZ, MaxZ);
	return !FMath::IsNearlyEqual(MinZ, MaxZ);
}

float ABallRoom::GetLowestFloorBottomWorldZ() const
{
	float MinZ, MaxZ;
	GetFloorZRange(MinZ, MaxZ);
	// 部屋は Z 軸まわりにしか回さない前提なので、高さはアクターの Z に足すだけでよい
	return GetActorLocation().Z + GetCenterOffset().Z + MinZ - GetWallBottomDepth();
}

void ABallRoom::ApplyCheckpoint()
{
	if (!bCheckpoint)
	{
		if (CheckpointActor->GetChildActorClass() != nullptr)
		{
			CheckpointActor->SetChildActorClass(nullptr);
		}
		return;
	}
	if (CheckpointActor->GetChildActorClass() != ABallCheckpoint::StaticClass())
	{
		CheckpointActor->SetChildActorClass(ABallCheckpoint::StaticClass());
	}

	// 位置: 部屋の中心から見た XY、高さはその場所の床の上面 + CheckpointHeight
	const FVector Center = GetCenterOffset();
	const bool bIsGame = GetWorld() && GetWorld()->IsGameWorld();
	if (!bIsGame) CheckpointActor->SetRelativeLocationAndRotation(
		Center + FVector(CheckpointPosition.X, CheckpointPosition.Y, GetFloorZ(CheckpointPosition.X) + CheckpointHeight),
		FRotator(0.f, CheckpointYaw, 0.f));

	ABallCheckpoint* Checkpoint = Cast<ABallCheckpoint>(CheckpointActor->GetChildActor());
	if (Checkpoint == nullptr) return;
	Checkpoint->PlayerStartTag = RoomTag;

	// 部屋の範囲: 床の一番低いところから、一番高いところの壁の上端まで
	float MinZ, MaxZ;
	GetFloorZRange(MinZ, MaxZ);
	const FVector AreaCenter = Center + FVector(0.f, 0.f, (MinZ + MaxZ + WallHeight) * 0.5f);
	const FVector HalfExtent(RoomSize.X * 0.5f, RoomSize.Y * 0.5f, (MaxZ + WallHeight - MinZ) * 0.5f);
	const FTransform RoomTM(GetActorQuat(), GetActorLocation());
	Checkpoint->SetRoomArea(FTransform(RoomTM.GetRotation(), RoomTM.TransformPositionNoScale(AreaCenter)), HalfExtent);
}

void ABallRoom::ApplySafeArea()
{
	FVector Center, HalfExtent;
	GetSafeZoneBox(Center, HalfExtent);
	SafeArea->SetRelativeLocation(Center);
	SafeArea->SetBoxExtent(HalfExtent);
	// 坂の部屋では、箱は実際の範囲（斜め）と違うので表示しない。代わりに選んだときに Tick で線を描く
	SafeArea->SetVisibility(!IsFloorSloped());
}

void ABallRoom::SetCheckpointToOpening()
{
	if (!Openings.IsValidIndex(CheckpointOpeningIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("BallRoom %s: Openings に %d 番の穴がありません"), *GetName(), CheckpointOpeningIndex);
		return;
	}
	const FRoomOpening& Opening = Openings[CheckpointOpeningIndex];
	// 壁の厚さの真ん中から測る
	const float HalfX = RoomSize.X * 0.5f - WallThickness * 0.5f;
	const float HalfY = RoomSize.Y * 0.5f - WallThickness * 0.5f;
	// 部屋の中心から見た位置と、部屋の内側を向く角度
	FVector2D Local;
	float Yaw = 0.f;
	switch (Opening.Side)
	{
	case ERoomSide::PlusX:  Local = FVector2D( HalfX - CheckpointInset, Opening.Offset); Yaw = 180.f; break;
	case ERoomSide::MinusX: Local = FVector2D(-HalfX + CheckpointInset, Opening.Offset); Yaw = 0.f;   break;
	case ERoomSide::PlusY:  Local = FVector2D(Opening.Offset,  HalfY - CheckpointInset); Yaw = -90.f; break;
	case ERoomSide::MinusY: Local = FVector2D(Opening.Offset, -HalfY + CheckpointInset); Yaw = 90.f;  break;
	}
	Modify();
	CheckpointPosition = Local;
	CheckpointYaw = Yaw;
#if WITH_EDITOR
	RerunConstructionScripts();
#endif
}

FRoomFloorHole ABallRoom::MakeDefaultHole() const
{
	FRoomFloorHole Hole;
	// Position はアクターの位置から測るので、坂の部屋でも部屋の真ん中に出るように中心のずれを足す
	Hole.Position = FVector2D(GetCenterOffset());
	Hole.Size = DefaultHoleSize;
	Hole.CornerRadius = DefaultHoleCornerRadius;
	Hole.bCircle = bDefaultHoleCircle;
	if (Hole.bCircle)
	{
		Hole.Size.Y = Hole.Size.X;
	}
	return Hole;
}

void ABallRoom::AddCircleHole()
{
	Modify();
	FRoomFloorHole Hole = MakeDefaultHole();
	Hole.bCircle = true;
	Hole.Size.Y = Hole.Size.X;
	FloorHoles.Add(Hole);
#if WITH_EDITOR
	RerunConstructionScripts();
#endif
}

#if WITH_EDITOR
void ABallRoom::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ABallRoom, FloorHoles))
	{
		// ＋（追加）や挿入で増えた穴に、この部屋のデフォルト値を入れる。「複製」で増えた穴はコピー元の値のまま
		if (PropertyChangedEvent.ChangeType == EPropertyChangeType::ArrayAdd)
		{
			int32 Index = PropertyChangedEvent.GetArrayIndex(GET_MEMBER_NAME_STRING_CHECKED(ABallRoom, FloorHoles));
			if (!FloorHoles.IsValidIndex(Index))
			{
				Index = FloorHoles.Num() - 1;
			}
			if (FloorHoles.IsValidIndex(Index))
			{
				FloorHoles[Index] = MakeDefaultHole();
			}
		}
		// 円の穴は、Size の Y を X（直径）にそろえる
		for (FRoomFloorHole& Hole : FloorHoles)
		{
			if (Hole.bCircle)
			{
				Hole.Size.Y = Hole.Size.X;
			}
		}
	}
	// Super の中で OnConstruction が呼ばれて作り直されるので、値を直してから呼ぶ
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

bool ABallRoom::IsInsideSafeZone(const FVector& WorldLocation) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldLocation) - GetCenterOffset();
	if (FMath::Abs(Local.X) > RoomSize.X * 0.5f + SafeZoneMargin || FMath::Abs(Local.Y) > RoomSize.Y * 0.5f + SafeZoneMargin)
	{
		return false;
	}
	// 鉄球の真下の床の高さから、下面と上面を決める（坂の部屋では斜めになる）
	float Bottom, Top;
	GetSafeZoneZRange(Local.X, Bottom, Top);
	return Local.Z >= Bottom && Local.Z <= Top;
}

void ABallRoom::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if WITH_EDITOR
	// エディタで選んでいる坂の部屋だけ、坂に沿った生存範囲を水色の線で描く
	const UWorld* World = GetWorld();
	if (World == nullptr || World->IsGameWorld() || !IsSelectedInEditor() || !IsFloorSloped()) return;

	const float HX = RoomSize.X * 0.5f + SafeZoneMargin;
	const float HY = RoomSize.Y * 0.5f + SafeZoneMargin;
	const FTransform RoomTM = GetActorTransform();
	const FVector Center = GetCenterOffset();
	// 角の8点: [X 端][Y 端][下/上]
	FVector P[2][2][2];
	for (int32 ix = 0; ix < 2; ++ix)
	{
		const float X = ix == 0 ? -HX : HX;
		float Bottom, Top;
		GetSafeZoneZRange(X, Bottom, Top);
		for (int32 iy = 0; iy < 2; ++iy)
		{
			const float Y = iy == 0 ? -HY : HY;
			P[ix][iy][0] = RoomTM.TransformPositionNoScale(Center + FVector(X, Y, Bottom));
			P[ix][iy][1] = RoomTM.TransformPositionNoScale(Center + FVector(X, Y, Top));
		}
	}
	const FColor Color = FColor::Cyan;
	for (int32 a = 0; a < 2; ++a)
	{
		for (int32 b = 0; b < 2; ++b)
		{
			DrawDebugLine(World, P[0][a][b], P[1][a][b], Color, false, -1.f, 0, 8.f); // X 方向（坂に沿う辺）
			DrawDebugLine(World, P[a][0][b], P[a][1][b], Color, false, -1.f, 0, 8.f); // Y 方向
			DrawDebugLine(World, P[a][b][0], P[a][b][1], Color, false, -1.f, 0, 8.f); // 縦
		}
	}
#endif
}

void ABallRoom::BuildFloor()
{
	{
		// 壁がある面は壁の厚さだけ縮めて、壁の内側に収める（壁が床の下まで伸びて縁を覆う）。
		// 壁をオフにした面は縮めずに、境界線まで伸ばす
		const float X0 = -RoomSize.X * 0.5f + GetFloorInset(ERoomSide::MinusX);
		const float X1 =  RoomSize.X * 0.5f - GetFloorInset(ERoomSide::PlusX);
		const float Y0 = -RoomSize.Y * 0.5f + GetFloorInset(ERoomSide::MinusY);
		const float Y1 =  RoomSize.Y * 0.5f - GetFloorInset(ERoomSide::PlusY);
		if (X1 > X0 && Y1 > Y0)
		{
			AddFloorBox(FVector((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, -FloorThickness * 0.5f),
				FVector(X1 - X0, Y1 - Y0, FloorThickness));
		}
	}
}

float ABallRoom::GetFloorInset(ERoomSide Side) const
{
	bool bWall = false;
	switch (Side)
	{
	case ERoomSide::PlusX:  bWall = bWallPlusX; break;
	case ERoomSide::MinusX: bWall = bWallMinusX; break;
	case ERoomSide::PlusY:  bWall = bWallPlusY; break;
	case ERoomSide::MinusY: bWall = bWallMinusY; break;
	}
	return bWall ? WallThickness : 0.f;
}

void ABallRoom::AddFloorBox(const FVector& Center, const FVector& Size, const FQuat& Rotation)
{
	if (!bFloorToMesh)
	{
		AddBox(FloorBoxes, Center, Size, Rotation);
		return;
	}
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(FloorMesh->GetDynamicMesh(), FGeometryScriptPrimitiveOptions(),
		FTransform(Rotation, Center), Size.X, Size.Y, Size.Z, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
}

TArray<FVector2D> ABallRoom::MakeHolePolygon(const FRoomFloorHole& Hole, FVector2D& OutHalfSize, float& OutRadius) const
{
	const int32 Segs = FMath::Clamp(HoleCornerSegments, 1, 32);
	// 円の穴は、Size の X を直径にして、角の丸の半径を半分にした角丸の四角（= 円）として作る
	const float W = FMath::Max(Hole.Size.X, 1.f);
	const float D = Hole.bCircle ? W : FMath::Max(Hole.Size.Y, 1.f);
	const float R = Hole.bCircle ? W * 0.5f : FMath::Clamp(Hole.CornerRadius, 0.f, FMath::Min(W, D) * 0.5f);
	// 真上から見た角丸の四角（反時計回り）。四隅の丸の中心を回って点を並べる
	TArray<FVector2D> Poly;
	const FVector2D Corners[4] = {
		FVector2D( W * 0.5f - R,  D * 0.5f - R),
		FVector2D(-W * 0.5f + R,  D * 0.5f - R),
		FVector2D(-W * 0.5f + R, -D * 0.5f + R),
		FVector2D( W * 0.5f - R, -D * 0.5f + R),
	};
	for (int32 c = 0; c < 4; ++c)
	{
		const int32 N = R > 0.5f ? Segs : 0;
		for (int32 i = 0; i <= N; ++i)
		{
			const float A = FMath::DegreesToRadians(90.f * c + (N > 0 ? 90.f * i / N : 45.f));
			const FVector2D P = Corners[c] + (R > 0.5f ? FVector2D(FMath::Cos(A), FMath::Sin(A)) * R
				: FVector2D(FMath::Sign(FMath::Cos(A)) * W * 0.5f, FMath::Sign(FMath::Sin(A)) * D * 0.5f) - Corners[c]);
			// 直線の辺の長さが 0 のとき（半径 = 辺の半分）は、同じ点が続くので飛ばす
			if (Poly.Num() == 0 || FVector2D::Distance(Poly.Last(), P) > 0.01f)
			{
				Poly.Add(P);
			}
		}
	}
	if (Poly.Num() > 2 && FVector2D::Distance(Poly.Last(), Poly[0]) <= 0.01f)
	{
		Poly.Pop();
	}

	// 回転（円は回しても同じなので回さない）
	if (!Hole.bCircle && !FMath::IsNearlyZero(Hole.Yaw))
	{
		for (FVector2D& P : Poly)
		{
			P = P.GetRotated(Hole.Yaw);
		}
	}

	OutHalfSize = FVector2D(W * 0.5f, D * 0.5f);
	OutRadius = R;
	return Poly;
}

void ABallRoom::CutFloorHoles()
{
	if (!HoleToolMesh)
	{
		HoleToolMesh = NewObject<UDynamicMesh>(this);
	}
	UDynamicMesh* Floor = FloorMesh->GetDynamicMesh();
	const FVector2D Center2D(GetCenterOffset());

	for (const FRoomFloorHole& Hole : FloorHoles)
	{
		FVector2D Half;
		float R = 0.f;
		const TArray<FVector2D> Poly = MakeHolePolygon(Hole, Half, R);
		// X 方向の幅（回した穴は、回したあとの形の幅。坂の高低差を測るのに使う）
		float W = 0.f;
		for (const FVector2D& P : Poly)
		{
			W = FMath::Max(W, FMath::Abs(P.X) * 2.f);
		}
		// 部屋の中心を原点にした位置
		const FVector2D C = Hole.Position - Center2D;

		// 床を上下に突き抜ける高さの柱にする（坂なら穴の範囲の高低差も足す）
		const float Z0 = FMath::Min(GetFloorZ(C.X - W * 0.5f), GetFloorZ(C.X + W * 0.5f));
		const float Z1 = FMath::Max(GetFloorZ(C.X - W * 0.5f), GetFloorZ(C.X + W * 0.5f));
		const float Bottom = Z0 - FloorThickness * 3.f - 100.f;
		const float Height = (Z1 + 100.f) - Bottom;

		HoleToolMesh->Reset();
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSimpleExtrudePolygon(HoleToolMesh, FGeometryScriptPrimitiveOptions(),
			FTransform(FVector(C.X, C.Y, Bottom)), Poly, Height, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		// [12/3 Claude] 穴で全部くり抜かれて空になるのは正常なので、空の結果を許可する
		// （許可しないとエラーログが出て、パッケージ化のクックが失敗する）
		FGeometryScriptMeshBooleanOptions BoolOptions;
		BoolOptions.bAllowEmptyResult = true;
		UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(Floor, FTransform::Identity, HoleToolMesh, FTransform::Identity,
			EGeometryScriptBooleanOperation::Subtract, BoolOptions);
	}
}

void ABallRoom::BuildCeiling()
{
	// 部屋の外周（壁の外側の面）まで覆う
	AddBox(FloorBoxes, FVector(0.f, 0.f, WallHeight + CeilingThickness * 0.5f),
		FVector(RoomSize.X, RoomSize.Y, CeilingThickness));
}

void ABallRoom::BuildWall(ERoomSide Side)
{
	if (WallHeight <= 0.f)
	{
		return;
	}

	// 壁は Room Size の内側に立つ（外側の面が境界線）。
	// ±Y の壁は角まで含めて境界線から境界線まで、±X の壁はその間（±Y の壁の内側の面まで）に収める
	const bool bAlongX = (Side == ERoomSide::PlusY || Side == ERoomSide::MinusY);
	const float HalfT = WallThickness * 0.5f;
	float UMin, UMax;
	if (bAlongX)
	{
		UMin = -RoomSize.X * 0.5f;
		UMax =  RoomSize.X * 0.5f;
	}
	else
	{
		UMin = -RoomSize.Y * 0.5f + (bWallMinusY ? WallThickness : 0.f);
		UMax =  RoomSize.Y * 0.5f - (bWallPlusY  ? WallThickness : 0.f);
	}
	if (UMax - UMin <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	// 床がある部屋では、壁を床の下面まで伸ばして床の縁を覆う
	// （高さはすべて、その場所の床の上面からの高さ。坂の部屋では区間ごとに床の高さを足す）
	const float WallBottom = bFloor ? -GetWallBottomDepth() : 0.f;

	// 壁の厚さの真ん中の位置（壁と直交する方向）。壁は境界線から内側に壁の厚さぶん
	float Normal = 0.f;
	switch (Side)
	{
	case ERoomSide::PlusX:  Normal =  RoomSize.X * 0.5f - HalfT; break;
	case ERoomSide::MinusX: Normal = -RoomSize.X * 0.5f + HalfT; break;
	case ERoomSide::PlusY:  Normal =  RoomSize.Y * 0.5f - HalfT; break;
	case ERoomSide::MinusY: Normal = -RoomSize.Y * 0.5f + HalfT; break;
	}

	// この面の穴を、壁に沿った区間 [U0,U1] と高さの区間 [Z0,Z1] にする
	struct FHole { float U0, U1, Z0, Z1; };
	TArray<FHole> Holes;
	TArray<float> Cuts = { UMin, UMax };
	for (const FRoomOpening& O : Openings)
	{
		if (O.Side != Side || O.Width <= 0.f || (O.bUseHeight && O.Height <= 0.f))
		{
			continue;
		}
		FHole H;
		H.U0 = FMath::Clamp(O.Offset - O.Width * 0.5f, UMin, UMax);
		H.U1 = FMath::Clamp(O.Offset + O.Width * 0.5f, UMin, UMax);
		H.Z0 = FMath::Clamp(O.Bottom, 0.f, WallHeight);
		// 扉のある床ぎわの穴は、穴の下の壁も作らない（沈んだ扉が入る場所）
		if (O.Door && O.Door->NeedsSpaceBelow() && O.Bottom <= 0.f)
		{
			H.Z0 = WallBottom;
		}
		// 高さを使わない穴は、壁の上端まで抜く
		H.Z1 = O.bUseHeight ? FMath::Clamp(O.Bottom + O.Height, 0.f, WallHeight) : WallHeight;
		if (H.U1 - H.U0 > KINDA_SMALL_NUMBER && H.Z1 - H.Z0 > KINDA_SMALL_NUMBER)
		{
			Holes.Add(H);
			Cuts.Add(H.U0);
			Cuts.Add(H.U1);
		}
	}

	Cuts.Sort();

	// 穴の端で壁を縦に区切り、区間ごとに穴のない高さだけ箱を置く
	for (int32 i = 0; i + 1 < Cuts.Num(); ++i)
	{
		const float U0 = Cuts[i];
		const float U1 = Cuts[i + 1];
		if (U1 - U0 <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const float UMid = (U0 + U1) * 0.5f;

		// この区間にかかる穴の高さ区間を集めて、下から順に並べる
		TArray<TPair<float, float>> ZHoles;
		for (const FHole& H : Holes)
		{
			if (H.U0 <= UMid && UMid <= H.U1)
			{
				ZHoles.Add({ H.Z0, H.Z1 });
			}
		}
		ZHoles.Sort([](const TPair<float, float>& A, const TPair<float, float>& B) { return A.Key < B.Key; });

		// 穴の高さは床の上面（0）から測るので、穴の下には床の厚さぶんの壁が残る
		float Z = WallBottom;
		auto EmitSolid = [&](float ZFrom, float ZTo)
		{
			if (ZTo - ZFrom > KINDA_SMALL_NUMBER)
			{
				AddWallPiece(bAlongX, Normal, U0, U1, ZFrom, ZTo);
			}
		};
		for (const TPair<float, float>& ZH : ZHoles)
		{
			EmitSolid(Z, ZH.Key);
			Z = FMath::Max(Z, ZH.Value);
		}
		EmitSolid(Z, WallHeight);
	}
}

void ABallRoom::SetupInvisibleWallComponent(UPrimitiveComponent* Comp) const
{
	if (Comp == nullptr)
	{
		return;
	}
	// 何でも止める静的な物。ただし Visibility（接地判定やマウスのトレース）は通し、カメラは設定しだい
	Comp->SetCollisionEnabled(bInvisibleWalls ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Comp->SetCollisionObjectType(ECC_WorldStatic);
	Comp->SetCollisionResponseToAllChannels(ECR_Block);
	Comp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Comp->SetCollisionResponseToChannel(ECC_Camera, bInvisibleWallBlocksCamera ? ECR_Block : ECR_Ignore);
	Comp->SetHiddenInGame(true);
	Comp->SetVisibility(bInvisibleWalls && bShowInvisibleWallsInEditor);
}

void ABallRoom::BuildInvisibleWall(ERoomSide Side)
{
	// 壁の上端から、生存範囲の上面（壁の上端 + Safe Zone Top Margin）まで
	const float ZFrom = FMath::Max(WallHeight, 0.f);
	const float ZTo = ZFrom + SafeZoneTopMargin;

	// 壁に沿った範囲と、壁の厚さの真ん中の位置は BuildWall と同じ
	const bool bAlongX = (Side == ERoomSide::PlusY || Side == ERoomSide::MinusY);
	const float HalfT = WallThickness * 0.5f;
	float UMin, UMax;
	if (bAlongX)
	{
		UMin = -RoomSize.X * 0.5f;
		UMax =  RoomSize.X * 0.5f;
	}
	else
	{
		UMin = -RoomSize.Y * 0.5f + (bWallMinusY ? WallThickness : 0.f);
		UMax =  RoomSize.Y * 0.5f - (bWallPlusY  ? WallThickness : 0.f);
	}
	if (UMax - UMin <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	float Normal = 0.f;
	switch (Side)
	{
	case ERoomSide::PlusX:  Normal =  RoomSize.X * 0.5f - HalfT; break;
	case ERoomSide::MinusX: Normal = -RoomSize.X * 0.5f + HalfT; break;
	case ERoomSide::PlusY:  Normal =  RoomSize.Y * 0.5f - HalfT; break;
	case ERoomSide::MinusY: Normal = -RoomSize.Y * 0.5f + HalfT; break;
	}

	// 壁の上端まで抜けている穴（上から鉄球が通れる穴）だけを避ける。上に壁が残る穴の上は、壁と同じくふさぐ
	TArray<TPair<float, float>> Holes;
	TArray<float> Cuts = { UMin, UMax };
	for (const FRoomOpening& O : Openings)
	{
		if (O.Side != Side || O.Width <= 0.f || (O.bUseHeight && O.Height <= 0.f))
		{
			continue;
		}
		const bool bReachesTop = !O.bUseHeight || O.Bottom + O.Height >= WallHeight - KINDA_SMALL_NUMBER;
		if (!bReachesTop)
		{
			continue;
		}
		const float U0 = FMath::Clamp(O.Offset - O.Width * 0.5f, UMin, UMax);
		const float U1 = FMath::Clamp(O.Offset + O.Width * 0.5f, UMin, UMax);
		if (U1 - U0 > KINDA_SMALL_NUMBER)
		{
			Holes.Add({ U0, U1 });
			Cuts.Add(U0);
			Cuts.Add(U1);
		}
	}
	Cuts.Sort();

	for (int32 i = 0; i + 1 < Cuts.Num(); ++i)
	{
		const float U0 = Cuts[i];
		const float U1 = Cuts[i + 1];
		if (U1 - U0 <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const float UMid = (U0 + U1) * 0.5f;
		bool bInHole = false;
		for (const TPair<float, float>& H : Holes)
		{
			if (H.Key <= UMid && UMid <= H.Value)
			{
				bInHole = true;
				break;
			}
		}
		if (!bInHole)
		{
			// bBuildingInvisibleWall が立っているので、透明の壁に入る（坂の部屋では斜めの透明の壁になる）
			AddWallPiece(bAlongX, Normal, U0, U1, ZFrom, ZTo);
		}
	}
}

void ABallRoom::AddWallPiece(bool bAlongX, float Normal, float U0, float U1, float ZFrom, float ZTo)
{
	UInstancedStaticMeshComponent* Target = bBuildingInvisibleWall ? InvisibleWallBoxes.Get() : WallBoxes.Get();
	// その場所の床の上面の高さを足す（平らな部屋では 0）
	const float UMid = (U0 + U1) * 0.5f;
	const float ZMid = GetFloorZ(bAlongX ? UMid : Normal) + (ZFrom + ZTo) * 0.5f;
	const float Height = ZTo - ZFrom;
	const float Width = U1 - U0;
	if (bAlongX)
	{
		AddBox(Target, FVector(UMid, Normal, ZMid), FVector(Width, WallThickness, Height));
	}
	else
	{
		AddBox(Target, FVector(Normal, UMid, ZMid), FVector(WallThickness, Width, Height));
	}
}

void ABallRoom::FitDoors()
{
	UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		// ゲーム中は保存済みの位置をそのまま使う
		return;
	}

	const FTransform RoomTM = GetActorTransform();
	for (const FRoomOpening& O : Openings)
	{
		ABallOpeningActor* Door = O.Door;
		if (!Door || O.Width <= 0.f)
		{
			continue;
		}

		const float Height = O.bUseHeight ? O.Height : FMath::Max(WallHeight - O.Bottom, 0.f);
		if (Height <= 0.f)
		{
			continue;
		}

		// 扉の足元（穴の下端の中心、壁の厚さの真ん中）と向き（扉のローカル X = 壁の厚さ方向）
		const float HX = RoomSize.X * 0.5f - WallThickness * 0.5f;
		const float HY = RoomSize.Y * 0.5f - WallThickness * 0.5f;
		FVector Local = FVector::ZeroVector;
		float Yaw = 0.f;
		switch (O.Side)
		{
		case ERoomSide::PlusX:  Local = FVector( HX, O.Offset, O.Bottom); Yaw = 0.f;  break;
		case ERoomSide::MinusX: Local = FVector(-HX, O.Offset, O.Bottom); Yaw = 0.f;  break;
		case ERoomSide::PlusY:  Local = FVector(O.Offset,  HY, O.Bottom); Yaw = 90.f; break;
		case ERoomSide::MinusY: Local = FVector(O.Offset, -HY, O.Bottom); Yaw = 90.f; break;
		}

		// 穴の下端は、その場所の床の上面から測る。部屋の中心のずれも足す
		Local.Z += GetFloorZ(Local.X);
		Local += GetCenterOffset();

		const FVector WorldLoc = RoomTM.TransformPosition(Local);
		const FQuat WorldRot = RoomTM.GetRotation() * FRotator(0.f, Yaw, 0.f).Quaternion();
		Door->SetActorTransform(FTransform(WorldRot, WorldLoc, FVector::OneVector));
		Door->FitSize(O.Width, Height, WallThickness);
#if WITH_EDITOR
		Door->MarkPackageDirty();
#endif
	}
}

void ABallRoom::AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, const FQuat& Rotation)
{
	const FTransform T(Rotation, Center, Size / CubeSize);
	ISM->AddInstance(T, /*bWorldSpace=*/false);
}

UMaterialInterface* ABallRoom::GetRoomParentMaterial() const
{
	UMaterialInterface* Parent = RoomMaterial.LoadSynchronous();
	return Parent ? Parent : BaseMaterial.Get();
}

void ABallRoom::ApplyColor(UInstancedStaticMeshComponent* ISM, const FLinearColor& Color, TObjectPtr<UMaterialInstanceDynamic>& MID)
{
	UMaterialInterface* Parent = GetRoomParentMaterial();
	if (!Parent)
	{
		return;
	}
	// 元のマテリアルが変わったときだけ作り直し、それ以外は色だけ変える
	// （ドラッグ中は OnConstruction が毎フレーム呼ばれるため）
	if (!MID || MID->Parent != Parent)
	{
		MID = UMaterialInstanceDynamic::Create(Parent, this);
	}
	MID->SetVectorParameterValue(RoomColorParamName, Color);
	if (ISM->GetMaterial(0) != MID)
	{
		ISM->SetMaterial(0, MID);
	}
}
