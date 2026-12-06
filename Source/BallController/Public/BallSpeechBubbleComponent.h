// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 鉄球の頭の上に出すフキダシ。PlayerController（BP_CursorController）に付けて使う。
// - チェックポイントが変わったとき（ABallGameMode::OnCheckpointChanged）と、鉄球が死んだとき（OnPawnDied）に、
//   決めておいた絵文字の画像からランダムに1つ選んで出す（同じ絵文字が2回続かない）
// - 毎フレーム、今の鉄球（PlayerController の Pawn）の頭の上の位置を画面に写して、そこにフキダシを置く。
//   死んで落ちている鉄球にも付いていき、復活して鉄球が出し直されたら新しい鉄球に付いていく
// - 一時停止中（能力説明パネルなど）は隠す
// WBP は使わず、全画面の Canvas Panel の上に、角の丸い Border + Image（または Text Block）+ しっぽ（▼）を C++ で組み立てる。
// 絵文字の画像の出どころとライセンスは、README.md の「クレジット」参照。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "BallSpeechBubbleComponent.generated.h"

class UBorder;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class APlayerStart;

/// 見た目の設定（コンポーネントからウィジェットに渡す）
struct FBallSpeechBubbleLook
{
	FSlateFontInfo Font;
	FLinearColor TextColor = FLinearColor::Black;
	FLinearColor BackgroundColor = FLinearColor::White;
	FLinearColor OutlineColor = FLinearColor::Black;
	float OutlineWidth = 2.f;
	float CornerRadius = 16.f;
	FMargin Padding = FMargin(16.f, 8.f);
	float MaxWidth = 360.f;
	float TailSize = 20.f;
	FVector2D TailOffset = FVector2D::ZeroVector;
	float TailAngle = 0.f;
	float EmojiSize = 56.f;
};

/// フキダシを描くだけの全画面ウィジェット（WBP は不要）。UBallSpeechBubbleComponent が作って毎フレーム位置を渡す。
UCLASS(NotBlueprintable)
class BALLCONTROLLER_API UBallSpeechBubbleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyLook(const FBallSpeechBubbleLook& Look);
	// 文字を出す（絵文字は隠す）
	void SetBubbleText(const FText& Text);
	// 絵文字の画像を出す（文字は隠す）
	void SetBubbleEmoji(UTexture2D* Texture, float Size);
	// Position はウィジェットの座標（DPI の拡大縮小を済ませた値）。フキダシのしっぽの先がこの位置に来る
	void SetBubblePosition(const FVector2D& Position);
	void SetBubbleOpacityAndScale(float Opacity, float Scale);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Bubble;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Background;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Content;
	UPROPERTY(Transient)
	TObjectPtr<UImage> Emoji;
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> TextBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Text;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Tail;

	void BuildLayout();
	UCanvasPanelSlot* GetBubbleSlot() const;
};

