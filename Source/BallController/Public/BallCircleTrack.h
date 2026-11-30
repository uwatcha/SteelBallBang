// Author: Claude（円軌道レール。登録したActor（バンパー等）を、ワールドに置いた円の上で等間隔に回し続ける）
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallCircleTrack.generated.h"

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

	/** エディタ上で円を線で表示する（プレイ中は表示しない）。 */
	UPROPERTY(EditAnywhere, Category = "CircleTrack|Editor")
	bool bShowPathInEditor = true;

	UPROPERTY(EditAnywhere, Category = "CircleTrack|Editor", meta = (EditCondition = "bShowPathInEditor"))
	FColor PathColor = FColor::Cyan;

	UFUNCTION(BlueprintCallable, Category = "CircleTrack")
	void StartMoving() { bMoving = true; }

	UFUNCTION(BlueprintCallable, Category = "CircleTrack")
	void StopMoving() { bMoving = false; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override;

private:
	void GatherMovers(TArray<AActor*>& Out) const;
	void PlaceMovers(const TArray<AActor*>& InMovers);
	FVector GetPointOnCircle(float AngleDeg) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> ActiveMovers;

	float ElapsedAngle = 0.f;
	bool bMoving = false;
};
