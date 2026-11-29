// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 画面のデバッグ表示を、コンソール変数 sbb.Debug でまとめて出し分けるためのマクロ。
// Shipping ビルドでは何も出さない。エディタでは最初から表示、パッケージしたビルドでは最初は非表示。
// コンソール（` キー）で「sbb.Debug 0」と打つと消え、「sbb.Debug 1」で出る（動画を撮るときに使う）。

#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Misc/Crc.h"

namespace BallDebug
{
	// 画面のデバッグ表示を出してよいか
	BALLCONTROLLER_API bool IsScreenEnabled();
}

// 表示を区別する Key。ファイル名と行番号から作るので、別のファイルの同じ行番号でも上書きし合わない
#define SB_SCREEN_KEY ((static_cast<uint64>(FCrc::StrCrc32(__FILE__)) << 32) | static_cast<uint32>(__LINE__))

// 毎フレーム同じ場所に出し直す表示（1フレームだけ出る。Key で前の表示を置き換える）
#define SB_SCREEN(Color, Text) \
	do { if (GEngine && BallDebug::IsScreenEnabled()) { GEngine->AddOnScreenDebugMessage(SB_SCREEN_KEY, 0.f, Color, Text); } } while (0)

// 一度だけ出して Seconds 秒残す表示（下に積み重なる）
#define SB_SCREEN_MSG(Seconds, Color, Text) \
	do { if (GEngine && BallDebug::IsScreenEnabled()) { GEngine->AddOnScreenDebugMessage(-1, Seconds, Color, Text); } } while (0)