UCLASS(ClassGroup=(UI), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("SpeechBubble"))
class BALLCONTROLLER_API UBallSpeechBubbleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallSpeechBubbleComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Emojis からランダムに1つ選んで出す（直前と同じ絵文字は、ほかにあれば選ばない）。空なら何もしない
	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void ShowRandomEmoji(const TArray<UTexture2D*>& Emojis);

	// 絵文字の画像を出す（出ているフキダシは置き換える）
	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void ShowEmoji(UTexture2D* Texture);

	// 文字を出す（出ているフキダシは置き換える）
	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void ShowText(const FText& Text);

	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void ShowCheckpointEmoji();

	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void ShowFallEmoji();

	UFUNCTION(BlueprintCallable, Category="SpeechBubble")
	void HideBubble();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ====== 出す絵文字 ======

	// チェックポイントが変わったときの絵文字（空なら出さない）
	UPROPERTY(EditAnywhere, Category="SpeechBubble")
	TArray<TObjectPtr<UTexture2D>> CheckpointEmojis;

	// 鉄球が落ちて死んだときの絵文字（空なら出さない）
	UPROPERTY(EditAnywhere, Category="SpeechBubble")
	TArray<TObjectPtr<UTexture2D>> FallEmojis;

	// オン: 初めて来たチェックポイントのときだけ出す（前に来た部屋へ戻ったときは出さない。チェックポイントの音と同じ）。
	// オフ: 今のチェックポイントが変わるたびに出す
	UPROPERTY(EditAnywhere, Category="SpeechBubble")
	bool bCheckpointOnlyFirstVisit = true;

	// この Player Start Tag のチェックポイントは、初めて今のチェックポイントになったときに出さない。
	// 最初の部屋 A は、ゲームを始めて転がり出しただけで更新されるため
	UPROPERTY(EditAnywhere, Category="SpeechBubble")
	TArray<FName> SkipFirstCheckpointTags = { FName(TEXT("A")) };

	// 鉄球が出てきて（ゲーム開始・復活・ワープ）からこの秒数の間は、チェックポイントのフキダシを出さない。
	// 出てきた場所がチェックポイントの箱の中だと、すぐに「チェックポイントが変わった」になるため
	UPROPERTY(EditAnywhere, Category="SpeechBubble", meta=(ClampMin="0", Units="s"))
	float IgnoreCheckpointAfterSpawnSeconds = 0.5f;

	// ====== 時間 ======

	// はっきり出している時間
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Timing", meta=(ClampMin="0.1", Units="s"))
	float DisplaySeconds = 1.8f;

	// 消えるまでのフェードアウトの時間
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Timing", meta=(ClampMin="0", Units="s"))
	float FadeOutSeconds = 0.3f;

	// 出るときに小さい大きさから膨らむ時間（0 で膨らまない）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Timing", meta=(ClampMin="0", Units="s"))
	float PopInSeconds = 0.15f;

	// 膨らみ始めの大きさ（1 = 元の大きさ）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Timing", meta=(ClampMin="0", ClampMax="1"))
	float PopInStartScale = 0.5f;

	// ====== 位置・大きさ ======

	// 絵文字の画像の大きさ（px、正方形の一辺）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout", meta=(ClampMin="4"))
	float EmojiSize = 56.f;

	// 鉄球の上端（当たり判定の箱の上）からずらす量（cm、ワールド座標）。Z を大きくすると高く出る
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout")
	FVector WorldOffset = FVector(0.0, 0.0, 30.0);

	// 画面上でさらにずらす量（px。Y はマイナスで上）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout")
	FVector2D ScreenOffset = FVector2D(0.0, -8.0);

	// 文字を出すときのフキダシの最大の幅（px）。これより長い文字は折り返す
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout", meta=(ClampMin="20"))
	float MaxWidth = 360.f;

	// 中身（絵文字・文字）のまわりの余白
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout")
	FMargin Padding = FMargin(12.f, 8.f);

	// 角の丸みの大きさ
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout", meta=(ClampMin="0"))
	float CornerRadius = 18.f;

	// 下に出すしっぽ（▼）の大きさ（0 で無し）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout", meta=(ClampMin="0"))
	float TailSize = 20.f;

	// しっぽの位置のずらし（px。X: プラスで右、Y: プラスで下）。0, 0 でフキダシの下の中央
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout")
	FVector2D TailOffset = FVector2D::ZeroVector;

	// しっぽの回転（度。プラスで時計回り）。しっぽの中心で回る
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout", meta=(ClampMin="-180", ClampMax="180", Units="deg"))
	float TailAngle = 0.f;

	// 他の UI との前後関係（能力説明パネルは 100、カーソルは 100、能力キー表示は 10）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Layout")
	int32 ZOrder = 20;

	// ====== 色・文字 ======

	// フキダシ（としっぽ）の色
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Look")
	FLinearColor BackgroundColor = FLinearColor(1.f, 1.f, 1.f, 0.95f);

	// フキダシの枠線の色（しっぽには付かない）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Look")
	FLinearColor OutlineColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);

	// フキダシの枠線の太さ（0 で無し）
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Look", meta=(ClampMin="0"))
	float OutlineWidth = 2.f;

	// ShowText で文字を出すときのフォント
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Look")
	FSlateFontInfo Font;

	// ShowText で文字を出すときの色
	UPROPERTY(EditAnywhere, Category="SpeechBubble|Look")
	FLinearColor TextColor = FLinearColor(0.05f, 0.05f, 0.05f, 1.f);

	UPROPERTY(Transient)
	TObjectPtr<UBallSpeechBubbleWidget> BubbleWidget;

	bool bShowing = false;
	float Elapsed = 0.f;
	TWeakObjectPtr<UTexture2D> LastShownEmoji;
	double LastSpawnTime = 0.0;
	// 一度でも今のチェックポイントになったもの
	TSet<TWeakObjectPtr<APlayerStart>> VisitedCheckpoints;

	FDelegateHandle PawnDiedHandle;
	FDelegateHandle RespawnedHandle;
	FDelegateHandle CheckpointHandle;

	void HandlePawnDied(AController* Controller);
	void HandlePlayerRespawned(AController* Controller);
	void HandleCheckpointChanged(APlayerStart* Checkpoint);

	bool BeginShow();
	FBallSpeechBubbleLook MakeLook() const;
	void SetWidgetVisible(bool bVisible);
};
