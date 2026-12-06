// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// クリア演出のタイトルロゴとスタッフロール。ロゴを大きな状態から画面中央へバン！と縮めて出し、少し止めてから、
// 下のスタッフロールごと上へスクロールする。最後まで流れたら OnFinished を通知する（BallGoal が暗転してタイトルへ戻る）。
// 配置は C++ で組むので Widget Blueprint は不要。中身は BallGoal の詳細パネル「Goal|Credits」で設定する。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BallCreditsWidget.generated.h"

class UCanvasPanelSlot;
class UTexture2D;
class UVerticalBox;
class UWidget;

/** クリア演出のロゴとスタッフロールの内容。BallGoal の詳細パネルで設定する */
USTRUCT(BlueprintType)
struct FBallCreditsData
{
	GENERATED_BODY()

	// ロゴの画像（既定は Content/UI/T_TitleLogo）。空なら下の Title Text を文字で出す
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo")
	TObjectPtr<UTexture2D> Logo;

	// ロゴが空のときに出す文字
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo")
	FText TitleText = NSLOCTEXT("BallCredits", "DefaultTitle", "Steel Ball Bang !!");

	// ロゴの枠の最大の大きさ（画面 1920x1080 のときのピクセル数）。画像は縦横比を保ってこの枠に収まる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo")
	FVector2D LogoMaxSize = FVector2D(1100.0, 420.0);

	// ロゴを出す位置のずれ（画面の幅・高さに対する割合）。(0,0) が画面の真ん中。
	// X は +で右、Y は +で下（例: (0, -0.1) で画面の高さの 10% だけ上）。スクロールはこの位置から始まる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo", meta=(ClampMin="-0.5", ClampMax="0.5"))
	FVector2D LogoPositionOffset = FVector2D::ZeroVector;

	// バン！の始まりの大きさ（倍率）。ここから 1 倍まで一気に縮んで止まる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo", meta=(ClampMin="1.0"))
	float SlamStartScale = 3.f;

	// バン！にかける秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo", meta=(ClampMin="0.01", Units="s"))
	float SlamTime = 0.2f;

	// ロゴを画面の真ん中で止めておく秒数（このあとスクロールが始まる）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Logo", meta=(ClampMin="0.0", Units="s"))
	float LogoHoldTime = 2.f;

	// スタッフロールの文字（入力欄で Shift+Enter で改行）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Roll", meta=(MultiLine=true))
	FText CreditsText;

	// ロゴとスタッフロールのすき間（px）。大きくすると、ロゴが止まっている間はスタッフロールが画面の外に隠れる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Roll", meta=(ClampMin="0.0"))
	float GapBelowLogo = 600.f;

	// スクロールの速さ（画面の高さ 1080 として、1 秒に何ピクセル上がるか）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Roll", meta=(ClampMin="1.0"))
	float ScrollSpeed = 150.f;

	// 全部が画面の上に流れきってから、終わりを知らせる（暗転を始める）までの秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Roll", meta=(ClampMin="0.0", Units="s"))
	float EndWaitTime = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Look")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Look")
	FSlateFontInfo CreditsFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Credits|Look")
	FLinearColor TextColor = FLinearColor::White;

	FBallCreditsData();
};

DECLARE_MULTICAST_DELEGATE(FOnBallCreditsFinished);

UCLASS()
class BALLCONTROLLER_API UBallCreditsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetCreditsData(const FBallCreditsData& InData) { Data = InData; }

	// スタッフロールが最後まで流れきったときの通知
	FOnBallCreditsFinished OnFinished;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	FBallCreditsData Data;

	// ロゴとスタッフロールを縦に並べた列。これを丸ごと上へ動かす
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Column;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanelSlot> ColumnSlot;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> LogoWidget;

	bool bPositioned = false;
	bool bFinished = false;
	float Elapsed = 0.f;
	float EndElapsed = 0.f;
	// 列の上端の位置（画面の上端から下へ px）
	float ColumnTopY = 0.f;
	// 列の横位置（画面の中央から px）
	float ColumnX = 0.f;

	void BuildLayout();
};
