// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// Esc（Pause Action）でポーズ画面を開く。

#include "BallPauseMenuComponent.h"

#include "BallAbilityPickup.h"
#include "BallAbilitySubsystem.h"
#include "BallLog.h"
#include "BallPauseMenuWidget.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"

UBallPauseMenuComponent::UBallPauseMenuComponent()
{
	// 入力のバインドを、InputComponent ができるまで Tick で試す
	PrimaryComponentTick.bCanEverTick = true;

	TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 56);
	HintFont = FCoreStyle::GetDefaultFontStyle("Regular", 20);
	TitleLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Lvl_Title.Lvl_Title")));
	QuitFont = FCoreStyle::GetDefaultFontStyle("Bold", 28);
}

void UBallPauseMenuComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TryBindInput();
	// バインドできたら Tick は要らない
	if (bIsInputBound) SetComponentTickEnabled(false);
}

void UBallPauseMenuComponent::TryBindInput()
{
	if (bIsInputBound) return;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PC->InputComponent);
	if (EIC == nullptr) return; // まだ作られていない。次の Tick で再挑戦する

	if (PauseAction)
	{
		BindingHandles.Add(EIC->BindAction(PauseAction, ETriggerEvent::Started, this, &UBallPauseMenuComponent::OnPausePressed).GetHandle());
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("BallPauseMenuComponent: Pause Action が未設定です"));
	}

	if (PauseMappingContext)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(PauseMappingContext, MappingPriority);
			MappedPlayer = PC->GetLocalPlayer();
		}
	}
	bIsInputBound = true;
}

void UBallPauseMenuComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PC->InputComponent))
		{
			for (const uint32 Handle : BindingHandles) EIC->RemoveBindingByHandle(Handle);
		}
	}
	BindingHandles.Reset();
	bIsInputBound = false;

	if (ULocalPlayer* LocalPlayer = MappedPlayer.Get())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->RemoveMappingContext(PauseMappingContext);
		}
	}
	MappedPlayer.Reset();

	if (MenuWidget)
	{
		MenuWidget->RemoveFromParent();
		MenuWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UBallPauseMenuComponent::OnPausePressed()
{
	OpenMenu();
}

bool UBallPauseMenuComponent::IsMenuOpen() const
{
	return MenuWidget != nullptr && !MenuWidget->IsClosed();
}

void UBallPauseMenuComponent::OpenMenu()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr || !PC->IsLocalController()) return;
	// 能力説明パネルなどで、すでにゲームが止まっているときは開かない
	if (IsMenuOpen() || PC->IsPaused()) return;

	UWorld* World = GetWorld();
	const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());

	FBallPauseMenuContent Content;
	Content.Title = Title;
	Content.Hint = Hint;
	Content.EmptyText = EmptyText;
	Content.MinDisplaySeconds = MinDisplaySeconds;
	Content.PageSize = PageSize;
	Content.ArrowSize = ArrowSize;
	Content.ArrowMargin = ArrowMargin;
	Content.TitleFont = TitleFont;
	Content.HintFont = HintFont;
	Content.ScreenDimColor = ScreenDimColor;
	Content.TextColor = TextColor;
	Content.ArrowColor = ArrowColor;
	Content.ArrowHoverColor = ArrowHoverColor;
	Content.QuitText = QuitText;
	Content.QuitButtonSize = QuitButtonSize;
	Content.QuitMargin = QuitMargin;
	Content.QuitButtonColor = QuitButtonColor;
	Content.QuitTextColor = QuitTextColor;
	Content.QuitFont = QuitFont;
	Content.TitleLevel = TitleLevel;

	// Pause Action のキーでも閉じられるようにする（Esc はウィジェット側で常に閉じる）
	if (Input && PauseAction)
	{
		Content.CloseKeys = Input->QueryKeysMappedToAction(PauseAction);
	}

	// 取得した能力のページを、EBallAbility の順（MF → SB）に並べる。取っていない能力は飛ばす
	const UBallAbilitySubsystem* Abilities = World ? World->GetSubsystem<UBallAbilitySubsystem>() : nullptr;
	const UEnum* Enum = StaticEnum<EBallAbility>();
	// 最後の1つは自動で付く _MAX なので除く
	for (int32 i = 0; Abilities && i < Enum->NumEnums() - 1; ++i)
	{
		const EBallAbility Type = static_cast<EBallAbility>(Enum->GetValueByIndex(i));
		if (!Abilities->IsAbilityUnlocked(Type)) continue;

		// 中身は、同じ能力の取得アイテムの Panel をそのまま使う（取った後も隠れているだけで残っている）
		FBallAbilityPanelData Page;
		for (TActorIterator<ABallAbilityPickup> It(World); It; ++It)
		{
			if (It->GetAbility() == Type && !It->GetPanelData().Title.IsEmpty())
			{
				Page = It->GetPanelData();
				break;
			}
		}
		// 取得アイテムが見つからない（デバッグで全取得したなど）ときは、能力の種類の名前だけのページにする
		if (Page.Title.IsEmpty())
		{
			Page.Title = Enum->GetDisplayNameTextByIndex(i);
		}
		Content.AbilityPages.Add(Page);
	}

	MenuWidget = CreateWidget<UBallPauseMenuWidget>(PC, UBallPauseMenuWidget::StaticClass());
	if (MenuWidget == nullptr) return;
	MenuWidget->SetContent(Content);
	// ほかの UI（能力説明パネル・カーソル）より手前に出す。一時停止と入力の切り替えはウィジェットが開いたときにする
	MenuWidget->AddToViewport(ZOrder);
}
