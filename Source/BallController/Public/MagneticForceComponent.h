// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// マグネティックフォース（MF）。鉄球の BP（BP_SteelBall）に付けるコンポーネント。
// キーを押している間だけ有効。射程内の「引き寄せ対象のタグが付いた、物理で動く物」を全てつかみ、球の方へ引っ張る。
// 力は対象にだけかけるので、球の動きは対象の重さの影響を受けない。
// 発動中は射程の大きさの半透明の球を表示する。調整値は全て DataAsset（Ability|MagneticForce）で設定する。
// 取得の確認と入力は親クラス UBallAbilityComponent がまとめて行う（2026-11-29 に共通化）。

#pragma once

#include "CoreMinimal.h"
#include "BallAbilityComponent.h"
#include "MagneticForceComponent.generated.h"

class UMyPrimaryDataAsset;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS(ClassGroup=(Ability), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("MagneticForce", "Ability"))
class BALLCONTROLLER_API UMagneticForceComponent : public UBallAbilityComponent
{
	GENERATED_BODY()

public:
	UMagneticForceComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 発動中か（キーを押している間 true）
	UFUNCTION(BlueprintPure, Category="MagneticForce")
	bool IsMagnetActive() const { return IsAbilityActive(); }

	// 今つかんでいる対象の数
	UFUNCTION(BlueprintPure, Category="MagneticForce")
	int32 GetHeldCount() const { return Held.Num(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 調整値を読むデータアセット（鉄球と同じ MyPrimaryDataAsset を入れる）
	UPROPERTY(EditAnywhere, Category="MagneticForce")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// 半透明の領域のマテリアル（"Color" ベクトルと "Opacity" スカラーのパラメータを持つ、半透明のもの）
	UPROPERTY(EditAnywhere, Category="MagneticForce|Field")
	TObjectPtr<UMaterialInterface> FieldMaterial;

	// 領域に使うメッシュ（直径 100cm の球。エンジン標準の Sphere）
	UPROPERTY(EditAnywhere, Category="MagneticForce|Field")
	TObjectPtr<UStaticMesh> FieldMesh;

	// エディタで遊んでいる間、状態を画面に出し、球から対象へ線を描く
	UPROPERTY(EditAnywhere, Category="MagneticForce|Debug")
	bool bShowDebug = true;

private:
	// つかんでいる対象
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Held;

	// 半透明の領域（BeginPlay で作る）
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FieldComponent;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FieldMID;

	// キーを離したら、つかんでいた対象を全て手放す
	virtual void OnAbilityCompleted() override;

	// 鉄球の物理の本体（Pawn のルート）
	UPrimitiveComponent* GetBallBody() const;

	// 射程内の対象を探して Held に足す
	void GrabTargetsInRange(const FVector& BallLocation);
	// Held の対象を引っ張る。解除距離より遠い対象は離す
	void PullTargets(UPrimitiveComponent* Ball);
	// 距離から、引っ張る強さの倍率を求める（射程内 / 射程外のカーブ）
	float EvalPullRate(float Distance, float Hold, float Range, float Release) const;

	void UpdateField(const FVector& BallLocation);
};
