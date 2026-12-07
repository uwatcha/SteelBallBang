// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// タイトル画面のレベル用の GameMode。

#include "BallTitleGameMode.h"

#include "Components/Button.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "BallLog.h"

ABallTitleGameMode::ABallTitleGameMode()
{
	// タイトルでは鉄球を出さない。コントローラーは標準の PlayerController
	DefaultPawnClass = nullptr;
	PlayerControllerClass = APlayerController::StaticClass();
	WidgetClass = UBallTitleWidget::StaticClass();
	GameLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Lvl_ThirdPerson.Lvl_ThirdPerson")));
}

void ABallTitleGameMode::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !WidgetClass) return;

	TitleWidget = CreateWidget<UBallTitleWidget>(PC, WidgetClass);
	if (!TitleWidget) return;

	TitleWidget->SetScreenData(Screen);
	TitleWidget->OnStart.AddUObject(this, &ABallTitleGameMode::StartGame);
	TitleWidget->AddToViewport();

	// マウス（トラックパッド）でボタンを押せるようにする。Enter / Space でも押せるようにボタンにフォーカスを当てる
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	if (UButton* Button = TitleWidget->GetStartButton())
	{
		Mode.SetWidgetToFocus(Button->TakeWidget());
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
}

void ABallTitleGameMode::StartGame()
{
	if (GameLevel.IsNull())
	{
		SB_LOG(LogTemp, Warning, TEXT("GameLevel が設定されていません"));
		return;
	}
	if (bStarting) return; // 連打対策
	bStarting = true;

	// ロゴやボタンだけを消して、背景（黒）だけを残してから切り替える。黒は本編側の開始時に晴らす
	if (TitleWidget && FadeTime > 0.f)
	{
		TitleWidget->FadeOutContent(FadeTime);
	}
	GetWorldTimerManager().SetTimer(OpenLevelTimer, this, &ABallTitleGameMode::OpenGameLevel, FMath::Max(FadeTime, 0.01f), false);
}

void ABallTitleGameMode::OpenGameLevel()
{
	// 次のレベルではゲーム用のコントローラーが入力モードを決めるので、ここでは戻しておくだけ
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, GameLevel);
}
