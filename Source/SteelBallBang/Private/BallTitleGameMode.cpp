// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// タイトル画面のレベル用の GameMode。

#include "BallTitleGameMode.h"

#include "Components/Button.h"
#include "Engine/World.h"
#include "Engine/Engine.h"                     // [Claude 12/15]
#include "GameFramework/GameUserSettings.h"  // [Claude 12/15]
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "BallLog.h"
#include "BallSaveSubsystem.h" // [Claude 12/12]
#include "BallLoadingWidget.h" // [Claude 12/12]
#include "UObject/UObjectGlobals.h" // [Claude 12/12] LoadPackageAsync

ABallTitleGameMode::ABallTitleGameMode()
{
	// タイトルでは鉄球を出さない。コントローラーは標準の PlayerController
	DefaultPawnClass = nullptr;
	PlayerControllerClass = APlayerController::StaticClass();
	WidgetClass = UBallTitleWidget::StaticClass();
	LoadingWidgetClass = UBallLoadingWidget::StaticClass(); // [Claude 12/12]
	GameLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Lvl_ThirdPerson.Lvl_ThirdPerson")));
}

void ABallTitleGameMode::BeginPlay()
{
	Super::BeginPlay();

	// [Claude 12/15] フレームレートの上限は 60 に固定（ゲームに FPS の設定はない）。
	// 上限を入れる前のビルドで遊んだ PC には、上限なし（0）の設定が保存されて残っているので、起動のたびに直す
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		if (!FMath::IsNearlyEqual(Settings->GetFrameRateLimit(), 60.f))
		{
			Settings->SetFrameRateLimit(60.f);
			Settings->ApplyNonResolutionSettings(); // 画面の大きさ・全画面は触らない
			Settings->SaveSettings();
		}
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !WidgetClass) return;

	TitleWidget = CreateWidget<UBallTitleWidget>(PC, WidgetClass);
	if (!TitleWidget) return;

	TitleWidget->SetScreenData(Screen);
	// [Claude 12/12] セーブがあるときだけ Continue を出す
	const UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this);
	TitleWidget->SetHasSave(SaveSystem && SaveSystem->HasSave());
	TitleWidget->OnStart.AddUObject(this, &ABallTitleGameMode::StartGame);
	TitleWidget->OnContinue.AddUObject(this, &ABallTitleGameMode::ContinueGame);
	TitleWidget->AddToViewport();

	// マウス（トラックパッド）でボタンを押せるようにする。Enter / Space でも押せるようにボタンにフォーカスを当てる
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	if (UButton* Button = TitleWidget->GetFocusButton())
	{
		Mode.SetWidgetToFocus(Button->TakeWidget());
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);

	// [Claude 12/15] 動作確認用: 起動時の引数 -SBBAutoNewGame があれば、New Game を押したのと同じことをする
	// （パッケージ版で、タイトル → 本編の切り替えを人の操作なしで試すため）
	if (FParse::Param(FCommandLine::Get(), TEXT("SBBAutoNewGame")))
	{
		StartGame();
	}
}

void ABallTitleGameMode::StartGame()
{
	if (bStarting) return;
	// [Claude 12/12] New Game: セーブを消して最初から
	if (UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this)) SaveSystem->NewGame();
	BeginLevelChange();
}

// [Claude 12/12]
void ABallTitleGameMode::ContinueGame()
{
	if (bStarting) return;
	if (UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this)) SaveSystem->RequestContinue();
	BeginLevelChange();
}

void ABallTitleGameMode::BeginLevelChange()
{
	if (GameLevel.IsNull())
	{
		SB_LOG(LogTemp, Warning, TEXT("GameLevel が設定されていません"));
		return;
	}
	if (bStarting) return; // 連打対策
	bStarting = true;

	// [Claude 12/12] 右下に Loading を出す。本編側でも、明るくなり始めるまで出し続ける
	if (UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this)) SaveSystem->RequestLoadingScreen();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && LoadingWidgetClass)
	{
		if (UUserWidget* Loading = CreateWidget<UUserWidget>(PC, LoadingWidgetClass))
		{
			Loading->SetVisibility(ESlateVisibility::HitTestInvisible);
			Loading->AddToViewport(100);
		}
	}

	// ロゴやボタンだけを消して、背景（黒）だけを残してから切り替える。黒は本編側の開始時に晴らす
	if (TitleWidget && FadeTime > 0.f)
	{
		TitleWidget->FadeOutContent(FadeTime);
	}
	GetWorldTimerManager().SetTimer(OpenLevelTimer, this, &ABallTitleGameMode::OnFadeDone, FMath::Max(FadeTime, 0.01f), false);

	// [Claude 12/12] レベルを裏で読み込む（非同期）。読み込み中も画面は更新され、重い処理のときだけ円が止まる
	LoadPackageAsync(GameLevel.ToSoftObjectPath().GetLongPackageName(), FLoadPackageAsyncDelegate::CreateWeakLambda(this,
		[this](const FName&, UPackage* Package, EAsyncLoadingResult::Type)
		{
			// 失敗しても、このあとの Open Level が普通に読み込むので、先へ進む
			if (UBallSaveSubsystem* SaveSystem = UBallSaveSubsystem::Get(this))
			{
				SaveSystem->PreloadedLevel = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
			}
			bPreloadDone = true;
			TryOpenGameLevel();
		}));
}

// [Claude 12/12]
void ABallTitleGameMode::OnFadeDone()
{
	bFadeDone = true;
	TryOpenGameLevel();
}

// [Claude 12/12]
void ABallTitleGameMode::TryOpenGameLevel()
{
	if (bFadeDone && bPreloadDone) OpenGameLevel();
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
