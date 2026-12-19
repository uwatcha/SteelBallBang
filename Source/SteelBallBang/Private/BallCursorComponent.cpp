// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
#include "BallCursorComponent.h"

#include "ReticleWidget.h"
#include "ABallGameMode.h"
#include "TimerManager.h"
#include "BallDebug.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "UnrealClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SViewport.h"
#include "Engine/Engine.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/AppStyle.h"

// ====================== UBallCursorWidget ======================

void UBallCursorWidget::SetCursorState(bool bInVisible, const FVector2D& InCursorViewport, float InAngleDeg, bool bInCircle)
{
	bVisibleCursor = bInVisible;
	CursorViewport = InCursorViewport;
	AngleDeg = InAngleDeg;
	bCircle = bInCircle;
	// 毎フレーム描き直す
	if (TSharedPtr<SWidget> Slate = GetCachedWidget())
	{
		Slate->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UBallCursorWidget::SetLook(UTexture2D* InArrow, UTexture2D* InCircle, const FLinearColor& InColor, float InArrowSize, float InCircleSize, const FVector2D& InArrowPivot, const FVector2D& InArrowAnchor)
{
	if (ArrowBrush.GetResourceObject() != InArrow) ArrowBrush.SetResourceObject(InArrow);
	if (CircleBrush.GetResourceObject() != InCircle) CircleBrush.SetResourceObject(InCircle);
	Color = InColor;
	ArrowSize = InArrowSize;
	CircleSize = InCircleSize;
	ArrowPivot = InArrowPivot;
	ArrowAnchor = InArrowAnchor;
}

void UBallCursorWidget::SetShape(bool bInDrawShape, const FLinearColor& InOutlineColor, float InOutlineWidth,
	const FVector2D& InTip, const FVector2D& InLeftWing, const FVector2D& InRightWing, int32 InCircleSegments)
{
	bDrawShape = bInDrawShape;
	OutlineColor = InOutlineColor;
	OutlineWidth = InOutlineWidth;
	ArrowTip = InTip;
	ArrowLeftWing = InLeftWing;
	ArrowRightWing = InRightWing;
	CircleSegments = FMath::Clamp(InCircleSegments, 8, 128);
}

void UBallCursorWidget::PaintFill(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FLinearColor& InColor,
	const TArray<FVector2f>& Points, const TArray<int32>& Triangles) const
{
	if (Points.Num() < 3 || Triangles.Num() < 3 || !FSlateApplication::IsInitialized()) return;

	// 白いブラシに頂点の色を付けて、三角形で描く
	const FSlateBrush* WhiteBrush = FAppStyle::GetBrush("WhiteBrush");
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*WhiteBrush);
	const FSlateRenderTransform& ElementTransform = Geometry.GetAccumulatedRenderTransform();
	const FColor VertexColor = InColor.ToFColor(true);

	TArray<FSlateVertex> Verts;
	Verts.Reserve(Points.Num());
	for (const FVector2f& P : Points)
	{
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(ElementTransform, P, FVector2f(0.f, 0.f), VertexColor));
	}
	TArray<SlateIndex> Indices;
	Indices.Reserve(Triangles.Num());
	for (const int32 Index : Triangles) Indices.Add(static_cast<SlateIndex>(Index));
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, Verts, Indices, nullptr, 0, 0);
}

void UBallCursorWidget::PaintOutline(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FLinearColor& InColor,
	const TArray<FVector2f>& Points) const
{
	if (OutlineWidth <= 0.f || Points.Num() < 2) return;
	// 辺の途中から始めて一周する（線のつなぎ目が角に来ないように）
	TArray<FVector2f> Line;
	Line.Reserve(Points.Num() + 2);
	const FVector2f Start = (Points.Last() + Points[0]) * 0.5f;
	Line.Add(Start);
	Line.Append(Points);
	Line.Add(Start);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), Line, ESlateDrawEffect::None, InColor, true, OutlineWidth);
}

