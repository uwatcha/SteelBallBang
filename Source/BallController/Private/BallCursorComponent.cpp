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
		CursorWidget->SetCursorState(false, FVector2D::ZeroVector, LastAngleDeg, false);
		return;
	}

	// ゲーム側（CursorController）と同じく、PlayerController からビューポートのピクセル座標でマウスを読む
	float MouseX = 0.f, MouseY = 0.f;
	const bool bGotMouse = PC->GetMousePosition(MouseX, MouseY);
	const FVector2D MousePx(MouseX, MouseY);
	FVector2D CursorPx = MousePx;
	int32 SizeX = 0, SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	// ピクセル → UMG の単位（DPI の倍率で割る）
	const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);

	// ゲームの画面（ビューポート）の上にカーソルがあり、画面にフォーカスがあるか
	const ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
	const FViewport* Viewport = (LocalPlayer && LocalPlayer->ViewportClient) ? LocalPlayer->ViewportClient->Viewport : nullptr;
	const bool bMouseOnViewport = bGotMouse && Viewport != nullptr && Viewport->HasFocus()
		&& MousePx.X >= 0.0 && MousePx.Y >= 0.0 && MousePx.X < SizeX && MousePx.Y < SizeY;
	// 画面の外（閉じるボタンなど）では OS のカーソルを出し、ゲームのカーソルは消す。円に戻すこともしない
	if (bShowSystemCursorOutsideViewport && !bMouseOnViewport)
	{
		SetSystemCursorHidden(PC, false);
		CursorWidget->SetCursorState(false, MousePx / ViewportScale, LastAngleDeg, false);
		return;
	}

	bool bInPoint = false;
	UReticleWidget* ReticleWidget = FindReticle();
	const UWidget* Circle = ReticleWidget != nullptr ? ReticleWidget->GetWidgetFromName(ReticleCircleWidgetName) : nullptr;
	// レティクルの中心は、CursorController と同じく画面の中央
	const FVector2D CenterPx(SizeX * 0.5, SizeY * 0.5);
	const FVector2D Offset = MousePx - CenterPx;
	const double Distance = Offset.Size();

	// 向き: レティクルの中心 → カーソル。矢印は上向きに描くので +90 度
	if (Distance > MinDistanceForAngle * ViewportScale)
	{
		LastAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X)) + 90.f + ArrowAngleOffset;
	}

	if (Circle != nullptr && Circle->GetCachedGeometry().GetLocalSize().X > UE_KINDA_SMALL_NUMBER)
	{
		bInPoint = ReticleWidget->IsCursorInPoint();

		// 外周円の半径（ピクセル）。円ウィジェットの中心と右端を、マウスと同じビューポートのピクセル座標に直して測る
		const FGeometry& Geometry = Circle->GetCachedGeometry();
		const FVector2D LocalSize = Geometry.GetLocalSize();
		FVector2D CirclePx, EdgePx, UnusedVp;
		USlateBlueprintLibrary::LocalToViewport(this, Geometry, LocalSize * 0.5, CirclePx, UnusedVp);
		USlateBlueprintLibrary::LocalToViewport(this, Geometry, FVector2D(LocalSize.X, LocalSize.Y * 0.5), EdgePx, UnusedVp);
		const double RadiusPx = FVector2D::Distance(CirclePx, EdgePx) * ClampRadiusScale;

		// 凹んだ点（基準点）を外周円の内側に収める。
		// 先端をカーソルに合わせるときは、凹んだ点はカーソルから「先端→凹んだ点の長さ」だけ中心側にある
		const double TipToPivotPx = bAlignTipToMouse ? FVector2D::Distance(ArrowTip, ArrowPivot) * ArrowSize * ViewportScale : 0.0;
		if (bClampToCircle && Distance - TipToPivotPx > RadiusPx && Distance > UE_KINDA_SMALL_NUMBER)
		{
			CursorPx = CenterPx + Offset / Distance * (RadiusPx + TipToPivotPx);
			// OS のカーソルも戻す
			if (bWarpMouseToCircle)
			{
				PC->SetMouseLocation(FMath::RoundToInt(CursorPx.X), FMath::RoundToInt(CursorPx.Y));
			}
		}

		if (bShowCursorDebug)
		{
			SB_SCREEN(FColor::Orange, FString::Printf(TEXT("BallCursor: Mouse(px) %s  ScreenCenter(px) %s  CircleCenter(px) %s  Radius(px) %.0f  Scale %.2f"),
				*MousePx.ToString(), *CenterPx.ToString(), *CirclePx.ToString(), RadiusPx, ViewportScale));
		}
	}
	else
	{
		SB_SCREEN(FColor::Red, FString::Printf(TEXT("BallCursor: WBP_Reticle に「%s」が見つからないため、円に収めていません"), *ReticleCircleWidgetName.ToString()));
	}

	CursorWidget->SetCursorState(bHasLook, CursorPx / ViewportScale, LastAngleDeg, bInPoint);
}

void UBallCursorComponent::BeginPlay()
{
	Super::BeginPlay();
	// リスポーンの通知を受け取る（タイトル画面など、BallGameMode でないレベルでは何もしない）
	if (ABallGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ABallGameMode>() : nullptr)
	{
		RespawnedHandle = GameMode->OnPlayerRespawned.AddUObject(this, &UBallCursorComponent::HandlePlayerRespawned);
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
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;
	// ほかのウィンドウを触っているときにカーソルを奪わないよう、ゲーム画面にフォーカスがあるときだけ動かす
	const ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
	const FViewport* Viewport = (LocalPlayer && LocalPlayer->ViewportClient) ? LocalPlayer->ViewportClient->Viewport : nullptr;
	if (Viewport == nullptr || !Viewport->HasFocus()) return;
	int32 SizeX = 0, SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	if (SizeX <= 0 || SizeY <= 0) return;
	// レティクルの中心は、CursorController と同じく画面の中央
	PC->SetMouseLocation(SizeX / 2, SizeY / 2);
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
