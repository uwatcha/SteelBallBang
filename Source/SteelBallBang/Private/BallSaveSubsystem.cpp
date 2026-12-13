// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）

#include "BallSaveSubsystem.h"

#include "ABallGameMode.h"
#include "BallAbilitySubsystem.h"
#include "BallSaveGame.h"
#include "BallSaveable.h"
#include "BallLog.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"

const FString UBallSaveSubsystem::SlotName = TEXT("BallSave");

UBallSaveSubsystem* UBallSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UBallSaveSubsystem>() : nullptr;
}

void UBallSaveSubsystem::AutoSave(const UObject* WorldContext)
{
	if (UBallSaveSubsystem* Self = Get(WorldContext))
	{
		Self->SaveNow();
	}
}

// [Claude 12/12]
void UBallSaveSubsystem::RequestContinue()
{
	bContinuePending = true;
	// 印はレベルの BeginPlay から読めるように、レベルを開く前に読み込んでおく
	Flags.Empty();
	if (HasSave())
	{
		if (const UBallSaveGame* Save = Cast<UBallSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0))) Flags = Save->Flags;
	}
}

// [Claude 12/12]
void UBallSaveSubsystem::SetBallSaveFlag(const UObject* WorldContextObject, FName FlagName)
{
	UBallSaveSubsystem* Self = Get(WorldContextObject);
	if (Self == nullptr || FlagName.IsNone()) return;
	Self->Flags.Add(FlagName);
	Self->SaveNow();
}

// [Claude 12/12]
bool UBallSaveSubsystem::HasBallSaveFlag(const UObject* WorldContextObject, FName FlagName)
{
	const UBallSaveSubsystem* Self = Get(WorldContextObject);
	return Self != nullptr && Self->Flags.Contains(FlagName);
}

// [Claude 12/12]
bool UBallSaveSubsystem::ConsumeContinue()
{
	const bool bResult = bContinuePending;
	bContinuePending = false;
	if (bResult)
	{
		ContinuedWorld = GetWorld();
		bRestoring = true; // 復元が終わる前に、中途半端な状態で上書き保存しない
	}
	return bResult;
}

bool UBallSaveSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

void UBallSaveSubsystem::NewGame()
{
	bContinuePending = false;
	bRestoring = false; // [Claude 12/12]
	Flags.Empty();      // [Claude 12/12]
	if (HasSave())
	{
		UGameplayStatics::DeleteGameInSlot(SlotName, 0);
	}
}

void UBallSaveSubsystem::SaveNow()
{
	if (bRestoring || bContinuePending) return;
	UWorld* World = GetWorld();
	// ゲームのレベル（ABallGameMode）でだけ保存する。タイトルでは保存しない
	ABallGameMode* GameMode = World ? World->GetAuthGameMode<ABallGameMode>() : nullptr;
	if (!GameMode) return;

	UBallSaveGame* Save = NewObject<UBallSaveGame>();
	if (const APlayerStart* Checkpoint = GameMode->GetCurrentCheckpoint())
	{
		Save->CheckpointName = Checkpoint->GetFName();
	}
	if (const UBallAbilitySubsystem* Abilities = World->GetSubsystem<UBallAbilitySubsystem>())
	{
		const UEnum* Enum = StaticEnum<EBallAbility>();
		for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
		{
			const EBallAbility Ability = static_cast<EBallAbility>(Enum->GetValueByIndex(i));
			if (Abilities->IsAbilityUnlocked(Ability)) Save->Abilities.Add(static_cast<uint8>(Ability));
		}
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (const IBallSaveable* Saveable = Cast<IBallSaveable>(*It))
		{
			FBallSavedActor Record;
			if (Saveable->BallSave(Record)) Save->Actors.Add(It->GetFName(), Record);
		}
	}
	Save->Flags = Flags; // [Claude 12/12]
	if (!UGameplayStatics::SaveGameToSlot(Save, SlotName, 0))
	{
		SB_LOG(LogTemp, Warning, TEXT("セーブに失敗しました"));
	}
}

bool UBallSaveSubsystem::LoadAndApply(ABallGameMode* GameMode)
{
	UWorld* World = GetWorld();
	if (!World || !GameMode || !HasSave()) return false;
	UBallSaveGame* Save = Cast<UBallSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save) return false;

	bRestoring = true;
	if (UBallAbilitySubsystem* Abilities = World->GetSubsystem<UBallAbilitySubsystem>())
	{
		for (const uint8 A : Save->Abilities) Abilities->UnlockAbility(static_cast<EBallAbility>(A));
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (IBallSaveable* Saveable = Cast<IBallSaveable>(*It))
		{
			if (const FBallSavedActor* Record = Save->Actors.Find(It->GetFName())) Saveable->BallLoad(*Record);
		}
	}
	if (!Save->CheckpointName.IsNone())
	{
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			if (It->GetFName() == Save->CheckpointName)
			{
				GameMode->SetCurrentCheckpoint(*It);
				break;
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("セーブを読み込みました checkpoint=%s actors=%d"), *Save->CheckpointName.ToString(), Save->Actors.Num());
	return true;
}
