// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）

#include "BallIntroCameraComponent.h"
#include "BallSaveSubsystem.h" // [Claude 12/12]

#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"

UBallIntroCameraComponent::UBallIntroCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UBallIntroCameraComponent::BeginPlay()
{
	Super::BeginPlay();
	const UWorld* World = GetWorld();
	if (!bEnabled || World == nullptr || World->GetTimeSeconds() > OnlyWithinSecondsFromLevelStart) return;

	SpringArm = GetOwner()->FindComponentByClass<USpringArmComponent>();
	if (SpringArm == nullptr) return;

	SetComponentTickEnabled(true); // 角度の取得と設定は最初の Tick（コントローラが付いたあと）で行う
}

void UBallIntroCameraComponent::ApplyPitch(float Pitch)
{
	if (SpringArm->bUsePawnControlRotation)
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		if (AController* C = Pawn ? Pawn->GetController() : nullptr)
		{
			FRotator R = C->GetControlRotation();
			R.Pitch = Pitch;
			C->SetControlRotation(R);
		}
	}
	else
	{
		FRotator R = SpringArm->GetRelativeRotation();
		R.Pitch = Pitch;
		SpringArm->SetRelativeRotation(R);
	}
}

void UBallIntroCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (SpringArm == nullptr) { SetComponentTickEnabled(false); return; }

	// [Claude 12/12] Continue で始めたときは演出しない（角度を変えない）。
	// Continue かどうかは GameMode の BeginPlay で決まるので、BeginPlay ではなく最初の Tick で調べる
	if (!bInitialized && !bPlayOnContinue)
	{
		const UBallSaveSubsystem* Save = UBallSaveSubsystem::Get(this);
		if (Save && Save->IsContinuedWorld(GetWorld())) { SetComponentTickEnabled(false); return; }
	}

	if (!bInitialized)
	{
		bInitialized = true;
		if (SpringArm->bUsePawnControlRotation)
		{
			const APawn* Pawn = Cast<APawn>(GetOwner());
			const AController* C = Pawn ? Pawn->GetController() : nullptr;
			TargetPitch = C ? FRotator::NormalizeAxis(C->GetControlRotation().Pitch) : 0.f;
		}
		else
		{
			TargetPitch = SpringArm->GetRelativeRotation().Pitch;
		}
	}

	Elapsed += DeltaTime;
	const float Alpha = FMath::Clamp((Elapsed - HoldTime) / ReturnTime, 0.f, 1.f);
	const float Eased = 1.f - FMath::Pow(1.f - Alpha, EaseExponent);
	ApplyPitch(FMath::Lerp(StartPitch, TargetPitch, Eased));

	if (Alpha >= 1.f) SetComponentTickEnabled(false);
}
