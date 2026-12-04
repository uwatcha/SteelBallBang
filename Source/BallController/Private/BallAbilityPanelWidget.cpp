// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力を取ったときに出す説明パネル。

#include "BallAbilityPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaSource.h"
#include "MediaTexture.h"
#include "Styling/CoreStyle.h"

FBallAbilityPanelData::FBallAbilityPanelData()
{
	TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 56);
	BodyFont = FCoreStyle::GetDefaultFontStyle("Regular", 28);
	HintFont = FCoreStyle::GetDefaultFontStyle("Regular", 20);
}

TSharedRef<SWidget> UBallAbilityPanelWidget::RebuildWidget()
{
	// Widget Blueprint を使わず、ここで部品を組み立てる
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UBallAbilityPanelWidget::BuildLayout()
{
	const FSlateColor TextColor(Data.TextColor);

	// 全画面の背景
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrushColor(Data.BackgroundColor);
	Background->SetPadding(FMargin(100.f, 60.f));
	Background->SetHorizontalAlignment(HAlign_Fill);
	Background->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Background;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Background->SetContent(Column);

	// 上: 能力名
	UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetText(Data.Title);
	TitleText->SetFont(Data.TitleFont);
	TitleText->SetColorAndOpacity(TextColor);
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(TitleText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 50.f));
	}

	// 中: 左に説明文、右に動画
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Row))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}

	UTextBlock* BodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BodyText"));
	BodyText->SetText(Data.Description);
	BodyText->SetFont(Data.BodyFont);
	BodyText->SetColorAndOpacity(TextColor);
	BodyText->SetAutoWrapText(true);
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(BodyText))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, Data.DemoVideo ? 60.f : 0.f, 0.f));
	}

	if (Data.DemoVideo)
	{
		USizeBox* VideoBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("VideoBox"));
		VideoBox->SetWidthOverride(Data.VideoSize.X);
		VideoBox->SetHeightOverride(Data.VideoSize.Y);
		DemoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DemoImage"));
		VideoBox->SetContent(DemoImage);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(VideoBox))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			S->SetVerticalAlignment(VAlign_Center);
		}
	}

	// 下: 閉じ方の案内
	UTextBlock* HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintText"));
	HintText->SetText(Data.Hint);
	HintText->SetFont(Data.HintFont);
	HintText->SetColorAndOpacity(FSlateColor(Data.TextColor * FLinearColor(1.f, 1.f, 1.f, 0.6f)));
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(HintText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 50.f, 0.f, 0.f));
	}
}

void UBallAbilityPanelWidget::StartVideo()
{
	if (!Data.DemoVideo || !DemoImage) return;

	// Media Player と Media Texture はここで作るので、アセットは File Media Source だけでよい
	DemoPlayer = NewObject<UMediaPlayer>(this);
	DemoPlayer->PlayOnOpen = true;
	DemoPlayer->SetLooping(true);

	DemoTexture = NewObject<UMediaTexture>(this);
	DemoTexture->AutoClear = true;
	DemoTexture->SetMediaPlayer(DemoPlayer);
	DemoTexture->UpdateResource();

	DemoImage->SetBrushResourceObject(DemoTexture);
	DemoPlayer->OpenSource(Data.DemoVideo);
}

void UBallAbilityPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	bClosed = false;
	OpenedRealTime = FPlatformTime::Seconds();
	SetIsFocusable(true);
	StartVideo();

	// ゲームを止めて、入力をこのパネルだけに向ける（キーで閉じられるようにフォーカスも当てる）
	UGameplayStatics::SetGamePaused(this, true);
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
}

void UBallAbilityPanelWidget::NativeDestruct()
{
	if (DemoPlayer)
	{
		DemoPlayer->Close();
	}
	Super::NativeDestruct();
}

bool UBallAbilityPanelWidget::CanClose() const
{
	return !bClosed && FPlatformTime::Seconds() - OpenedRealTime >= Data.MinDisplaySeconds;
}

void UBallAbilityPanelWidget::ClosePanel()
{
	if (bClosed) return;
	bClosed = true;

	if (DemoPlayer)
	{
		DemoPlayer->Close();
	}
	UGameplayStatics::SetGamePaused(this, false);
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
	RemoveFromParent();
}

FReply UBallAbilityPanelWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (CanClose())
	{
		ClosePanel();
	}
	return FReply::Handled();
}

FReply UBallAbilityPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CanClose() && !InKeyEvent.IsRepeat())
	{
		ClosePanel();
	}
	return FReply::Handled();
}
