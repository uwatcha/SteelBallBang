// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 床に貼る白黒のスタートライン（市松模様のデカール）。
// 長さ・幅・1マスの大きさ (cm) を決めると、マス数を自動で計算して、マスがいつも正方形になるようにする。
// スケールで引き伸ばしても、マスは正方形のまま数が増える（マテリアルは M_CheckerDecal を使う）。
// アクターの X = ラインの長さ方向、Y = 幅方向。アクターの位置から下（-Z）へ投影する。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallStartLine.generated.h"

class UDecalComponent;
class UMaterialInterface;

UCLASS(PrioritizeCategories=("StartLine"))
class BALLCONTROLLER_API ABallStartLine : public AActor
{
	GENERATED_BODY()

public:
	ABallStartLine();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	UPROPERTY(VisibleAnywhere, Category="StartLine")
	TObjectPtr<UDecalComponent> Decal;

	// ===== 大きさ =====

	// ラインの長さ (cm)（アクターの X 方向）。スケール X を掛けた長さで、マス数を決める
	UPROPERTY(EditAnywhere, Category="StartLine", meta=(ClampMin="1.0", Units="cm"))
	float Length = 400.f;

	// ラインの幅 (cm)（アクターの Y 方向）。スケール Y を掛けた幅で、マス数を決める
	UPROPERTY(EditAnywhere, Category="StartLine", meta=(ClampMin="1.0", Units="cm"))
	float Width = 50.f;

	// 1マスの大きさ (cm)。マスはいつも正方形
	UPROPERTY(EditAnywhere, Category="StartLine", meta=(ClampMin="1.0", Units="cm"))
	float SquareSize = 25.f;

	// ON: 長さ・幅を1マスの整数倍に丸める（端のマスが欠けない）。
	// OFF: 長さ・幅はそのまま、端のマスが途中で切れる
	UPROPERTY(EditAnywhere, Category="StartLine")
	bool bSnapToWholeSquares = true;

	// 投影の深さ (cm)。アクターの位置から上下にこの半分ずつ。床が少し凸凹でも映るように
	UPROPERTY(EditAnywhere, Category="StartLine", meta=(ClampMin="1.0", Units="cm"))
	float ProjectionDepth = 32.f;

	// 計算されたマス数（長さ方向・幅方向）。確認用
	UPROPERTY(VisibleAnywhere, Category="StartLine")
	float Columns = 0.f;

	UPROPERTY(VisibleAnywhere, Category="StartLine")
	float Rows = 0.f;

	// ===== 見た目 =====

	// 市松模様のデカール用マテリアル（パラメータ Columns・Rows・ColorA・ColorB・Opacity・Roughness を持つもの）
	UPROPERTY(EditAnywhere, Category="StartLine|Look")
	TObjectPtr<UMaterialInterface> CheckerMaterial;

	UPROPERTY(EditAnywhere, Category="StartLine|Look")
	FLinearColor ColorA = FLinearColor::Black;

	UPROPERTY(EditAnywhere, Category="StartLine|Look")
	FLinearColor ColorB = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category="StartLine|Look", meta=(ClampMin="0.0", ClampMax="1.0"))
	float Opacity = 1.f;

	UPROPERTY(EditAnywhere, Category="StartLine|Look", meta=(ClampMin="0.0", ClampMax="1.0"))
	float Roughness = 0.8f;
};
