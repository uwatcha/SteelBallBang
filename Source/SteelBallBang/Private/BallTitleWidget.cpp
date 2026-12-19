// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// タイトル画面。

#include "BallTitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"     // [Claude 12/15]
#include "Components/OverlaySlot.h" // [Claude 12/15]
#include "BallGraphicsQualityWidget.h" // [Claude 12/15]
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"

FBallTitleScreenData::FBallTitleScreenData()
{
	TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 96);
	StartFont = FCoreStyle::GetDefaultFontStyle("Bold", 30.6f); // [Claude 12/19] 36 の 85%
	HintFont = FCoreStyle::GetDefaultFontStyle("Regular", 24);
}

TSharedRef<SWidget> UBallTitleWidget::RebuildWidget()
{
	// Widget Blueprint を使わず、ここで部品を組み立てる（WBP を親にして自分で配置した場合はそちらが使われる）
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

namespace
{
	// 画像を縦横比を保ったまま、決めた枠に収める（SizeBox > ScaleBox > Image）
	UWidget* MakeFittedImage(UWidgetTree* Tree, UTexture2D* Texture, float MaxWidth, float MaxHeight, const TCHAR* Name)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		if (MaxWidth > 0.f) Box->SetMaxDesiredWidth(MaxWidth);
		if (MaxHeight > 0.f) Box->SetMaxDesiredHeight(MaxHeight);

		UScaleBox* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Scale->SetStretch(EStretch::ScaleToFit);
		Box->SetContent(Scale);

		UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		Image->SetBrushFromTexture(Texture, true);
		Scale->SetContent(Image);
		return Box;
	}
}

