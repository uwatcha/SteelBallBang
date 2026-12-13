// Author: Claude（Interp To Movement に「軌道上の開始位置」と「ここを通ったら始動」「復活で元に戻す」を足したもの）
#include "BallInterpToMovementComponent.h"

#include "ABallGameMode.h"
#include "BallStartTrigger.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UBallInterpToMovementComponent::BeginPlay()
{
	// 親の BeginPlay で軌道が確定し（StartLocation を記録）、最初の点へ移動する
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (ABallGameMode* GameMode = World->GetAuthGameMode<ABallGameMode>())
		{
			RespawnHandle = GameMode->OnPlayerRespawned.AddUObject(this, &UBallInterpToMovementComponent::HandlePlayerRespawned);
		}
	}
	ResetToStart();
}

void UBallInterpToMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartDelayTimer);
		if (ABallGameMode* GameMode = World->GetAuthGameMode<ABallGameMode>())
		{
			GameMode->OnPlayerRespawned.Remove(RespawnHandle);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UBallInterpToMovementComponent::ApplyStartPosition()
{
	if (!UpdatedComponent || ControlPoints.Num() == 0)
	{
		return;
	}
	// 軌道がまだ確定していなければ確定させる（確定済みなら何もしない）
	FinaliseControlPoints();
	// Duration はプレイ開始時に一度だけ速さ（TimeMultiplier）に変換されるので、あとから Duration を変えても反映されるようにここで計算し直す
	TimeMultiplier = 1.f / FMath::Max(Duration, 0.1f);

	// CurrentTime は軌道全体を 0〜1 で表す進み具合。StartLocation は変えないので、軌道は置いた位置が基準のまま
	CurrentTime = FMath::Clamp(StartPosition, 0.f, 1.f);
	CurrentDirection = bStartReversed ? -1.f : 1.f;
	bIsWaiting = false;

	const FVector MoveDelta = ComputeMoveDelta(CurrentTime);
	UpdatedComponent->MoveComponent(MoveDelta, UpdatedComponent->GetComponentQuat(), false, nullptr, MOVECOMP_NoFlags, ETeleportType::TeleportPhysics);
}

void UBallInterpToMovementComponent::ResetToStart()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartDelayTimer);
	}
	ApplyStartPosition();
	Velocity = FVector::ZeroVector;

	ResolvedTrigger = BallStartTrigger::Resolve(GetWorld(), StartTrigger, StartTriggerTag);
	bWaitingForTrigger = ResolvedTrigger.IsValid();
	// 親の Tick は bStopped の間は動かさない。トリガー待ちの間は止めておく
	bStopped = bWaitingForTrigger;
}

void UBallInterpToMovementComponent::StartMoving()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartDelayTimer);
	}
	bWaitingForTrigger = false;
	bStopped = false;
}

void UBallInterpToMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// トリガー待ち: 鉄球が入ったら（StartDelay 秒後に）動き出す。1回きりで、復活で元に戻るまで再び待たない
	if (bWaitingForTrigger && BallStartTrigger::IsPlayerInside(ResolvedTrigger.Get()))
	{
		bWaitingForTrigger = false;
		if (StartDelay > 0.f && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(StartDelayTimer, this, &UBallInterpToMovementComponent::StartMoving, StartDelay, false);
		}
		else
		{
			StartMoving();
		}
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UBallInterpToMovementComponent::HandlePlayerRespawned(AController* Controller)
{
	if (bResetOnRespawn)
	{
		ResetToStart();
	}
}
