// Author: Claude

#include "BallLoadingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

TSharedRef<SWidget> UBallLoadingWidget::RebuildWidget()
{
	// ウィジェット BP で中身を自分で組んだときは、そちらをそのまま使う
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LoadingScreen"));
		Screen->SetBrushColor(FLinearColor::Transparent);
		Screen->SetHorizontalAlignment(HAlign_Right);
		Screen->SetVerticalAlignment(VAlign_Bottom);
		Screen->SetPadding(FMargin(0.f, 0.f, Margin.X, Margin.Y));

		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LoadingText"));
		Text->SetText(LoadingText);
		Text->SetColorAndOpacity(FSlateColor(TextColor));
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		Text->SetFont(Font);

		Screen->SetContent(Text);
		WidgetTree->RootWidget = Screen;
	}
	return Super::RebuildWidget();
}