void UBallTitleWidget::BuildLayout()
{
	const FSlateColor TextColor(Data.TextColor);

	// 全画面の背景
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrushColor(Data.BackgroundColor);
	Background->SetPadding(FMargin(80.f, 60.f));
	// [Claude 12/15] 中央の並びと右下の画質の切り替えを重ねるので、中身は画面いっぱいに広げる
	Background->SetHorizontalAlignment(HAlign_Fill);
	Background->SetVerticalAlignment(VAlign_Fill);
	WidgetTree->RootWidget = Background;

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Layers"));
	Background->SetContent(Layers);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	if (UOverlaySlot* S = Layers->AddChildToOverlay(Column))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
	}

	// [Claude 12/15] 右下: 画質の切り替え
	UBallGraphicsQualityWidget* Quality = CreateWidget<UBallGraphicsQualityWidget>(this, UBallGraphicsQualityWidget::StaticClass());
	if (Quality)
	{
		if (UOverlaySlot* S = Layers->AddChildToOverlay(Quality))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetVerticalAlignment(VAlign_Bottom);
		}
	}

	// 上: ロゴ（未設定なら仮の文字）
	UWidget* LogoWidget = nullptr;
	if (Data.Logo)
	{
		LogoWidget = MakeFittedImage(WidgetTree, Data.Logo, Data.LogoMaxSize.X, Data.LogoMaxSize.Y, TEXT("LogoImage"));
	}
	else
	{
		UTextBlock* TitleTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LogoPlaceholder"));
		TitleTextBlock->SetText(Data.TitleText);
		TitleTextBlock->SetFont(Data.TitleFont);
		TitleTextBlock->SetColorAndOpacity(TextColor);
		TitleTextBlock->SetJustification(ETextJustify::Center);
		LogoWidget = TitleTextBlock;
	}
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(LogoWidget))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 90.f));
	}

	// 中: New Game ボタン（セーブがあれば右に Continue。2つ並べたまとまりを画面の中央に揃える）
	UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonRow"));
	USizeBox* StartBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StartBox"));
	StartBox->SetWidthOverride(Data.StartButtonSize.X);
	StartBox->SetHeightOverride(Data.StartButtonSize.Y);

	StartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("StartButton"));
	StartButton->SetBackgroundColor(Data.StartButtonColor);
	StartButton->OnClicked.AddDynamic(this, &UBallTitleWidget::HandleStartClicked);
	StartBox->SetContent(StartButton);

	UTextBlock* StartTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StartText"));
	StartTextBlock->SetText(Data.StartText);
	StartTextBlock->SetFont(Data.StartFont);
	StartTextBlock->SetColorAndOpacity(FSlateColor(Data.StartTextColor));
	StartTextBlock->SetJustification(ETextJustify::Center);
	StartButton->SetContent(StartTextBlock);

	if (UHorizontalBoxSlot* S = ButtonRow->AddChildToHorizontalBox(StartBox))
	{
		S->SetVerticalAlignment(VAlign_Center);
	}

	if (bHasSave)
	{
		USizeBox* ContinueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ContinueBox"));
		ContinueBox->SetWidthOverride(Data.StartButtonSize.X);
		ContinueBox->SetHeightOverride(Data.StartButtonSize.Y);
		ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ContinueButton"));
		ContinueButton->SetBackgroundColor(Data.StartButtonColor);
		ContinueButton->OnClicked.AddDynamic(this, &UBallTitleWidget::HandleContinueClicked);
		ContinueBox->SetContent(ContinueButton);
		UTextBlock* ContinueTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ContinueText"));
		ContinueTextBlock->SetText(Data.ContinueText);
		ContinueTextBlock->SetFont(Data.StartFont);
		ContinueTextBlock->SetColorAndOpacity(FSlateColor(Data.StartTextColor));
		ContinueTextBlock->SetJustification(ETextJustify::Center);
		ContinueButton->SetContent(ContinueTextBlock);
		if (UHorizontalBoxSlot* S = ButtonRow->AddChildToHorizontalBox(ContinueBox))
		{
			S->SetPadding(FMargin(Data.ButtonGap, 0.f, 0.f, 0.f));
			S->SetVerticalAlignment(VAlign_Center);
		}
	}

	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(ButtonRow))
	{
		S->SetHorizontalAlignment(HAlign_Center);
	}

	// GAME START の下: Close ボタン（押すとゲーム終了）
	USizeBox* CloseBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CloseBox"));
	CloseBox->SetWidthOverride(Data.CloseButtonSize.X);
	CloseBox->SetHeightOverride(Data.CloseButtonSize.Y);

	UButton* CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	CloseButton->SetBackgroundColor(Data.CloseButtonColor);
	CloseButton->OnClicked.AddDynamic(this, &UBallTitleWidget::HandleCloseClicked);
	CloseBox->SetContent(CloseButton);

	UTextBlock* CloseTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CloseText"));
	CloseTextBlock->SetText(Data.CloseText);
	CloseTextBlock->SetFont(Data.StartFont);
	CloseTextBlock->SetColorAndOpacity(FSlateColor(Data.CloseTextColor));
	CloseTextBlock->SetJustification(ETextJustify::Center);
	CloseButton->SetContent(CloseTextBlock);

	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(CloseBox))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, Data.CloseTopMargin, 0.f, 0.f));
	}

	// 下: トラックパッドの案内（画像と文字。どちらも空なら出さない）
	if (Data.HintImage)
	{
		UWidget* HintImageWidget = MakeFittedImage(WidgetTree, Data.HintImage, 0.f, Data.HintImageHeight, TEXT("HintImage"));
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(HintImageWidget))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, Data.HintTopMargin, 0.f, 0.f));
		}
	}
	if (!Data.HintText.IsEmpty())
	{
		UTextBlock* HintTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintText"));
		HintTextBlock->SetText(Data.HintText);
		HintTextBlock->SetFont(Data.HintFont);
		HintTextBlock->SetColorAndOpacity(FSlateColor(Data.TextColor * FLinearColor(1.f, 1.f, 1.f, 0.8f)));
		HintTextBlock->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(HintTextBlock))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, Data.HintImage ? Data.HintTextTopMargin : Data.HintTopMargin, 0.f, 0.f));
		}
	}
}

void UBallTitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (FadeDuration <= 0.f || !WidgetTree) return;

	FadeElapsed += InDeltaTime;
	// 背景（Border）の中身だけを薄くする
	if (const UBorder* Background = Cast<UBorder>(WidgetTree->RootWidget))
	{
		if (UWidget* Content = Background->GetContent())
		{
			Content->SetRenderOpacity(FMath::Clamp(1.f - FadeElapsed / FadeDuration, 0.f, 1.f));
		}
	}
}

void UBallTitleWidget::HandleStartClicked()
{
	// 連打で2回レベルを開かないように
	if (bStarted) return;
	bStarted = true;
	OnStart.Broadcast();
}

void UBallTitleWidget::HandleContinueClicked()
{
	if (bStarted) return;
	bStarted = true;
	OnContinue.Broadcast();
}

void UBallTitleWidget::HandleCloseClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
