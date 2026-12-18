// Author: Claude
#include "BallGraphicsQualityWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"

namespace BallGraphicsQuality
{
	// GameUserSettings.ini の中の保存場所
	const TCHAR* ConfigSection = TEXT("/Script/SteelBallBang.BallGraphicsQuality");
	const TCHAR* ConfigKey = TEXT("Preset");
}

void UBallGraphicsQualityWidget::ApplyPreset(EBallGraphicsPreset Preset)
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (Settings == nullptr) return;

	// スケーラビリティ: 0=Low 1=Medium 2=High 3=Epic
	switch (Preset)
	{
	case EBallGraphicsPreset::Graphics:
		Settings->SetOverallScalabilityLevel(3);
		Settings->SetResolutionScaleNormalized(1.f);
		break;
	case EBallGraphicsPreset::Balance:
		Settings->SetOverallScalabilityLevel(2);
		Settings->SetShadowQuality(1); // 影は4段のカスケードが重いので Medium（1段）
		Settings->SetResolutionScaleNormalized(1.f);
		break;
	case EBallGraphicsPreset::Performance:
		// すべて Low。描く解像度も半分（画面の大きさはそのまま、引き伸ばして表示）
		Settings->SetOverallScalabilityLevel(0);
		Settings->SetResolutionScaleNormalized(0.f); // 0 = 下限（標準の設定で 50%）
		break;
	}
	Settings->ApplyNonResolutionSettings(); // 画面の大きさ・全画面は触らない

	GConfig->SetInt(BallGraphicsQuality::ConfigSection, BallGraphicsQuality::ConfigKey, static_cast<int32>(Preset), GGameUserSettingsIni);
	Settings->SaveSettings(); // GameUserSettings.ini を書き出す（上の値も一緒に保存される）
}

EBallGraphicsPreset UBallGraphicsQualityWidget::GetSavedPreset()
{
	int32 Value = static_cast<int32>(EBallGraphicsPreset::Balance);
	GConfig->GetInt(BallGraphicsQuality::ConfigSection, BallGraphicsQuality::ConfigKey, Value, GGameUserSettingsIni);
	return static_cast<EBallGraphicsPreset>(FMath::Clamp(Value, 0, 2));
}

TSharedRef<SWidget> UBallGraphicsQualityWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UBallGraphicsQualityWidget::BuildLayout()
{
	const FSlateFontInfo DefaultButtonFont = FCoreStyle::GetDefaultFontStyle("Bold", 20);
	const FSlateFontInfo DefaultHeaderFont = FCoreStyle::GetDefaultFontStyle("Regular", 18);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QualityColumn"));
	WidgetTree->RootWidget = Column;

	if (!HeaderText.IsEmpty())
	{
		UTextBlock* Header = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("QualityHeader"));
		Header->SetText(HeaderText);
		Header->SetFont(HeaderFont.HasValidFont() ? HeaderFont : DefaultHeaderFont);
		Header->SetColorAndOpacity(FSlateColor(HeaderColor));
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Header))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("QualityRow"));
	Column->AddChildToVerticalBox(Row);

	const FText Labels[3] = { GraphicsText, BalanceText, PerformanceText };
	Buttons.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(ButtonSize.X);
		Box->SetHeightOverride(ButtonSize.Y);
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Box->SetContent(Button);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(Labels[i]);
		Label->SetFont(ButtonFont.HasValidFont() ? ButtonFont : DefaultButtonFont);
		Label->SetColorAndOpacity(FSlateColor(ButtonTextColor));
		Label->SetJustification(ETextJustify::Center);
		Button->SetContent(Label);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Box))
		{
			S->SetPadding(FMargin(i == 0 ? 0.f : ButtonGap, 0.f, 0.f, 0.f));
		}
		Buttons.Add(Button);
	}
	Buttons[0]->OnClicked.AddDynamic(this, &UBallGraphicsQualityWidget::HandleGraphicsClicked);
	Buttons[1]->OnClicked.AddDynamic(this, &UBallGraphicsQualityWidget::HandleBalanceClicked);
	Buttons[2]->OnClicked.AddDynamic(this, &UBallGraphicsQualityWidget::HandlePerformanceClicked);

	RefreshColors();
}

void UBallGraphicsQualityWidget::Select(EBallGraphicsPreset Preset)
{
	ApplyPreset(Preset);
	RefreshColors();
}

void UBallGraphicsQualityWidget::RefreshColors()
{
	const int32 Selected = static_cast<int32>(GetSavedPreset());
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		if (Buttons[i]) Buttons[i]->SetBackgroundColor(i == Selected ? SelectedColor : UnselectedColor);
	}
}

void UBallGraphicsQualityWidget::HandleGraphicsClicked() { Select(EBallGraphicsPreset::Graphics); }
void UBallGraphicsQualityWidget::HandleBalanceClicked() { Select(EBallGraphicsPreset::Balance); }
void UBallGraphicsQualityWidget::HandlePerformanceClicked() { Select(EBallGraphicsPreset::Performance); }
