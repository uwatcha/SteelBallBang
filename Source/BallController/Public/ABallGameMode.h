// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照）
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ABallGameMode.generated.h"

class APlayerStart;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnPawnDied, AController*);

UCLASS()
class BALLCONTROLLER_API ABallGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
	public:
		ABallGameMode();
		bool RespawnPlayer(AController*);
		FOnPawnDied OnPawnDied;

		// [Claude] ここから
		// Delay 秒たったら RespawnPlayer する。鉄球が落ちて死んだときに呼ぶ（秒数は鉄球の DataAsset の RespawnDelay）
		void RequestRespawn(AController* Controller, float Delay);

		// Player Start Tag が RoomTag の PlayerStart（チェックポイント）を今のチェックポイントにして、そこにリスポーンする
		bool WarpToRoom(AController* Controller, FName RoomTag);

		// 今のチェックポイント。リスポーンするときの場所。nullptr なら最初の PlayerStart
		APlayerStart* GetCurrentCheckpoint() const;
		void SetCurrentCheckpoint(APlayerStart* Checkpoint);
		// [Claude] ここまで

protected:
	// [Claude] 最初に出てくる場所を選ぶ。標準ではすべての PlayerStart（チェックポイントも含む）からランダムに選ぶので、
	// 今のチェックポイントがあればそこを、なければチェックポイントではない普通の PlayerStart を返す
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private: 
	APlayerController* PlayerController;

	// [Claude] 今のチェックポイント（BallCheckpoint が鉄球が入ったときに設定する）
	TWeakObjectPtr<APlayerStart> CurrentCheckpoint;

	// [Claude] RequestRespawn のタイマー
	FTimerHandle RespawnTimer;
};
