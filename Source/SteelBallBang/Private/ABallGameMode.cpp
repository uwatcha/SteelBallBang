// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照。関数ごとの作者は各関数直前の [User]/[Claude] を参照）
#include "ABallGameMode.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "SteelBallPawn.h"
#include "Kismet/GameplayStatics.h"
#include "BallLog.h"
#include "EngineUtils.h"                // [Claude] TActorIterator
#include "GameFramework/PlayerStart.h" // [Claude]
#include "BallCheckpoint.h"             // [Claude]
#include "BallRoom.h"                   // [Claude]
#include "BallMagnetRail.h"             // [Claude 12/6]
#include "BallSafeZone.h"               // [Claude 12/6]
#include "GameFramework/DamageType.h"   // [Claude]
#include "Sound/SoundBase.h"             // [Claude 12/6]
#include "Camera/PlayerCameraManager.h" // [Claude 12/7]
#include "BallSaveSubsystem.h"           // [Claude 12/12]
#include "BallLoadingWidget.h"           // [Claude 12/12]
#include "Blueprint/UserWidget.h"        // [Claude 12/12]

class ASteelBallPawn;

// [User + Claude] Tick を有効にする行は Claude
ABallGameMode::ABallGameMode()
{
	PrimaryActorTick.bCanEverTick = true; // [Claude] 鉄球の生存範囲を調べる
	LoadingWidgetClass = UBallLoadingWidget::StaticClass(); // [Claude 12/12]
}

// [Claude 12/7]
void ABallGameMode::BeginPlay()
{
	Super::BeginPlay();

	// [Claude 12/12] タイトルの Continue から来たときは、全アクターの BeginPlay が終わった次のフレームでセーブを反映して、
	// 保存したチェックポイントで鉄球を出し直す
	if (UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this))
	{
		if (SaveSystem->ConsumeContinue())
		{
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				UBallSaveSubsystem* S = UBallSaveSubsystem::Get(this);
				if (!S) return;
				if (S->LoadAndApply(this))
				{
					if (AController* PC = UGameplayStatics::GetPlayerController(this, 0)) RespawnPlayer(PC);
				}
				S->EndRestore();
			}));
		}
	}

	if (FadeInTime <= 0.f) return;

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager) return;

	// [Claude 12/12] タイトルから来たときは、明るくなり始めるまで Loading を出す
	UBallSaveSubsystem* Loader = UBallSaveSubsystem::Get(this);
	if (Loader) Loader->PreloadedLevel = nullptr; // [Claude 12/12] 先読みの参照を放す
	if (Loader && Loader->ConsumeLoadingScreen() && LoadingWidgetClass)
	{
		LoadingWidget = CreateWidget<UUserWidget>(PC, LoadingWidgetClass);
		if (LoadingWidget)
		{
			LoadingWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			LoadingWidget->AddToViewport(100);
		}
	}

	// まず真っ暗にしてから、少し待って晴らす
	PC->PlayerCameraManager->SetManualCameraFade(1.f, FadeInColor, false);
	if (FadeInDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(FadeInTimer, this, &ABallGameMode::StartFadeIn, FadeInDelay, false);
	}
	else
	{
		StartFadeIn();
	}
}

// [Claude 12/7]
void ABallGameMode::StartFadeIn()
{
	// [Claude 12/12] 明るくなり始めるので Loading を消す
	if (LoadingWidget)
	{
		LoadingWidget->RemoveFromParent();
		LoadingWidget = nullptr;
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeInTime, FadeInColor, false, false);
	}
}

