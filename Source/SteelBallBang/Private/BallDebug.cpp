// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// コンソール変数 sbb.Debug の本体。

#include "BallDebug.h"

#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<bool> CVarBallDebugScreen(
		TEXT("sbb.Debug"),
		WITH_EDITOR ? true : false,
		TEXT("1: 画面にデバッグ表示を出す / 0: 出さない（動画を撮るとき用）"));
}

bool BallDebug::IsScreenEnabled()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return CVarBallDebugScreen.GetValueOnGameThread();
#endif
}
