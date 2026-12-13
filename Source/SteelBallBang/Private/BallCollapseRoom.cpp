// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 崩れる床の部屋。

#include "BallCollapseRoom.h"

#include "ABallGameMode.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "UDynamicMesh.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName CollapseTileColorParamName(TEXT("Color"));
	// エンジン標準の Cube は 100cm 角で中心が原点
	constexpr float CollapseCubeSize = 100.f;
	// 落ちきった・立っていないタイルを置いておく場所（見えない・当たらない深さ）
	constexpr float CollapseHiddenZ = -1000000.f;
	// 床の穴にかかったタイル（くり抜いたメッシュ）に付ける目印
	const FName CollapseCutTileTag(TEXT("CollapseCutTile"));

	// 角丸の四角（中心が原点、半分の大きさ Half、角の丸の半径 R）までの符号付き距離。中なら負
	float RoundedRectDistance(const FVector2D& P, const FVector2D& Half, float R)
	{
		const FVector2D Q(FMath::Abs(P.X) - (Half.X - R), FMath::Abs(P.Y) - (Half.Y - R));
		const FVector2D Outside(FMath::Max(Q.X, 0.f), FMath::Max(Q.Y, 0.f));
		return Outside.Size() + FMath::Min(FMath::Max(Q.X, Q.Y), 0.f) - R;
	}
}

