// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力の共通の親クラス。

#include "BallAbilityComponent.h"

#include "BallLog.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

UBallAbilityComponent::UBallAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UBallAbilityComponent::IsAbilityUsable() const
{
	if (bUsableWithoutPickup) return true;
	const UBallAbilitySubsystem* Abilities = GetWorld() ? GetWorld()->GetSubsystem<UBallAbilitySubsystem>() : nullptr;
	return Abilities && Abilities->IsAbilityUnlocked(AbilityType);
}

void UBallAbilityComponent::BindAbilityInput(UEnhancedInputComponent* EIC, APlayerController* PC)
{
	if (EIC == nullptr) return;

	if (IA_Ability)
	{
		EIC->BindAction(IA_Ability, ETriggerEvent::Started, this, &UBallAbilityComponent::HandleStarted);
		EIC->BindAction(IA_Ability, ETriggerEvent::Completed, this, &UBallAbilityComponent::HandleCompleted);
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("%s: IA_Ability が未設定です"), *GetName());
	}

	if (IMC_Ability && PC)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(IMC_Ability, IMCPriority);
			MappedController = PC;
		}
	}
	else if (IMC_Ability == nullptr)
	{
		SB_LOG(LogTemp, Warning, TEXT("%s: IMC_Ability が未設定です"), *GetName());
	}
}

void UBallAbilityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 入力のバインドは鉄球の InputComponent と一緒に消えるので、IMC だけ外す
	if (APlayerController* PC = MappedController.Get())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(IMC_Ability);
		}
	}
	MappedController.Reset();
	bIsActive = false;
	Super::EndPlay(EndPlayReason);
}

void UBallAbilityComponent::HandleStarted()
{
	// まだ取得していなければ発動しない
	if (!IsAbilityUsable()) return;
	bIsActive = true;
	OnAbilityStarted();
}

void UBallAbilityComponent::HandleCompleted()
{
	if (!bIsActive) return;
	bIsActive = false;
	OnAbilityCompleted();
}

UBallAbilityComponent* UBallAbilityComponent::FindAbility(const AActor* Owner, EBallAbility Type)
{
	if (Owner == nullptr) return nullptr;
	TArray<UBallAbilityComponent*> Abilities;
	Owner->GetComponents(Abilities);
	for (UBallAbilityComponent* Ability : Abilities)
	{
		if (Ability && Ability->GetAbilityType() == Type) return Ability;
	}
	return nullptr;
}
