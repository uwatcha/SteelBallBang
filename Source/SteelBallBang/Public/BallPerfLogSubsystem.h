// Author: Claude
// [12/15] テスター用の負荷の記録。Development 版（Shipping 以外）で、起動時に PC の情報を、そのあと 10 秒ごとに
// FPS・CPU / 描画 / GPU の時間・メモリ・画質をログ（Mac: ~/Library/Logs/SteelBallBang/SteelBallBang.log）に書き出す。
// テスターはログファイルを送るだけでよい。ログでは "[PERF]" で探せる。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "BallPerfLogSubsystem.generated.h"

UCLASS()
class STEELBALLBANG_API UBallPerfLogSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBallPerfLogSubsystem, STATGROUP_Tickables); }
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

private:
	// 何秒ごとに書き出すか
	float Interval = 10.f;

	// 今の区間の集計
	float Elapsed = 0.f;
	int32 Frames = 0;
	double SumFrameMs = 0.0;
	double MaxFrameMs = 0.0;
	int32 SlowFrames = 0;   // 33.3ms（30fps）より遅いフレーム
	double SumGameMs = 0.0;
	double SumRhiMs = 0.0;
	double SumGpuMs = 0.0;

	void LogSystemInfo() const;
	void LogInterval();
};
