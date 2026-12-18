// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// Esc で開くポーズ画面。

#include "BallPauseMenuWidget.h"
#include "BallSaveSubsystem.h" // [Claude 12/12]
#include "BallGraphicsQualityWidget.h" // [Claude 12/15]

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace BallPauseMenuWidgetLocal
{
	// 三角の幅（ArrowSize に対する割合）と、クリックを受け付ける三角の周りの余白
	constexpr float ArrowWidthRate = 0.75f;
	constexpr float ArrowHitPadding = 20.f;
}

TSharedRef<SWidget> UBallPauseMenuWidget::RebuildWidget()
{
	// Widget Blueprint を使わず、ここで部品を組み立てる
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

UTextBlock* UBallPauseMenuWidget::MakeText(const FName& Name, const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	TextBlock->SetText(Text);
	TextBlock->SetFont(Font);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	return TextBlock;
}

void UBallPauseMenuWidget::BuildLayout()
{
	// 画面全体を暗くし、その上に縦に「タイトル / ページ / 案内」を並べる。三角は NativePaint で描く
	UBorder* Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScreenDim"));
	Screen->SetBrushColor(Content.ScreenDimColor);
	// 左右は三角の分だけ空ける
	const float Side = Content.ArrowMargin + Content.ArrowSize + 30.f;
	Screen->SetPadding(FMargin(0.f));
	Screen->SetHorizontalAlignment(HAlign_Center);
	Screen->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Screen;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));

	// 縦の並びと、右上の Game Quit ボタンを重ねる
	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Layers"));
	Screen->SetContent(Layers);
	if (UOverlaySlot* S = Layers->AddChildToOverlay(Column))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(Side, 30.f));
	}

	if (!Content.QuitText.IsEmpty())
	{
		USizeBox* QuitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QuitBox"));
		QuitBox->SetWidthOverride(Content.QuitButtonSize.X);
		QuitBox->SetHeightOverride(Content.QuitButtonSize.Y);
		UButton* QuitButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("QuitButton"));
		QuitButton->SetBackgroundColor(Content.QuitButtonColor);
		QuitButton->OnClicked.AddDynamic(this, &UBallPauseMenuWidget::HandleQuitClicked);
		QuitBox->SetContent(QuitButton);
		UTextBlock* QuitLabel = MakeText(TEXT("QuitText"), Content.QuitText, Content.QuitFont, Content.QuitTextColor);
		QuitLabel->SetJustification(ETextJustify::Center);
		QuitButton->SetContent(QuitLabel);
		if (UOverlaySlot* S = Layers->AddChildToOverlay(QuitBox))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetVerticalAlignment(VAlign_Top);
			S->SetPadding(FMargin(0.f, Content.QuitMargin, Content.QuitMargin, 0.f));
		}
	}

	// [Claude 12/15] 右下: 画質の切り替え
	if (UBallGraphicsQualityWidget* Quality = CreateWidget<UBallGraphicsQualityWidget>(this, UBallGraphicsQualityWidget::StaticClass()))
	{
		if (UOverlaySlot* S = Layers->AddChildToOverlay(Quality))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetVerticalAlignment(VAlign_Bottom);
			S->SetPadding(FMargin(0.f, 0.f, Content.QuitMargin, Content.QuitMargin));
		}
	}

	// 上: PAUSE
	if (!Content.Title.IsEmpty())
	{
		UTextBlock* TitleText = MakeText(TEXT("TitleText"), Content.Title, Content.TitleFont, Content.TextColor);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(TitleText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
		}
	}

	// 中: ページ。画面が小さいときは縮める
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("PageScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Scale))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	PageBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PageBox"));
	PageBox->SetWidthOverride(Content.PageSize.X);
	PageBox->SetHeightOverride(Content.PageSize.Y);
	Scale->SetContent(PageBox);

	// 下: 戻り方の案内
	if (!Content.Hint.IsEmpty())
	{
		UTextBlock* HintText = MakeText(TEXT("HintText"), Content.Hint, Content.HintFont, Content.TextColor * FLinearColor(1.f, 1.f, 1.f, 0.6f));
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(HintText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 20.f, 0.f, 0.f));
		}
	}
}

void UBallPauseMenuWidget::ShowPage(int32 NewIndex)
{
	PageIndex = FMath::Clamp(NewIndex, 0, FMath::Max(GetPageCount() - 1, 0));

	// 前のページの能力説明パネルを消す（動画も NativeDestruct で止まる）
	if (PagePanel)
	{
		PagePanel->RemoveFromParent();
		PagePanel = nullptr;
	}
	PageBox->ClearChildren();

	// 能力を1つも取っていない: 文字だけを枠の中央に出す
	if (GetPageCount() == 0)
	{
		if (!Content.EmptyText.IsEmpty())
		{
			// ページはこのとき一度しか作らないので、名前は付けない
			UTextBlock* EmptyBlock = MakeText(NAME_None, Content.EmptyText, Content.HintFont, Content.TextColor);
			EmptyBlock->SetJustification(ETextJustify::Center);
			UBorder* Center = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Center->SetBrushColor(FLinearColor::Transparent);
			Center->SetHorizontalAlignment(HAlign_Center);
			Center->SetVerticalAlignment(VAlign_Center);
			Center->SetContent(EmptyBlock);
			PageBox->SetContent(Center);
		}
		return;
	}

	// 能力の説明: 取得したときのパネルを、説明のページだけ埋め込む
	PagePanel = CreateWidget<UBallAbilityPanelWidget>(this, UBallAbilityPanelWidget::StaticClass());
	if (PagePanel == nullptr) return;
	PagePanel->SetPanelData(Content.AbilityPages[PageIndex]);
	PagePanel->SetEmbedded();
	PageBox->SetContent(PagePanel);
}

