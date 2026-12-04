// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力を取ったときに出す説明パネル。上に能力名、左に説明文、右にデモ動画（ループ再生）。
// 配置は C++ で組むので Widget Blueprint は不要。中身は BallAbilityPickup の詳細パネル「Pickup|Panel」で設定する。
// 出ている間はゲームを一時停止し、クリックかキーで閉じる。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BallAbilityPanelWidget.generated.h"

class UBorder;
class UTextBlock;
class UImage;
class UMediaSource;
class UMediaPlayer;
class UMediaTexture;

/** 能力説明パネルに出す内容。BallAbilityPickup の詳細パネルで設定する */
USTRUCT(BlueprintType)
struct FBallAbilityPanelData
{
	GENERATED_BODY()

	// 上に出す能力名。空ならパネルを出さない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	FText Title;

	// 左に出す説明文（Shift + Enter で改行）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel", meta=(MultiLine=true))
	FText Description;

	// 右に流すデモ動画。Content/Movies に置いた mp4 の File Media Source。空なら動画の枠を出さない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	TObjectPtr<UMediaSource> DemoVideo;

	// 下に小さく出す閉じ方の案内
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	FText Hint = NSLOCTEXT("BallAbilityPanel", "DefaultHint", "Click to continue");

	// 能力名のフォント（フォント・太さ・大きさ）。Nunito などを入れられる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FSlateFontInfo TitleFont;

	// 説明文のフォント
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FSlateFontInfo BodyFont;

	// 案内のフォント
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FSlateFontInfo HintFont;

	// 動画の枠の大きさ（画面 1920x1080 のときのピクセル数）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FVector2D VideoSize = FVector2D(880.0, 495.0);

	// 背景の色（A = 不透明度）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FLinearColor BackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.92f);

	// 文字の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FLinearColor TextColor = FLinearColor::White;

	// 出てからこの秒数は閉じない（取った直後の操作でうっかり閉じないように）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel", meta=(ClampMin="0.0", Units="s"))
	float MinDisplaySeconds = 0.5f;

	FBallAbilityPanelData();
};

UCLASS()
class BALLCONTROLLER_API UBallAbilityPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetPanelData(const FBallAbilityPanelData& InData) { Data = InData; }

	UFUNCTION(BlueprintCallable, Category="Panel")
	void ClosePanel();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UPROPERTY(Transient)
	FBallAbilityPanelData Data;

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> DemoPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> DemoTexture;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DemoImage;

	// 表示し始めた時刻（一時停止中も進む実時間）
	double OpenedRealTime = 0.0;
	bool bClosed = false;

	void BuildLayout();
	void StartVideo();
	bool CanClose() const;
};
