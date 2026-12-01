// Author: Claude（動く物の「ここを通ったら始動」の共通処理。BallInterpToMovementComponent と BallCircleTrack が使う）
#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace BallStartTrigger
{
	/** トリガーのアクターを決める。Ref が有効ならそれ、なければ Tag を持つ最初のアクター（どちらもなければ nullptr）。 */
	BALLCONTROLLER_API AActor* Resolve(UWorld* World, AActor* Ref, FName Tag);

	/**
	 * プレイヤーが操作している Pawn（鉄球）が、トリガーの当たり判定の中にいるか。
	 * 鉄球側の Generate Overlap Events やコリジョンのチャンネル設定に左右されないよう、
	 * オーバーラップのイベントではなく、トリガーの各コンポーネントと鉄球の球の形を直接比べる。
	 */
	BALLCONTROLLER_API bool IsPlayerInside(const AActor* Trigger);
}
