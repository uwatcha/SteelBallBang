// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 部屋ごとに置くチェックポイント。標準の PlayerStart に「部屋に入ったか」を見る箱を足したもの。
// 鉄球が箱の中に入ると、GameMode がこれを「今のチェックポイント」として覚え、死んだらここで復活する。
// Player Start Tag に部屋の名前（A, B, C …）を入れると、DebugWarpComponent のワープ先になる。
// 箱は当たり判定を持たない（毎フレーム、鉄球の位置が箱の中かを計算で見る）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerStart.h"
#include "BallCheckpoint.generated.h"

class UBoxComponent;

UCLASS(PrioritizeCategories=("Checkpoint"))
class BALLCONTROLLER_API ABallCheckpoint : public APlayerStart
{
	GENERATED_BODY()

public:
	ABallCheckpoint(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

	// 部屋の範囲の箱を、ワールド座標の位置・向きと、半分の大きさで合わせる（BallRoom が自分の大きさに合わせるときに使う）
	void SetRoomArea(const FTransform& WorldTransform, const FVector& HalfExtent);

protected:
	// 鉄球がこの中に入ったら、ここを今のチェックポイントにする。
	// ビューポートで選んで動かす・大きさを変えることもできる（Box Extent は半分の大きさ）。
	// 部屋の床から壁の高さまでを覆う大きさにする。隣の部屋の箱と重ならないようにする
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Checkpoint")
	TObjectPtr<UBoxComponent> RoomArea;

	// SetRoomArea で渡された部屋の範囲（ワールド座標）。ゲーム中は静的な箱を動かせないので、判定はこの値で行う
	bool bHasRoomArea = false;
	FTransform RoomAreaTransform;
	FVector RoomAreaExtent = FVector::ZeroVector;

	// オンなら、今のチェックポイントになったときに画面に部屋の名前を出す
	UPROPERTY(EditAnywhere, Category="Checkpoint")
	bool bShowMessage = true;

	// [Claude 12/6] 一度でも今のチェックポイントになったか（2回目からは更新の音を鳴らさない）
	bool bReachedOnce = false;
};
