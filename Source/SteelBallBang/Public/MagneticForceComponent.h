// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// マグネティックフォース（MF）。鉄球の BP（BP_SteelBall）に付けるコンポーネント。
// キーを押している間だけ有効。射程内の「引き寄せ対象のタグが付いた、物理で動く物」を全てつかみ、球の方へ引っ張る。
// 力は対象にだけかけるので、球の動きは対象の重さの影響を受けない。
// 発動中は射程の大きさの円を雷の線で描き、引っ張っている対象との間にも雷の直線を描く（2026-12-03 に半透明の球から変更）。
// 雷は ProceduralMeshComponent でカメラの方を向いた細い帯として毎フレーム作る。調整値は全て DataAsset（Ability|MagneticForce）で設定する。
// 取得の確認と入力は親クラス UBallAbilityComponent がまとめて行う（2026-11-29 に共通化）。

#pragma once

#include "CoreMinimal.h"
#include "BallAbilityComponent.h"
#include "MagneticForceComponent.generated.h"

class UMyPrimaryDataAsset;
class UPrimitiveComponent;
class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UAudioComponent; // [Claude 12/6]
class UBallSparkComponent; // [Claude 12/19]

UCLASS(ClassGroup=(Ability), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("MagneticForce", "Ability"))
class STEELBALLBANG_API UMagneticForceComponent : public UBallAbilityComponent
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

	// 折れ線を、カメラの方を向いた帯にして頂点と三角形に足す（[Claude 12/6] 金属レール BallMagnetRail も使うので public に移した）
	static void AppendRibbon(const TArray<FVector>& Points, bool bClosed, const FVector& CameraLocation, float Width,
		TArray<FVector>& OutVertices, TArray<int32>& OutTriangles);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 調整値を読むデータアセット（鉄球と同じ MyPrimaryDataAsset を入れる）
	UPROPERTY(EditAnywhere, Category="MagneticForce")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// 雷の線のマテリアル（"Color" ベクトルと "Opacity" スカラーのパラメータを持つ、半透明のもの。M_MagneticField をそのまま使える）
	// 名前は以前の半透明の球のときのまま（BP に設定済みの値を消さないため）
	UPROPERTY(EditAnywhere, Category="MagneticForce|Field", meta=(DisplayName="Lightning Material"))
	TObjectPtr<UMaterialInterface> FieldMaterial;

	// エディタで遊んでいる間、状態を画面に出し、球から対象へ線を描く
	UPROPERTY(EditAnywhere, Category="MagneticForce|Debug")
	bool bShowDebug = true;

private:
	// つかんでいる対象
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Held;

	// 雷の線を描くメッシュ（BeginPlay で作る）。セクション 0 = 芯、1 = 外側の光
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> LightningComponent;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlowMID;

	// [Claude 12/19] 発動中に球の中心から外へ出す小さい⚡（BeginPlay で作る。調整値は DataAsset の MFSpark）
	UPROPERTY(Transient)
	TObjectPtr<UBallSparkComponent> SparkComponent;

	// 雷の折れ目のずれ（線に対する横・縦のずれを -1〜1 で持つ）。一定間隔で作り直す
	TArray<FVector2D> JitterTable;
	float JitterTimer = 0.f;
	FRandomStream Random;

	// キーを離したら、つかんでいた対象を全て手放す
	virtual void OnAbilityCompleted() override;

	// [Claude 12/6] キーを押して発動したとき（発動の音を鳴らす）
	virtual void OnAbilityStarted() override;

	// [Claude 12/6] 発動中に鳴らし続ける音（DataAsset の MFLoopSound があるときだけ作る）
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopAudio;

	// 鉄球の物理の本体（Pawn のルート）
	UPrimitiveComponent* GetBallBody() const;

	// 射程内の対象を探して Held に足す
	void GrabTargetsInRange(const FVector& BallLocation);
	// Held の対象を引っ張る。解除距離より遠い対象は離す
	void PullTargets(UPrimitiveComponent* Ball);
	// 距離から、引っ張る強さの倍率を求める（射程内 / 射程外のカーブ）
	float EvalPullRate(float Distance, float Hold, float Range, float Release) const;

	// 円と直線の雷を作り直す
	void UpdateLightning(const FVector& BallLocation, float DeltaTime);
};
