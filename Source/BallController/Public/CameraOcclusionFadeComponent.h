// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// カメラと鉄球の間にある壁などを、鉄球の周りだけ透かすためのコンポーネント。鉄球の BP（BP_SteelBallPawn）に付ける。
// SpringArm の当たり判定（Do Collision Test）を切ってカメラの距離を変えないようにし、
// 毎フレーム Material Parameter Collection（MPC）に鉄球の位置・透かす半径・不透明度を書き込む。
// 実際に透かすのはマテリアル側（MPC を読んで、カメラ→鉄球の線の近くで鉄球より手前のピクセルだけ網点で抜く）。
// 調整値は DataAsset（Camera|Occlusion）で設定する。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CameraOcclusionFadeComponent.generated.h"

class UMyPrimaryDataAsset;
class UMaterialParameterCollection;

UCLASS(ClassGroup=(Camera), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("CameraOcclusion"))
class BALLCONTROLLER_API UCameraOcclusionFadeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCameraOcclusionFadeComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 調整値を読むデータアセット（鉄球と同じ MyPrimaryDataAsset を入れる）
	UPROPERTY(EditAnywhere, Category="CameraOcclusion")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// 値を書き込む Material Parameter Collection。次のパラメータを持たせる:
	//   Vector: BallPosition / Scalar: HoleRadius, HoleSoftness, HoleOpacity, HoleMinHeight
	//   Vector: HoleParams (R=HoleRadius, G=HoleSoftness, B=HoleOpacity, A=HoleMinHeight。マテリアル関数 MF_CameraOcclusion はこちらを読む)
	// 初期値は /Game/Materials/MPC_CameraOcclusion
	UPROPERTY(EditAnywhere, Category="CameraOcclusion")
	TObjectPtr<UMaterialParameterCollection> OcclusionCollection;

private:
	// 透かさない状態（不透明度 1）を書き込む
	void WriteDisabled() const;
};
