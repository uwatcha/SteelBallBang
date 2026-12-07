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

	// スタートボタンの文字
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start")
	FText StartText = NSLOCTEXT("BallTitle", "DefaultStart", "GAME START");

	// スタートボタンの大きさ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Start")
	FVector2D StartButtonSize = FVector2D(420.0, 96.0);

	// 下に出す案内の画像（例: Content/UI/T_ControlsPanel）。空なら画像なしで文字だけ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	TObjectPtr<UTexture2D> HintImage;

	// 案内の画像の高さ（横幅は縦横比から決まる）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Title|Hint")
	float HintImageHeight = 200.f;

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

UCLASS()
class BALLCONTROLLER_API UBallTitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetScreenData(const FBallTitleScreenData& InData) { Data = InData; }

	// GAME START が押されたときの通知（BallTitleGameMode がレベルを開く）
	FOnBallTitleStart OnStart;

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

	bool bStarted = false;

	// FadeOutContent の進み具合（FadeDuration が 0 の間は何もしない）
	float FadeDuration = 0.f;
	float FadeElapsed = 0.f;

	void BuildLayout();

	UFUNCTION()
	void HandleStartClicked();
};
