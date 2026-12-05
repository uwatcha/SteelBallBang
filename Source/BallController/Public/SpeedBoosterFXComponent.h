// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）のエフェクト。鉄球の BP（BP_SteelBallPawn）に、SpeedBoosterComponent と一緒に付けるコンポーネント。
// ・閾値の前（SB を押しているが、まだ突進中でない）: まわりから球に向かって集まる線と、縮む輪で「チャージ」を見せる
// ・閾値を超えた瞬間（突進中になった瞬間）: その場に残る衝撃の輪と、後ろ向きに飛び散るトゲでソニックブームを見せる
// ・突進中: 球の前から後ろへ流れる線で、正面から風を受けているように見せる
// 漫画の集中線・効果線のような白い線を、ProceduralMeshComponent でカメラの方を向いた細い帯として毎フレーム作る（MF の雷と同じやり方）。
// アセットを新しく作らずに済むよう、マテリアルは MF の雷と同じ M_MagneticField（"Color" と "Opacity" のパラメータを持つ半透明）を初期値にしている。
// 調整値は全て DataAsset（MyPrimaryDataAsset の Ability|SpeedBooster|FX）で変えられる（12/5 にコンポーネントから移動）。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpeedBoosterFXComponent.generated.h"

class USpeedBoosterComponent;
class UMyPrimaryDataAsset;
class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;

UCLASS(ClassGroup=(Ability), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("SpeedBoosterFX"))
class BALLCONTROLLER_API USpeedBoosterFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USpeedBoosterFXComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ソニックブームを今すぐ出す（突進中になった瞬間に自動で呼ばれる。BP から試しに呼んでもよい）
	UFUNCTION(BlueprintCallable, Category="SpeedBoosterFX")
	void PlaySonicBoom();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 線のマテリアル（"Color" ベクトルと "Opacity" スカラーのパラメータを持つ半透明のもの）。初期値は M_MagneticField
	UPROPERTY(EditAnywhere, Category="SpeedBoosterFX")
	TObjectPtr<UMaterialInterface> LineMaterial;

	// 調整値を読むデータアセット。空なら、同じアクタの SpeedBoosterComponent の TuningData を使う
	// エフェクトの調整値は全て DataAsset の Ability|SpeedBooster|FX にある
	UPROPERTY(EditAnywhere, Category="SpeedBoosterFX")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

private:
	enum class EFXGroup : uint8 { Charge, Boom, Wind };

	// 1本の線（頭と尾を持つ、太さが変わる帯）
	struct FStreak
	{
		EFXGroup Group = EFXGroup::Charge;
		bool bFollowBall = true;     // true: 球と一緒に動く（Origin を毎フレーム球の位置にする）
		float FollowRate = 0.f;      // bFollowBall が false のとき、球の移動量の何割だけ Origin を動かすか
		FVector Origin = FVector::ZeroVector;
		FVector Offset = FVector::ZeroVector;    // 頭の、Origin からの位置
		FVector Velocity = FVector::ZeroVector;  // Offset が動く速さ
		FVector Dir = FVector::ForwardVector;    // 頭から見た尾と逆の向き（線は頭から -Dir に伸びる）
		float Length = 100.f;
		float Width = 5.f;
		float Age = 0.f;
		float Life = 0.3f;
		float Delay = 0.f;
		// トゲ用: 長さが伸びて、根元が追いかける
		bool bSpike = false;
		// 風用: 進行方向の軸と、軸からの距離（球の前で外へ曲げる）
		float AxisRadius = 0.f;
		float StartAngle = 0.f;  // 風用: 出る位置の、球の先端からの角度（ラジアン）
		FVector Radial = FVector::ZeroVector;
	};

	// 輪
	struct FRing
	{
		EFXGroup Group = EFXGroup::Charge;
		bool bFollowBall = true;
		float FollowRate = 0.f;
		bool bFaceCamera = true;     // true: カメラの方を向いた円。false: Normal に直角な面の円
		FVector Origin = FVector::ZeroVector;
		FVector Normal = FVector::ForwardVector;
		FVector Velocity = FVector::ZeroVector;
		float StartRadius = 100.f;
		float EndRadius = 10.f;
		float Width = 5.f;
		float Age = 0.f;
		float Life = 0.3f;
		float Delay = 0.f;
	};

	TArray<FStreak> Streaks;
	TArray<FRing> Rings;

	UPROPERTY(Transient)
	TObjectPtr<USpeedBoosterComponent> SpeedBooster;

	// 線を描くメッシュ。セクション 0 = チャージ、1 = ソニックブーム、2 = 風
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> MeshComponent;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SectionMIDs;

	FRandomStream Random;
	float ChargeSpawnCarry = 0.f;
	float WindSpawnCarry = 0.f;
	float ChargeRingTimer = 0.f;
	FVector LastMoveDir = FVector::ForwardVector;
	// 前のフレームの球の位置（ソニックブームを球について行かせるため）
	FVector PrevBallLocation = FVector::ZeroVector;
	bool bHasPrevBallLocation = false;

	UFUNCTION()
	void HandleRammingChanged(bool bIsRamming);

	// 調整値のデータアセット（TuningData、空なら SpeedBoosterComponent のもの）
	const UMyPrimaryDataAsset* GetFXData() const;
	UPrimitiveComponent* GetBallBody() const;
	float GetBallRadius() const;
	FVector GetCameraLocation(const FVector& Fallback) const;

	void SpawnChargeLine(float Radius);
	void SpawnWindLine(const FVector& BallLocation, float Radius);
	void UpdateParticles(float DeltaTime, const FVector& BallLocation, float Radius);
	void BuildMesh(const FVector& BallLocation, float Radius);

	// 頭 A（太さ WA）から尾 B（太さ WB）までの、カメラを向いた帯を足す
	static void AppendStroke(const FVector& A, const FVector& B, float WA, float WB, const FVector& CameraLocation,
		TArray<FVector>& OutVertices, TArray<int32>& OutTriangles);
	// 閉じた折れ線を、カメラを向いた一定の太さの帯として足す
	static void AppendLoop(const TArray<FVector>& Points, float Width, const FVector& CameraLocation,
		TArray<FVector>& OutVertices, TArray<int32>& OutTriangles);
};
