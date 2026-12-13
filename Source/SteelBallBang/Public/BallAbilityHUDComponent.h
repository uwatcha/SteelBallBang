// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 画面左下に、能力（MF・SB）のアイコンと、使うキーを表示する。PlayerController（BP_CursorController）に付けて使う。
// - アイコン: 取得アイテム（カプセル）の中の画像を塗りつぶした画像（Scripts/MakeAbilityHUDIcons.py で作成）に Icon Color を掛けて描く
// - キー: Enhanced Input に割り当てられたキーを毎フレーム読み、キーボードのキーの形（台形）の中に文字を描く。
//         スペースキーだけは、横長の角の丸い長方形の中に「Space」と描く
// - 取得アイテムを取る前の能力は出さない（Show Locked Abilities で変えられる）。キーを押している間は Active Color で光る
// WBP は使わず、全画面のウィジェット（UBallAbilityHUDWidget）が線と文字と画像を直接描く。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "InputCoreTypes.h"
#include "BallAbilitySubsystem.h"
#include "BallAbilityHUDComponent.generated.h"

class UTexture2D;

/// 表示する能力の1つ分の設定
USTRUCT(BlueprintType)
struct FBallAbilityHUDEntry
{
	GENERATED_BODY()

	// どの能力か（鉄球に付いている、この種類の能力のキーを表示する）
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	EBallAbility Ability = EBallAbility::MagneticForce;

	// キーの上に出すアイコン（白で塗った画像。Icon Color が掛かる）
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	TSoftObjectPtr<UTexture2D> Icon;
};

/// 見た目の設定（コンポーネントからウィジェットに渡す）
struct FBallAbilityHUDLook
{
	FVector2f Margin = FVector2f(32.f, 32.f);
	float Spacing = 24.f;
	float IconSize = 64.f;
	float IconKeyGap = 8.f;
	float KeyHeight = 44.f;
	float KeyMinWidth = 44.f;
	float KeyTextPadding = 14.f;
	float KeyTaper = 0.15f;
	float SpaceKeyWidth = 120.f;
	float CornerRadius = 8.f;
	float LineThickness = 3.f;
	float ShadowThickness = 2.f;
	FLinearColor IconColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);
	FLinearColor KeyColor = FLinearColor::White;
	FLinearColor ShadowColor = FLinearColor(0.f, 0.f, 0.f, 0.8f);
	FLinearColor ActiveColor = FLinearColor(1.f, 0.85f, 0.2f, 1.f);
	FLinearColor PauseIconColor = FLinearColor::White;
	FSlateFontInfo KeyFont;
};

/// 能力のアイコンとキーを描くだけの全画面ウィジェット（WBP は不要）。UBallAbilityHUDComponent が作って毎フレーム値を渡す。
UCLASS(NotBlueprintable)
class STEELBALLBANG_API UBallAbilityHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	struct FSlot
	{
		UTexture2D* Icon = nullptr;
		FString KeyLabel;
		bool bSpaceKey = false;
		bool bActive = false;
		bool bPauseGlyph = false; // オン: Icon の代わりに「一時停止」の記号（縦棒2本）を描く
	};

	void SetLook(const FBallAbilityHUDLook& InLook) { Look = InLook; }
	void SetSlots(const TArray<FSlot>& InSlots);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FBallAbilityHUDLook Look;
	TArray<FSlot> Slots;
	TArray<FSlateBrush> IconBrushes;

	// キーの枠の幅（文字の幅に合わせて広げる。スペースキーは SpaceKeyWidth）
	float GetKeyWidth(const FSlot& InSlot) const;
};