ABallCollapseRoom::ABallCollapseRoom()
{
	// この部屋の中で復活すると崩れた床の上に出てしまうので、チェックポイントは初めはオフ（手前の部屋で復活する）
	bCheckpoint = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cube = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;

	Tiles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Tiles"));
	Tiles->SetupAttachment(GetRootComponent());
	Tiles->SetMobility(EComponentMobility::Movable);
	Tiles->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// 当たり判定のタイルはゲーム中は見せない（揺れ・落下は FallingTiles の見た目で表示し、当たり判定は動かさない）
	Tiles->SetHiddenInGame(true);

	FallingTiles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FallingTiles"));
	FallingTiles->SetupAttachment(GetRootComponent());
	FallingTiles->SetMobility(EComponentMobility::Movable);
	FallingTiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FadingTiles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FadingTiles"));
	FadingTiles->SetupAttachment(GetRootComponent());
	FadingTiles->SetMobility(EComponentMobility::Movable);
	FadingTiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FadingTiles->SetCastShadow(false);

	if (Cube)
	{
		Tiles->SetStaticMesh(Cube);
		FallingTiles->SetStaticMesh(Cube);
		FadingTiles->SetStaticMesh(Cube);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FallingMat(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Translucent_Gray.MI_PrototypeGrid_Translucent_Gray"));
	if (FallingMat.Succeeded())
	{
		FallingTileMaterial = FallingMat.Object;
	}
}

void ABallCollapseRoom::BuildFloor()
{
	// BallRoom の1枚の床の代わりに、格子のタイルを置く
	BuildTiles();
}

UDynamicMeshComponent* ABallCollapseRoom::GetCutTileMesh(int32 Index) const
{
	const int32 Cut = TileCutIndex.IsValidIndex(Index) ? TileCutIndex[Index] : INDEX_NONE;
	return CutTileMeshes.IsValidIndex(Cut) ? CutTileMeshes[Cut].Get() : nullptr;
}

UDynamicMeshComponent* ABallCollapseRoom::GetCutTileVisual(int32 Index) const
{
	const int32 Cut = TileCutIndex.IsValidIndex(Index) ? TileCutIndex[Index] : INDEX_NONE;
	return CutTileVisuals.IsValidIndex(Cut) ? CutTileVisuals[Cut].Get() : nullptr;
}

void ABallCollapseRoom::DestroyCutTileMeshes()
{
	for (UDynamicMeshComponent* Mesh : CutTileMeshes)
	{
		if (IsValid(Mesh))
		{
			Mesh->DestroyComponent();
		}
	}
	CutTileMeshes.Reset();
	for (UDynamicMeshComponent* Mesh : CutTileVisuals)
	{
		if (IsValid(Mesh))
		{
			Mesh->DestroyComponent();
		}
	}
	CutTileVisuals.Reset();
	// 一覧から漏れたもの（複製されたアクターなど）も目印で探して消す
	TArray<UDynamicMeshComponent*> Others;
	GetComponents<UDynamicMeshComponent>(Others);
	for (UDynamicMeshComponent* Mesh : Others)
	{
		if (IsValid(Mesh) && Mesh->ComponentHasTag(CollapseCutTileTag))
		{
			Mesh->DestroyComponent();
		}
	}
}

void ABallCollapseRoom::BuildTiles()
{
	DestroyCutTileMeshes();
	TileCutIndex.Reset();
	Tiles->ClearInstances();
	FallingTiles->ClearInstances();
	FadingTiles->ClearInstances();
	TileFadeIndex.Reset();
	TileCenters.Reset();
	TileDistances.Reset();
	TileSizes.Reset();

	if (!bFloor)
	{
		return;
	}

	// ゲーム中だけ、当たり判定とは別の見た目用のタイルを作る（エディタでは当たり判定のタイルがそのまま見える）
	const bool bGame = GetWorld() && GetWorld()->IsGameWorld();
	Tiles->SetHiddenInGame(true); // 配置済みのアクターにも確実に効かせる

	// 壁の内側の床の範囲
	const float X0 = -RoomSize.X * 0.5f + GetFloorInset(ERoomSide::MinusX);
	const float X1 =  RoomSize.X * 0.5f - GetFloorInset(ERoomSide::PlusX);
	const float Y0 = -RoomSize.Y * 0.5f + GetFloorInset(ERoomSide::MinusY);
	const float Y1 =  RoomSize.Y * 0.5f - GetFloorInset(ERoomSide::PlusY);
	const float Size = FMath::Max(TileSize, 20.f);

	// 崩れ始める辺から格子を切る（端の半端なマスは、崩れの最後の側に来る）
	const bool bFromMax = CollapseFrom == ERoomSide::PlusX || CollapseFrom == ERoomSide::PlusY;
	const bool bAlongX = CollapseFrom == ERoomSide::PlusX || CollapseFrom == ERoomSide::MinusX;

	auto MakeCells = [Size](float Min, float Max, bool bReverse, TArray<FVector2D>& Out)
	{
		// Out: (中心, 幅)
		if (!bReverse)
		{
			for (float A = Min; A < Max - 1.f; A += Size)
			{
				const float B = FMath::Min(A + Size, Max);
				Out.Add(FVector2D((A + B) * 0.5f, B - A));
			}
		}
		else
		{
			for (float B = Max; B > Min + 1.f; B -= Size)
			{
				const float A = FMath::Max(B - Size, Min);
				Out.Add(FVector2D((A + B) * 0.5f, B - A));
			}
		}
	};
	TArray<FVector2D> CellsX, CellsY;
	MakeCells(X0, X1, bAlongX && bFromMax, CellsX);
	MakeCells(Y0, Y1, !bAlongX && bFromMax, CellsY);

	TArray<FVector2D> CellSizes;
	for (const FVector2D& CX : CellsX)
	{
		for (const FVector2D& CY : CellsY)
		{
			TileCenters.Add(FVector(CX.X, CY.X, 0.f));
			CellSizes.Add(FVector2D(CX.Y, CY.Y));
			// 崩れ始める辺から、タイルの手前の端までの距離
			float D = 0.f;
			switch (CollapseFrom)
			{
			case ERoomSide::MinusX: D = (CX.X - CX.Y * 0.5f) - X0; break;
			case ERoomSide::PlusX:  D = X1 - (CX.X + CX.Y * 0.5f); break;
			case ERoomSide::MinusY: D = (CY.X - CY.Y * 0.5f) - Y0; break;
			case ERoomSide::PlusY:  D = Y1 - (CY.X + CY.Y * 0.5f); break;
			}
			TileDistances.Add(FMath::Max(D, 0.f));
		}
	}

	TileSizes = MoveTemp(CellSizes);

	if (BaseMaterial)
	{
		if (!TileMaterial || TileMaterial->Parent != BaseMaterial)
		{
			TileMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		}
		TileMaterial->SetVectorParameterValue(CollapseTileColorParamName, TileColor);
		Tiles->SetMaterial(0, TileMaterial);
		FallingTiles->SetMaterial(0, TileMaterial);
	}

	// [12/2] 落ち始めたタイル用の半透明のマテリアル
	if (FallingTileMaterial)
	{
		if (!FallingTileMID || FallingTileMID->Parent != FallingTileMaterial)
		{
			FallingTileMID = UMaterialInstanceDynamic::Create(FallingTileMaterial, this);
		}
		FallingTileMID->SetVectorParameterValue(CollapseTileColorParamName, TileColor);
		FallingTileMID->SetScalarParameterValue(TEXT("Opacity"), FallingTileOpacity);
		FadingTiles->SetMaterial(0, FallingTileMID);
	}
	else
	{
		FallingTileMID = nullptr;
	}
	TileFadeIndex.Init(INDEX_NONE, TileCenters.Num());

	// 床の穴（Floor Holes。普通の部屋と同じ項目）の形を用意する
	struct FHoleShape { FVector2D Center; FVector2D Half; float Radius; float Yaw = 0.f; TArray<FVector2D> Poly; };
	TArray<FHoleShape> Holes;
	for (const FRoomFloorHole& Hole : FloorHoles)
	{
		FHoleShape& Shape = Holes.AddDefaulted_GetRef();
		Shape.Poly = MakeHolePolygon(Hole, Shape.Half, Shape.Radius);
		Shape.Center = Hole.Position - FVector2D(GetCenterOffset());
		Shape.Yaw = Hole.bCircle ? 0.f : Hole.Yaw;
	}

	TileCutIndex.Init(INDEX_NONE, TileCenters.Num());
	TArray<bool> bTileInHole;
	bTileInHole.Init(false, TileCenters.Num());
	for (int32 i = 0; i < TileCenters.Num(); ++i)
	{
		const FVector2D TC(TileCenters[i]);
		const FVector2D TH(FMath::Max(TileSizes[i].X - TileGap, 1.f) * 0.5f, FMath::Max(TileSizes[i].Y - TileGap, 1.f) * 0.5f);

		// どの穴にかかっているか（穴をタイルの半分の大きさだけ広げた形に、タイルの中心が入っていれば重なる）
		TArray<int32> Overlaps;
		bool bInside = false;
		for (int32 h = 0; h < Holes.Num(); ++h)
		{
			const FHoleShape& Shape = Holes[h];
			// 穴の向きにそろえた座標で調べる（回した穴では、タイルを穴の向きで囲んだ箱で大きめに判定する。
			// 実際には重なっていないタイルをくり抜こうとしても、形は変わらないので問題ない）
			const float CosY = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Shape.Yaw)));
			const float SinY = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Shape.Yaw)));
			const FVector2D THInHole(CosY * TH.X + SinY * TH.Y, SinY * TH.X + CosY * TH.Y);
			if (RoundedRectDistance((TC - Shape.Center).GetRotated(-Shape.Yaw), Shape.Half + THInHole, Shape.Radius) >= 0.f)
			{
				continue;
			}
			// タイルの四隅が全部穴の中なら、タイルごと置かない
			bool bAllCorners = true;
			for (int32 c = 0; c < 4 && bAllCorners; ++c)
			{
				const FVector2D Corner = TC + FVector2D((c & 1) ? TH.X : -TH.X, (c & 2) ? TH.Y : -TH.Y);
				bAllCorners = RoundedRectDistance((Corner - Shape.Center).GetRotated(-Shape.Yaw), Shape.Half, Shape.Radius) <= 0.f;
			}
			if (bAllCorners)
			{
				bInside = true;
				break;
			}
			Overlaps.Add(h);
		}

		if (bInside)
		{
			bTileInHole[i] = true;
		}
		else if (Overlaps.Num() > 0)
		{
			// 穴にかかったタイルは、箱から穴の柱をくり抜いたメッシュで作る（このタイルだけ別のコンポーネント）
			UDynamicMeshComponent* Mesh = NewObject<UDynamicMeshComponent>(this, NAME_None, RF_Transient);
			Mesh->ComponentTags.Add(CollapseCutTileTag);
			Mesh->SetMobility(EComponentMobility::Movable);
			Mesh->SetupAttachment(GetRootComponent());
			Mesh->RegisterComponent();
			Mesh->SetRelativeLocation(TileCenters[i] + FVector(0.f, 0.f, -FloorThickness * 0.5f));

			UDynamicMesh* Dyn = Mesh->GetDynamicMesh();
			Dyn->Reset();
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(Dyn, FGeometryScriptPrimitiveOptions(), FTransform::Identity,
				TH.X * 2.f, TH.Y * 2.f, FloorThickness, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
			if (!HoleTool)
			{
				HoleTool = NewObject<UDynamicMesh>(this);
			}
			for (const int32 h : Overlaps)
			{
				const FVector2D C = Holes[h].Center - TC;
				const float Bottom = -FloorThickness * 2.f - 100.f;
				HoleTool->Reset();
				UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSimpleExtrudePolygon(HoleTool, FGeometryScriptPrimitiveOptions(),
					FTransform(FVector(C.X, C.Y, Bottom)), Holes[h].Poly, FloorThickness * 4.f + 200.f, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
				// [12/3 Claude] 穴で全部くり抜かれて空になるのは正常なので、空の結果を許可する
				// （許可しないとエラーログが出て、パッケージ化のクックが失敗する）
				FGeometryScriptMeshBooleanOptions BoolOptions;
				BoolOptions.bAllowEmptyResult = true;
				UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(Dyn, FTransform::Identity, HoleTool, FTransform::Identity,
					EGeometryScriptBooleanOperation::Subtract, BoolOptions);
			}
			Mesh->SetComplexAsSimpleCollisionEnabled(true, true);
			Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			if (TileMaterial)
			{
				Mesh->SetMaterial(0, TileMaterial);
			}
			Mesh->SetHiddenInGame(true); // 見た目は下のコピーが受け持つ
			TileCutIndex[i] = CutTileMeshes.Add(Mesh);

			// 見た目のコピー（当たり判定なし）。揺れ・落下はこちらだけを動かす
			UDynamicMeshComponent* Visual = nullptr;
			if (bGame)
			{
				Visual = NewObject<UDynamicMeshComponent>(this, NAME_None, RF_Transient);
				Visual->ComponentTags.Add(CollapseCutTileTag);
				Visual->SetMobility(EComponentMobility::Movable);
				Visual->SetupAttachment(GetRootComponent());
				Visual->RegisterComponent();
				Visual->SetRelativeLocation(Mesh->GetRelativeLocation());
				Visual->GetDynamicMesh()->SetMesh(Dyn->GetMeshRef());
				Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				if (TileMaterial)
				{
					Visual->SetMaterial(0, TileMaterial);
				}
			}
			CutTileVisuals.Add(Visual);
		}

		// インスタンスの番号をタイルの番号とそろえるため、穴の中・くり抜いたタイルも見えない場所に1つ置く
		FTransform T = MakeTileTransform(i, 0.f);
		if (bTileInHole[i] || TileCutIndex[i] != INDEX_NONE)
		{
			T.SetLocation(FVector(T.GetLocation().X, T.GetLocation().Y, CollapseHiddenZ));
		}
		Tiles->AddInstance(T, /*bWorldSpace=*/false);
		if (bGame)
		{
			// 見た目のタイルも同じ番号で置く（穴の中・くり抜いたタイルは見えない場所）
			FallingTiles->AddInstance(T, /*bWorldSpace=*/false);
		}
	}

	FallTime = FallDistance / FMath::Max(FallSpeed, 1.f);

	TileStates.Reset();
	TileStates.SetNum(TileCenters.Num());
	for (int32 i = 0; i < TileStates.Num(); ++i)
	{
		if (bTileInHole[i])
		{
			TileStates[i].State = ETileState::Gone; // 穴の中のマスにはタイルがない
		}
	}
	bTriggered = false;
	ShakeHoldTimer = 0.f;
	CollapseFront = 0.f;
}

