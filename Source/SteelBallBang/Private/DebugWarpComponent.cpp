// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）

#include "DebugWarpComponent.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "ABallGameMode.h"
#include "BallAbilitySubsystem.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "BallLog.h"

UDebugWarpComponent::UDebugWarpComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UDebugWarpComponent::BeginPlay()
{
	Super::BeginPlay();
	if (Cast<APlayerController>(GetOwner()) == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("DebugWarpComponent: PlayerController に付けてください"));
	}
	TryBindInput();
}

void UDebugWarpComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PC->InputComponent))
		{
			for (const uint32 Handle : BindingHandles) EIC->RemoveBindingByHandle(Handle);
		}
	}
	BindingHandles.Reset();
	bIsInputBound = false;
	Super::EndPlay(EndPlayReason);
}

void UDebugWarpComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TryBindInput();
	// バインドできたら Tick は要らない
	if (bIsInputBound) SetComponentTickEnabled(false);
}

void UDebugWarpComponent::TryBindInput()
{
	if (bIsInputBound) return;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC == nullptr) return;
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PC->InputComponent);
	if (EIC == nullptr) return; // まだ作られていない。次の Tick で再挑戦する

	if (IA_DebugWarpHold)
	{
		BindingHandles.Add(EIC->BindAction(IA_DebugWarpHold, ETriggerEvent::Started, this, &UDebugWarpComponent::OnWarpHoldStarted).GetHandle());
		BindingHandles.Add(EIC->BindAction(IA_DebugWarpHold, ETriggerEvent::Completed, this, &UDebugWarpComponent::OnWarpHoldCompleted).GetHandle());
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("DebugWarpComponent: IA_DebugWarpHold が未設定です"));
	}
	for (const FDebugWarpBinding& Binding : WarpBindings)
	{
		if (Binding.Action == nullptr || Binding.RoomTag.IsNone())
		{
			SB_LOG(LogTemp, Warning, TEXT("DebugWarpComponent: Warp Bindings に IA か Room Tag が空の行があります"));
			continue;
		}
		// 部屋の名前を引数として一緒に渡す
		BindingHandles.Add(EIC->BindAction(Binding.Action, ETriggerEvent::Started, this, &UDebugWarpComponent::OnWarpKey, Binding.RoomTag).GetHandle());
	}
	if (IA_DebugUnlockAll)
	{
		BindingHandles.Add(EIC->BindAction(IA_DebugUnlockAll, ETriggerEvent::Started, this, &UDebugWarpComponent::UnlockAllAbilities).GetHandle());
	}
	else
	{
		SB_LOG(LogTemp, Warning, TEXT("DebugWarpComponent: IA_DebugUnlockAll が未設定です"));
	}
	bIsInputBound = true;
}

void UDebugWarpComponent::OnWarpKey(FName RoomTag)
{
	if (bIsWarpHeld) WarpToRoom(RoomTag);
}

void UDebugWarpComponent::WarpToRoom(FName RoomTag)
{
	AController* PC = Cast<AController>(GetOwner());
	ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>();
	if (PC == nullptr || GameMode == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("DebugWarpComponent: Controller か BallGameMode を取得できません"));
		return;
	}
	GameMode->WarpToRoom(PC, RoomTag);
}

void UDebugWarpComponent::UnlockAllAbilities()
{
	if (UBallAbilitySubsystem* Abilities = GetWorld()->GetSubsystem<UBallAbilitySubsystem>())
	{
		Abilities->UnlockAllAbilities();
		SB_SCREEN_MSG(2.f, FColor::Yellow, TEXT("All abilities unlocked"));
	}
}
