// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
#include "BallCursorComponent.h"

#include "ReticleWidget.h"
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

// ====================== UBallCursorWidget ======================

void UBallCursorWidget::SetCursorState(bool bInVisible, const FVector2D& InCursorAbs, float InAngleDeg, bool bInCircle)
{
	bVisibleCursor = bInVisible;
	CursorAbs = InCursorAbs;
	AngleDeg = InAngleDeg;
	bCircle = bInCircle;
	// 毎フレーム描き直す
	if (TSharedPtr<SWidget> Slate = GetCachedWidget())
	{
		Slate->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UBallCursorWidget::SetLook(UTexture2D* InArrow, UTexture2D* InCircle, const FLinearColor& InColor, float InArrowSize, float InCircleSize, const FVector2D& InArrowPivot)
{
	if (ArrowBrush.GetResourceObject() != InArrow) ArrowBrush.SetResourceObject(InArrow);
	if (CircleBrush.GetResourceObject() != InCircle) CircleBrush.SetResourceObject(InCircle);
	Color = InColor;
	ArrowSize = InArrowSize;
	CircleSize = InCircleSize;
	ArrowPivot = InArrowPivot;
}

int32 UBallCursorWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bVisibleCursor) return MaxLayer;

	const FSlateBrush& Brush = bCircle ? CircleBrush : ArrowBrush;
	if (Brush.GetResourceObject() == nullptr) return MaxLayer;

	const float Size = bCircle ? CircleSize : ArrowSize;
	const FVector2f BoxSize(Size, Size);
	const FVector2f Pivot01 = bCircle ? FVector2f(0.5f, 0.5f) : FVector2f(ArrowPivot);
	const FVector2f PivotPx = Pivot01 * BoxSize;

	// 基準点がカーソル位置に来るように、画像の左上を決める
	const FVector2f Local = FVector2f(AllottedGeometry.AbsoluteToLocal(CursorAbs));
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
	CursorWidget->SetLook(ArrowTexture, CircleTexture, CursorColor, ArrowSize, CircleSize, ArrowPivot);

	if (ArrowTexture == nullptr)
	{
		SB_SCREEN(FColor::Red, TEXT("BallCursor: Arrow Texture が未設定です（BP_CursorController の BallCursor）"));
	}

	// 一時停止中（操作説明パネルなど）は、いつもの OS のカーソルに戻す
	const bool bPaused = PC->IsPaused();
	const bool bHide = bHideSystemCursor && !bPaused && ArrowTexture != nullptr;
	SetSystemCursorHidden(PC, bHide);
	if (bPaused)
	{
		CursorWidget->SetCursorState(false, FVector2D::ZeroVector, LastAngleDeg, false);
		return;
	}

	FVector2D MouseAbs = UWidgetLayoutLibrary::GetMousePositionOnPlatform();
	FVector2D CursorAbs = MouseAbs;
	bool bInPoint = false;

	UReticleWidget* ReticleWidget = FindReticle();
	const UWidget* Circle = ReticleWidget != nullptr ? ReticleWidget->GetWidgetFromName(ReticleCircleWidgetName) : nullptr;
	if (Circle != nullptr && Circle->GetCachedGeometry().GetLocalSize().X > UE_KINDA_SMALL_NUMBER)
	{
		bInPoint = ReticleWidget->IsCursorInPoint();

		// 外周円の中心と半径を、カーソルと同じデスクトップ座標で求める
		const FGeometry& Geometry = Circle->GetCachedGeometry();
		const FVector2D LocalSize = Geometry.GetLocalSize();
		const FVector2D CenterAbs = Geometry.LocalToAbsolute(LocalSize * 0.5);
		const FVector2D EdgeAbs = Geometry.LocalToAbsolute(LocalSize * 0.5 + FVector2D(LocalSize.X * 0.5, 0.0));
		const double RadiusAbs = FVector2D::Distance(CenterAbs, EdgeAbs) * ClampRadiusScale;

		const FVector2D Offset = MouseAbs - CenterAbs;
		const double Distance = Offset.Size();

		// 向き: レティクルの中心 → カーソル。画像は上向きなので +90 度
		if (Distance > MinDistanceForAngle)
		{
			LastAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X)) + 90.f + ArrowAngleOffset;
		}

		// 基準点を外周円の内側に収める
		if (bClampToCircle && Distance > RadiusAbs && Distance > UE_KINDA_SMALL_NUMBER)
		{
			CursorAbs = CenterAbs + Offset / Distance * RadiusAbs;

			// OS のカーソルも円の上に戻す（ゲームの画面にフォーカスがあるときだけ）
			const ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
			const FViewport* Viewport = (LocalPlayer && LocalPlayer->ViewportClient) ? LocalPlayer->ViewportClient->Viewport : nullptr;
			if (bWarpMouseToCircle && Viewport != nullptr && Viewport->HasFocus())
			{
				FVector2D PixelPos, ViewportPos;
				USlateBlueprintLibrary::AbsoluteToViewport(this, CursorAbs, PixelPos, ViewportPos);
				PC->SetMouseLocation(FMath::RoundToInt(PixelPos.X), FMath::RoundToInt(PixelPos.Y));
			}
		}
	}
	else
	{
		SB_SCREEN(FColor::Red, FString::Printf(TEXT("BallCursor: WBP_Reticle に「%s」が見つからないため、円に収めていません"), *ReticleCircleWidgetName.ToString()));
	}

	CursorWidget->SetCursorState(ArrowTexture != nullptr, CursorAbs, LastAngleDeg, bInPoint);
}

void UBallCursorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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
