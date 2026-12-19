// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）。鉄球の BP（BP_SteelBallPawn）に付けるコンポーネント。
// キーを押している間、接地中なら鉄球の今の進行方向に加速し続ける（止まりかけのときはカメラの前方向）。
// カーソルの操作（Pawn の Move）はそのまま効くが、加速のほうが強いので急には曲がれない。
// 押している間は速度の上限を MaxSpeed × SBMaxSpeedRate に上げる（坂の部屋の下る速さの上限にも効く）。
// 条件を満たすと「突進中」になり、レンガの壁（ABallBrickWall）を壊せる（突進中は鉄球の Breakable チャンネルへの反応を Overlap にしてすり抜ける。12/3）。突進の閾値は鉄球側（DataAsset）が持つ（12/2）。
// 調整値は全て DataAsset（Ability|SpeedBooster）で設定する。取得の確認と入力は親クラス UBallAbilityComponent が行う。

#pragma once

#include "CoreMinimal.h"
#include "BallAbilityComponent.h"
#include "SpeedBoosterComponent.generated.h"

class UMyPrimaryDataAsset;
class ASteelBallPawn;
class UAudioComponent; // [Claude 12/6]

// 突進中になった（true）・突進が終わった（false）ときのイベント
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRammingChanged, bool, bIsRamming);

UCLASS(ClassGroup=(Ability), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("SpeedBooster", "Ability"))
class STEELBALLBANG_API USpeedBoosterComponent : public UBallAbilityComponent
{
	GENERATED_BODY()

public:
	USpeedBoosterComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 今、レンガの壁を壊せる状態（突進中）か。DataAsset の SBRamActiveTime / SBRamSpeed で判定する。
	// レンガの壁は、手前の判定に鉄球が触れた瞬間にこれを呼ぶ
	UFUNCTION(BlueprintPure, Category="SpeedBooster")
	bool CanBreakWall() const;

	// 突進中か（On Ramming Changed で最後に知らせた状態）
	UFUNCTION(BlueprintPure, Category="SpeedBooster")
	bool IsRamming() const { return bIsRamming; }

	// 突進までの進み具合（0〜1）。押していなければ 0、突進中なら 1。秒数と速さの条件のうち、遅れているほうで決まる。
	// エフェクト（SpeedBoosterFXComponent）のチャージの強さに使う
	UFUNCTION(BlueprintPure, Category="SpeedBooster")
	float GetRamProgress() const;

	// 調整値のデータアセット（エフェクトの SpeedBoosterFXComponent も使う）
	UMyPrimaryDataAsset* GetTuningData() const { return TuningData; }

	// SB を押し続けている秒数（離すと 0）
	float GetActiveTime() const { return ActiveTime; }

	// 物理の計算の前（このフレームのはじめ）の鉄球の速度。壁にぶつかって速さが落ちたときに、元の速さに戻すために使う
	FVector GetVelocityBeforePhysics() const { return VelocityBeforePhysics; }

	// 押し続けた秒数を 0 に戻し、突進を終わらせる（押したままなら、また 0 から数え直す）。ダンパー（ABallDamper）が呼ぶ
	void ResetActiveTime();

	// 突進中になった・終わったときに1回だけ呼ばれる。効果音やエフェクトをここにつなぐ
	UPROPERTY(BlueprintAssignable, Category="SpeedBooster")
	FOnRammingChanged OnRammingChanged;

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
	// SB を押し続けている秒数
	float ActiveTime = 0.f;
	bool bIsRamming = false;
	FVector VelocityBeforePhysics = FVector::ZeroVector;

	// [Claude 12/6] チャージ中の音（DataAsset の SBChargeSound があるときだけ作る）
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeAudio;
	// チャージ中の音をフェードアウトして止める
	void StopChargeSound();
	void SetRamming(bool bNewRamming);
	// 突進中かに合わせて、鉄球の Breakable（レンガの壁）への反応を Overlap / Block に切り替える
	void ApplyRamCollision();

	ASteelBallPawn* GetBall() const;
	// 加速する向き（水平の単位ベクトル）。進行方向、止まりかけならカメラの前方向
	FVector GetBoostDirection(const ASteelBallPawn* Ball, const FVector& Velocity) const;
};
