// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// タイトル画面のレベル（Lvl_Title）用の GameMode。鉄球は出さず、タイトル画面（UBallTitleWidget）を出す。
// GAME START でゲーム本編のレベルを開く。ロゴなどの中身は、これを親にした BP の詳細パネル「Title」で設定する。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BallTitleWidget.h"
#include "BallTitleGameMode.generated.h"

UCLASS(PrioritizeCategories=("Title"))
class BALLCONTROLLER_API ABallTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABallTitleGameMode();

	// タイトル画面に出す内容（ロゴ・ボタンの文字・トラックパッドの案内など）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title", meta=(ShowOnlyInnerProperties))
	FBallTitleScreenData Screen;

	// GAME START で開くレベル
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title")
	TSoftObjectPtr<UWorld> GameLevel;

	// GAME START を押してから、ロゴやボタンが消えるまでの時間（秒）。背景は残る。0 なら即座にレベルを切り替える。
	// そのあと背景の黒が晴れる時間は、BP_SteelBallGameMode の「FadeIn」で設定する
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Fade", meta=(ClampMin="0.0", Units="s"))
	float FadeTime = 0.8f;

	// [Claude 12/12] New Game / Continue を押したあと、右下に出す表示
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Loading")
	TSubclassOf<UUserWidget> LoadingWidgetClass;

	// 使うウィジェットのクラス。ふつうはこのままでよい（UBallTitleWidget を親にした WBP に差し替えることもできる）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Advanced")
	TSubclassOf<UBallTitleWidget> WidgetClass;

	// GAME START を押したのと同じ。BP から呼んでもよい
	UFUNCTION(BlueprintCallable, Category="Title")
	void StartGame();

	// [12/12] Continue を押したのと同じ。セーブを読んで続きから始める
	UFUNCTION(BlueprintCallable, Category="Title")
	void ContinueGame();

protected:
	virtual void BeginPlay() override;

private:
	void OpenGameLevel();
	FTimerHandle OpenLevelTimer;
	bool bStarting = false;
	void BeginLevelChange(); // [12/12] 共通: 画面を消してからレベルを開く

	// [Claude 12/12] 画面が消え終わり、レベルの先読みも終わったら開く
	bool bFadeDone = false;
	bool bPreloadDone = false;
	void OnFadeDone();
	void TryOpenGameLevel();

	UPROPERTY(Transient)
	TObjectPtr<UBallTitleWidget> TitleWidget;
};
