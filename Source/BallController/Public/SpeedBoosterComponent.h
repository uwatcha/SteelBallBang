// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）。鉄球の BP（BP_SteelBallPawn）に付けるコンポーネント。
// キーを押している間、接地中なら鉄球の今の進行方向に加速し続ける（止まりかけのときはカメラの前方向）。
// カーソルの操作（Pawn の Move）はそのまま効くが、加速のほうが強いので急には曲がれない。
// 押している間は速度の上限を MaxSpeed × SBMaxSpeedRate に上げる（坂の部屋の下る速さの上限にも効く）。
// 調整値は全て DataAsset（Ability|SpeedBooster）で設定する。取得の確認と入力は親クラス UBallAbilityComponent が行う。

#pragma once

#include "CoreMinimal.h"
#include "BallAbilityComponent.h"
#include "SpeedBoosterComponent.generated.h"

class UMyPrimaryDataAsset;
class ASteelBallPawn;

UCLASS(ClassGroup=(Ability), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("SpeedBooster", "Ability"))
class BALLCONTROLLER_API USpeedBoosterComponent : public UBallAbilityComponent
{
	GENERATED_BODY()

public:
	USpeedBoosterComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnAbilityStarted() override;
	virtual void OnAbilityCompleted() override;

	// 調整値を読むデータアセット（鉄球と同じ MyPrimaryDataAsset を入れる）
	UPROPERTY(EditAnywhere, Category="SpeedBooster")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// エディタで遊んでいる間、状態を画面に出す
	UPROPERTY(EditAnywhere, Category="SpeedBooster|Debug")
	bool bShowDebug = true;

private:
	ASteelBallPawn* GetBall() const;
	// 加速する向き（水平の単位ベクトル）。進行方向、止まりかけならカメラの前方向
	FVector GetBoostDirection(const ASteelBallPawn* Ball, const FVector& Velocity) const;
};