int32 UBallCursorWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bVisibleCursor) return MaxLayer;

	// このウィジェットは画面全体に広がっているので、ローカル座標 = ビューポートの座標（UMG の単位）
	const FVector2f Local = FVector2f(CursorViewport);

	// ---- 形を直接描く方式 ----
	if (bDrawShape)
	{
		const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
		TArray<FVector2f> Points;
		TArray<int32> Triangles;
		if (bCircle)
		{
			// 枠線が外にはみ出さないよう、線の中心を内側にずらす
			const float Radius = FMath::Max(1.f, CircleSize * 0.5f - OutlineWidth * 0.5f);
			for (int32 i = 0; i < CircleSegments; ++i)
			{
				const float A = 2.f * PI * i / CircleSegments;
				Points.Add(Local + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius);
			}
			// 外周の点で扇形に分ける（円は凸なので 0 番から順に三角形を作れる）
			for (int32 i = 1; i + 1 < CircleSegments; ++i) Triangles.Append({0, i, i + 1});
		}
		else
		{
			// 矢印の4点（先端・左の羽・凹んだ点・右の羽）を、カーソルに合わせる点（Anchor）を中心に回してから置く
			const FVector2f BoxSize(ArrowSize, ArrowSize);
			const FVector2f PivotPx = FVector2f(ArrowAnchor) * BoxSize;
			const float AngleRad = FMath::DegreesToRadians(AngleDeg);
			const float Cos = FMath::Cos(AngleRad);
			const float Sin = FMath::Sin(AngleRad);
			auto Place = [&](const FVector2D& P01)
			{
				const FVector2f D = FVector2f(P01) * BoxSize - PivotPx; // Anchor から見た位置
				return Local + FVector2f(D.X * Cos - D.Y * Sin, D.X * Sin + D.Y * Cos);
			};
			Points = {Place(ArrowTip), Place(ArrowLeftWing), Place(ArrowPivot), Place(ArrowRightWing)};
			// 凹んだ形なので、凹んだ点で2つの三角形に分ける
			Triangles = {0, 1, 2, 0, 2, 3};
		}
		PaintFill(AllottedGeometry, OutDrawElements, MaxLayer + 1, Color * Tint, Points, Triangles);
		PaintOutline(AllottedGeometry, OutDrawElements, MaxLayer + 2, OutlineColor * Tint, Points);
		return MaxLayer + 2;
	}

	const FSlateBrush& Brush = bCircle ? CircleBrush : ArrowBrush;
	if (Brush.GetResourceObject() == nullptr) return MaxLayer;

	const float Size = bCircle ? CircleSize : ArrowSize;
	const FVector2f BoxSize(Size, Size);
	const FVector2f Pivot01 = bCircle ? FVector2f(0.5f, 0.5f) : FVector2f(ArrowAnchor);
	const FVector2f PivotPx = Pivot01 * BoxSize;

	// Anchor（円は中心）がカーソル位置に来るように、画像の左上を決める
	const FVector2f TopLeft = Local - PivotPx;

	const FPaintGeometry PaintGeometry = AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(TopLeft));
	const float AngleRad = bCircle ? 0.f : FMath::DegreesToRadians(AngleDeg);
	FSlateDrawElement::MakeRotatedBox(OutDrawElements, MaxLayer + 1, PaintGeometry, &Brush, ESlateDrawEffect::None,
		AngleRad, PivotPx, FSlateDrawElement::RelativeToElement, Color * InWidgetStyle.GetColorAndOpacityTint());
	return MaxLayer + 1;
}

// ====================== UBallCursorComponent ======================

UBallCursorComponent::UBallCursorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// CursorController の Tick（カーソル位置で Force を決める）の後に、見た目とカーソル位置を整える
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UReticleWidget* UBallCursorComponent::FindReticle()
{
	if (Reticle.IsValid()) return Reticle.Get();
	TArray<UUserWidget*> Found;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Found, UReticleWidget::StaticClass(), true);
	if (Found.Num() > 0) Reticle = Cast<UReticleWidget>(Found[0]);
	return Reticle.Get();
}