void ABallCollapseRoom::SwitchToFallingLook(int32 Index)
{
	if (FallingTileMID == nullptr)
	{
		return;
	}
	if (GetCutTileMesh(Index))
	{
		// くり抜いたタイルは自分のメッシュを持っているので、マテリアルだけ差し替える（作り直しのときに元に戻る）
		if (UDynamicMeshComponent* Visual = GetCutTileVisual(Index))
		{
			Visual->SetMaterial(0, FallingTileMID);
		}
		return;
	}
	if (!TileFadeIndex.IsValidIndex(Index) || TileFadeIndex[Index] != INDEX_NONE)
	{
		return;
	}
	// 普通のタイルは、不透明の FallingTiles から隠して、半透明の FadingTiles に同じ位置で置き直す
	FTransform Hidden = MakeTileTransform(Index, 0.f);
	Hidden.SetLocation(FVector(Hidden.GetLocation().X, Hidden.GetLocation().Y, CollapseHiddenZ));
	FallingTiles->UpdateInstanceTransform(Index, Hidden, false, false, true);
	TileFadeIndex[Index] = FadingTiles->AddInstance(MakeTileTransform(Index, 0.f), /*bWorldSpace=*/false);
}

FTransform ABallCollapseRoom::MakeTileTransform(int32 Index, float ZOffset) const
{
	const FVector Center = TileCenters[Index] + FVector(0.f, 0.f, -FloorThickness * 0.5f + ZOffset);
	const FVector Scale = FVector(FMath::Max(TileSizes[Index].X - TileGap, 1.f), FMath::Max(TileSizes[Index].Y - TileGap, 1.f), FloorThickness) / CollapseCubeSize;
	return FTransform(FQuat::Identity, Center, Scale);
}