bool UBallPauseMenuWidget::CanTurn(int32 Direction) const
{
	const int32 Next = PageIndex + Direction;
	return Next >= 0 && Next < GetPageCount();
}

void UBallPauseMenuWidget::GetArrowPoints(const FVector2D& LocalSize, int32 Direction, FVector2D OutPoints[3]) const
{
	const float W = Content.ArrowSize * BallPauseMenuWidgetLocal::ArrowWidthRate;
	const float H = Content.ArrowSize;
	const float CenterY = LocalSize.Y * 0.5f;
	// 左の三角は左向き、右の三角は右向き
	const float BaseX = Direction < 0 ? Content.ArrowMargin + W : LocalSize.X - Content.ArrowMargin - W;
	const float TipX = Direction < 0 ? Content.ArrowMargin : LocalSize.X - Content.ArrowMargin;
	OutPoints[0] = FVector2D(TipX, CenterY);
	OutPoints[1] = FVector2D(BaseX, CenterY - H * 0.5f);
	OutPoints[2] = FVector2D(BaseX, CenterY + H * 0.5f);
}

int32 UBallPauseMenuWidget::FindArrowAt(const FGeometry& Geometry, const FVector2D& ScreenPos) const
{
	const FVector2D Local = Geometry.AbsoluteToLocal(ScreenPos);
	const FVector2D Size = Geometry.GetLocalSize();
	for (const int32 Direction : { -1, 1 })
	{
		FVector2D P[3];
		GetArrowPoints(Size, Direction, P);
		// 三角を囲む四角に余白を足した範囲で判定する（押しやすいように）
		const float Pad = BallPauseMenuWidgetLocal::ArrowHitPadding;
		const float MinX = FMath::Min(P[0].X, P[1].X) - Pad;
		const float MaxX = FMath::Max(P[0].X, P[1].X) + Pad;
		if (Local.X >= MinX && Local.X <= MaxX && Local.Y >= P[1].Y - Pad && Local.Y <= P[2].Y + Pad)
		{
			return Direction;
		}
	}
	return 0;
}

int32 UBallPauseMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	// 左右の三角を、塗りつぶした三角形として描く
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	++Layer;
	for (const int32 Direction : { -1, 1 })
	{
		// 進めない方の三角は描かない
		if (!CanTurn(Direction)) continue;
		const FLinearColor Color = HoveredArrow == Direction ? Content.ArrowHoverColor : Content.ArrowColor;
		const FColor VertexColor = Color.ToFColor(true);

		FVector2D P[3];
		GetArrowPoints(AllottedGeometry.GetLocalSize(), Direction, P);
		TArray<FSlateVertex> Verts;
		for (const FVector2D& Point : P)
		{
			Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(Point), FVector2f(0.5f, 0.5f), VertexColor));
		}
		TArray<SlateIndex> Indices = { 0, 1, 2 };
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, Layer, Handle, Verts, Indices, nullptr, 0, 0);
	}
	return Layer;
}

void UBallPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	bClosed = false;
	OpenedRealTime = FPlatformTime::Seconds();
	HoveredArrow = 0;
	SetIsFocusable(true);
	ShowPage(0);

	// ゲームを止めて、入力をこの画面だけに向ける（キーで閉じられるようにフォーカスも当てる）
	UGameplayStatics::SetGamePaused(this, true);
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
}

void UBallPauseMenuWidget::TryClose()
{
	// 開いた直後は閉じない（開いたときのキーやクリックで、すぐ閉じないように）
	if (FPlatformTime::Seconds() - OpenedRealTime < Content.MinDisplaySeconds) return;
	CloseMenu();
}

void UBallPauseMenuWidget::CloseMenu()
{
	if (bClosed) return;
	bClosed = true;

	if (PagePanel)
	{
		PagePanel->RemoveFromParent();
		PagePanel = nullptr;
	}
	UGameplayStatics::SetGamePaused(this, false);
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
	RemoveFromParent();
}

FReply UBallPauseMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FVector2D MousePos = InMouseEvent.GetScreenSpacePosition();

	// 三角: 進めるならページをめくる（出ていない方は何もしない）
	const int32 Arrow = FindArrowAt(InGeometry, MousePos);
	if (Arrow != 0)
	{
		if (CanTurn(Arrow)) ShowPage(PageIndex + Arrow);
		return FReply::Handled();
	}
	// 三角以外の場所のクリックでは閉じない（閉じるのは Esc・Pause Action のキーだけ）
	return FReply::Handled();
}

FReply UBallPauseMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// マウスが乗っている三角を覚えておき、NativePaint で色を変える
	HoveredArrow = FindArrowAt(InGeometry, InMouseEvent.GetScreenSpacePosition());
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UBallPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (InKeyEvent.IsRepeat()) return FReply::Handled();

	if (Key == EKeys::Escape || Content.CloseKeys.Contains(Key))
	{
		TryClose();
	}
	else if ((Key == EKeys::Left || Key == EKeys::A) && CanTurn(-1))
	{
		ShowPage(PageIndex - 1);
	}
	else if ((Key == EKeys::Right || Key == EKeys::D) && CanTurn(1))
	{
		ShowPage(PageIndex + 1);
	}
	// ほかのキーはゲームに渡さない
	return FReply::Handled();
}

void UBallPauseMenuWidget::HandleQuitClicked()
{
	if (Content.TitleLevel.IsNull()) return;
	UBallSaveSubsystem::AutoSave(this); // [Claude 12/12] Save and Quit: 保存してからタイトルへ
	// 一時停止と入力モードを戻してからレベルを切り替える
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Content.TitleLevel);
}