void UBallCursorComponent::SetSystemCursorHidden(APlayerController* PC, bool bHidden)
{
	if (bCursorHidden == bHidden) return;
	bCursorHidden = bHidden;
	// bShowMouseCursor はそのまま（カーソル位置を読めるように）、形だけ「なし」にする
	PC->CurrentMouseCursor = bHidden ? EMouseCursor::None : PC->DefaultMouseCursor.GetValue();
}

void UBallCursorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;

	if (CursorWidget == nullptr)
	{
		CursorWidget = CreateWidget<UBallCursorWidget>(PC, UBallCursorWidget::StaticClass());
		if (CursorWidget == nullptr) return;
		CursorWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		CursorWidget->AddToViewport(ZOrder);
	}
	CursorWidget->SetLook(ArrowTexture, CircleTexture, CursorColor, ArrowSize, CircleSize, ArrowPivot, bAlignTipToMouse ? ArrowTip : ArrowPivot);
	CursorWidget->SetShape(bDrawShape, OutlineColor, OutlineWidth, ArrowTip, ArrowLeftWing, ArrowRightWing, CircleSegments);
	const bool bHasLook = CursorWidget->HasLook();

	if (!bHasLook)
	{
		SB_SCREEN(FColor::Red, TEXT("BallCursor: Draw Shape がオフで Arrow Texture が未設定です（BP_CursorController の BallCursor）"));
	}

	// ゴールに入ったあとは、ゲームのカーソルも OS のカーソルも出さない
	if (bForceHidden)
	{
		SetGameplayMouseMode(PC, false);
		SetSystemCursorHidden(PC, true);
		CursorWidget->SetCursorState(false, FVector2D::ZeroVector, LastAngleDeg, false);
		return;
	}

	// 一時停止中（操作説明パネルなど）は、いつもの OS のカーソルに戻す
	const bool bPaused = PC->IsPaused();
	const bool bHide = bHideSystemCursor && !bPaused && bHasLook;
	SetSystemCursorHidden(PC, bHide);
	if (bPaused)
	{
		SetGameplayMouseMode(PC, false);
		CursorWidget->SetCursorState(false, FVector2D::ZeroVector, LastAngleDeg, false);
		return;
	}

	// ゲームの画面（ビューポート）にフォーカスがあるか
	FIntPoint SizePx;
	const FSceneViewport* Viewport = GetSceneViewport(SizePx);
	const bool bViewportFocused = Viewport != nullptr && Viewport->HasFocus();
	// ほかのウィンドウを触っているときは OS のカーソルを出し、ゲームのカーソルは消す
	if (bShowSystemCursorOutsideViewport && !bViewportFocused)
	{
		SetGameplayMouseMode(PC, false);
		SetSystemCursorHidden(PC, false);
		CursorWidget->SetCursorState(false, FVector2D::ZeroVector, LastAngleDeg, false);
		return;
	}
	if (SizePx.X <= 0 || SizePx.Y <= 0) return;

	// プレイ中は、OS のカーソルを画面に閉じ込めて Raw Input にする（移動量が画面の端で止まらないように）
	SetGameplayMouseMode(PC, bViewportFocused);

	// ピクセル → UMG の単位（DPI の倍率で割る）
	const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);

	// 仮想カーソル。マウスの移動量はプリプロセッサが AddMouseDelta で足している（そのときに円にも収めている）
	// 画面の大きさや外周円の大きさが変わったときのために、ここでも収め直す
	ClampVirtualCursor();
	const FVector2D CursorPx = VirtualCursorPx;

	bool bInPoint = false;
	UReticleWidget* ReticleWidget = FindReticle();
	// レティクルの中心は、CursorController と同じく画面の中央
	const FVector2D CenterPx(SizePx.X * 0.5, SizePx.Y * 0.5);
	const FVector2D Offset = CursorPx - CenterPx;
	const double Distance = Offset.Size();

	// 向き: レティクルの中心 → カーソル。矢印は上向きに描くので +90 度
	if (Distance > MinDistanceForAngle * ViewportScale)
	{
		LastAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X)) + 90.f + ArrowAngleOffset;
	}

	double RadiusPx = 0.0;
	if (ReticleWidget != nullptr && GetCircleRadiusPx(RadiusPx))
	{
		bInPoint = ReticleWidget->IsCursorInPoint();
		if (bShowCursorDebug)
		{
			SB_SCREEN(FColor::Orange, FString::Printf(TEXT("BallCursor: Virtual(px) %s  ScreenCenter(px) %s  Radius(px) %.0f  Scale %.2f"),
				*CursorPx.ToString(), *CenterPx.ToString(), RadiusPx, ViewportScale));
		}
	}
	else
	{
		SB_SCREEN(FColor::Red, FString::Printf(TEXT("BallCursor: WBP_Reticle に「%s」が見つからないため、円に収めていません"), *ReticleCircleWidgetName.ToString()));
	}

	CursorWidget->SetCursorState(bHasLook, CursorPx / ViewportScale, LastAngleDeg, bInPoint);
}