void ABallCollapseRoom::BeginPlay()
{
	Super::BeginPlay();
	// ゲーム開始時の状態から作り直す（エディタで作ったタイルの一覧は保存されないため）
	BuildTiles();

	if (ABallGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ABallGameMode>() : nullptr)
	{
		RespawnHandle = GameMode->OnPlayerRespawned.AddUObject(this, &ABallCollapseRoom::HandlePlayerRespawned);
	}

	// 連鎖: 待つ部屋の「崩れが終わった」通知を受け取る
	if (ABallCollapseRoom* Source = ResolveStartAfter())
	{
		if (IsStartAfterLoop())
		{
			UE_LOG(LogTemp, Warning, TEXT("BallCollapseRoom %s: Start After が自分自身か輪になっているので、連鎖を使わずに鉄球の着地で崩れ始めます"), *GetName());
		}
		else
		{
			ChainSource = Source;
			Source->OnCollapseFinished.AddDynamic(this, &ABallCollapseRoom::HandleStartAfterFinished);
		}
	}
}

void ABallCollapseRoom::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ChainTimer);
		if (ABallGameMode* GameMode = World->GetAuthGameMode<ABallGameMode>())
		{
			GameMode->OnPlayerRespawned.Remove(RespawnHandle);
		}
	}
	if (ABallCollapseRoom* Source = ChainSource.Get())
	{
		Source->OnCollapseFinished.RemoveDynamic(this, &ABallCollapseRoom::HandleStartAfterFinished);
	}
	Super::EndPlay(EndPlayReason);
}

