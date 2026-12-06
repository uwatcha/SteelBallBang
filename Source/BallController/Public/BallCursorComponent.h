// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゲーム専用のマウスカーソル。PlayerController（BP_CursorController）に付けて使う。
// - OS のカーソルを隠し、矢印の画像を「レティクルの中心 → カーソル」の向きに回して描く
// - 矢印の凹んだ点（基準点）がレティクルの外周円より外に出ないようにする（OS のカーソル位置も円の上に戻す）
// - カーソルが Damping の中心点にある間は、同じ色の円に差し替える
// - 形（矢印の4点・円）は C++ で直接描くので、色・枠線の太さ・形を詳細パネルから調整できる（画像を使う方式も残している）
// - 鉄球がリスポーンしたら、マウスカーソルを画面の中央（レティクルの中心点）に戻す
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
	// 描く内容を更新する。InCursorViewport はゲーム画面（ビューポート）の左上からの位置（DPI で割った UMG の単位）
	void SetCursorState(bool bInVisible, const FVector2D& InCursorViewport, float InAngleDeg, bool bInCircle);
	// 画像・色・大きさを設定する
	// InArrowAnchor は、矢印の中でカーソル位置に合わせる点（0〜1）
	void SetLook(UTexture2D* InArrow, UTexture2D* InCircle, const FLinearColor& InColor, float InArrowSize, float InCircleSize, const FVector2D& InArrowPivot, const FVector2D& InArrowAnchor);
	// 形を描く方式の設定。bInDrawShape が false なら画像を使う
	void SetShape(bool bInDrawShape, const FLinearColor& InOutlineColor, float InOutlineWidth,
		const FVector2D& InTip, const FVector2D& InLeftWing, const FVector2D& InRightWing, int32 InCircleSegments);

	// 形を描けるか、画像が設定されているか
	bool HasLook() const { return bDrawShape || ArrowBrush.GetResourceObject() != nullptr; }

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
	FVector2D ArrowAnchor = FVector2D(0.5, 0.055);

	bool bDrawShape = true;
	FLinearColor OutlineColor = FLinearColor::Black;
	float OutlineWidth = 2.f;
	FVector2D ArrowTip = FVector2D(0.5, 0.055);
	FVector2D ArrowLeftWing = FVector2D(0.15, 0.92);
	FVector2D ArrowRightWing = FVector2D(0.85, 0.92);
	int32 CircleSegments = 48;

	// 塗りを描く（形の方式）。Points はウィジェットのローカル座標、Triangles は三角形ごとの Points の番号
	void PaintFill(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FLinearColor& InColor,
		const TArray<FVector2f>& Points, const TArray<int32>& Triangles) const;
	// 閉じた多角形の枠線を描く（形の方式）
	void PaintOutline(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FLinearColor& InColor,
		const TArray<FVector2f>& Points) const;

	bool bVisibleCursor = false;
	FVector2D CursorViewport = FVector2D::ZeroVector;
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

	// true にすると、ゲームのカーソル（矢印と円）を消し、OS のカーソルも出さない。ゴールに入ったときに BallGoal から呼ぶ
	void SetCursorHidden(bool bInHidden) { bForceHidden = bInHidden; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ====== 見た目 ======

	// オン: 矢印と円を C++ で直接描く（下の Cursor|Shape で形・枠線を調整できる）。オフ: Arrow Texture / Circle Texture の画像を使う
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	bool bDrawShape = true;

	// 矢印の画像（Draw Shape がオフのとき）。先端が「上」を向いた画像にする（向きが違うときは Arrow Angle Offset で直す）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(EditCondition="!bDrawShape"))
	TObjectPtr<UTexture2D> ArrowTexture;

	// Damping の中心点にあるときに出す円の画像（Draw Shape がオフのとき）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(EditCondition="!bDrawShape"))
	TObjectPtr<UTexture2D> CircleTexture;

	// カーソルの塗りの色（矢印と円で共通）。画像の方式では、画像の白い部分にこの色が掛かる
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	FLinearColor CursorColor = FLinearColor::White;

	// 矢印の大きさ（画面の単位。1080p の画面で px）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(ClampMin="1"))
	float ArrowSize = 40.f;

	// 円の大きさ（画面の単位。1080p の画面で px）
	UPROPERTY(EditAnywhere, Category="Cursor|Look", meta=(ClampMin="1"))
	float CircleSize = 24.f;

	// 矢印の中で、基準点（凹んだ点）の位置。0〜1（Arrow Size の四角の左上が 0,0、先端は上向き）。外周円に収めるのはこの点
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	FVector2D ArrowPivot = FVector2D(0.5, 0.6875);

	// オン: 矢印の先端（Arrow Tip）を OS のカーソルの位置に合わせる。オフ: 凹んだ点（Arrow Pivot）を合わせる
	UPROPERTY(EditAnywhere, Category="Cursor|Look")
	bool bAlignTipToMouse = true;

	// ====== 形（Draw Shape がオンのとき） ======

	// 枠線の色
	UPROPERTY(EditAnywhere, Category="Cursor|Shape", meta=(EditCondition="bDrawShape"))
	FLinearColor OutlineColor = FLinearColor::Black;

	// 枠線の太さ（画面の単位。0 で枠線なし）
	UPROPERTY(EditAnywhere, Category="Cursor|Shape", meta=(EditCondition="bDrawShape", ClampMin="0"))
	float OutlineWidth = 2.f;

	// 矢印の先端の位置。0〜1（Arrow Size の四角の左上が 0,0。先端は上向きに描く）。Align Tip To Mouse がオンなら、画像の方式でもこの点をカーソルに合わせる
	UPROPERTY(EditAnywhere, Category="Cursor|Shape")
	FVector2D ArrowTip = FVector2D(0.5, 0.055);

	// 矢印の左の羽の先の位置。0〜1
	UPROPERTY(EditAnywhere, Category="Cursor|Shape", meta=(EditCondition="bDrawShape"))
	FVector2D ArrowLeftWing = FVector2D(0.15, 0.92);

	// 矢印の右の羽の先の位置。0〜1
	UPROPERTY(EditAnywhere, Category="Cursor|Shape", meta=(EditCondition="bDrawShape"))
	FVector2D ArrowRightWing = FVector2D(0.85, 0.92);

	// 円をなめらかにするための分割数
	UPROPERTY(EditAnywhere, Category="Cursor|Shape", meta=(EditCondition="bDrawShape", ClampMin="8", ClampMax="128"))
	int32 CircleSegments = 48;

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

	// カーソルがゲームの画面の外に出たとき（ウィンドウの閉じるボタンなどを押すとき）や、画面にフォーカスがないときは、OS のカーソルに戻す
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bShowSystemCursorOutsideViewport = true;

	// 基準点を外周円の内側に収める
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bClampToCircle = true;

	// 外周円の半径に掛ける倍率（1 = 外周円ちょうど）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(EditCondition="bClampToCircle", ClampMin="0.1"))
	float ClampRadiusScale = 1.f;

	// OS のカーソル位置も外周円の上に戻す（オフだと見た目だけ円に収まり、戻すときに遠くまで引き戻す必要がある）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(EditCondition="bClampToCircle"))
	bool bWarpMouseToCircle = true;

	// 画面にカーソル位置の数値を出す（ずれの確認用。sbb.Debug が有効なときだけ）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bShowCursorDebug = false;

	// WBP_Reticle の中で外周円になっているウィジェットの名前（CursorController の Reticle Circle Widget Name と同じ）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	FName ReticleCircleWidgetName = TEXT("Circle");

	// ====== リスポーン ======

	// 鉄球がリスポーンしたら、マウスカーソルを画面の中央（レティクルの中心点 = Force がかからず Damping が効く位置）に戻す。
	// 戻さないと、死ぬ前のカーソル位置（外周円の上なら MaxForce）のまま、復活した瞬間に鉄球が走り出す
	UPROPERTY(EditAnywhere, Category="Cursor|Respawn")
	bool bResetMouseOnRespawn = true;

	// リスポーンしてからカーソルを戻すまでの秒数（0 ならすぐ）
	UPROPERTY(EditAnywhere, Category="Cursor|Respawn", meta=(EditCondition="bResetMouseOnRespawn", ClampMin="0"))
	float ResetMouseDelay = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UBallCursorWidget> CursorWidget;

	FDelegateHandle RespawnedHandle;
	FTimerHandle ResetMouseTimer;

	// ABallGameMode::OnPlayerRespawned から呼ばれる
	void HandlePlayerRespawned(AController* Controller);
	// マウスカーソルを画面の中央に移す（ゲーム画面にフォーカスがあるときだけ）
	void ResetMouseToCenter();

	TWeakObjectPtr<UReticleWidget> Reticle;

	float LastAngleDeg = 0.f;
	bool bCursorHidden = false;
	bool bForceHidden = false;

	UReticleWidget* FindReticle();
	void SetSystemCursorHidden(APlayerController* PC, bool bHidden);
};