// ====== 仮想カーソル ======

void UBallCursorComponent::SetGameplayMouseMode(APlayerController* PC, bool bGameplay)
{
	if (PC == nullptr) return;
	if (bGameplayMouseMode == bGameplay) return;
	bGameplayMouseMode = bGameplay;

	// プレイ中は OS のカーソルを出さない設定にする（FPS などと同じ標準のやり方）。
	// bShowMouseCursor が true のままだと、エンジンは Raw Input（High Precision Mouse）にしないので、
	// 隠れた OS のカーソルが画面の端に着いたところで移動量が届かなくなり、仮想カーソルが途中で止まる（2026-12-18）
	PC->SetShowMouseCursor(!bGameplay);
	if (!bGameplay) return;

	// 一時停止メニューなどから戻ったときは、マウスのキャプチャが外れているので取り直す
	// （FSceneViewport::AcquireFocusAndCapture と同じ処理を、LocalPlayer の Slate の操作として頼む）
	ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
	UGameViewportClient* ViewportClient = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	TSharedPtr<SViewport> ViewportWidget = ViewportClient ? ViewportClient->GetGameViewportWidget() : nullptr;
	if (ViewportWidget.IsValid())
	{
		const TSharedRef<SViewport> ViewportWidgetRef = ViewportWidget.ToSharedRef();
		LocalPlayer->GetSlateOperations()
			.CaptureMouse(ViewportWidgetRef)
			.UseHighPrecisionMouseMovement(ViewportWidgetRef)
			.LockMouseToWidget(ViewportWidgetRef);
	}
}

/// マウスの移動量を UBallCursorComponent に渡すだけの Slate の入力プリプロセッサ。入力は横取りしない（false を返す）
class FBallCursorInputProcessor : public IInputProcessor
{
public:
	explicit FBallCursorInputProcessor(UBallCursorComponent* InOwner) : Owner(InOwner) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		// Windows のゲーム中（Raw Input）でも Mac でも、ここには OS から届いた移動量がそのまま入っている
		if (UBallCursorComponent* Component = Owner.Get())
		{
			Component->AddMouseDelta(FVector2D(MouseEvent.GetCursorDelta()));
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("BallCursorInputProcessor"); }

private:
	TWeakObjectPtr<UBallCursorComponent> Owner;
};

const FSceneViewport* UBallCursorComponent::GetSceneViewport(FIntPoint& OutSizePx) const
{
	OutSizePx = FIntPoint::ZeroValue;
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	const UGameViewportClient* ViewportClient = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	const FSceneViewport* Viewport = ViewportClient ? ViewportClient->GetGameViewport() : nullptr;
	if (Viewport != nullptr) OutSizePx = Viewport->GetSizeXY();
	return Viewport;
}

