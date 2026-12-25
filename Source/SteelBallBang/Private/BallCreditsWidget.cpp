// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// クリア演出のタイトルロゴとスタッフロール。

#include "BallCreditsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

FBallCreditsData::FBallCreditsData()
{
	TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 96);
	CreditsFont = FCoreStyle::GetDefaultFontStyle("Regular", 36);
	// 素材の出どころとライセンスは README.md の「Credits / Licenses」と同じ内容（表記が不要なものも全部載せる）
	CreditsText = NSLOCTEXT("BallCredits", "DefaultCredits",
		"Game Design / Programming\nuwatcha\n\n\n"
		"Development Support (Code / Images)\nClaude (Anthropic)\n\n\n"
		"3D Materials\nQuixel Megascans via Fab\nRoman Stone Floor\nScratched Painted Metal\n\n"
		"Brick Textures\nambientCG (CC0)\n\n\n"
		"Magnet Illustration\nIrasutoya\n\n"
		"Running Silhouette\nSilhouette AC\n\n"
		"Mouse / Keyboard Icons\nICOOON MONO\n\n"
		"Emoji\nNoto Emoji (Google)\nApache License 2.0 / SIL Open Font License 1.1\n\n\n"
		"Fonts\nBungee - The Bungee Project Authors\nM PLUS Rounded 1c - The M+ Project Authors\nNunito - The Nunito Project Authors\n(SIL Open Font License 1.1)\nRoboto - Google (Apache License 2.0)\n\n\n"
		"Engine / Template Assets\nUnreal Engine 5 (Epic Games)\n\n\n\n"
		"Thank you for playing!");
}

TSharedRef<SWidget> UBallCreditsWidget::RebuildWidget()
{
	// Widget Blueprint を使わず、ここで部品を組み立てる（WBP を親にして自分で配置した場合はそちらが使われる）
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UBallCreditsWidget::BuildLayout()
{
	// 全画面のキャンバス。列を上端中央に置き、位置（Y）を毎フレーム動かす
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;

	Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	ColumnSlot = Canvas->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.f));
	ColumnSlot->SetAutoSize(true);
	// 最初の位置が決まるまでは見せない
	Column->SetRenderOpacity(0.f);

	// ロゴ（画像は縦横比を保って LogoMaxSize に収める。空なら文字）
	if (Data.Logo)
	{
		const float W = FMath::Max(1.f, static_cast<float>(Data.Logo->GetSizeX()));
		const float H = FMath::Max(1.f, static_cast<float>(Data.Logo->GetSizeY()));
		const float Fit = FMath::Min(Data.LogoMaxSize.X / W, Data.LogoMaxSize.Y / H);

		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LogoBox"));
		Box->SetWidthOverride(W * Fit);
		Box->SetHeightOverride(H * Fit);

		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LogoImage"));
		Image->SetBrushFromTexture(Data.Logo, false);
		Box->SetContent(Image);
		LogoWidget = Box;
	}
	else
	{
		UTextBlock* TitleTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LogoText"));
		TitleTextBlock->SetText(Data.TitleText);
		TitleTextBlock->SetFont(Data.TitleFont);
		TitleTextBlock->SetColorAndOpacity(FSlateColor(Data.TextColor));
		TitleTextBlock->SetJustification(ETextJustify::Center);
		LogoWidget = TitleTextBlock;
	}
	LogoWidget->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	LogoWidget->SetRenderOpacity(0.f);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(LogoWidget))
	{
		S->SetHorizontalAlignment(HAlign_Center);
	}

	// スタッフロール
	UTextBlock* CreditsTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CreditsText"));
	CreditsTextBlock->SetText(Data.CreditsText);
	CreditsTextBlock->SetFont(Data.CreditsFont);
	CreditsTextBlock->SetColorAndOpacity(FSlateColor(Data.TextColor));
	CreditsTextBlock->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(CreditsTextBlock))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, Data.GapBelowLogo, 0.f, 0.f));
	}
}

void UBallCreditsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Column || !ColumnSlot || !LogoWidget || bFinished) return;

	// 最初の位置: ロゴの中心が画面の真ん中に来るようにする（大きさは一度レイアウトされてから分かる）
	if (!bPositioned)
	{
		const float ViewHeight = MyGeometry.GetLocalSize().Y;
		const float LogoHeight = LogoWidget->GetDesiredSize().Y;
		if (ViewHeight <= 0.f || LogoHeight <= 0.f) return;
		ColumnTopY = ViewHeight * (0.5f + Data.LogoPositionOffset.Y) - LogoHeight * 0.5f;
		ColumnX = MyGeometry.GetLocalSize().X * Data.LogoPositionOffset.X;
		ColumnSlot->SetPosition(FVector2D(ColumnX, ColumnTopY));
		Column->SetRenderOpacity(1.f);
		bPositioned = true;
		return;
	}

	Elapsed += InDeltaTime;

	// バン！: 大きい状態から 1 倍へ、最初が速く最後がゆっくりな動きで縮める
	const float SlamAlpha = FMath::Clamp(Elapsed / FMath::Max(Data.SlamTime, 0.01f), 0.f, 1.f);
	const float Eased = 1.f - FMath::Square(1.f - SlamAlpha);
	LogoWidget->SetRenderScale(FVector2D(FMath::Lerp(Data.SlamStartScale, 1.f, Eased)));
	LogoWidget->SetRenderOpacity(SlamAlpha);

	// 止めたあと、列ごと上へスクロール
	if (Elapsed > Data.SlamTime + Data.LogoHoldTime)
	{
		ColumnTopY -= Data.ScrollSpeed * InDeltaTime;
		ColumnSlot->SetPosition(FVector2D(ColumnX, ColumnTopY));
	}

	// 全部が画面の上に出きったら、少し待って終わりを知らせる
	const float ColumnHeight = Column->GetDesiredSize().Y;
	if (ColumnHeight > 0.f && ColumnTopY + ColumnHeight < 0.f)
	{
		EndElapsed += InDeltaTime;
		if (EndElapsed >= Data.EndWaitTime)
		{
			bFinished = true;
			OnFinished.Broadcast();
		}
	}
}
