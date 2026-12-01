// Author: Claude（Interp To Movement に「軌道上の開始位置」と「ここを通ったら始動」「復活で元に戻す」を足したもの）
#pragma once

#include "CoreMinimal.h"
#include "Components/InterpToMovementComponent.h"
#include "BallInterpToMovementComponent.generated.h"

class AController;

/**
 * 標準の Interp To Movement と同じ使い方で、次の機能を足したもの（バンパー・移動床など、何に付けてもよい）。
 * - プレイ開始時の位置と向きを軌道の途中にずらす（軌道の基準は置いた位置のまま）
 * - Start Trigger を指定すると、鉄球がそのトリガーに入るまで止まっている
 * - 鉄球が復活したら、開始時の状態に戻す
 */
UCLASS(ClassGroup = Movement, meta = (BlueprintSpawnableComponent))
class BALLCONTROLLER_API UBallInterpToMovementComponent : public UInterpToMovementComponent
{
	GENERATED_BODY()

public:
	/** 軌道上の開始位置。0 = 最初の点、1 = 最後の点。軌道全体の長さに対する割合（0.5 = 道のりの真ん中）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Control", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float StartPosition = 0.f;

	/** オンなら、最初の点へ戻る向きから動き始める（Ping Pong 用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Control")
	bool bStartReversed = false;

	/** 鉄球がこのアクター（標準の Trigger Box など、当たり判定のあるもの）に入ったら動き出す。空なら最初から動く。 */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Trigger")
	TObjectPtr<AActor> StartTrigger;

	/** Start Trigger が空のとき、このタグを持つアクターをトリガーにする（参照が消えたとき用の予備。None = 使わない）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	FName StartTriggerTag = NAME_None;

	/** トリガーに入ってから動き出すまでの秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 0.f;

	/** 鉄球が復活したら、開始時の状態（位置・向き。トリガーがあれば止まった状態）に戻す。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	bool bResetOnRespawn = true;

	/** StartPosition / bStartReversed の位置と向きにし、Duration の変更も反映する。BeginPlay で自動で呼ばれる。プレイ中に値を変えたらこれを呼ぶ。 */
	UFUNCTION(BlueprintCallable, Category = "Control")
	void ApplyStartPosition();

	/** 開始時の状態に戻す（トリガーがあれば止めて、もう一度トリガーを待つ）。復活時に自動で呼ばれる。 */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	void ResetToStart();

	/** 今すぐ動き出す（トリガーを待たない）。 */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	void StartMoving();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void HandlePlayerRespawned(AController* Controller);

	/** トリガー待ちの間 true。 */
	bool bWaitingForTrigger = false;

	TWeakObjectPtr<AActor> ResolvedTrigger;
	FTimerHandle StartDelayTimer;
	FDelegateHandle RespawnHandle;
};