bool UBallCursorComponent::GetCircleRadiusPx(double& OutRadiusPx)
{
	UReticleWidget* ReticleWidget = FindReticle();
	const UWidget* Circle = ReticleWidget != nullptr ? ReticleWidget->GetWidgetFromName(ReticleCircleWidgetName) : nullptr;
	if (Circle == nullptr || Circle->GetCachedGeometry().GetLocalSize().X <= UE_KINDA_SMALL_NUMBER) return false;
	// 外周円の中心と右端を、ビューポートのピクセル座標に直して測る
	const FGeometry& Geometry = Circle->GetCachedGeometry();
	const FVector2D LocalSize = Geometry.GetLocalSize();
	FVector2D CirclePx, EdgePx, UnusedVp;
	USlateBlueprintLibrary::LocalToViewport(this, Geometry, LocalSize * 0.5, CirclePx, UnusedVp);
	USlateBlueprintLibrary::LocalToViewport(this, Geometry, FVector2D(LocalSize.X, LocalSize.Y * 0.5), EdgePx, UnusedVp);
	OutRadiusPx = FVector2D::Distance(CirclePx, EdgePx) * ClampRadiusScale;
	return true;
}

void UBallCursorComponent::ClampVirtualCursor()
{
	FIntPoint SizePx;
	if (GetSceneViewport(SizePx) == nullptr || SizePx.X <= 0 || SizePx.Y <= 0) return;
	const FVector2D CenterPx(SizePx.X * 0.5, SizePx.Y * 0.5);
	if (!bVirtualCursorReady)
	{
		// 最初は画面の中央（レティクルの中心点 = Force がかからない位置）から始める
		VirtualCursorPx = CenterPx;
		bVirtualCursorReady = true;
	}

	// 画面の外には出さない
	VirtualCursorPx.X = FMath::Clamp(VirtualCursorPx.X, 0.0, SizePx.X - 1.0);
	VirtualCursorPx.Y = FMath::Clamp(VirtualCursorPx.Y, 0.0, SizePx.Y - 1.0);

	double RadiusPx = 0.0;
	if (!bClampToCircle || !GetCircleRadiusPx(RadiusPx)) return;

	// 凹んだ点（基準点）を外周円の内側に収める。
	// 先端をカーソルに合わせるときは、凹んだ点はカーソルから「先端→凹んだ点の長さ」だけ中心側にある
	const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);
	const double TipToPivotPx = bAlignTipToMouse ? FVector2D::Distance(ArrowTip, ArrowPivot) * ArrowSize * ViewportScale : 0.0;
	const FVector2D Offset = VirtualCursorPx - CenterPx;
	const double Distance = Offset.Size();
	if (Distance - TipToPivotPx > RadiusPx && Distance > UE_KINDA_SMALL_NUMBER)
	{
		VirtualCursorPx = CenterPx + Offset / Distance * (RadiusPx + TipToPivotPx);
	}
}

void UBallCursorComponent::AddMouseDelta(const FVector2D& AbsoluteDelta)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;
	// 一時停止中（メニュー）やゴール後は動かさない。ほかのウィンドウを触っているときも動かさない
	if (PC->IsPaused() || bForceHidden) return;
	FIntPoint SizePx;
	const FSceneViewport* Viewport = GetSceneViewport(SizePx);
	if (Viewport == nullptr || !Viewport->HasFocus() || SizePx.X <= 0) return;

	// 絶対座標の移動量 → ビューポートのピクセル（AbsoluteToViewport で 2 点を直した差。DPI やフルスクリーンの解像度の違いも含めて直る）
	FVector2D Px0, Px1, UnusedVp;
	USlateBlueprintLibrary::AbsoluteToViewport(this, FVector2D::ZeroVector, Px0, UnusedVp);
	USlateBlueprintLibrary::AbsoluteToViewport(this, AbsoluteDelta, Px1, UnusedVp);
	const FVector2D PxDelta = Px1 - Px0;

	if (!bVirtualCursorReady) ClampVirtualCursor();
	VirtualCursorPx += PxDelta * CursorSensitivity;
	ClampVirtualCursor();
}

