// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゲーム専用のマウスカーソル。PlayerController（BP_CursorController）に付けて使う。
// - OS のカーソルを隠し、矢印の画像を「レティクルの中心 → カーソル」の向きに回して描く
// - 矢印の凹んだ点（基準点）がレティクルの外周円より外に出ないようにする（OS のカーソル位置も円の上に戻す）
// - カーソルが Damping の中心点にある間は、同じ色の円の画像に差し替える
// User が書いた CursorController / ReticleWidget のコードは変更せず、外から読むだけにしている。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "Styling/SlateBrush.h"
#include "BallCursorComponent.generated.h"

class UReticleWidget;
class UTexture2D;

/// カーソルの画像を描くだけの全画面ウィジェット（WBP は不要）。UBallCursorComponent が作って毎フレーム値を渡す。
UCLASS(NotBlueprintable)
class BALLCONTROLLER_API UBallCursorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 描く内容を更新する。CursorAbs はデスクトップ座標（Slate の Absolute 座標）
	void SetCursorState(bool bInVisible, const FVector2D& InCursorAbs, float InAngleDeg, bool bInCircle);
	// 画像・色・大きさを設定する
	void SetLook(UTexture2D* InArrow, UTexture2D* InCircle, const FLinearColor& InColor, float InArrowSize, float InCircleSize, const FVector2D& InArrowPivot);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateBrush ArrowBrush;
	FSlateBrush CircleBrush;
	FLinearColor Color = FLinearColor::White;
	float ArrowSize = 40.f;
	float CircleSize = 24.f;
	FVector2D ArrowPivot = FVector2D(0.5, 0.6875);

	bool bVisibleCursor = false;
	FVector2D CursorAbs = FVector2D::ZeroVector;
	float AngleDeg = 0.f;
	bool bCircle = false;
};

UCLASS(ClassGroup=(UI), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("Cursor"))
class BALLCONTROLLER_API UBallCursorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallCursorComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ====== 見た目 ======

	// 矢印の画像。先端が「上」を向いた画像にする（向きが違うときは Arrow Angle Offset で直す）
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	TObjectPtr<UTexture2D> ArrowTexture;

	// Damping の中心点にあるときに出す円の画像
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	TObjectPtr<UTexture2D> CircleTexture;

	// カーソルの色。画像の白い部分にこの色が掛かる（矢印と円で共通）
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	FLinearColor CursorColor = FLinearColor::White;

	// 矢印の大きさ（画面の単位。1080p の画面で px）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(ClampMin="1"))
	float ArrowSize = 40.f;

	// 円の大きさ（画面の単位。1080p の画面で px）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(ClampMin="1"))
	float CircleSize = 24.f;

	// 矢印の画像の中で、基準点（凹んだ点）の位置。0〜1（左上が 0,0）。回転の中心にもなる
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	FVector2D ArrowPivot = FVector2D(0.5, 0.6875);

	// 矢印の向きの補正（度）。画像の先端が上向きなら 0
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	float ArrowAngleOffset = 0.f;

	// レティクルの中心からこの距離（px）より近いときは、向きを変えない（中心でくるくる回らないように）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(ClampMin="0"))
	float MinDistanceForAngle = 2.f;

	// 他の UI より手前に出すための ZOrder
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	int32 ZOrder = 100;

	// ====== 動き ======

	// OS のカーソルを隠す
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bHideSystemCursor = true;

	// 基準点を外周円の内側に収める
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bClampToCircle = true;

	// 外周円の半径に掛ける倍率（1 = 外周円ちょうど）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(EditCondition="bClampToCircle", ClampMin="0.1"))
	float ClampRadiusScale = 1.f;

	// OS のカーソル位置も外周円の上に戻す（オフだと見た目だけ円に収まり、戻すときに遠くまで引き戻す必要がある）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(EditCondition="bClampToCircle"))
	bool bWarpMouseToCircle = true;

	// WBP_Reticle の中で外周円になっているウィジェットの名前（CursorController の Reticle Circle Widget Name と同じ）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	FName ReticleCircleWidgetName = TEXT("Circle");

	UPROPERTY(Transient)
	TObjectPtr<UBallCursorWidget> CursorWidget;

	TWeakObjectPtr<UReticleWidget> Reticle;

	float LastAngleDeg = 0.f;
	bool bCursorHidden = false;

	UReticleWidget* FindReticle();
	void SetSystemCursorHidden(APlayerController* PC, bool bHidden);
};
