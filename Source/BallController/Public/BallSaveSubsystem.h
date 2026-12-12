// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// セーブ・ロードの窓口（GameInstance Subsystem。タイトル → ゲームとレベルを替えても生き残る）。
// 自動保存: チェックポイント更新・復活・能力取得・スイッチ・壁の変化・Save and Quit。
// 再開: タイトルの Continue → RequestContinue → ゲームのレベルで ABallGameMode が LoadAndApply。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/World.h" // [Claude 12/12] TWeakObjectPtr<const UWorld>
#include "BallSaveSubsystem.generated.h"

class ABallGameMode;

UCLASS()
class BALLCONTROLLER_API UBallSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// WorldContext のゲームインスタンスから取る（なければ nullptr）
	static UBallSaveSubsystem* Get(const UObject* WorldContext);

	// 自動保存。サブシステムがない・ゲームのレベルでない・復元中なら何もしない
	static void AutoSave(const UObject* WorldContext);

	// [Claude 12/12] ブループリント用: 「済んだ」印を立てて保存する。一度だけのトリガーなどに使う（名前はトリガーごとに変える）
	UFUNCTION(BlueprintCallable, Category="Save", meta=(WorldContext="WorldContextObject"))
	static void SetBallSaveFlag(const UObject* WorldContextObject, FName FlagName);

	// [Claude 12/12] ブループリント用: その印が立っているか。Continue で始めたときは BeginPlay から正しい値が返る
	UFUNCTION(BlueprintPure, Category="Save", meta=(WorldContext="WorldContextObject"))
	static bool HasBallSaveFlag(const UObject* WorldContextObject, FName FlagName);

	// セーブファイルがあるか
	bool HasSave() const;

	// 新規開始（セーブを消す）
	void NewGame();

	// タイトルの Continue が押された。次のゲームのレベルで復元する
	void RequestContinue();

	// [Claude 12/12] タイトルから本編を開くとき、本編側でも Loading を出すための印（New Game / Continue 共通）
	void RequestLoadingScreen() { bLoadingPending = true; }
	bool ConsumeLoadingScreen() { const bool b = bLoadingPending; bLoadingPending = false; return b; }
	bool ConsumeContinue();

	// [Claude 12/12] このワールドが Continue で始まったか
	bool IsContinuedWorld(const UWorld* World) const { return World != nullptr && ContinuedWorld.Get() == World; }

	// 今の状態を保存する
	void SaveNow();

	// 保存を読んで、能力・ギミック・チェックポイントに反映する。成功したら true。
	// 終わったら（鉄球を出し直したあとで）EndRestore を呼ぶ。それまで自動保存は止まる
	bool LoadAndApply(ABallGameMode* GameMode);
	void EndRestore() { bRestoring = false; }

	static const FString SlotName;

	// [Claude 12/12] 先読みした本編のレベル。レベルを開く途中で解放されないように持っておき、本編が始まったら放す
	UPROPERTY(Transient)
	TObjectPtr<UObject> PreloadedLevel;

private:
	bool bContinuePending = false;
	bool bRestoring = false;
	bool bLoadingPending = false; // [Claude 12/12]
	TWeakObjectPtr<const UWorld> ContinuedWorld; // [Claude 12/12]
	TSet<FName> Flags; // [Claude 12/12] 今の「済んだ」印
};
