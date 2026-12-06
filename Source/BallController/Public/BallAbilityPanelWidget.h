// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力を取ったときに出すパネル。まず「〜を入手した」のページを出し、クリックで説明のページ（上に能力名、左に説明文、右にデモ動画）に切り替える。
// 配置は C++ で組むので Widget Blueprint は不要。中身は BallAbilityPickup の詳細パネル「Pickup|Panel」で設定する。
// 出ている間はゲームを一時停止し、説明のページでクリックかキーで閉じる。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BallAbilityPanelWidget.generated.h"

class UBorder;
class USizeBox;
class UTextBlock;
class UImage;
class UWidgetSwitcher;
class UMediaSource;
class UMediaPlayer;
class UMediaTexture;

/** 能力パネルに出す内容。BallAbilityPickup の詳細パネルで設定する */
USTRUCT(BlueprintType)
struct FBallAbilityPanelData
{
	GENERATED_BODY()

	// 能力名。説明のページの上に出し、「入手した」のページでも使う。空ならパネルを出さない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	FText Title;

	// 左に出す説明文（Shift + Enter で改行）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel", meta=(MultiLine=true))
	FText Description;

	// 右に流すデモ動画。Content/Movies に置いた mp4 の File Media Source。空なら動画の枠を出さない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	TObjectPtr<UMediaSource> DemoVideo;

	// 下に小さく出す閉じ方・進み方の案内（両方のページで使う）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel")
	FText Hint = NSLOCTEXT("BallAbilityPanel", "DefaultHint", "Click to continue");

	// 説明のページが出てからこの秒数は閉じない（うっかり閉じないように）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel", meta=(ClampMin="0.0", Units="s"))
	float MinDisplaySeconds = 0.5f;

	// 説明のページの大きさ（画面 1920x1080 のときのピクセル数）。0 の向きは画面いっぱい
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FVector2D PanelSize = FVector2D(0.0, 0.0);

	// パネルの内側の余白（画面 1920x1080 のときのピクセル数）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FMargin PanelPadding = FMargin(100.f, 60.f);

	// 能力名のフォント（フォント・太さ・大きさ）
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

	// パネルの背景の色（A = 不透明度）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FLinearColor BackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.92f);

	// パネルの外側（画面の残り）を暗くする色。パネルが画面いっぱいなら見えない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FLinearColor ScreenDimColor = FLinearColor(0.f, 0.f, 0.f, 0.5f);

	// 文字の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Look")
	FLinearColor TextColor = FLinearColor::White;

	// ===== 「〜を入手した」のページ =====

	// オフにすると「入手した」のページを出さず、すぐ説明のページを出す
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired")
	bool bShowAcquiredPage = true;

	// 能力名のあとに付ける文。「Title + 文」で表示する
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired")
	FText AcquiredSuffix = NSLOCTEXT("BallAbilityPanel", "DefaultAcquiredSuffix", "を入手した");

	// オン: 能力名と文のあいだに半角スペースを入れる（例「Magnetic Force を入手した」）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired")
	bool bAcquiredInsertSpace = true;

	// この秒数がたったら案内（Click to continue）を出し、クリックで説明のページへ進めるようにする
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired", meta=(ClampMin="0.0", Units="s"))
	float AcquiredContinueSeconds = 1.5f;

	// 「入手した」のページの大きさ（画面 1920x1080 のときのピクセル数）。0 の向きは画面いっぱい
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired")
	FVector2D AcquiredPanelSize = FVector2D(1100.0, 360.0);

	// 「入手した」の文のフォント
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Panel|Acquired")
	FSlateFontInfo AcquiredFont;

	FBallAbilityPanelData();
};

UCLASS()
class BALLCONTROLLER_API UBallAbilityPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetPanelData(const FBallAbilityPanelData& InData) { Data = InData; }

	// ポーズ画面の中にページとして埋め込むとき用（親に追加する前に呼ぶ）。「入手した」のページを飛ばして説明のページだけ出し（下の案内も出さない）、
	// 一時停止・入力の切り替え・クリックやキーで閉じる処理はしない（クリックとキーは親のポーズ画面に渡す）
	void SetEmbedded() { bEmbedded = true; }

	UFUNCTION(BlueprintCallable, Category="Panel")
	void ClosePanel();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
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

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ScreenBorder;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> PanelBox;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> Pages;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AcquiredHintText;

	// 今のページを出し始めた時刻（一時停止中も進む実時間）
	double PageOpenedRealTime = 0.0;
	bool bOnAcquiredPage = false;
	bool bClosed = false;
	bool bEmbedded = false;

	void BuildLayout();
	UWidget* BuildAcquiredPage();
	UWidget* BuildDetailPage();
	UTextBlock* MakeText(const FName& Name, const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color);
	void ApplyPageSize(const FVector2D& Size);
	void ShowDetailPage();
	void StartVideo();
	double GetPageElapsed() const;
	void HandleInput();
};
