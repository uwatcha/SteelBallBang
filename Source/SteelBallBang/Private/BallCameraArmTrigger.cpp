// Author: Claude（カメラの距離を変える Trigger Box。BallCameraArmTrigger.h の説明を参照）
#include "BallCameraArmTrigger.h"

#include "BallStartTrigger.h"
#include "SteelBallPawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"

TWeakObjectPtr<ABallCameraArmTrigger> ABallCameraArmTrigger::ActiveBlender;

ABallCameraArmTrigger::ABallCameraArmTrigger()
{
	PrimaryActorTick.bCanEverTick = true;
}

USpringArmComponent* ABallCameraArmTrigger::GetSpringArm() const
{
	return TrackedPawn.IsValid() ? TrackedPawn->FindComponentByClass<USpringArmComponent>() : nullptr;
}

void ABallCameraArmTrigger::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Pawn != TrackedPawn.Get())
	{
		// 復活などで鉄球が変わった。新しい鉄球は元の距離から始まるので、出たときの処理はしない
		TrackedPawn = Pawn;
		bPlayerInside = false;
		bBlending = false;
	}
	if (!Pawn)
	{
		return;
	}

	// 死んで落ちている間は、箱から出ても距離を戻さない（カメラは切り離されている）
	const ASteelBallPawn* Ball = Cast<ASteelBallPawn>(Pawn);
	if (!(Ball && Ball->IsDead()))
	{
		// 鉄球のオーバーラップの設定に左右されないよう、ほかのギミックと同じく形を直接比べる
		const bool bInsideNow = BallStartTrigger::IsPlayerInside(this);
		if (bInsideNow && !bPlayerInside)
		{
			if (const USpringArmComponent* Arm = GetSpringArm())
			{
				LengthAtEnter = Arm->TargetArmLength;
			}
			StartBlend(TargetArmLength);
		}
		else if (!bInsideNow && bPlayerInside && bReturnOnExit)
		{
			StartBlend(LengthAtEnter);
		}
		bPlayerInside = bInsideNow;
	}

	UpdateBlend(DeltaSeconds);
}

void ABallCameraArmTrigger::StartBlend(float ToLength)
{
	const USpringArmComponent* Arm = GetSpringArm();
	if (!Arm)
	{
		return;
	}
	// ほかの箱が動かしている途中なら止めて、ここから引き継ぐ
	if (ActiveBlender.IsValid() && ActiveBlender.Get() != this)
	{
		ActiveBlender->bBlending = false;
	}
	ActiveBlender = this;

	BlendFrom = Arm->TargetArmLength;
	BlendTo = ToLength;
	BlendElapsed = 0.f;
	bBlending = true;
}

void ABallCameraArmTrigger::UpdateBlend(float DeltaSeconds)
{
	if (!bBlending)
	{
		return;
	}
	USpringArmComponent* Arm = GetSpringArm();
	if (!Arm)
	{
		bBlending = false;
		return;
	}

	BlendElapsed += DeltaSeconds;
	const float Alpha = BlendTime > 0.f ? FMath::Clamp(BlendElapsed / BlendTime, 0.f, 1.f) : 1.f;
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, EaseExponent);
	Arm->TargetArmLength = FMath::Lerp(BlendFrom, BlendTo, Eased);

	if (Alpha >= 1.f)
	{
		bBlending = false;
		if (ActiveBlender.Get() == this)
		{
			ActiveBlender.Reset();
		}
	}
}
