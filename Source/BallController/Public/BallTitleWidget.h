// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// タイトル画面。上にゲームロゴ（未設定なら仮の文字）、その下に GAME START ボタン、下に「トラックパッドで遊べる」案内。
// 配置は C++ で組むので Widget Blueprint は不要。中身は BallTitleGameMode（を親にした BP）の詳細パネル「Title」で設定する。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BallTitleWidget.generated.h"

class UButton;
class UTexture2D;

/** タイトル画面に出す内容。BallTitleGameMode の詳細パネルで設定する */
USTRUCT(BlueprintType)
struct FBallTitleScreenData
{
	GENERATED_BODY()

	// ゲームロゴの画像。空のあいだは下の Title Text を仮のロゴとして出す
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Logo")
	TObjectPtr<UTexture2D> Logo;

	// ロゴが未設定のときに出す仮の文字
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Logo")
	FText TitleText = NSLOCTEXT("BallTitle", "DefaultTitle", "Steel Ball Bang !!");

	// ロゴの枠の最大の大きさ（画面 1920x1080 のときのピクセル数）。画像は縦横比を保ってこの枠に収まる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Logo")
	FVector2D LogoMaxSize = FVector2D(1100.0, 420.0);

	// 新規開始ボタンの文字（セーブがあっても、押すと最初から始める）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start")
	FText StartText = NSLOCTEXT("BallTitle", "DefaultStart", "New Game");

	// [12/12] セーブがあるときだけ New Game の右に出る、続きから始めるボタンの文字。大きさ・色・フォントは New Game と同じ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start")
	FText ContinueText = NSLOCTEXT("BallTitle", "DefaultContinue", "Continue");

	// [12/12] New Game と Continue の間の余白
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start", meta=(ClampMin="0.0"))
	float ButtonGap = 40.f;

	// スタートボタンの大きさ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start")
	FVector2D StartButtonSize = FVector2D(420.0, 96.0);

	// Close ボタン（GAME START の下）の文字。押すとゲームを終了する
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Close")
	FText CloseText = NSLOCTEXT("BallTitle", "DefaultClose", "Close");

	// Close ボタンの大きさ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Close")
	FVector2D CloseButtonSize = FVector2D(420.0, 72.0);

	// GAME START の下の余白
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Close")
	float CloseTopMargin = 24.f;

	// Close ボタンの色（ボタンの標準の見た目にかける色）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Close")
	FLinearColor CloseButtonColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);

	// Close ボタンの文字の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Close")
	FLinearColor CloseTextColor = FLinearColor::Black;

	// 下に出す案内の画像（例: Content/UI/T_ControlsPanel）。空なら画像なしで文字だけ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	TObjectPtr<UTexture2D> HintImage;

	// 案内の画像の高さ（横幅は縦横比から決まる）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	float HintImageHeight = 200.f;

	// 案内の画像の上の余白
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	float HintTopMargin = 80.f;

	// 案内の文字の上の余白（画像があるとき）。画像がないときは Hint Top Margin を使う
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	float HintTextTopMargin = 20.f;

	// 下に出す案内の文字。空なら出さない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint", meta=(MultiLine=true))
	FText HintText = NSLOCTEXT("BallTitle", "DefaultHint", "No mouse needed - a trackpad is all you need to play.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FSlateFontInfo StartFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FSlateFontInfo HintFont;

	// 背景の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FLinearColor BackgroundColor = FLinearColor::Black;

	// 文字の色（ボタンの文字は除く）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FLinearColor TextColor = FLinearColor::White;

	// スタートボタンの色（ボタンの標準の見た目にかける色）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FLinearColor StartButtonColor = FLinearColor::White;

	// スタートボタンの文字の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Look")
	FLinearColor StartTextColor = FLinearColor::Black;

	FBallTitleScreenData();
};

DECLARE_MULTICAST_DELEGATE(FOnBallTitleStart);
DECLARE_MULTICAST_DELEGATE(FOnBallTitleContinue); // [12/12]

UCLASS()
class BALLCONTROLLER_API UBallTitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetScreenData(const FBallTitleScreenData& InData) { Data = InData; }

	// GAME START が押されたときの通知（BallTitleGameMode がレベルを開く）
	FOnBallTitleStart OnStart;

	// [12/12] Continue が押されたときの通知
	FOnBallTitleContinue OnContinue;

	// [12/12] セーブがあるか。true のときだけ Continue を出す（AddToViewport の前に呼ぶ）
	void SetHasSave(bool bInHasSave) { bHasSave = bInHasSave; }

	// [12/12] 最初にフォーカスを当てるボタン（Continue があれば Continue、なければ New Game）
	UButton* GetFocusButton() const { return ContinueButton ? ContinueButton : StartButton; }

	// 背景を残して、ロゴ・ボタン・案内を Duration 秒かけて透明にする
	void FadeOutContent(float Duration) { FadeDuration = Duration; FadeElapsed = 0.f; }

	// キー操作用に、最初にフォーカスを当てるボタン
	UButton* GetStartButton() const { return StartButton; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	FBallTitleScreenData Data;

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ContinueButton;

	bool bHasSave = false;

	bool bStarted = false;

	// FadeOutContent の進み具合（FadeDuration が 0 の間は何もしない）
	float FadeDuration = 0.f;
	float FadeElapsed = 0.f;

	void BuildLayout();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleContinueClicked();

	// Close: ゲームを終了する（PIE ではプレイを止める）
	UFUNCTION()
	void HandleCloseClicked();
};
