// Author: Claude
// [12/15] 画質の切り替え（Graphics / Balance / Performance の3つのボタン）。タイトル画面の右下とポーズ画面に置く。
// [12/19] 表示を日本語（画質設定 / グラフィック / バランス / パフォーマンス）に変更。初回起動の画質は DefaultGameUserSettings.ini で Balance と同じ値にしている。
// 中身は UE 標準のスケーラビリティ（UGameUserSettings）。選んだ画質は GameUserSettings.ini に保存され、次の起動でも使われる。
// 配置は C++ で組むので Widget Blueprint は不要。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BallGraphicsQualityWidget.generated.h"

class UButton;

UENUM(BlueprintType)
enum class EBallGraphicsPreset : uint8
{
	Graphics,     // 見た目優先（Epic）
	Balance,      // 標準（High、影は Medium）
	Performance,  // 軽さ優先（Low、解像度 50%）
};

UCLASS()
class STEELBALLBANG_API UBallGraphicsQualityWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 画質を当てはめて保存する
	static void ApplyPreset(EBallGraphicsPreset Preset);

	// 保存されている画質（一度も選んでいなければ Balance）
	static EBallGraphicsPreset GetSavedPreset();

	// 見出しの文字（空なら出さない）
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FText HeaderText = NSLOCTEXT("BallGraphics", "Header", "画質設定");

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FText GraphicsText = NSLOCTEXT("BallGraphics", "Graphics", "グラフィック");

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FText BalanceText = NSLOCTEXT("BallGraphics", "Balance", "バランス");

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FText PerformanceText = NSLOCTEXT("BallGraphics", "Performance", "パフォーマンス");

	// ボタン1つの大きさ
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FVector2D ButtonSize = FVector2D(190.0, 48.0);

	// ボタンどうしの間隔
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	float ButtonGap = 8.f;

	// 選んでいる画質のボタンの色 / それ以外のボタンの色
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FLinearColor SelectedColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FLinearColor UnselectedColor = FLinearColor(0.35f, 0.35f, 0.35f, 1.f);

	// ボタンの文字の色 / 見出しの文字の色
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FLinearColor ButtonTextColor = FLinearColor::Black;

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FLinearColor HeaderColor = FLinearColor::White;

	// 空ならエンジンの標準フォント（大きさ 20 / 18）
	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FSlateFontInfo ButtonFont;

	UPROPERTY(EditAnywhere, Category="GraphicsQuality")
	FSlateFontInfo HeaderFont;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> Buttons;

	void BuildLayout();
	void Select(EBallGraphicsPreset Preset);
	void RefreshColors();

	UFUNCTION()
	void HandleGraphicsClicked();

	UFUNCTION()
	void HandleBalanceClicked();

	UFUNCTION()
	void HandlePerformanceClicked();
};
