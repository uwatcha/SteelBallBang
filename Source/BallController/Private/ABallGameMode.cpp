// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照）
#include "ABallGameMode.h"

#include "SteelBallPawn.h"
#include "Kismet/GameplayStatics.h"
#include "BallLog.h"
#include "EngineUtils.h"                // [Claude] TActorIterator
#include "GameFramework/PlayerStart.h" // [Claude]
#include "BallCheckpoint.h"             // [Claude]

class ASteelBallPawn;

ABallGameMode::ABallGameMode()
{
}

bool ABallGameMode::RespawnPlayer(AController* AController)
{
	if (AController == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("RespawnPlayer: Controllerがnullです。"));
		return false;
	}
	
	// [Claude] 古い鉄球（生きていても、死んで落ちている途中でも）を消してから復活させる。
	// Die() は鉄球を消さなくなったので、ここで消す
	if (APawn* OldPawn = AController->GetPawn())
	{
		OldPawn->Destroy();
	}
	
	// GameModeが再スタートさせる
	// [Claude] 今のチェックポイントがあればそこで、なければ最初の PlayerStart で復活させる
	if (APlayerStart* Checkpoint = CurrentCheckpoint.Get())
	{
		this->RestartPlayerAtPlayerStart(AController, Checkpoint);
	}
	else
	{
		this->RestartPlayer(AController);
	}
	// [Claude] 出す場所が物に埋まっていると、鉄球（Pawn）は出せずに消される（Pawn の標準の Spawn Collision Handling）
	if (AController->GetPawn() == nullptr)
	{
		const APlayerStart* Spot = CurrentCheckpoint.Get();
		const FString Name = Spot ? Spot->PlayerStartTag.ToString() : TEXT("(最初の PlayerStart)");
		SB_LOG(LogTemp, Error, TEXT("RespawnPlayer: %s の位置が物に埋まっていて、鉄球を出せませんでした"), *Name);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red,
			FString::Printf(TEXT("Respawn failed: Checkpoint %s is inside something. Move it (Checkpoint Position)."), *Name));
		return false;
	}
	return true;
}

// [Claude] ここから
APlayerStart* ABallGameMode::GetCurrentCheckpoint() const { return CurrentCheckpoint.Get(); }
void ABallGameMode::SetCurrentCheckpoint(APlayerStart* Checkpoint) { CurrentCheckpoint = Checkpoint; }

void ABallGameMode::RequestRespawn(AController* Controller, float Delay)
{
	if (Controller == nullptr) return;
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

bool ABallGameMode::WarpToRoom(AController* Controller, FName RoomTag)
{
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->PlayerStartTag == RoomTag)
		{
			CurrentCheckpoint = *It;
			GetWorldTimerManager().ClearTimer(RespawnTimer);
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green, FString::Printf(TEXT("Warp: %s"), *RoomTag.ToString()));
			return RespawnPlayer(Controller);
		}
	}
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red, FString::Printf(TEXT("Warp: Player Start Tag が %s の PlayerStart がありません"), *RoomTag.ToString()));
	return false;
}

AActor* ABallGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (APlayerStart* Checkpoint = CurrentCheckpoint.Get()) return Checkpoint;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (!It->IsA<ABallCheckpoint>()) return *It;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}
// [Claude] ここまで
