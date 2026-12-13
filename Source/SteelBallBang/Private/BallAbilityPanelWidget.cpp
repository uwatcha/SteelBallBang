// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力を取ったときに出すパネル。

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
#include "Components/WidgetSwitcher.h"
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
	AcquiredFont = FCoreStyle::GetDefaultFontStyle("Bold", 48);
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

UTextBlock* UBallAbilityPanelWidget::MakeText(const FName& Name, const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	TextBlock->SetText(Text);
	TextBlock->SetFont(Font);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	return TextBlock;
}

void UBallAbilityPanelWidget::BuildLayout()
{
	// 画面全体: 外側を暗くする。中央にパネル
	ScreenBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScreenDim"));
	ScreenBorder->SetBrushColor(Data.ScreenDimColor);
	ScreenBorder->SetPadding(FMargin(0.f));
	WidgetTree->RootWidget = ScreenBorder;

	PanelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelBox"));
	ScreenBorder->SetContent(PanelBox);

	UBorder* PanelBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBackground"));
	PanelBackground->SetBrushColor(Data.BackgroundColor);
	PanelBackground->SetPadding(Data.PanelPadding);
	PanelBackground->SetHorizontalAlignment(HAlign_Fill);
	PanelBackground->SetVerticalAlignment(VAlign_Center);
	PanelBox->SetContent(PanelBackground);

	// 0 = 「入手した」、1 = 説明
	Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Pages"));
	PanelBackground->SetContent(Pages);
	Pages->AddChild(BuildAcquiredPage());
	Pages->AddChild(BuildDetailPage());
}

UWidget* UBallAbilityPanelWidget::BuildAcquiredPage()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AcquiredColumn"));

	// 「能力名 + を入手した」。スペースを入れるかは選べる
	FString Line = Data.Title.ToString();
	if (Data.bAcquiredInsertSpace)
	{
		Line += TEXT(" ");
	}
	Line += Data.AcquiredSuffix.ToString();

	UTextBlock* AcquiredText = MakeText(TEXT("AcquiredText"), FText::FromString(Line), Data.AcquiredFont, Data.TextColor);
	AcquiredText->SetJustification(ETextJustify::Center);
	AcquiredText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(AcquiredText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
	}

	// 秒数がたつまで隠しておく（場所は取っておき、出たときに文がずれないようにする）
	AcquiredHintText = MakeText(TEXT("AcquiredHintText"), Data.Hint, Data.HintFont, Data.TextColor * FLinearColor(1.f, 1.f, 1.f, 0.6f));
	AcquiredHintText->SetVisibility(ESlateVisibility::Hidden);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(AcquiredHintText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 40.f, 0.f, 0.f));
	}
	return Column;
}

UWidget* UBallAbilityPanelWidget::BuildDetailPage()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailColumn"));

	// 上: 能力名
	UTextBlock* TitleText = MakeText(TEXT("TitleText"), Data.Title, Data.TitleFont, Data.TextColor);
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

	UTextBlock* BodyText = MakeText(TEXT("BodyText"), Data.Description, Data.BodyFont, Data.TextColor);
	BodyText->SetAutoWrapText(true);
	// 折り返し幅が確定する前の1フレームで縦に伸びないよう、最低幅を持たせる（Claude追記）
	USizeBox* BodyBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BodyBox"));
	BodyBox->SetMinDesiredWidth(400.f);
	BodyBox->SetContent(BodyText);
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(BodyBox))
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
			S->SetVerticalAlignment(VAlign_Top);
		}
	}

	// 下: 閉じ方の案内（ポーズ画面に埋め込むときは、ポーズ画面の案内があるので出さない）
	if (!bEmbedded)
	{
		UTextBlock* HintText = MakeText(TEXT("HintText"), Data.Hint, Data.HintFont, Data.TextColor * FLinearColor(1.f, 1.f, 1.f, 0.6f));
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(HintText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 50.f, 0.f, 0.f));
		}
	}
	return Column;
}

void UBallAbilityPanelWidget::ApplyPageSize(const FVector2D& Size)
{
	// 0 以下の向きは画面いっぱいに広げる
	if (Size.X > 0.0)
	{
		PanelBox->SetWidthOverride(Size.X);
		ScreenBorder->SetHorizontalAlignment(HAlign_Center);
	}
	else
	{
		PanelBox->ClearWidthOverride();
		ScreenBorder->SetHorizontalAlignment(HAlign_Fill);
	}

	if (Size.Y > 0.0)
	{
		PanelBox->SetHeightOverride(Size.Y);
		ScreenBorder->SetVerticalAlignment(VAlign_Center);
	}
	else
	{
		PanelBox->ClearHeightOverride();
		ScreenBorder->SetVerticalAlignment(VAlign_Fill);
	}
}

void UBallAbilityPanelWidget::StartVideo()
{
	if (!Data.DemoVideo || !DemoImage || DemoPlayer) return;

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

void UBallAbilityPanelWidget::ShowDetailPage()
{
	bOnAcquiredPage = false;
	PageOpenedRealTime = FPlatformTime::Seconds();
	Pages->SetActiveWidgetIndex(1);
	// 埋め込むときは、親（ポーズ画面のページの枠）いっぱいに広げる
	ApplyPageSize(bEmbedded ? FVector2D::ZeroVector : Data.PanelSize);
	ForceLayoutPrepass();
	StartVideo();
}

void UBallAbilityPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	bClosed = false;

	// ポーズ画面に埋め込むときは、説明のページを出すだけ（止める・入力を向けるのはポーズ画面がする）
	if (bEmbedded)
	{
		ShowDetailPage();
		return;
	}

	SetIsFocusable(true);

	if (Data.bShowAcquiredPage)
	{
		bOnAcquiredPage = true;
		PageOpenedRealTime = FPlatformTime::Seconds();
		Pages->SetActiveWidgetIndex(0);
		ApplyPageSize(Data.AcquiredPanelSize);
	}
	else
	{
		ShowDetailPage();
	}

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

void UBallAbilityPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Widget はゲームの一時停止中も Tick する。秒数がたったら案内を出す
	if (bOnAcquiredPage && AcquiredHintText && !AcquiredHintText->IsVisible()
		&& GetPageElapsed() >= Data.AcquiredContinueSeconds)
	{
		AcquiredHintText->SetVisibility(ESlateVisibility::HitTestInvisible);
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

double UBallAbilityPanelWidget::GetPageElapsed() const
{
	return FPlatformTime::Seconds() - PageOpenedRealTime;
}

void UBallAbilityPanelWidget::HandleInput()
{
	if (bClosed) return;

	if (bOnAcquiredPage)
	{
		if (GetPageElapsed() >= Data.AcquiredContinueSeconds)
		{
			ShowDetailPage();
		}
	}
	else if (GetPageElapsed() >= Data.MinDisplaySeconds)
	{
		ClosePanel();
	}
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
	if (bEmbedded) return FReply::Unhandled();
	HandleInput();
	return FReply::Handled();
}

FReply UBallAbilityPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bEmbedded) return FReply::Unhandled();
	if (!InKeyEvent.IsRepeat())
	{
		HandleInput();
	}
	return FReply::Handled();
}
