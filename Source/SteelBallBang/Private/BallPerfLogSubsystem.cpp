// Author: Claude
#include "BallPerfLogSubsystem.h"

#include "BallGraphicsQualityWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformMemory.h"
#include "Misc/App.h"
#include "RHI.h"
#include "RenderCore.h"
#include "RenderTimer.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogBallPerf, Log, All);

void UBallPerfLogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	LogSystemInfo();
#endif
}

ETickableTickType UBallPerfLogSubsystem::GetTickableTickType() const
{
#if UE_BUILD_SHIPPING
	return ETickableTickType::Never;
#else
	// CDO（クラスの見本）では動かさない
	return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Always;
#endif
}

void UBallPerfLogSubsystem::LogSystemInfo() const
{
	const FPlatformMemoryConstants& Mem = FPlatformMemory::GetConstants();
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] ===== PC の情報 ====="));
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] OS: %s"), *FPlatformMisc::GetOSVersion());
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] CPU: %s（%d コア）"), *FPlatformMisc::GetCPUBrand(), FPlatformMisc::NumberOfCores());
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] GPU: %s（%s）"), *GRHIAdapterName, GDynamicRHI ? GDynamicRHI->GetName() : TEXT("?"));
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] メモリ: %u GB"), Mem.TotalPhysicalGB);
	UE_LOG(LogBallPerf, Display, TEXT("[PERF] 記録の見方: FPS / Frame=1フレームの時間 / Game=CPU（ゲームの処理）/ RHI=CPU（GPU への命令の送り出し）/ GPU=GPU の時間（いずれも ms、平均）。上限は 60fps なので FPS 60・Frame 16.7ms なら余裕あり。Game・RHI・GPU のうち 16.7ms を超えているものが原因"));
}

void UBallPerfLogSubsystem::Tick(float DeltaTime)
{
#if !UE_BUILD_SHIPPING
	const double FrameMs = FApp::GetDeltaTime() * 1000.0;
	++Frames;
	SumFrameMs += FrameMs;
	MaxFrameMs = FMath::Max(MaxFrameMs, FrameMs);
	if (FrameMs > 33.3) ++SlowFrames;
	// stat unit と同じ値（前のフレームの時間）
	SumGameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
	// 描画スレッドの時間（GRenderThreadTime）は Mac では GPU を待つ時間まで入り、Frame とほぼ同じになるので記録しない
	SumRhiMs += FPlatformTime::ToMilliseconds(GRHIThreadTime);
	SumGpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());

	Elapsed += FApp::GetDeltaTime();
	if (Elapsed >= Interval)
	{
		LogInterval();
	}
#endif
}

void UBallPerfLogSubsystem::LogInterval()
{
	if (Frames > 0)
	{
		const double N = Frames;
		const FPlatformMemoryStats Stats = FPlatformMemory::GetStats();

		// 画質と解像度
		FString Quality = TEXT("?");
		if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			static const TCHAR* PresetNames[] = { TEXT("Graphics"), TEXT("Balance"), TEXT("Performance") };
			// 実際に描いている画面の大きさ（保存された設定ではなく）
			FIntPoint Res(0, 0);
			if (GEngine->GameViewport && GEngine->GameViewport->Viewport) Res = GEngine->GameViewport->Viewport->GetSizeXY();
			Quality = FString::Printf(TEXT("%s（全体 %d / 影 %d / 解像度 %.0f%%）画面 %dx%d"),
				PresetNames[static_cast<int32>(UBallGraphicsQualityWidget::GetSavedPreset())],
				Settings->GetOverallScalabilityLevel(), Settings->GetShadowQuality(), Settings->GetResolutionScaleNormalized() * 100.f, Res.X, Res.Y);
		}
		const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;

		UE_LOG(LogBallPerf, Display, TEXT("[PERF] FPS %.1f | Frame %.1fms（最大 %.1fms、30fps 未満 %d/%d フレーム）| Game %.1f | RHI %.1f | GPU %.1f | メモリ %.0fMB | %s | マップ %s"),
			N / Elapsed, SumFrameMs / N, MaxFrameMs, SlowFrames, Frames,
			SumGameMs / N, SumRhiMs / N, SumGpuMs / N,
			Stats.UsedPhysical / (1024.0 * 1024.0),
			*Quality, World ? *World->GetMapName() : TEXT("?"));
	}
	Elapsed = 0.f;
	Frames = 0;
	SumFrameMs = MaxFrameMs = SumGameMs = SumRhiMs = SumGpuMs = 0.0;
	SlowFrames = 0;
}
