// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// Esc で開くポーズ画面。上に「PAUSE」、中央にページ、下に戻り方の案内を出す。
// ページは取得した能力の説明（MF → SB の順）。1つもなければ空のときの文字を出す。能力の説明は、取得したときに出した能力説明パネル
// （UBallAbilityPanelWidget）を説明のページだけ出す形で中に埋め込む。
// 画面の左右の三角（または ← → / A D キー）でページをめくる。ループはせず、端のページでは進めない方の三角を出さない。
// 配置は C++ で組むので Widget Blueprint は不要。中身と見た目は UBallPauseMenuComponent（BP_CursorController）が渡す。
// 出ている間はゲームを一時停止し、Esc・ポーズのキーで閉じる（クリックでは閉じない）。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "UObject/SoftObjectPtr.h"
#include "InputCoreTypes.h"
#include "BallAbilityPanelWidget.h"
#include "BallPauseMenuWidget.generated.h"

class USizeBox;
class UTextBlock;

/// ポーズ画面の中身と見た目（コンポーネントからウィジェットに渡す）
struct FBallPauseMenuContent
{
	FText Title;
	FText Hint;
	// 能力のページが1つもないときに出す文字
	FText EmptyText;
	// 能力のページ（取得した能力だけ、出す順に並べる）
	TArray<FBallAbilityPanelData> AbilityPages;

	float MinDisplaySeconds = 0.3f;
	// Esc 以外に、閉じるのに使うキー（ポーズの IA に割り当てたキー）
	TArray<FKey> CloseKeys;

	FVector2D PageSize = FVector2D(1440.0, 810.0);
	float ArrowSize = 64.f;
	float ArrowMargin = 40.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo HintFont;
	FLinearColor ScreenDimColor = FLinearColor(0.f, 0.f, 0.f, 0.85f);
	FLinearColor TextColor = FLinearColor::White;
	FLinearColor ArrowColor = FLinearColor::White;
	FLinearColor ArrowHoverColor = FLinearColor(1.f, 0.85f, 0.2f, 1.f);

	// 右上の Game Quit ボタン
	FText QuitText;
	FVector2D QuitButtonSize = FVector2D(240.0, 64.0);
	float QuitMargin = 30.f;
	FSlateFontInfo QuitFont;
	FLinearColor QuitButtonColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);
	FLinearColor QuitTextColor = FLinearColor::Black;
	// Game Quit で開くレベル（タイトル画面）
	TSoftObjectPtr<UWorld> TitleLevel;
};

UCLASS(NotBlueprintable)
class BALLCONTROLLER_API UBallPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// AddToViewport の前に呼ぶ
	void SetContent(const FBallPauseMenuContent& InContent) { Content = InContent; }

	// ゲームを再開して閉じる
	void CloseMenu();
	bool IsClosed() const { return bClosed; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	FBallPauseMenuContent Content;

	// ページの中身を入れる枠
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> PageBox;

	// 今のページの能力説明パネル（能力がないときは空）。ページを変えると消す（動画も止まる）
	UPROPERTY(Transient)
	TObjectPtr<UBallAbilityPanelWidget> PagePanel;

	int32 PageIndex = 0;
	// マウスが乗っている三角（-1 = 左、1 = 右、0 = なし）
	int32 HoveredArrow = 0;

	// 開いた時刻（一時停止中も進む実時間）
	double OpenedRealTime = 0.0;
	bool bClosed = false;

	void BuildLayout();
	UTextBlock* MakeText(const FName& Name, const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color);
	int32 GetPageCount() const { return Content.AbilityPages.Num(); }
	void ShowPage(int32 NewIndex);
	bool CanTurn(int32 Direction) const;
	// 三角の3つの頂点（このウィジェットのローカル座標）。Direction: -1 = 左、1 = 右
	void GetArrowPoints(const FVector2D& LocalSize, int32 Direction, FVector2D OutPoints[3]) const;
	// LocalPos がどちらの三角の上か（-1 / 1 / 0）
	int32 FindArrowAt(const FGeometry& Geometry, const FVector2D& ScreenPos) const;
	void TryClose();

	// Game Quit: ゲームを再開してからタイトル画面のレベルを開く
	UFUNCTION()
	void HandleQuitClicked();
};
