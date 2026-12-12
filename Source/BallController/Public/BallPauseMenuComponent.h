// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// Esc（Pause Action）でポーズ画面（UBallPauseMenuWidget）を開く。PlayerController（BP_CursorController）に付けて使う。
// - ページは取得した能力の説明（EBallAbility の順: MF → SB）。取っていない能力は飛ばし、1つもなければ Empty Text を出す
// - 能力の説明は、取得したときに出した能力説明パネルを中に埋め込む。中身はレベルに置いた BallAbilityPickup の
//   「Pickup|Panel」をそのまま使う（二重に入力しない）
// - 画面の左右の三角でページをめくる（ループしない。端のページでは進めない方の三角を出さない）
// - 能力説明パネルなどでゲームがすでに止まっているときは開かない
// 閉じるのはウィジェット側（Esc・Pause Action のキー）なので、IA の Trigger When Paused は要らない。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Fonts/SlateFontInfo.h"
#include "UObject/SoftObjectPtr.h"
#include "BallPauseMenuComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UBallPauseMenuWidget;

UCLASS(ClassGroup=(UI), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("PauseMenu"))
class BALLCONTROLLER_API UBallPauseMenuComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallPauseMenuComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ポーズ画面を開く（ゲームがすでに止まっていれば何もしない）
	UFUNCTION(BlueprintCallable, Category="PauseMenu")
	void OpenMenu();

	UFUNCTION(BlueprintPure, Category="PauseMenu")
	bool IsMenuOpen() const;

	// ポーズ画面を開く入力（左下のキー表示 UBallAbilityHUDComponent が、表示するキーを調べるのに使う）
	UInputAction* GetPauseAction() const { return PauseAction; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ポーズ画面を開く入力（IA_Pause。Value Type は Digital (bool)）
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	TObjectPtr<UInputAction> PauseAction;

	// Pause Action にキーを割り当てた Input Mapping Context。空なら追加しない（ほかの IMC に入れた場合）
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	TObjectPtr<UInputMappingContext> PauseMappingContext;

	// Pause Mapping Context の優先度
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	int32 MappingPriority = 0;

	// 能力を1つも取っていないときに、ページの場所に出す文字。空なら出さない
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	FText EmptyText = NSLOCTEXT("BallPauseMenu", "DefaultEmpty", "まだ能力を持っていません");

	// 上に出す文字。空なら出さない
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	FText Title = NSLOCTEXT("BallPauseMenu", "DefaultTitle", "PAUSE");

	// 下に出す案内。空なら出さない
	UPROPERTY(EditAnywhere, Category="PauseMenu")
	FText Hint = NSLOCTEXT("BallPauseMenu", "DefaultHint", "左右の三角でページを切り替え　/　Esc で戻る");

	// 開いてからこの秒数は閉じない（開いたときのキーで、すぐ閉じないように）
	UPROPERTY(EditAnywhere, Category="PauseMenu", meta=(ClampMin="0.0", Units="s"))
	float MinDisplaySeconds = 0.3f;

	// ====== 配置（画面 1920x1080 のときのピクセル数） ======

	// ページ（能力の説明）の大きさ。画面に入らないときは縮める
	UPROPERTY(EditAnywhere, Category="PauseMenu|Layout")
	FVector2D PageSize = FVector2D(1440.0, 810.0);

	// 三角の高さ（幅はその 0.75 倍）
	UPROPERTY(EditAnywhere, Category="PauseMenu|Layout", meta=(ClampMin="1"))
	float ArrowSize = 64.f;

	// 画面の左右の端から三角までの距離
	UPROPERTY(EditAnywhere, Category="PauseMenu|Layout", meta=(ClampMin="0"))
	float ArrowMargin = 40.f;

	// ====== 色・文字 ======

	// 画面を暗くする色（A = 不透明度）
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FLinearColor ScreenDimColor = FLinearColor(0.f, 0.f, 0.f, 0.85f);

	// 文字の色
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FLinearColor TextColor = FLinearColor::White;

	// 三角の色
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FLinearColor ArrowColor = FLinearColor::White;

	// マウスが乗っているときの三角の色
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FLinearColor ArrowHoverColor = FLinearColor(1.f, 0.85f, 0.2f, 1.f);

	// 「PAUSE」のフォント
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FSlateFontInfo TitleFont;

	// 案内のフォント
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	FSlateFontInfo HintFont;

	// 右上のボタンの文字。押すとタイトル画面に戻る。空ならボタンを出さない
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	FText QuitText = NSLOCTEXT("BallPauseMenu", "DefaultQuit", "Save and Quit");

	// 押したときに開くレベル（タイトル画面）
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	TSoftObjectPtr<UWorld> TitleLevel;

	// ボタンの大きさ
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	FVector2D QuitButtonSize = FVector2D(300.0, 64.0);

	// 画面の右上の角からの余白
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit", meta=(ClampMin="0"))
	float QuitMargin = 30.f;

	// ボタンの色（ボタンの標準の見た目にかける色）
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	FLinearColor QuitButtonColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);

	// ボタンの文字の色
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	FLinearColor QuitTextColor = FLinearColor::Black;

	// ボタンの文字のフォント
	UPROPERTY(EditAnywhere, Category="PauseMenu|Quit")
	FSlateFontInfo QuitFont;

	// 他の UI との前後関係（能力説明パネルは 100、カーソルは 100）
	UPROPERTY(EditAnywhere, Category="PauseMenu|Look")
	int32 ZOrder = 200;

	UPROPERTY(Transient)
	TObjectPtr<UBallPauseMenuWidget> MenuWidget;

	TArray<uint32> BindingHandles;
	bool bIsInputBound = false;
	TWeakObjectPtr<class ULocalPlayer> MappedPlayer;

	// PlayerController の InputComponent ができてからバインドする
	void TryBindInput();
	void OnPausePressed();
};
