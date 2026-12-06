// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
#include "BallSpeechBubbleComponent.h"

#include "ABallGameMode.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"

// ====================== UBallSpeechBubbleWidget ======================

TSharedRef<SWidget> UBallSpeechBubbleWidget::RebuildWidget()
{
	// Widget Blueprint を使わず、ここで部品を組み立てる
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UBallSpeechBubbleWidget::BuildLayout()
{
	// 画面全体の Canvas Panel。フキダシはこの上の好きな位置に置く
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BubbleCanvas"));
	WidgetTree->RootWidget = Canvas;

	// フキダシ本体（上: 角の丸い箱と中身、下: しっぽ）
	Bubble = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Bubble"));
	Bubble->SetRenderTransformPivot(FVector2D(0.5, 1.0)); // しっぽの先を中心に膨らむ
	if (UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Bubble))
	{
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetAlignment(FVector2D(0.5, 1.0)); // 下の中央（しっぽの先）を位置に合わせる
	}

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BubbleBackground"));
	Background->SetHorizontalAlignment(HAlign_Center);
	Background->SetVerticalAlignment(VAlign_Center);
	if (UVerticalBoxSlot* BoxSlot = Bubble->AddChildToVerticalBox(Background))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// 中身: 絵文字の画像か文字のどちらかを出す
	Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BubbleContent"));
	Background->SetContent(Content);

	Emoji = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BubbleEmoji"));
	if (UVerticalBoxSlot* EmojiSlot = Content->AddChildToVerticalBox(Emoji))
	{
		EmojiSlot->SetHorizontalAlignment(HAlign_Center);
	}

	TextBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BubbleTextBox"));
	if (UVerticalBoxSlot* TextSlot = Content->AddChildToVerticalBox(TextBox))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
	}
	Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BubbleText"));
	Text->SetAutoWrapText(true);
	Text->SetJustification(ETextJustify::Center);
	TextBox->SetContent(Text);

	// しっぽ: 文字の「▼」を箱と同じ色で、箱の下端に少し重ねて出す
	Tail = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BubbleTail"));
	Tail->SetText(FText::FromString(TEXT("▼")));
	Bubble->AddChildToVerticalBox(Tail);
}

UCanvasPanelSlot* UBallSpeechBubbleWidget::GetBubbleSlot() const
{
	return Bubble ? Cast<UCanvasPanelSlot>(Bubble->Slot) : nullptr;
}

void UBallSpeechBubbleWidget::ApplyLook(const FBallSpeechBubbleLook& Look)
{
	if (Background == nullptr) return;

	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FLinearColor::White);
	const float R = Look.CornerRadius;
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(R, R, R, R), FSlateColor(Look.OutlineColor), Look.OutlineWidth);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Background->SetBrush(Brush);
	Background->SetBrushColor(Look.BackgroundColor);
	Background->SetPadding(Look.Padding);

	TextBox->SetMaxDesiredWidth(Look.MaxWidth);
	Text->SetFont(Look.Font);
	Text->SetColorAndOpacity(FSlateColor(Look.TextColor));

	const bool bTail = Look.TailSize > 0.f;
	Tail->SetVisibility(bTail ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bTail)
	{
		FSlateFontInfo TailFont = Look.Font;
		TailFont.Size = Look.TailSize;
		TailFont.OutlineSettings = FFontOutlineSettings::NoOutline;
		Tail->SetFont(TailFont);
		Tail->SetColorAndOpacity(FSlateColor(Look.BackgroundColor));
		if (UVerticalBoxSlot* TailSlot = Cast<UVerticalBoxSlot>(Tail->Slot))
		{
			TailSlot->SetHorizontalAlignment(HAlign_Center);
			// 文字の上の余白の分と枠線の分だけ上に重ねて、箱としっぽをつなげる
			TailSlot->SetPadding(FMargin(0.f, -Look.TailSize * 0.55f - Look.OutlineWidth, 0.f, 0.f));
		}
		// 位置と角度は Render Transform で変える（レイアウトは変わらないので、フキダシの位置の基準はそのまま）
		FWidgetTransform TailTransform;
		TailTransform.Translation = Look.TailOffset;
		TailTransform.Angle = Look.TailAngle;
		Tail->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Tail->SetRenderTransform(TailTransform);
	}
}

void UBallSpeechBubbleWidget::SetBubbleText(const FText& InText)
{
	if (Text == nullptr) return;
	Text->SetText(InText);
	TextBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	Emoji->SetVisibility(ESlateVisibility::Collapsed);
}

