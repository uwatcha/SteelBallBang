// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// セーブデータ本体（USaveGame）。Save Game to Slot / Load Game from Slot で出し入れする。
// 鉄球の位置は保存しない。再開は「最後に通ったチェックポイント」から。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BallSaveGame.generated.h"

/** ギミック1つ分の保存内容。IBallSaveable を実装したアクターが、必要な欄だけ使う */
USTRUCT()
struct FBallSavedActor
{
	GENERATED_BODY()

	// 押された・壊れた・取得済み、など「済んだか」
	UPROPERTY()
	bool bFlag = false;

	// 動かせる物の位置と向き（鉄箱）
	UPROPERTY()
	FTransform Transform;

	// 鉄箱: マグネティックフォースで固定が解けたか
	UPROPERTY()
	bool bFlag2 = false;
};

UCLASS()
class BALLCONTROLLER_API UBallSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// 今のチェックポイント（PlayerStart のアクター名）。空なら最初の PlayerStart
	UPROPERTY()
	FName CheckpointName;

	// 取得した能力（EBallAbility の値）
	UPROPERTY()
	TArray<uint8> Abilities;

	// ギミックの状態。キーはアクター名（GetFName）
	UPROPERTY()
	TMap<FName, FBallSavedActor> Actors;

	// [Claude 12/12] レベルブループリントなどが Set Ball Save Flag で立てた印（一度だけのトリガーなど）
	UPROPERTY()
	TSet<FName> Flags;
};