ABallCollapseRoom* ABallCollapseRoom::ResolveStartAfter() const
{
	if (IsValid(StartAfter))
	{
		return StartAfter;
	}
	if (!StartAfterTag.IsNone() && GetWorld())
	{
		for (TActorIterator<ABallCollapseRoom> It(GetWorld()); It; ++It)
		{
			if (IsValid(*It) && *It != this && It->ActorHasTag(StartAfterTag))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

bool ABallCollapseRoom::IsStartAfterLoop() const
{
	const ABallCollapseRoom* Room = ResolveStartAfter();
	for (int32 Step = 0; Room && Step < 64; ++Step)
	{
		if (Room == this)
		{
			return true;
		}
		Room = Room->ResolveStartAfter();
	}
	return false;
}

void ABallCollapseRoom::HandleStartAfterFinished(ABallCollapseRoom* Room)
{
	if (bTriggered)
	{
		return;
	}
	if (StartAfterDelay > 0.f && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(ChainTimer, this, &ABallCollapseRoom::StartChainedCollapse, StartAfterDelay, false);
	}
	else
	{
		StartChainedCollapse();
	}
}

void ABallCollapseRoom::StartChainedCollapse()
{
	if (!bTriggered && TileStates.Num() == TileCenters.Num() && TileCenters.Num() > 0)
	{
		// 連鎖のときは Start Delay を使わない（待ち時間は Start After Delay で決める）
		StartCollapse(0.f);
	}
}

void ABallCollapseRoom::StartCollapse(float InStartDelay)
{
	bTriggered = true;
	CollapseFront = -CollapseSpeed * InStartDelay;
	ShakeHoldTimer = bShakeDuringStartDelay ? 0.f : InStartDelay;
	for (int32 i = 0; i < TileStates.Num(); ++i)
	{
		if (TileStates[i].State == ETileState::Standing && TileDistances[i] <= StartDistance + KINDA_SMALL_NUMBER)
		{
			TileStates[i].State = ETileState::Shaking;
			TileStates[i].Timer = 0.f;
		}
	}
}

void ABallCollapseRoom::HandlePlayerRespawned(AController* Controller)
{
	ResetCollapse();
}

void ABallCollapseRoom::ResetCollapse()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ChainTimer);
	}
	bCollapseFinished = false;
	BuildTiles();
}