bool UBallCursorComponent::GetCursorViewportPosition(FVector2D& OutPx) const
{
	FIntPoint SizePx;
	const FSceneViewport* Viewport = GetSceneViewport(SizePx);
	if (!bVirtualCursorReady || Viewport == nullptr)
	{
		OutPx = FVector2D(SizePx.X * 0.5, SizePx.Y * 0.5);
		return false;
	}
	OutPx = VirtualCursorPx;
	return Viewport->HasFocus();
}

FVector2D UBallCursorComponent::GetGameCursorAbsolutePosition(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const UBallCursorComponent* Component = PC ? PC->FindComponentByClass<UBallCursorComponent>() : nullptr;
	FIntPoint SizePx;
	const FSceneViewport* Viewport = Component ? Component->GetSceneViewport(SizePx) : nullptr;
	if (Component != nullptr && Component->bVirtualCursorReady && Viewport != nullptr && SizePx.X > 0 && SizePx.Y > 0)
	{
		// ビューポートのピクセル → 絶対座標。外周円の半径を測る LocalToViewport（AbsoluteToViewport）の逆の変換を使う
		// （FSceneViewport のジオメトリで直すと、Mac の PIE で数百 px ずれた。2026-12-18）
		FVector2D Absolute;
		USlateBlueprintLibrary::ScreenToWidgetAbsolute(WorldContextObject, Component->VirtualCursorPx, Absolute, false);
		return Absolute;
	}
	// 仮想カーソルがない（タイトル画面など）ときは、OS のマウス位置
	return FSlateApplication::IsInitialized() ? FVector2D(FSlateApplication::Get().GetCursorPos()) : FVector2D::ZeroVector;
}

void UBallCursorComponent::BeginPlay()
{
	Super::BeginPlay();
	// リスポーンの通知を受け取る（タイトル画面など、BallGameMode でないレベルでは何もしない）
	if (ABallGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ABallGameMode>() : nullptr)
	{
		RespawnedHandle = GameMode->OnPlayerRespawned.AddUObject(this, &UBallCursorComponent::HandlePlayerRespawned);
	}
	// マウスの移動量を受け取る
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC != nullptr && PC->IsLocalController() && FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FBallCursorInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor);
	}
}

void UBallCursorComponent::HandlePlayerRespawned(AController* Controller)
{
	if (!bResetMouseOnRespawn || Controller != GetOwner()) return;
	if (ResetMouseDelay > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(ResetMouseTimer, FTimerDelegate::CreateUObject(this, &UBallCursorComponent::ResetMouseToCenter), ResetMouseDelay, false);
	}
	else
	{
		ResetMouseToCenter();
	}
}

void UBallCursorComponent::ResetMouseToCenter()
{
	// 仮想カーソルを画面の中央（レティクルの中心）に戻す。OS のカーソルは動かさない
	FIntPoint SizePx;
	if (GetSceneViewport(SizePx) == nullptr || SizePx.X <= 0 || SizePx.Y <= 0) return;
	VirtualCursorPx = FVector2D(SizePx.X * 0.5, SizePx.Y * 0.5);
	bVirtualCursorReady = true;
}

void UBallCursorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ResetMouseTimer);
		if (ABallGameMode* GameMode = World->GetAuthGameMode<ABallGameMode>())
		{
			GameMode->OnPlayerRespawned.Remove(RespawnedHandle);
		}
	}
	RespawnedHandle.Reset();
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		SetSystemCursorHidden(PC, false);
	}
	if (CursorWidget != nullptr)
	{
		CursorWidget->RemoveFromParent();
		CursorWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
