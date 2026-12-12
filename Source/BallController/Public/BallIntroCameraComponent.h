// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゲーム開始の落下演出用。鉄球の BP（BP_SteelBallPawn）に付ける。
// 開始時にカメラ（SpringArm）を真下に向け、Duration 秒かけて元の（BP で決めた）角度へなめらかに戻す。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BallIntroCameraComponent.generated.h"

class USpringArmComponent;

UCLASS(ClassGroup=(Camera), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("IntroCamera"))
class BALLCONTROLLER_API UBallIntroCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallIntroCameraComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	// オフにすると何もしない
	UPROPERTY(EditAnywhere, Category="IntroCamera")
	bool bEnabled = true;

	// [Claude 12/12] タイトルの Continue で始めたときも演出するか。オフなら、初めから BP で決めた斜め見下ろしの角度
	UPROPERTY(EditAnywhere, Category="IntroCamera")
	bool bPlayOnContinue = false;

	// 開始時のカメラの縦の角度（度）。-90 で真下
	UPROPERTY(EditAnywhere, Category="IntroCamera", meta=(ClampMin="-90", ClampMax="90", Units="deg"))
	float StartPitch = -90.f;

	// 真下を向いたまま待つ秒数
	UPROPERTY(EditAnywhere, Category="IntroCamera", meta=(ClampMin="0", Units="s"))
	float HoldTime = 0.5f;

	// 元の角度に戻るまでの秒数（速度の調整。短いほど速く戻る）
	UPROPERTY(EditAnywhere, Category="IntroCamera", meta=(ClampMin="0.01", Units="s"))
	float ReturnTime = 2.f;

	// 1 で一定の速さ。大きいほど、戻り始めが速く終わりぎわがゆっくりになる
	UPROPERTY(EditAnywhere, Category="IntroCamera", meta=(ClampMin="1", ClampMax="5"))
	float EaseExponent = 2.f;

	// レベルが始まってからこの秒数を過ぎてスポーンしたとき（リスポーン）は演出しない
	UPROPERTY(EditAnywhere, Category="IntroCamera", meta=(ClampMin="0", Units="s"))
	float OnlyWithinSecondsFromLevelStart = 1.f;

	void ApplyPitch(float Pitch);

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> SpringArm;

	bool bInitialized = false;
	float TargetPitch = 0.f;
	float Elapsed = 0.f;
};
