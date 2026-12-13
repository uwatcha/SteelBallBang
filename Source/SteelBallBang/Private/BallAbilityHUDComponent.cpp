// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
#include "BallAbilityHUDComponent.h"

#include "BallAbilityComponent.h"
#include "BallPauseMenuComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace BallAbilityHUD
{
	// 角を丸めた多角形の線の点を作る（Corners は時計回りでも反時計回りでもよい）。最後に始点を足して閉じる
	void MakeRoundedPolygon(const TArray<FVector2f>& Corners, float Radius, TArray<FVector2f>& OutPoints)
	{
		constexpr int32 Segments = 6;
		const int32 Num = Corners.Num();
		OutPoints.Reset();
		for (int32 i = 0; i < Num; ++i)
		{
			const FVector2f C = Corners[i];
			const FVector2f Prev = Corners[(i + Num - 1) % Num];
			const FVector2f Next = Corners[(i + 1) % Num];
			const FVector2f ToPrev = Prev - C;
			const FVector2f ToNext = Next - C;
			const float R = FMath::Min3(Radius, ToPrev.Size() * 0.5f, ToNext.Size() * 0.5f);
			const FVector2f A = C + ToPrev.GetSafeNormal() * R;
			const FVector2f B = C + ToNext.GetSafeNormal() * R;
			// A → (角) → B を2次ベジェ曲線でつなぐ
			for (int32 s = 0; s <= Segments; ++s)
			{
				const float T = static_cast<float>(s) / Segments;
				const float U = 1.f - T;
				OutPoints.Add(A * (U * U) + C * (2.f * U * T) + B * (T * T));
			}
		}
		// 始点を足して閉じる。OutPoints[0] をそのまま Add すると、配列が広がるときに参照先が消えるのでコピーしてから足す
		if (OutPoints.Num() > 0)
		{
			const FVector2f First = OutPoints[0];
			OutPoints.Add(First);
		}
	}
}

// ====================== UBallAbilityHUDWidget ======================

void UBallAbilityHUDWidget::SetSlots(const TArray<FSlot>& InSlots)
{
	Slots = InSlots;
	IconBrushes.SetNum(Slots.Num());
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (IconBrushes[i].GetResourceObject() != Slots[i].Icon)
		{
			IconBrushes[i].SetResourceObject(Slots[i].Icon);
		}
	}
	// 毎フレーム描き直す
	if (TSharedPtr<SWidget> Slate = GetCachedWidget())
	{
		Slate->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

float UBallAbilityHUDWidget::GetKeyWidth(const FSlot& InSlot) const
{
	if (InSlot.bSpaceKey) return Look.SpaceKeyWidth;
	float TextWidth = 0.f;
	if (FSlateApplication::IsInitialized() && !InSlot.KeyLabel.IsEmpty())
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		TextWidth = static_cast<float>(Measure->Measure(InSlot.KeyLabel, Look.KeyFont).X);
	}
	// 台形の上の辺の内側に文字が収まる幅
	const float Taper = Look.KeyHeight * Look.KeyTaper;
	return FMath::Max(Look.KeyMinWidth, TextWidth + Look.KeyTextPadding * 2.f + Taper * 2.f);
}