#if WITH_EDITOR
void ABallCollapseRoom::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// 作り直し（Super）の前に計算して、新しい Tile Size でタイルを並べる
	const FName Name = PropertyChangedEvent.GetMemberPropertyName();
	const float V = FMath::Max(CollapseSpeed, 1.f);

	if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, CollapseSpeed))
	{
		// 距離の側はそのままで、時間の側を計算し直す（タイルの並びを変えないため）
		ShakeTime = WarningDistance / V;
		RowInterval = TileSize / V;
		StartDelay = StartGraceDistance / V;
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, ShakeTime))
	{
		WarningDistance = ShakeTime * V;
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, WarningDistance))
	{
		ShakeTime = WarningDistance / V;
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, TileSize))
	{
		RowInterval = TileSize / V;
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, RowInterval))
	{
		TileSize = FMath::Max(RowInterval * V, 20.f);
		RowInterval = TileSize / V; // Tile Size の下限 20cm で切り詰めたときに合わせ直す
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, StartDelay))
	{
		StartGraceDistance = StartDelay * V;
	}
	else if (Name == GET_MEMBER_NAME_CHECKED(ABallCollapseRoom, StartGraceDistance))
	{
		StartDelay = StartGraceDistance / V;
	}

	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

bool ABallCollapseRoom::IsBallOnTiles() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Pawn == nullptr)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	if (Local.Z < 0.f || Local.Z > TriggerHeight)
	{
		return false;
	}
	for (int32 i = 0; i < TileCenters.Num(); ++i)
	{
		if (TileStates[i].State == ETileState::Standing
			&& FMath::Abs(Local.X - TileCenters[i].X) <= TileSizes[i].X * 0.5f
			&& FMath::Abs(Local.Y - TileCenters[i].Y) <= TileSizes[i].Y * 0.5f)
		{
			return true;
		}
	}
	return false;
}

