// Author: Claude（Claude が実装。README.md「実装者の記録」参照）。元は UE テンプレート生成のファイル
// Fill out your copyright notice in the Description page of Project Settings.

#include "BallController.h"
#include "Modules/ModuleManager.h"
#include "Misc/CoreDelegates.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/ICursor.h"

// ゲーム終了時に OS のカーソルを必ず元に戻すためのモジュール。
// OS のウィンドウの閉じるボタン（Mac の赤いボタン）や Cmd+Q で終了しても、エンジンは終了処理の最初に
// OnPreExit を呼ぶ。ゲーム内のどのクラスの EndPlay にも頼らず、ここで 1 回だけ戻す。
class FBallControllerModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		PreExitHandle = FCoreDelegates::OnPreExit.AddStatic(&FBallControllerModule::RestoreSystemCursor);
	}

	virtual void ShutdownModule() override
	{
		FCoreDelegates::OnPreExit.Remove(PreExitHandle);
		PreExitHandle.Reset();
		FDefaultGameModuleImpl::ShutdownModule();
	}

private:
	static void RestoreSystemCursor()
	{
		if (!FSlateApplication::IsInitialized()) return;
		const TSharedPtr<ICursor> Cursor = FSlateApplication::Get().GetPlatformCursor();
		if (Cursor.IsValid())
		{
			Cursor->SetType(EMouseCursor::Default);
			Cursor->Show(true);
		}
	}

	FDelegateHandle PreExitHandle;
};

IMPLEMENT_PRIMARY_GAME_MODULE( FBallControllerModule, BallController, "BallController" );