// [User + Claude] 関数と RestartPlayer で復活させる形は User。null チェック・古い鉄球を消す・チェックポイントの分岐・失敗時の表示・通知は Claude
bool ABallGameMode::RespawnPlayer(AController* Controller)
{
	if (Controller == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("RespawnPlayer: Controllerがnullです。"));
		return false;
	}
	
	// [Claude] 古い鉄球（生きていても、死んで落ちている途中でも）を消してから復活させる。
	// Die() は鉄球を消さなくなったので、ここで消す
	if (APawn* OldPawn = Controller->GetPawn())
	{
		OldPawn->Destroy();
	}
	
	// GameModeが再スタートさせる
	// [Claude] 今のチェックポイントがあればそこで、なければ最初の PlayerStart で復活させる
	if (APlayerStart* Checkpoint = CurrentCheckpoint.Get())
	{
		this->RestartPlayerAtPlayerStart(Controller, Checkpoint);
	}
	else
	{
		this->RestartPlayer(Controller);
	}
	// [Claude] 出す場所が物に埋まっていると、鉄球（Pawn）は出せずに消される（Pawn の標準の Spawn Collision Handling）
	if (Controller->GetPawn() == nullptr)
	{
		const APlayerStart* Spot = CurrentCheckpoint.Get();
		const FString Name = Spot ? Spot->PlayerStartTag.ToString() : TEXT("(最初の PlayerStart)");
		SB_LOG(LogTemp, Error, TEXT("RespawnPlayer: %s の位置が物に埋まっていて、鉄球を出せませんでした（再試行 %d 回目）"), *Name, RespawnRetryCount);
		SB_SCREEN_MSG(10.f, FColor::Red,
			FString::Printf(TEXT("Respawn failed: Checkpoint %s is inside something. Move it (Checkpoint Position)."), *Name));
		// [Claude 12/12] 固まらないよう再試行する。3回失敗したら最初の PlayerStart で復活させる
		++RespawnRetryCount;
		if (RespawnRetryCount > 3 && CurrentCheckpoint.Get() != nullptr)
		{
			UE_LOG(LogTemp, Warning, TEXT("RespawnPlayer: 3回失敗したので、最初の PlayerStart で復活させます"));
			CurrentCheckpoint = nullptr;
			RespawnRetryCount = 0;
		}
		else if (RespawnRetryCount > 6) { RespawnRetryCount = 0; return false; }
		TWeakObjectPtr<AController> WeakController = Controller;
		GetWorldTimerManager().SetTimer(RespawnRetryTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakController]()
		{
			if (AController* C = WeakController.Get()) RespawnPlayer(C);
		}), 0.5f, false);
		return false;
	}
	RespawnRetryCount = 0;
	// [Claude 12/12] 復活先の記録（UE_LOG。Development のパッケージでは出る。Shipping では出ない）
	UE_LOG(LogTemp, Display, TEXT("RespawnPlayer: 復活しました checkpoint=%s pos=%s"),
		CurrentCheckpoint.Get() ? *CurrentCheckpoint->PlayerStartTag.ToString() : TEXT("(none)"),
		*Controller->GetPawn()->GetActorLocation().ToString());
	// [Claude] 復活したことを、元に戻したいギミックに知らせる
	OnPlayerRespawned.Broadcast(Controller);
	UBallSaveSubsystem::AutoSave(this); // [Claude 12/12] 復活のたびに自動保存
	return true;
}

// [Claude] ここから
APlayerStart* ABallGameMode::GetCurrentCheckpoint() const { return CurrentCheckpoint.Get(); }
// [Claude]
void ABallGameMode::SetCurrentCheckpoint(APlayerStart* Checkpoint)
{
	const bool bChanged = CurrentCheckpoint.Get() != Checkpoint;
	if (bChanged) UE_LOG(LogTemp, Display, TEXT("SetCurrentCheckpoint: %s -> %s"), CurrentCheckpoint.Get() ? *CurrentCheckpoint->PlayerStartTag.ToString() : TEXT("(none)"), Checkpoint ? *Checkpoint->PlayerStartTag.ToString() : TEXT("(none)")); // [Claude 12/12]
	CurrentCheckpoint = Checkpoint;
	if (bChanged && Checkpoint != nullptr)
	{
		OnCheckpointChanged.Broadcast(Checkpoint);
		UBallSaveSubsystem::AutoSave(this); // [Claude 12/12] チェックポイント更新で自動保存
	}
}

// [Claude 12/6]
void ABallGameMode::PlayCheckpointSound()
{
	if (CheckpointSound) UGameplayStatics::PlaySound2D(this, CheckpointSound, CheckpointSoundVolume);
}

