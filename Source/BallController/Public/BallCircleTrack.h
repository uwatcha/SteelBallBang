// Author: Claude（円軌道レール。登録したActor（バンパー等）を、ワールドに置いた円の上で回し続ける。トリガーで始動・復活で元に戻す）
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallCircleTrack.generated.h"

class AController;

UENUM(BlueprintType)
enum class ECircleTrackSpacing : uint8
{
	EvenlyAround UMETA(DisplayName = "円全体に等間隔"),
	FixedInterval UMETA(DisplayName = "間隔を指定")
};

UCLASS()
class BALLCONTROLLER_API ABallCircleTrack : public AActor
{
	GENERATED_BODY()

public:
	ABallCircleTrack();

	/** 円の半径（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack", meta = (ClampMin = "10", Units = "cm"))
	float Radius = 1000.f;

	/** 回る速さ（度/秒）。マイナスで逆回り。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack")
	float DegreesPerSecond = 30.f;

	/** 1つ目の物体の開始角度（度）。0 = ActorのローカルX+方向。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack")
	float StartAngle = 0.f;

	/** 並べ方。EvenlyAround = 360/個数 度ずつ。FixedInterval = SpacingDegrees ずつ（1つ目が StartAngle）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack")
	ECircleTrackSpacing Spacing = ECircleTrackSpacing::EvenlyAround;

	/** FixedInterval のときの隣同士の間隔（度）。マイナスで逆向きに並ぶ。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack", meta = (EditCondition = "Spacing == ECircleTrackSpacing::FixedInterval", EditConditionHides))
	float SpacingDegrees = 30.f;

	/** 参考表示: FixedInterval の間隔を円周上の長さ（cm）にしたもの。 */
	UFUNCTION(BlueprintPure, Category = "CircleTrack")
	float GetSpacingArcLength() const { return FMath::DegreesToRadians(FMath::Abs(SpacingDegrees)) * Radius; }

	/** 軌道に載せるActor。Spacing に応じて、円全体に等間隔、または SpacingDegrees 度ずつ並ぶ。 */
	UPROPERTY(EditInstanceOnly, Category = "CircleTrack")
	TArray<TObjectPtr<AActor>> Movers;

	/** このタグを持つActorも軌道に載せる（Movers の参照が消えたとき用の予備。None = 使わない）。 */
	UPROPERTY(EditAnywhere, Category = "CircleTrack")
	FName MoverTag = NAME_None;

	/** プレイ開始と同時に回り始める。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CircleTrack")
	bool bAutoStart = true;

	/** 鉄球がこのアクター（標準の Trigger Box など、当たり判定のあるもの）に入ったら回り始める。指定すると Auto Start は無視される。 */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Trigger")
	TObjectPtr<AActor> StartTrigger;

	/** Start Trigger が空のとき、このタグを持つアクターをトリガーにする（参照が消えたとき用の予備。None = 使わない）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	FName StartTriggerTag = NAME_None;

	/** トリガーに入ってから回り始めるまでの秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 0.f;

	/** 鉄球が復活したら、開始時の状態（開始角度。トリガーがあれば止まった状態）に戻す。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	bool bResetOnRespawn = true;

	/** エディタ上で円を線で表示する（プレイ中は表示しない）。 */
	UPROPERTY(EditAnywhere, Category = "CircleTrack|Editor")
	bool bShowPathInEditor = true;

	UPROPERTY(EditAnywhere, Category = "CircleTrack|Editor", meta = (EditCondition = "bShowPathInEditor"))
	FColor PathColor = FColor::Cyan;

	UFUNCTION(BlueprintCallable, Category = "CircleTrack")
	void StartMoving();

	UFUNCTION(BlueprintCallable, Category = "CircleTrack")
	void StopMoving() { bMoving = false; }

	/** 開始時の状態に戻す（トリガーがあれば止めて、もう一度トリガーを待つ）。復活時に自動で呼ばれる。 */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	void ResetToStart();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override;

private:
	void GatherMovers(TArray<AActor*>& Out) const;
	void PlaceMovers(const TArray<AActor*>& InMovers);
	FVector GetPointOnCircle(float AngleDeg) const;
	void HandlePlayerRespawned(AController* Controller);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> ActiveMovers;

	float ElapsedAngle = 0.f;
	bool bMoving = false;

	/** トリガー待ちの間 true。 */
	bool bWaitingForTrigger = false;
	TWeakObjectPtr<AActor> ResolvedTrigger;
	FTimerHandle StartDelayTimer;
	FDelegateHandle RespawnHandle;
};
