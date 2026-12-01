// Author: Claude（鉄球が入ると、カメラの距離（SpringArm の Target Arm Length）を時間をかけて変える Trigger Box）
#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "BallCameraArmTrigger.generated.h"

class APawn;
class USpringArmComponent;

/**
 * レベルに置く Trigger Box。鉄球が中に入ると、カメラの距離を TargetArmLength へ BlendTime 秒かけて変える。
 * 出たときは（bReturnOnExit なら）入る前の距離へ戻す。
 * 鉄球が復活すると SpringArm ごと作り直されて元の距離に戻るので、リセットの処理は持たない。
 */
UCLASS()
class BALLCONTROLLER_API ABallCameraArmTrigger : public ATriggerBox
{
	GENERATED_BODY()

public:
	ABallCameraArmTrigger();

	/** 中に入ったときのカメラの距離（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CameraArm", meta = (ClampMin = "0", Units = "cm"))
	float TargetArmLength = 2000.f;

	/** 距離を変えるのにかける秒数。0 なら一瞬で変える。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CameraArm", meta = (ClampMin = "0", Units = "s"))
	float BlendTime = 1.f;

	/** 動き方のなめらかさ。1 = 一定の速さ、大きいほど出だしと終わりがゆっくり。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CameraArm", meta = (ClampMin = "1", ClampMax = "8"))
	float EaseExponent = 2.f;

	/** オンなら、出たときに入る前の距離へ戻す。オフなら変えたまま（一方通行の場所用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CameraArm")
	bool bReturnOnExit = true;

	virtual void Tick(float DeltaSeconds) override;

private:
	/** 今見ている鉄球。復活で別の鉄球になったら、状態を最初からにする */
	TWeakObjectPtr<APawn> TrackedPawn;
	bool bPlayerInside = false;
	/** 入ったときの距離。出たときにここへ戻す */
	float LengthAtEnter = 0.f;

	bool bBlending = false;
	float BlendFrom = 0.f;
	float BlendTo = 0.f;
	float BlendElapsed = 0.f;

	/** 今カメラを動かしているトリガー。重なった箱どうしが同じ SpringArm を取り合わないよう、後から始めた方だけが動かす */
	static TWeakObjectPtr<ABallCameraArmTrigger> ActiveBlender;

	USpringArmComponent* GetSpringArm() const;
	void StartBlend(float ToLength);
	void UpdateBlend(float DeltaSeconds);
};