UCLASS(ClassGroup=(UI), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("AbilityHUD"))
class STEELBALLBANG_API UBallAbilityHUDComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallAbilityHUDComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 左から順に表示する能力
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	TArray<FBallAbilityHUDEntry> Entries;

	// オン: 取得アイテムを取る前の能力も表示する。オフ: 使えるようになった能力だけ表示する
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	bool bShowLockedAbilities = false;

	// オン: 一番左に「一時停止」の項目を出す（取得済みの能力に関係なく常に表示）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Pause")
	bool bShowPause = true;

	// 一時停止の項目のアイコン。空なら縦棒2本の記号を描く
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Pause")
	TSoftObjectPtr<UTexture2D> PauseIcon;

	// 一時停止の記号の色
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Pause")
	FLinearColor PauseIconColor = FLinearColor::White;

	// 表示するキー。同じ所有者の Ball Pause Menu Component の Pause Action からも調べるが、見つからなければこのキーを出す
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Pause")
	FKey FallbackPauseKey = EKeys::Escape;

	// オン: キーを押している（能力を使っている）間、アイコンとキーを Active Color にする
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	bool bHighlightWhileActive = true;

	// ====== 配置（画面の単位。1080p の画面で px） ======

	// 画面の左下の角から、いちばん左の能力の下端までの距離
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout")
	FVector2D Margin = FVector2D(32.0, 32.0);

	// 能力どうしの横の間隔
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0"))
	float Spacing = 24.f;

	// アイコンの大きさ（正方形の一辺）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="1"))
	float IconSize = 64.f;

	// アイコンとキーの間の距離
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0"))
	float IconKeyGap = 8.f;

	// キーの高さ
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="1"))
	float KeyHeight = 44.f;

	// キーの台形の下の辺の最小の幅（文字が長いと自動で広がる）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="1"))
	float KeyMinWidth = 44.f;

	// キーの文字の左右に空ける余白（文字が長いときの幅の計算に使う）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0"))
	float KeyTextPadding = 14.f;

	// 台形のすぼまり具合。上の辺が左右それぞれ「キーの高さ × この値」だけ内側に入る（0 で長方形）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0", ClampMax="0.5"))
	float KeyTaper = 0.15f;

	// スペースキーの長方形の幅
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="1"))
	float SpaceKeyWidth = 120.f;

	// 角の丸みの大きさ
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0"))
	float CornerRadius = 8.f;

	// キーの枠線の太さ
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0.5"))
	float LineThickness = 3.f;

	// 枠線の外側に付ける縁取り（影）の太さ。明るい床の上でも見えるように。0 で無し
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Layout", meta=(ClampMin="0"))
	float ShadowThickness = 2.f;

	// ====== 色・文字 ======

	// アイコンの色（灰色の塗り）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look")
	FLinearColor IconColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);

	// キーの枠線と文字の色
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look")
	FLinearColor KeyColor = FLinearColor::White;

	// 枠線の縁取り（影）の色
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look")
	FLinearColor ShadowColor = FLinearColor(0.f, 0.f, 0.f, 0.8f);

	// キーを押している間の色
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look", meta=(EditCondition="bHighlightWhileActive"))
	FLinearColor ActiveColor = FLinearColor(1.f, 0.85f, 0.2f, 1.f);

	// キーの文字のフォント（Outline Settings で文字の縁取りも変えられる）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look")
	FSlateFontInfo KeyFont;

	// 他の UI との前後関係（能力説明パネルは 100、カーソルは 100）
	UPROPERTY(EditAnywhere, Category="AbilityHUD|Look")
	int32 ZOrder = 10;

	UPROPERTY(Transient)
	TObjectPtr<UBallAbilityHUDWidget> HUDWidget;

	// 読み込んだアイコン（Entries と同じ順）。消されないように持っておく
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> LoadedIcons;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> LoadedPauseIcon;

	FBallAbilityHUDLook MakeLook() const;
	FKey FindKeyForAction(const APlayerController* PC, const class UInputAction* Action) const;

	// 表示するキーを優先して探す IMC。IMC_Debug など他の IMC に同じアクションの別キーがあっても、これのキーを表示する
	UPROPERTY(EditAnywhere, Category="AbilityHUD")
	TSoftObjectPtr<class UInputMappingContext> PreferredIMC = TSoftObjectPtr<class UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_General.IMC_General")));
};
