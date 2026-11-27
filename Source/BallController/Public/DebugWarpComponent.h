// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// デバッグ兼通常機能のワープと能力の全取得。PlayerController（BP_CursorController）に付けて使う。
// IA_DebugWarpHold（Left Shift など）を押しながら部屋のキー（A, B, C …）を押すと、その部屋のチェックポイントへワープする。
// 「押しながら」は、IA_DebugWarpHold が押されている間だけ部屋の IA を受け付けることで判定する
// （部屋の IA にトリガーを付ける必要はない。部屋を増やすときは IA を作って IMC_Debug にキーを割り当て、Warp Bindings に1行足すだけ）。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DebugWarpComponent.generated.h"

class UInputAction;

// ワープ用の IA と、ワープ先の部屋の名前の組
USTRUCT(BlueprintType)
struct FDebugWarpBinding
{
	GENERATED_BODY()

	// 部屋の IA（IA_DebugWarp_A など）。IMC_Debug に部屋のアルファベットのキーを割り当てる
	UPROPERTY(EditAnywhere, Category="DebugWarp")
	TObjectPtr<UInputAction> Action;

	// ワープ先のチェックポイント（BallCheckpoint / PlayerStart）の Player Start Tag
	UPROPERTY(EditAnywhere, Category="DebugWarp")
	FName RoomTag;
};

UCLASS(ClassGroup=(Debug), meta=(BlueprintSpawnableComponent), PrioritizeCategories=("DebugWarp"))
class BALLCONTROLLER_API UDebugWarpComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDebugWarpComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Player Start Tag が RoomTag のチェックポイントへワープする
	UFUNCTION(BlueprintCallable, Category="DebugWarp")
	void WarpToRoom(FName RoomTag);

	// すべての能力を取得済みにする
	UFUNCTION(BlueprintCallable, Category="DebugWarp")
	void UnlockAllAbilities();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 押しながらにするキーの IA（IA_DebugWarpHold。IMC_Debug で Left Shift を割り当て済み）。
	// 押している間だけワープを受け付ける
	UPROPERTY(EditAnywhere, Category="DebugWarp")
	TObjectPtr<UInputAction> IA_DebugWarpHold;

	// 部屋ごとのワープの IA と部屋の名前。部屋を増やしたら IA を作って1行足す
	UPROPERTY(EditAnywhere, Category="DebugWarp")
	TArray<FDebugWarpBinding> WarpBindings;

	// 能力を全部取得する IA
	UPROPERTY(EditAnywhere, Category="DebugWarp")
	TObjectPtr<UInputAction> IA_DebugUnlockAll;

	// 入力をバインドしたか。InputComponent ができるまで Tick で試し続ける
	bool bIsInputBound = false;
	// IA_DebugWarpHold を押しているか
	bool bIsWarpHeld = false;
	TArray<uint32> BindingHandles;

	void TryBindInput();

	void OnWarpHoldStarted() { bIsWarpHeld = true; }
	void OnWarpHoldCompleted() { bIsWarpHeld = false; }
	// 部屋のキーが押されたとき。IA_DebugWarpHold を押していればワープする
	void OnWarpKey(FName RoomTag);
};
