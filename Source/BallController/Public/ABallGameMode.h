// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照）
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ABallGameMode.generated.h"

class APlayerStart;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnPawnDied, AController*);
// [Claude] 鉄球が復活した（チェックポイントで出し直した）ときの通知。死んだら元に戻したいギミックが受け取る
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPlayerRespawned, AController*);

UCLASS()
class BALLCONTROLLER_API ABallGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
	public:
		ABallGameMode();

		// [Claude] 毎フレーム、鉄球がどの BallRoom の生存範囲にもいなければ死なせ、果てのない落下死の判定より下なら最初の部屋で復活させる
		virtual void Tick(float DeltaSeconds) override;
		bool RespawnPlayer(AController* Controller);
		// [Claude] 鉄球が死んだとき（RequestRespawn の時点）に通知する
		FOnPawnDied OnPawnDied;
		// [Claude] 鉄球が復活したときに通知する（崩れる床などを元に戻すときに使う）
		FOnPlayerRespawned OnPlayerRespawned;

		// [Claude] ここから
		// Delay 秒たったら RespawnPlayer する。鉄球が落ちて死んだときに呼ぶ（秒数は鉄球の DataAsset の RespawnDelay）
		void RequestRespawn(AController* Controller, float Delay);

		// Player Start Tag が RoomTag の PlayerStart（チェックポイント）を今のチェックポイントにして、そこにリスポーンする
		bool WarpToRoom(AController* Controller, FName RoomTag);

		// 今のチェックポイント。リスポーンするときの場所。nullptr なら最初の PlayerStart
		APlayerStart* GetCurrentCheckpoint() const;
		void SetCurrentCheckpoint(APlayerStart* Checkpoint);

		// WorldLocation が、どれかの BallRoom の生存範囲の中にあるか（鉄球のほか、鉄箱が穴に落ちたかの判定にも使う）。
		// BallRoom が1つもないレベルでは常に true
		bool IsInsideAnySafeZone(const FVector& WorldLocation) const;
		// [Claude] ここまで

protected:
	// [Claude] 最初に出てくる場所を選ぶ。標準ではすべての PlayerStart（チェックポイントも含む）からランダムに選ぶので、
	// 今のチェックポイントがあればそこを、なければチェックポイントではない普通の PlayerStart を返す
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private: 
	// [Claude] 今のチェックポイント（BallCheckpoint が鉄球が入ったときに設定する）
	TWeakObjectPtr<APlayerStart> CurrentCheckpoint;

	// [Claude] レベルの一番低い BallRoom の床の下面の高さ。最初の Tick で一度だけ求める（部屋はゲーム中に動かない）
	bool bHasLowestRoomZ = false;
	float LowestRoomZ = 0.f;

	// [Claude] 鉄球の生存範囲と、果てのない落下死の判定を調べる
	void CheckBallOutOfBounds();

	// [Claude] RequestRespawn のタイマー
	FTimerHandle RespawnTimer;
};