void UBallSpeechBubbleWidget::SetBubbleEmoji(UTexture2D* Texture, float Size)
{
	if (Emoji == nullptr) return;
	Emoji->SetBrushFromTexture(Texture, false);
	Emoji->SetDesiredSizeOverride(FVector2D(Size, Size));
	Emoji->SetVisibility(ESlateVisibility::HitTestInvisible);
	TextBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UBallSpeechBubbleWidget::SetBubblePosition(const FVector2D& Position)
{
	if (UCanvasPanelSlot* CanvasSlot = GetBubbleSlot())
	{
		CanvasSlot->SetPosition(Position);
	}
}

void UBallSpeechBubbleWidget::SetBubbleOpacityAndScale(float Opacity, float Scale)
{
	if (Bubble == nullptr) return;
	Bubble->SetRenderOpacity(Opacity);
	Bubble->SetRenderScale(FVector2D(Scale, Scale));
}

// ====================== UBallSpeechBubbleComponent ======================

UBallSpeechBubbleComponent::UBallSpeechBubbleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 一時停止中もフキダシを隠すために Tick する（時間は進めない）
	PrimaryComponentTick.bTickEvenWhenPaused = true;

	if (!IsRunningDedicatedServer())
	{
		Font = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	}
}

void UBallSpeechBubbleComponent::BeginPlay()
{
	Super::BeginPlay();
	LastSpawnTime = GetWorld()->GetTimeSeconds();
	if (ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>())
	{
		PawnDiedHandle = GameMode->OnPawnDied.AddUObject(this, &UBallSpeechBubbleComponent::HandlePawnDied);
		RespawnedHandle = GameMode->OnPlayerRespawned.AddUObject(this, &UBallSpeechBubbleComponent::HandlePlayerRespawned);
		CheckpointHandle = GameMode->OnCheckpointChanged.AddUObject(this, &UBallSpeechBubbleComponent::HandleCheckpointChanged);
	}
}

void UBallSpeechBubbleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (ABallGameMode* GameMode = World->GetAuthGameMode<ABallGameMode>())
		{
			GameMode->OnPawnDied.Remove(PawnDiedHandle);
			GameMode->OnPlayerRespawned.Remove(RespawnedHandle);
			GameMode->OnCheckpointChanged.Remove(CheckpointHandle);
		}
	}
	if (BubbleWidget != nullptr)
	{
		BubbleWidget->RemoveFromParent();
		BubbleWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UBallSpeechBubbleComponent::HandlePawnDied(AController* Controller)
{
	if (Controller == GetOwner()) ShowFallEmoji();
}

void UBallSpeechBubbleComponent::HandlePlayerRespawned(AController* Controller)
{
	if (Controller == GetOwner()) LastSpawnTime = GetWorld()->GetTimeSeconds();
}

void UBallSpeechBubbleComponent::HandleCheckpointChanged(APlayerStart* Checkpoint)
{
	bool bAlreadyVisited = false;
	VisitedCheckpoints.Add(Checkpoint, &bAlreadyVisited);
	if (bCheckpointOnlyFirstVisit && bAlreadyVisited) return;
	// 最初の部屋 A など: 初めて今のチェックポイントになったときは出さない
	if (!bAlreadyVisited && Checkpoint != nullptr && SkipFirstCheckpointTags.Contains(Checkpoint->PlayerStartTag)) return;
	if (GetWorld()->GetTimeSeconds() - LastSpawnTime < IgnoreCheckpointAfterSpawnSeconds) return;
	ShowCheckpointEmoji();
}

void UBallSpeechBubbleComponent::ShowCheckpointEmoji()
{
	ShowRandomEmoji(TArray<UTexture2D*>(CheckpointEmojis));
}

void UBallSpeechBubbleComponent::ShowFallEmoji()
{
	ShowRandomEmoji(TArray<UTexture2D*>(FallEmojis));
}

void UBallSpeechBubbleComponent::ShowRandomEmoji(const TArray<UTexture2D*>& Emojis)
{
	// 直前と同じ絵文字は、ほかに候補があれば選ばない（空の要素は選ばない）
	TArray<UTexture2D*> Candidates;
	TArray<UTexture2D*> All;
	for (UTexture2D* Texture : Emojis)
	{
		if (Texture == nullptr) continue;
		All.Add(Texture);
		if (Texture != LastShownEmoji.Get()) Candidates.Add(Texture);
	}
	if (All.Num() == 0) return;
	const TArray<UTexture2D*>& Pool = Candidates.Num() > 0 ? Candidates : All;
	ShowEmoji(Pool[FMath::RandRange(0, Pool.Num() - 1)]);
}

void UBallSpeechBubbleComponent::ShowEmoji(UTexture2D* Texture)
{
	if (Texture == nullptr || !BeginShow()) return;
	LastShownEmoji = Texture;
	BubbleWidget->SetBubbleEmoji(Texture, EmojiSize);
}

void UBallSpeechBubbleComponent::ShowText(const FText& InText)
{
	if (InText.IsEmpty() || !BeginShow()) return;
	BubbleWidget->SetBubbleText(InText);
}

bool UBallSpeechBubbleComponent::BeginShow()
{
	if (BubbleWidget == nullptr)
	{
		APlayerController* PC = Cast<APlayerController>(GetOwner());
		if (PC == nullptr || !PC->IsLocalController()) return false;
		BubbleWidget = CreateWidget<UBallSpeechBubbleWidget>(PC, UBallSpeechBubbleWidget::StaticClass());
		if (BubbleWidget == nullptr) return false;
		BubbleWidget->SetVisibility(ESlateVisibility::Collapsed);
		BubbleWidget->AddToViewport(ZOrder); // ここで RebuildWidget が呼ばれて部品ができる
	}
	BubbleWidget->ApplyLook(MakeLook()); // 詳細パネルで変えた値を、次に出すときから使う
	bShowing = true;
	Elapsed = 0.f;
	// 位置は次の Tick で合わせる（それまでは隠しておく）
	SetWidgetVisible(false);
	return true;
}

void UBallSpeechBubbleComponent::HideBubble()
{
	bShowing = false;
	SetWidgetVisible(false);
}

FBallSpeechBubbleLook UBallSpeechBubbleComponent::MakeLook() const
{
	FBallSpeechBubbleLook Look;
	Look.Font = Font;
	Look.TextColor = TextColor;
	Look.BackgroundColor = BackgroundColor;
	Look.OutlineColor = OutlineColor;
	Look.OutlineWidth = OutlineWidth;
	Look.CornerRadius = CornerRadius;
	Look.Padding = Padding;
	Look.MaxWidth = MaxWidth;
	Look.TailSize = TailSize;
	Look.TailOffset = TailOffset;
	Look.TailAngle = TailAngle;
	Look.EmojiSize = EmojiSize;
	return Look;
}

void UBallSpeechBubbleComponent::SetWidgetVisible(bool bVisible)
{
	if (BubbleWidget == nullptr) return;
	const ESlateVisibility Wanted = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (BubbleWidget->GetVisibility() != Wanted) BubbleWidget->SetVisibility(Wanted);
}

void UBallSpeechBubbleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bShowing || BubbleWidget == nullptr) return;

	// 一時停止中は隠して、時間も止める（再開したら続きから出す）
	if (UGameplayStatics::IsGamePaused(this))
	{
		SetWidgetVisible(false);
		return;
	}

	Elapsed += DeltaTime;
	const float FadeSeconds = FMath::Max(FadeOutSeconds, 0.f);
	if (Elapsed >= DisplaySeconds + FadeSeconds)
	{
		HideBubble();
		return;
	}

	// 今の鉄球（死んで落ちている鉄球、または復活した新しい鉄球）の頭の上
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn == nullptr)
	{
		SetWidgetVisible(false);
		return;
	}
	FVector Origin, Extent;
	Pawn->GetActorBounds(true, Origin, Extent);
	if (Extent.IsNearlyZero()) Origin = Pawn->GetActorLocation();
	const FVector WorldLocation = Origin + FVector(0.0, 0.0, Extent.Z) + WorldOffset;

	FVector2D WidgetPosition;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, WorldLocation, WidgetPosition, false))
	{
		// カメラの後ろなど、画面に写せないときは隠す
		SetWidgetVisible(false);
		return;
	}
	BubbleWidget->SetBubblePosition(WidgetPosition + ScreenOffset);

	const float Opacity = (Elapsed > DisplaySeconds && FadeSeconds > 0.f)
		? 1.f - (Elapsed - DisplaySeconds) / FadeSeconds
		: 1.f;
	const float Scale = (PopInSeconds > 0.f && Elapsed < PopInSeconds)
		? FMath::InterpEaseOut(PopInStartScale, 1.f, Elapsed / PopInSeconds, 2.f)
		: 1.f;
	BubbleWidget->SetBubbleOpacityAndScale(FMath::Clamp(Opacity, 0.f, 1.f), Scale);
	SetWidgetVisible(true);
}
