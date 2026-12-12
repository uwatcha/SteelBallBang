// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// セーブしたい状態を持つアクターに付けるインターフェース。
// UBallSaveSubsystem が、レベルにある IBallSaveable を全部集めて保存・復元する。
// ギミックを増やすときは、このインターフェースを実装するだけでよい（サブシステムは直さない）。

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BallSaveGame.h"
#include "BallSaveable.generated.h"

UINTERFACE(MinimalAPI)
class UBallSaveable : public UInterface
{
	GENERATED_BODY()
};

class BALLCONTROLLER_API IBallSaveable
{
	GENERATED_BODY()

public:
	// 保存する内容を Out に書く。保存する物がない（状態を持たないモード）なら false
	virtual bool BallSave(FBallSavedActor& Out) const = 0;

	// 保存された内容を反映する（効果音や演出は出さない）。全アクターの BeginPlay が終わったあとに呼ばれる
	virtual void BallLoad(const FBallSavedActor& In) = 0;
};