int32 UBallAbilityHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (Slots.Num() == 0) return Layer;

	const FVector2f ScreenSize = FVector2f(AllottedGeometry.GetLocalSize());
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const FSlateFontMeasure* Measure = FSlateApplication::IsInitialized()
		? &FSlateApplication::Get().GetRenderer()->GetFontMeasureService().Get() : nullptr;

	const int32 ShadowLayer = Layer + 1;
	const int32 MainLayer = Layer + 2;
	const int32 TextLayer = Layer + 3;

	// いちばん下（キーの下端）
	const float Bottom = ScreenSize.Y - Look.Margin.Y;
	float X = Look.Margin.X;
	TArray<FVector2f> Points;

	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FSlot& KeySlot = Slots[i];
		const float KeyWidth = GetKeyWidth(KeySlot);
		const float ColumnWidth = FMath::Max(KeyWidth, Look.IconSize);
		const float CenterX = X + ColumnWidth * 0.5f;
		const FLinearColor KeyColor = (KeySlot.bActive ? Look.ActiveColor : Look.KeyColor) * Tint;
		const FLinearColor IconColor = (KeySlot.bActive ? Look.ActiveColor : (KeySlot.bPauseGlyph ? Look.PauseIconColor : Look.IconColor)) * Tint;

		// ---- キーの枠 ----
		const float KeyTop = Bottom - Look.KeyHeight;
		const float Left = CenterX - KeyWidth * 0.5f;
		const float Right = CenterX + KeyWidth * 0.5f;
		TArray<FVector2f> Corners;
		if (KeySlot.bSpaceKey)
		{
			// 横長の角の丸い長方形
			Corners = { FVector2f(Left, Bottom), FVector2f(Left, KeyTop), FVector2f(Right, KeyTop), FVector2f(Right, Bottom) };
		}
		else
		{
			// 台形（上の辺が短い）
			const float Taper = Look.KeyHeight * Look.KeyTaper;
			Corners = { FVector2f(Left, Bottom), FVector2f(Left + Taper, KeyTop), FVector2f(Right - Taper, KeyTop), FVector2f(Right, Bottom) };
		}
		BallAbilityHUD::MakeRoundedPolygon(Corners, Look.CornerRadius, Points);

		const FPaintGeometry Whole = AllottedGeometry.ToPaintGeometry();
		if (Look.ShadowThickness > 0.f)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, ShadowLayer, Whole, Points, ESlateDrawEffect::None,
				Look.ShadowColor * Tint, true, Look.LineThickness + Look.ShadowThickness * 2.f);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, MainLayer, Whole, Points, ESlateDrawEffect::None, KeyColor, true, Look.LineThickness);

		// ---- キーの文字（枠の中央） ----
		const FString Label = KeySlot.bSpaceKey ? FString(TEXT("Space")) : KeySlot.KeyLabel;
		if (!Label.IsEmpty() && Measure != nullptr)
		{
			const FVector2f TextSize = FVector2f(Measure->Measure(Label, Look.KeyFont));
			const FVector2f TextPos(CenterX - TextSize.X * 0.5f, KeyTop + (Look.KeyHeight - TextSize.Y) * 0.5f);
			FSlateDrawElement::MakeText(OutDrawElements, TextLayer, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(TextPos)),
				Label, Look.KeyFont, ESlateDrawEffect::None, KeyColor);
		}

		// ---- アイコン（キーの上） ----
		if (KeySlot.bPauseGlyph && IconBrushes.IsValidIndex(i) && IconBrushes[i].GetResourceObject() == nullptr)
		{
			// 画像が無いときは縦棒2本の「一時停止」記号
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
			const float IconTop = KeyTop - Look.IconKeyGap - Look.IconSize;
			const float BarW = Look.IconSize * 0.22f;
			const float BarH = Look.IconSize * 0.7f;
			const float BarY = IconTop + (Look.IconSize - BarH) * 0.5f;
			const float Gap = Look.IconSize * 0.16f;
			for (int32 b = 0; b < 2; ++b)
			{
				const float BarX = CenterX - Gap * 0.5f - BarW + b * (BarW + Gap);
				FSlateDrawElement::MakeBox(OutDrawElements, MainLayer,
					AllottedGeometry.ToPaintGeometry(FVector2f(BarW, BarH), FSlateLayoutTransform(FVector2f(BarX, BarY))),
					White, ESlateDrawEffect::None, IconColor);
			}
		}
		else if (IconBrushes.IsValidIndex(i) && IconBrushes[i].GetResourceObject() != nullptr)
		{
			const FVector2f IconPos(CenterX - Look.IconSize * 0.5f, KeyTop - Look.IconKeyGap - Look.IconSize);
			FSlateDrawElement::MakeBox(OutDrawElements, MainLayer,
				AllottedGeometry.ToPaintGeometry(FVector2f(Look.IconSize, Look.IconSize), FSlateLayoutTransform(IconPos)),
				&IconBrushes[i], ESlateDrawEffect::None, IconColor);
		}

		X += ColumnWidth + Look.Spacing;
	}
	return TextLayer;
}

// ====================== UBallAbilityHUDComponent ======================

UBallAbilityHUDComponent::UBallAbilityHUDComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	// 初期値: MF と SB（画像は Content/UI/HUD に置いたもの）
	FBallAbilityHUDEntry MF;
	MF.Ability = EBallAbility::MagneticForce;
	MF.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HUD/T_HUD_MagneticForce.T_HUD_MagneticForce")));
	Entries.Add(MF);

	FBallAbilityHUDEntry SB;
	SB.Ability = EBallAbility::SpeedBooster;
	SB.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HUD/T_HUD_SpeedBooster.T_HUD_SpeedBooster")));
	Entries.Add(SB);

	if (!IsRunningDedicatedServer())
	{
		KeyFont = FCoreStyle::GetDefaultFontStyle("Bold", 18);
		KeyFont.OutlineSettings.OutlineSize = 2;
		KeyFont.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.8f);
	}
}

FBallAbilityHUDLook UBallAbilityHUDComponent::MakeLook() const
{
	FBallAbilityHUDLook Look;
	Look.Margin = FVector2f(Margin);
	Look.Spacing = Spacing;
	Look.IconSize = IconSize;
	Look.IconKeyGap = IconKeyGap;
	Look.KeyHeight = KeyHeight;
	Look.KeyMinWidth = KeyMinWidth;
	Look.KeyTextPadding = KeyTextPadding;
	Look.KeyTaper = KeyTaper;
	Look.SpaceKeyWidth = SpaceKeyWidth;
	Look.CornerRadius = CornerRadius;
	Look.LineThickness = LineThickness;
	Look.ShadowThickness = ShadowThickness;
	Look.IconColor = IconColor;
	Look.KeyColor = KeyColor;
	Look.ShadowColor = ShadowColor;
	Look.ActiveColor = ActiveColor;
	Look.PauseIconColor = PauseIconColor;
	Look.KeyFont = KeyFont;
	return Look;
}