// [Claude]
void ABallGameMode::RequestRespawn(AController* Controller, float Delay)
{
	if (Controller == nullptr) return;
	OnPawnDied.Broadcast(Controller);
	// [Claude 12/6] 落ちた音
	if (FallSound) UGameplayStatics::PlaySound2D(this, FallSound, FallSoundVolume);
	TWeakObjectPtr<AController> WeakController = Controller;
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakController]()
	{
		AController* C = WeakController.Get();
		// 待っている間にワープなどで復活していたら何もしない（死んで落ちている鉄球なら復活させる）
		if (C == nullptr) return;
		const ASteelBallPawn* Ball = Cast<ASteelBallPawn>(C->GetPawn());
		if (Ball != nullptr && !Ball->IsDead()) return;
		RespawnPlayer(C);
	}), FMath::Max(Delay, 0.01f), false);
}

// [Claude]
bool ABallGameMode::WarpToRoom(AController* Controller, FName RoomTag)
{
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->PlayerStartTag == RoomTag)
		{
			CurrentCheckpoint = *It;
			GetWorldTimerManager().ClearTimer(RespawnTimer);
			SB_SCREEN_MSG(2.f, FColor::Green, FString::Printf(TEXT("Warp: %s"), *RoomTag.ToString()));
			return RespawnPlayer(Controller);
		}
	}
	SB_SCREEN_MSG(3.f, FColor::Red, FString::Printf(TEXT("Warp: Player Start Tag が %s の PlayerStart がありません"), *RoomTag.ToString()));
	return false;
}

// [Claude]
AActor* ABallGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (APlayerStart* Checkpoint = CurrentCheckpoint.Get()) return Checkpoint;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (!It->IsA<ABallCheckpoint>()) return *It;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}
// [Claude]
void ABallGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CheckBallOutOfBounds();
}

// [Claude]
void ABallGameMode::CheckBallOutOfBounds()
{
	if (!bOutOfBoundsCheckEnabled) return; // [Claude 12/6] クリア演出の間は判定しない
	ASteelBallPawn* Ball = Cast<ASteelBallPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Ball) || Ball->IsDead()) return;
	const FVector Location = Ball->GetActorLocation();

	if (!bHasLowestRoomZ)
	{
		for (TActorIterator<ABallRoom> It(GetWorld()); It; ++It)
		{
			const float Z = It->GetLowestFloorBottomWorldZ();
			LowestRoomZ = bHasLowestRoomZ ? FMath::Min(LowestRoomZ, Z) : Z;
			bHasLowestRoomZ = true;
		}
		if (!bHasLowestRoomZ) return; // BallRoom が1つもないレベルでは何もしない
	}

	// 果てのない落下死の判定: 一番低い部屋のさらに下に落ちたら、最初の部屋（ゲーム開始の PlayerStart）で復活させる
	if (Location.Z < LowestRoomZ - Ball->GetWorldKillDepth())
	{
		CurrentCheckpoint = nullptr;
		Ball->FellOutOfWorld(*GetDefault<UDamageType>());
		return;
	}

	// 生存範囲: どの部屋の生存範囲にもいなければ死ぬ（今のチェックポイントで復活）
	if (!IsInsideAnySafeZone(Location))
	{
		Ball->FellOutOfWorld(*GetDefault<UDamageType>());
	}
}

// [Claude]
// どこかの部屋（BallRoom）・金属レール（BallMagnetRail）・生存範囲の箱（BallSafeZone）の生存範囲にいるか。
// BallRoom が1つもないレベルでは、いつでも true（生存範囲の判定をしない）
bool ABallGameMode::IsInsideAnySafeZone(const FVector& WorldLocation) const
{
	bool bHasRoom = false;
	for (TActorIterator<ABallRoom> It(GetWorld()); It; ++It)
	{
		bHasRoom = true;
		if (It->IsInsideSafeZone(WorldLocation)) return true;
	}
	if (!bHasRoom) return true;
	// [Claude 12/6] レールの周りと、生存範囲だけの箱も生存範囲にする
	for (TActorIterator<ABallMagnetRail> It(GetWorld()); It; ++It)
	{
		if (It->IsInsideSafeZone(WorldLocation)) return true;
	}
	for (TActorIterator<ABallSafeZone> It(GetWorld()); It; ++It)
	{
		if (It->IsInsideSafeZone(WorldLocation)) return true;
	}
	return false;
}
// [Claude] ここまで
