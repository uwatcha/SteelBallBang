// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）

#include "BallCheckpoint.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "ABallGameMode.h"
#include "SteelBallPawn.h" // [Claude 12/12] 死んだ鉄球を無視する
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ABallCheckpoint::ABallCheckpoint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	// 鉄球が通るたびに処理が重くならないよう、10回/秒で十分
	PrimaryActorTick.TickInterval = 0.1f;

	RoomArea = CreateDefaultSubobject<UBoxComponent>(TEXT("RoomArea"));
	RoomArea->SetupAttachment(GetCapsuleComponent());
	// 標準の部屋（4000 x 4000、壁の高さ 400）を覆う大きさ。PlayerStart の位置が部屋の中心・床の少し上の想定
	RoomArea->SetBoxExtent(FVector(2000.f, 2000.f, 400.f));
	RoomArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RoomArea->SetGenerateOverlapEvents(false);
	RoomArea->SetHiddenInGame(true);
	RoomArea->ShapeColor = FColor::Green;
}

void ABallCheckpoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Pawn == nullptr) return;
	// [Claude 12/12] 死んで飛んでいく鉄球が別の部屋の箱を通っても、チェックポイントを書き換えない
	if (const ASteelBallPawn* Ball = Cast<ASteelBallPawn>(Pawn); Ball && Ball->IsDead()) return;

	ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>();
	if (GameMode == nullptr || GameMode->GetCurrentCheckpoint() == this) return;

	// 鉄球の位置を箱のローカル座標に直して、箱の中か調べる（箱が回転・拡大されていても正しく見られる）
	const FTransform AreaTM = bHasRoomArea ? RoomAreaTransform : RoomArea->GetComponentTransform();
	const FVector Local = AreaTM.InverseTransformPosition(Pawn->GetActorLocation());
	const FVector Extent = bHasRoomArea ? RoomAreaExtent : RoomArea->GetUnscaledBoxExtent();
	if (FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z)
	{
		GameMode->SetCurrentCheckpoint(this);
		// [Claude 12/6] 初めて来たチェックポイントだけ音を鳴らす。
		// ゲーム開始直後（最初の部屋に出てきたとき）は、更新したわけではないので鳴らさない
		if (!bReachedOnce && GetWorld()->GetTimeSeconds() > 1.f)
		{
			GameMode->PlayCheckpointSound();
		}
		bReachedOnce = true;
		if (bShowMessage && GEngine)
		{
			SB_SCREEN_MSG(2.f, FColor::Green,
				FString::Printf(TEXT("Checkpoint: %s"), *PlayerStartTag.ToString()));
		}
	}
}

void ABallCheckpoint::SetRoomArea(const FTransform& WorldTransform, const FVector& HalfExtent)
{
	bHasRoomArea = true;
	RoomAreaTransform = FTransform(WorldTransform.GetRotation(), WorldTransform.GetLocation());
	RoomAreaExtent = HalfExtent;
	// 箱の表示はエディタでだけ合わせる（ゲーム中は静的なコンポーネントを動かせない）
	if (GetWorld() && GetWorld()->IsGameWorld()) return;
	RoomArea->SetWorldLocationAndRotation(WorldTransform.GetLocation(), WorldTransform.GetRotation());
	RoomArea->SetWorldScale3D(FVector::OneVector);
	RoomArea->SetBoxExtent(HalfExtent);
}