FKey UBallAbilityHUDComponent::FindKeyForAction(const APlayerController* PC, const UInputAction* Action) const
{
	if (PC == nullptr || Action == nullptr) return EKeys::Invalid;
	const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (Input == nullptr) return EKeys::Invalid;

	// PreferredIMC（IMC_General）に割り当てがあれば、IMC_Debug など他の IMC より先にそれを使う
	if (const UInputMappingContext* IMC = PreferredIMC.LoadSynchronous())
	{
		FKey OtherKey = EKeys::Invalid; // キーボードのキーが無いときに出す、ゲームパッドやマウスのボタン
		for (const FEnhancedActionKeyMapping& Mapping : IMC->GetMappings())
		{
			if (Mapping.Action != Action || !Mapping.Key.IsValid()) continue;
			if (!Mapping.Key.IsGamepadKey() && !Mapping.Key.IsMouseButton() && !Mapping.Key.IsTouch()) return Mapping.Key;
			if (!OtherKey.IsValid()) OtherKey = Mapping.Key;
		}
		if (OtherKey.IsValid()) return OtherKey;
	}

	const TArray<FKey> Keys = Input->QueryKeysMappedToAction(Action);
	// キーボードのキーを優先する（ゲームパッドのボタンも割り当ててあるときのため）
	for (const FKey& Key : Keys)
	{
		if (!Key.IsGamepadKey() && !Key.IsMouseButton() && !Key.IsTouch()) return Key;
	}
	return Keys.Num() > 0 ? Keys[0] : EKeys::Invalid;
}

void UBallAbilityHUDComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;

	if (HUDWidget == nullptr)
	{
		HUDWidget = CreateWidget<UBallAbilityHUDWidget>(PC, UBallAbilityHUDWidget::StaticClass());
		if (HUDWidget == nullptr) return;
		HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		HUDWidget->AddToViewport(ZOrder);
	}
	HUDWidget->SetLook(MakeLook());

	// アイコンを読み込む（初回と、詳細パネルで変えたとき）
	LoadedIcons.SetNum(Entries.Num());
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		if (LoadedIcons[i] == nullptr || LoadedIcons[i] != Entries[i].Icon.Get())
		{
			LoadedIcons[i] = Entries[i].Icon.IsNull() ? nullptr : Entries[i].Icon.LoadSynchronous();
		}
	}

	TArray<UBallAbilityHUDWidget::FSlot> Slots;

	// 一時停止の項目（常に先頭）
	if (bShowPause)
	{
		if (LoadedPauseIcon == nullptr || LoadedPauseIcon != PauseIcon.Get())
		{
			LoadedPauseIcon = PauseIcon.IsNull() ? nullptr : PauseIcon.LoadSynchronous();
		}
		FKey PauseKey = EKeys::Invalid;
		if (const UBallPauseMenuComponent* Menu = PC->FindComponentByClass<UBallPauseMenuComponent>())
		{
			PauseKey = FindKeyForAction(PC, Menu->GetPauseAction());
		}
		if (!PauseKey.IsValid()) PauseKey = FallbackPauseKey;

		UBallAbilityHUDWidget::FSlot Slot;
		Slot.Icon = LoadedPauseIcon;
		Slot.bPauseGlyph = true;
		Slot.bSpaceKey = (PauseKey == EKeys::SpaceBar);
		Slot.KeyLabel = PauseKey.IsValid() ? PauseKey.GetDisplayName(false).ToString() : FString(TEXT("Esc"));
		Slots.Add(Slot);
	}

	const APawn* Pawn = PC->GetPawn();
	for (int32 i = 0; Pawn != nullptr && i < Entries.Num(); ++i)
	{
		const UBallAbilityComponent* Ability = UBallAbilityComponent::FindAbility(Pawn, Entries[i].Ability);
		if (Ability == nullptr) continue;
		if (!bShowLockedAbilities && !Ability->IsAbilityUsable()) continue;

		UBallAbilityHUDWidget::FSlot Slot;
		Slot.Icon = LoadedIcons[i];
		const FKey Key = FindKeyForAction(PC, Ability->GetInputAction());
		Slot.bSpaceKey = (Key == EKeys::SpaceBar);
		Slot.KeyLabel = Key.IsValid() ? Key.GetDisplayName(false).ToString() : FString(TEXT("?"));
		Slot.bActive = bHighlightWhileActive && Ability->IsAbilityActive();
		Slots.Add(Slot);
	}
	HUDWidget->SetSlots(Slots);
}

void UBallAbilityHUDComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget != nullptr)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
