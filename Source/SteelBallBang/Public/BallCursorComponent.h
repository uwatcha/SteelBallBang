// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゲーム専用のマウスカーソル。PlayerController（BP_CursorController）に付けて使う。
// - OS のカーソルを隠し、矢印の画像を「レティクルの中心 → カーソル」の向きに回して描く
// - 仮想カーソル: OS のカーソルは動かさず、マウスの移動量を自分の変数に足して、その位置にカーソルを描く（2026-12-18）
//   SetMouseLocation で OS のカーソルを戻す方式は、Windows で戻した位置を読み続けてカーソルが止まったため、やめた
// - 矢印の凹んだ点（基準点）がレティクルの外周円より外に出ないように、仮想カーソルの位置を円に収める
// - カーソルが Damping の中心点にある間は、同じ色の円に差し替える
// - 形（矢印の4点・円）は C++ で直接描くので、色・枠線の太さ・形を詳細パネルから調整できる（画像を使う方式も残している）
// - 鉄球がリスポーンしたら、カーソルを画面の中央（レティクルの中心点）に戻す
// CursorController（Force の計算）と WBP_Reticle（IsMouseIn）は、OS のマウス位置ではなく、ここの仮想カーソルの位置を読む

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "Styling/SlateBrush.h"
#include "BallCursorComponent.generated.h"

class UReticleWidget;
class UTexture2D;
class IInputProcessor;
class FSceneViewport;

/// カーソルの画像を描くだけの全画面ウィジェット（WBP は不要）。UBallCursorComponent が作って毎フレーム値を渡す。
UCLASS(NotBlueprintable)
class STEELBALLBANG_API UBallCursorWidget : public UUserWidget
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
class STEELBALLBANG_API UBallCursorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallCursorComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// true にすると、ゲームのカーソル（矢印と円）を消し、OS のカーソルも出さない。ゴールに入ったときに BallGoal から呼ぶ
	void SetCursorHidden(bool bInHidden) { bForceHidden = bInHidden; }

	// 仮想カーソルの位置（ゲーム画面の左上からのピクセル。GetMousePosition と同じ単位）。
	// ゲーム画面にフォーカスがないときは false（GetMousePosition が画面外で false を返すのと同じ扱い）
	bool GetCursorViewportPosition(FVector2D& OutPx) const;

	// 仮想カーソルの位置を、Slate の絶対座標（Get Mouse Position on Platform と同じ単位）で返す。
	// WBP_Reticle の IsMouseIn で、Get Mouse Position on Platform の代わりに使う。仮想カーソルがなければ OS のマウス位置を返す
	UFUNCTION(BlueprintPure, Category="Cursor", meta=(WorldContext="WorldContextObject"))
	static FVector2D GetGameCursorAbsolutePosition(const UObject* WorldContextObject);

	// マウスの移動量（Slate の絶対座標の単位）を仮想カーソルに足す。入力のプリプロセッサから呼ばれる
	void AddMouseDelta(const FVector2D& AbsoluteDelta);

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

	// ゲームの画面にフォーカスがないとき（ほかのウィンドウを触っているとき）は、OS のカーソルに戻す
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bShowSystemCursorOutsideViewport = true;

	// マウスの移動量に掛ける倍率（仮想カーソルの感度）。1 = OS から届いた移動量そのまま。
	// Windows のゲーム中は OS の加速なしの移動量が届くので、遅く感じたら上げる
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(ClampMin="0.01"))
	float CursorSensitivity = 1.f;

	// 基準点を外周円の内側に収める
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bClampToCircle = true;

	// 外周円の半径に掛ける倍率（1 = 外周円ちょうど）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior", meta=(EditCondition="bClampToCircle", ClampMin="0.1"))
	float ClampRadiusScale = 1.f;

	// 画面にカーソル位置の数値を出す（ずれの確認用。sbb.Debug が有効なときだけ）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	bool bShowCursorDebug = false;

	// WBP_Reticle の中で外周円になっているウィジェットの名前（CursorController の Reticle Circle Widget Name と同じ）
	UPROPERTY(EditAnywhere, Category="Cursor|Behavior")
	FName ReticleCircleWidgetName = TEXT("Circle");

	// ====== リスポーン ======

	// 鉄球がリスポーンしたら、カーソルを画面の中央（レティクルの中心点 = Force がかからず Damping が効く位置）に戻す。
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
	// 仮想カーソルを画面の中央に移す
	void ResetMouseToCenter();

	// ====== 仮想カーソル ======

	// 仮想カーソルの位置（ゲーム画面の左上からのピクセル）。bAlignTipToMouse がオンなら矢印の先端、オフなら凹んだ点の位置
	FVector2D VirtualCursorPx = FVector2D::ZeroVector;
	// VirtualCursorPx を画面の中央で初期化したか
	bool bVirtualCursorReady = false;
	// マウスの移動量を受け取る Slate の入力プリプロセッサ
	TSharedPtr<IInputProcessor> InputProcessor;

	// ゲーム画面（ビューポート）と、そのピクセル数。取れなければ nullptr
	const FSceneViewport* GetSceneViewport(FIntPoint& OutSizePx) const;
	// 仮想カーソルを画面の中と外周円の中に収める
	void ClampVirtualCursor();
	// 外周円の半径（ピクセル）。取れなければ false
	bool GetCircleRadiusPx(double& OutRadiusPx);

	TWeakObjectPtr<UReticleWidget> Reticle;

	float LastAngleDeg = 0.f;
	bool bCursorHidden = false;
	bool bForceHidden = false;

	// プレイ中のマウスの設定（OS のカーソルなし・キャプチャ・Raw Input）にしているか
	bool bGameplayMouseMode = false;
	// プレイ中かどうかで、OS のカーソルの表示とマウスのキャプチャを切り替える
	void SetGameplayMouseMode(APlayerController* PC, bool bGameplay);

	UReticleWidget* FindReticle();
	void SetSystemCursorHidden(APlayerController* PC, bool bHidden);
};