void ABallCollapseRoom::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

#if WITH_EDITOR
	// エディタで選んだときだけ、崩れ始める辺に緑の線を描く
	if (!World->IsGameWorld())
	{
		if (IsSelectedInEditor())
		{
			const float HX = RoomSize.X * 0.5f;
			const float HY = RoomSize.Y * 0.5f;
			FVector A = FVector::ZeroVector, B = FVector::ZeroVector;
			switch (CollapseFrom)
			{
			case ERoomSide::MinusX: A = FVector(-HX, -HY, 10.f); B = FVector(-HX, HY, 10.f); break;
			case ERoomSide::PlusX:  A = FVector( HX, -HY, 10.f); B = FVector( HX, HY, 10.f); break;
			case ERoomSide::MinusY: A = FVector(-HX, -HY, 10.f); B = FVector( HX, -HY, 10.f); break;
			case ERoomSide::PlusY:  A = FVector(-HX,  HY, 10.f); B = FVector( HX,  HY, 10.f); break;
			}
			const FTransform TM = GetActorTransform();
			DrawDebugLine(World, TM.TransformPosition(A), TM.TransformPosition(B), FColor::Green, false, -1.f, 0, 20.f);
			// 連鎖で待つ部屋へ、黄色の線を引く
			if (const ABallCollapseRoom* Source = ResolveStartAfter())
			{
				DrawDebugLine(World, GetActorLocation() + FVector(0.f, 0.f, 50.f), Source->GetActorLocation() + FVector(0.f, 0.f, 50.f), FColor::Yellow, false, -1.f, 0, 10.f);
			}
		}
		return;
	}
