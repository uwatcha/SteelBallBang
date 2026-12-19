// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// [12/19] 小さい⚡（稲妻の形の板）を、パチッと出しては消すエフェクト。
// MF 発動中の鉄球（MagneticForceComponent）と、磁石レール（BallMagnetRail）が BeginPlay で作って使う。
// ⚡は ProceduralMeshComponent で、いつもカメラの方を向いた平らな板として毎フレーム作る（頂点は保存しない Transient）。
// マテリアルは MF の雷と同じ M_MagneticField（Unlit・半透明なので、ライトや影の影響を受けず、影も落とさない）。
// どこから・どの向きに出すかは使う側が UpdateSparks に渡す関数で決める。⚡の長い向きは、その「外向き」にそろえる。
// 調整値は DataAsset の FBallSparkSettings（MFSpark / RailSpark）を毎フレーム読むので、プレイ中に変えてもすぐ反映される。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Materials/MaterialInterface.h"
#include "BallSparkComponent.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

// ⚡のエフェクトの調整値（DataAsset に置く）
USTRUCT(BlueprintType)
struct FBallSparkSettings
{
	GENERATED_BODY()

	FBallSparkSettings() = default;
	FBallSparkSettings(float InInterval, float InStartDistance, float InTravelDistance, float InAngleRandom = 0.f)
		: Interval(InInterval), StartDistance(InStartDistance), TravelDistance(InTravelDistance), AngleRandom(InAngleRandom) {}

	// ⚡を出す
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bEnabled = true;

	// 出す間隔 (秒)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.005", UIMax="1.0", Units="s"))
	float Interval = 0.08f;

	// 間隔のばらつき (0〜1)。0.5 なら Interval の 50%〜150% の間でランダム
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
	float IntervalRandomness = 0.5f;

	// 1回に出す数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="16"))
	int32 CountPerSpawn = 1;

	// 1つの⚡が見えている時間 (秒)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01", UIMax="1.0", Units="s"))
	float Lifetime = 0.12f;

	// 見えている時間のばらつき (0〜1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
	float LifetimeRandomness = 0.3f;

	// ⚡の長さ (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1", UIMax="100", Units="cm"))
	float Size = 20.f;

	// 長さのばらつき (0〜1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
	float SizeRandomness = 0.3f;

	// ⚡の太さの倍率（1 で標準の形）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.05", UIMax="3.0"))
	float WidthScale = 1.f;

	// 出る位置の距離 (cm)。鉄球は球の中心から、レールは管の表面（カメラから見た管の縁）から
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(UIMin="0", UIMax="300", Units="cm"))
	float StartDistance = 60.f;

	// 出る位置の距離のばらつき (cm)。StartDistance に 0〜この値を足す
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", UIMax="100", Units="cm"))
	float StartDistanceRandom = 10.f;

	// 見えている間に外へ進む距離 (cm)。0 でその場に止まる
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(UIMin="0", UIMax="200", Units="cm"))
	float TravelDistance = 20.f;

	// [12/19] 出る向きを、カメラから見てこの角度 (度) までランダムに傾ける（±）。0 で外向きのまま
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float AngleRandom = 0.f;

	// オン: ⚡のとがった先を外に向ける。オフ: 内（鉄球の中心・レール）に向ける
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bPointOutward = true;

	// ⚡のマテリアル（"Color" と "Opacity" のパラメータを持つ Unlit のもの）。地面などにめり込まずに見せるには、
	// マテリアルの Disable Depth Test をオンにする。空なら M_MagneticField（めり込むと隠れる）
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UMaterialInterface> Material;

	// 色（マテリアルの "Color" パラメータに渡す）
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FLinearColor Color = FLinearColor::White;

	// 不透明度（マテリアルの "Opacity" パラメータに渡す）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
	float Opacity = 1.f;

	// 同時に出せる最大の数（これ以上は出さない）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="512"))
	int32 MaxSparks = 64;
};

UCLASS(ClassGroup=(Effects))
class STEELBALLBANG_API UBallSparkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallSparkComponent();

	// ⚡のマテリアル（"Color" と "Opacity" のパラメータを持つ Unlit のもの）。初期値は M_MagneticField
	UPROPERTY(EditAnywhere, Category="Spark")
	TObjectPtr<UMaterialInterface> Material;

	// 出す場所を決める関数。カメラの位置を受け取り、⚡の起点 OutOrigin と外向き OutDir（長さ1）を返す。false なら今回は出さない
	using FMakeSpawn = TFunctionRef<bool(const FVector& CameraLocation, FVector& OutOrigin, FVector& OutDir)>;

	// 毎フレーム呼ぶ。bEmit が true の間、Settings の間隔で⚡を足す。出ている⚡は bEmit に関係なく寿命まで残る。
	// Anchor: ⚡はこの点からの相対位置で動く（鉄球は球の位置を渡して一緒に動かす。レールは原点を渡す）
	void UpdateSparks(float DeltaTime, const FBallSparkSettings& Settings, bool bEmit, const FVector& Anchor, FMakeSpawn MakeSpawn);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FSpark
	{
		FVector Offset;   // 起点の Anchor からの位置
		FVector Dir;      // 外向き
		float Start = 0.f; // 起点から外へずらす距離
		float Age = 0.f;
		float Life = 0.1f;
		float Size = 20.f;
	};
	TArray<FSpark> Sparks;
	float SpawnTimer = 0.f;
	FRandomStream Random;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MID;

	void EnsureMesh();
	void UpdateMaterial(const FBallSparkSettings& Settings);
};
