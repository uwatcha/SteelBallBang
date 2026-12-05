// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 板の形のバンパー。表の面（矢印の向き = アクターの前方向 +X）に当たったときだけ鉄球を弾く。
// 裏・側面に当たったときはただの壁。弾く速さ・クールダウンは BallBumper と同じくデータアセットで調整する。

#pragma once

#include "CoreMinimal.h"
#include "BallBumper.h"
#include "BallPlateBumper.generated.h"

class UArrowComponent;

// 板のバンパーの三角の模様で、隣り合う面の周期をどうするか
UENUM(BlueprintType)
enum class EPlateBumperPatternMatch : uint8
{
	// 横幅の面で決めた周期をほかの面にも使い、面の境目で三角の先どうしがそろう
	MatchAdjacent UMETA(DisplayName="隣の面と合わせる"),
	// 面ごとに、その面の長さに一番合う周期にする
	Independent UMETA(DisplayName="面ごとに決める"),
};

UCLASS(PrioritizeCategories=("Bumper"))
class BALLCONTROLLER_API ABallPlateBumper : public ABallBumper
{
	GENERATED_BODY()

public:
	ABallPlateBumper();

#if WITH_EDITOR
	// 円柱用の Diameter と、円柱の見た目の項目は使わないので灰色にする
	virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif

protected:
	// 板の横幅 (cm)。アクターの Y 方向
	UPROPERTY(EditAnywhere, Category="Bumper|Plate", meta=(ClampMin="1.0"))
	float Width = 300.f;

	// 板の厚さ (cm)。アクターの X 方向（表の面は +X 側）
	UPROPERTY(EditAnywhere, Category="Bumper|Plate", meta=(ClampMin="1.0"))
	float Thickness = 20.f;

	// true: 表の面の向きから上下の成分を除いた水平な向きに弾き、鉄球の上下の速さは残す（円柱のバンパーと同じ）
	// false: 板を傾けたとき、その傾いた表の面の向きそのままに弾く
	UPROPERTY(EditAnywhere, Category="Bumper|Plate")
	bool bHorizontalOnly = true;

	// true: 面に沿った向きの速さ（横すべり）は残し、面の向きの速さだけ弾く速さに置き換える
	// false: 面に沿った速さも消し、まっすぐ面の向きに弾く
	UPROPERTY(EditAnywhere, Category="Bumper|Plate")
	bool bKeepSpeedAlongFace = false;

	// ゲーム中も表の面の向きの矢印を表示する
	UPROPERTY(EditAnywhere, Category="Bumper|Plate")
	bool bShowArrowInGame = false;

	// 表の面の金属の板の厚さ (cm)。横から見ても金属だとわかる厚さにする
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook", ClampMin="1.0", ForceUnits="cm"))
	float MetalPlateThickness = 8.f;

	// 金属の板を、板の縁からどれだけ内側に収めるか (cm)。まわりに本体のピンクの縁が見える
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float MetalPlateInset = 6.f;

	// 表の金属の板を台形にする斜めの幅 (cm)。表の面が上下左右ともこの幅だけ小さくなる。
	// 板の厚さ（Metal Plate Thickness）と同じで 45度。0 なら Metal Bevel の小さな面取りだけ
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float MetalPlateSlant = 8.f;

	// 本体の各面（裏・上・左右）に三角の模様を入れる。三角は底辺と先端が面の両端に届き、隣の三角と交互に並ぶ
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook"))
	bool bFacePattern = true;

	// 三角の周期 (cm) の目安。面の端で三角が途切れないよう、面ごとに一番近い「面の長さ ÷ 整数」に自動で合わせる
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook && bFacePattern", ClampMin="2.0", ForceUnits="cm"))
	float PatternPeriod = 60.f;

	// 隣り合う面の三角の周期を合わせるか
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Plate", meta=(EditCondition="bUseLook && bFacePattern"))
	EPlateBumperPatternMatch PatternMatch = EPlateBumperPatternMatch::MatchAdjacent;

	// 表の面の向きを示す矢印
	UPROPERTY(VisibleAnywhere, Category="Bumper")
	TObjectPtr<UArrowComponent> FaceArrow;

	virtual void UpdateMeshShape() override;
	virtual bool ComputeBounceVelocity(UPrimitiveComponent* OtherComp, const FHitResult& Hit, FVector& OutVelocity) const override;
	virtual void BuildLookMeshes(TArray<FBumperLookMesh>& Sections) const override;
};