#endif

	if (TileStates.Num() != TileCenters.Num() || TileSizes.Num() != TileCenters.Num() || TileCenters.Num() == 0)
	{
		return;
	}

	// 鉄球が初めて乗ったら（着地したら）、すぐに辺から Start Distance までのタイル（最低でも1列目）が揺れ始め、
	// 床が消える線が伝播スピードで進み始める。線は辺の Start Grace Distance 手前から出発するので、
	// 1列目が落ちるのは着地の Start Delay 秒後になる
	if (!bTriggered)
	{
		// 連鎖で待っている部屋は、鉄球が乗っても崩れ始めない（待っている部屋の崩れが終わるのを待つ）
		if (ChainSource.IsValid() || !IsBallOnTiles())
		{
			return;
		}
		StartCollapse(StartDelay);
	}
	else
	{
		CollapseFront += CollapseSpeed * DeltaSeconds;
		ShakeHoldTimer = FMath::Max(ShakeHoldTimer - DeltaSeconds, 0.f);
	}
	const float WarningFront = CollapseFront + WarningDistance;

	bool bChanged = false;
	// [Claude 12/6] このフレームに落ち始めたタイルの位置の合計と数（音を1回だけ鳴らすため）
	FVector FallStartSum = FVector::ZeroVector;
	int32 FallStartCount = 0;
	for (int32 i = 0; i < TileStates.Num(); ++i)
	{
		FTileRuntime& Tile = TileStates[i];
		switch (Tile.State)
		{
		case ETileState::Standing:
			if (TileDistances[i] <= WarningFront)
			{
				Tile.State = ETileState::Shaking;
				Tile.Timer = 0.f;
			}
			break;

		case ETileState::Shaking:
			Tile.Timer += DeltaSeconds;
			if (TileDistances[i] > CollapseFront)
			{
				// 見た目だけを下向きに小刻みに揺らす。当たり判定は動かさない
				// （当たり判定ごと揺らすと、隣のタイルとの段差や突き上げで鉄球が跳ね上がるため）
				// Start Delay のあいだ揺らさない設定なら、その間は元の高さのまま
				const float Z = ShakeHoldTimer > 0.f ? 0.f : -ShakeAmount * FMath::Abs(FMath::Sin(Tile.Timer * 40.f + i));
				if (GetCutTileMesh(i))
				{
					if (UDynamicMeshComponent* Visual = GetCutTileVisual(i))
					{
						Visual->SetRelativeLocation(TileCenters[i] + FVector(0.f, 0.f, -FloorThickness * 0.5f + Z));
					}
				}
				else
				{
					FallingTiles->UpdateInstanceTransform(i, MakeTileTransform(i, Z), false, false, true);
				}
			}
			else
			{
				// 床が消える線が来た: 当たり判定を消し、見た目のタイルを落とす
				if (UDynamicMeshComponent* Cut = GetCutTileMesh(i))
				{
					Cut->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				}
				else
				{
					FTransform Hidden = MakeTileTransform(i, 0.f);
					Hidden.SetLocation(FVector(Hidden.GetLocation().X, Hidden.GetLocation().Y, CollapseHiddenZ));
					Tiles->UpdateInstanceTransform(i, Hidden, false, false, true);
				}
				SwitchToFallingLook(i);
				Tile.State = ETileState::Falling;
				Tile.Timer = 0.f;
				FallStartSum += TileCenters[i]; // [Claude 12/6]
				++FallStartCount;
			}
			bChanged = true;
			break;

		case ETileState::Falling:
		{
			Tile.Timer += DeltaSeconds;
			const float Drop = FallSpeed * Tile.Timer;
			FTransform T = MakeTileTransform(i, -Drop);
			if (Drop >= FallDistance)
			{
				T.SetLocation(FVector(T.GetLocation().X, T.GetLocation().Y, CollapseHiddenZ));
				Tile.State = ETileState::Gone;
			}
			if (GetCutTileMesh(i))
			{
				if (UDynamicMeshComponent* Visual = GetCutTileVisual(i))
				{
					Visual->SetRelativeLocation(TileCenters[i] + FVector(0.f, 0.f, -FloorThickness * 0.5f - Drop));
					if (Tile.State == ETileState::Gone)
					{
						Visual->SetVisibility(false);
					}
				}
			}
			else if (TileFadeIndex.IsValidIndex(i) && TileFadeIndex[i] != INDEX_NONE)
			{
				FadingTiles->UpdateInstanceTransform(TileFadeIndex[i], T, false, false, true);
			}
			else
			{
				FallingTiles->UpdateInstanceTransform(i, T, false, false, true);
			}
			bChanged = true;
			break;
		}

		case ETileState::Gone:
			break;
		}
	}

	// [Claude 12/6] 落ち始めたタイルがあれば、その真ん中で崩れる音を1回鳴らす
	if (FallStartCount > 0 && CollapseSound)
	{
		const FVector Location = GetActorTransform().TransformPosition(FallStartSum / FallStartCount);
		UGameplayStatics::PlaySoundAtLocation(this, CollapseSound, Location, CollapseSoundVolume);
	}

	if (bChanged)
	{
		Tiles->MarkRenderStateDirty();
		FallingTiles->MarkRenderStateDirty();
		FadingTiles->MarkRenderStateDirty();
	}

	// 全部のタイルが落ちきったら、崩れが終わったことを1回だけ知らせる
	if (!bCollapseFinished)
	{
		bool bAllGone = true;
		for (const FTileRuntime& Tile : TileStates)
		{
			if (Tile.State != ETileState::Gone)
			{
				bAllGone = false;
				break;
			}
		}
		if (bAllGone)
		{
			bCollapseFinished = true;
			OnCollapseFinished.Broadcast(this);
		}
	}
}
