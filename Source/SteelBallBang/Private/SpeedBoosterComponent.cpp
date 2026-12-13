// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）。鉄球の BP に付けるコンポーネント。

#include "SpeedBoosterComponent.h"
#include "BallDebug.h"

#include "BallCollision.h"
#include "BallLog.h"
#include "MyPrimaryDataAsset.h"
#include "SteelBallPawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/AudioComponent.h" // [Claude 12/6]
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	// SetSpeedCapMultiplier に渡す名前
	const FName SpeedBoosterCapSource(TEXT("SpeedBooster"));
}

USpeedBoosterComponent::USpeedBoosterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 物理の計算の前に力をかける
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	AbilityType = EBallAbility::SpeedBooster;
}

void USpeedBoosterComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetBall() == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("SpeedBoosterComponent: 鉄球（SteelBallPawn）に付けてください"));
	}
	if (TuningData == nullptr)
	{
		SB_LOG(LogTemp, Warning, TEXT("SpeedBoosterComponent: TuningData が空なので SB は効きません"));
	}
	// 始めは突進中でないので、レンガの壁を Block する
	ApplyRamCollision();
}

void USpeedBoosterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ASteelBallPawn* Ball = GetBall())
	{
		Ball->ClearSpeedCapMultiplier(SpeedBoosterCapSource);
	}
	if (ChargeAudio) // [Claude 12/6]
	{
		ChargeAudio->Stop();
		ChargeAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void USpeedBoosterComponent::OnAbilityStarted()
{
	// 倍率は TickComponent で毎フレームかけ直す（プレイ中に DataAsset を変えても反映するため）
	ActiveTime = 0.f;

	// [Claude 12/6] チャージの音（突進が始まるか、離すと止まる）
	StopChargeSound();
	if (TuningData && TuningData->SBChargeSound && GetOwner())
	{
		ChargeAudio = UGameplayStatics::SpawnSoundAttached(TuningData->SBChargeSound, GetOwner()->GetRootComponent(), NAME_None,
			FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/true, TuningData->SBChargeSoundVolume);
	}
}

// [Claude 12/6]
void USpeedBoosterComponent::StopChargeSound()
{
	if (ChargeAudio)
	{
		ChargeAudio->FadeOut(TuningData ? TuningData->SBChargeFadeOutTime : 0.1f, 0.f);
		ChargeAudio = nullptr;
	}
}

bool USpeedBoosterComponent::CanBreakWall() const
{
	const ASteelBallPawn* Ball = GetBall();
	if (!bIsActive || TuningData == nullptr || Ball == nullptr || Ball->IsDead()) return false;
	if (TuningData->SBRamActiveTime > 0.f && ActiveTime < TuningData->SBRamActiveTime) return false;
	if (TuningData->SBRamSpeed > 0.f)
	{
		UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Ball->GetRootComponent());
		if (Body == nullptr || Body->GetPhysicsLinearVelocity().Size() < TuningData->SBRamSpeed) return false;
	}
	return true;
}

float USpeedBoosterComponent::GetRamProgress() const
{
	const ASteelBallPawn* Ball = GetBall();
	if (!bIsActive || TuningData == nullptr || Ball == nullptr) return 0.f;
	if (bIsRamming) return 1.f;
	float Progress = 1.f;
	if (TuningData->SBRamActiveTime > 0.f)
	{
		Progress = FMath::Min(Progress, ActiveTime / TuningData->SBRamActiveTime);
	}
	if (TuningData->SBRamSpeed > 0.f)
	{
		UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Ball->GetRootComponent());
		const float Speed = Body ? Body->GetPhysicsLinearVelocity().Size() : 0.f;
		Progress = FMath::Min(Progress, Speed / TuningData->SBRamSpeed);
	}
	return FMath::Clamp(Progress, 0.f, 1.f);
}

void USpeedBoosterComponent::SetRamming(bool bNewRamming)
{
	if (bIsRamming == bNewRamming) return;
	bIsRamming = bNewRamming;
	ApplyRamCollision();
	// [Claude 12/6] 突進が始まったら、チャージの音を止めてソニックブームの音を鳴らす
	if (bIsRamming)
	{
		StopChargeSound();
		if (TuningData && TuningData->SBBoomSound && GetOwner())
		{
			UGameplayStatics::PlaySoundAtLocation(this, TuningData->SBBoomSound, GetOwner()->GetActorLocation(), TuningData->SBBoomSoundVolume);
		}
	}
	OnRammingChanged.Broadcast(bIsRamming);
}

void USpeedBoosterComponent::ApplyRamCollision()
{
	// 突進中だけレンガの壁（Object Type が Breakable）を Overlap にして、跳ね返らずに重なれるようにする（重なった壁が自分で壊れる）。
	// Tick（物理の計算の前）で切り替えるので、そのフレームの物理から効く
	const ASteelBallPawn* Ball = GetBall();
	if (UPrimitiveComponent* Body = Ball ? Cast<UPrimitiveComponent>(Ball->GetRootComponent()) : nullptr)
	{
		Body->SetCollisionResponseToChannel(ECC_Breakable, bIsRamming ? ECR_Overlap : ECR_Block);
	}
}

void USpeedBoosterComponent::OnAbilityCompleted()
{
	// 離したら上限を元に戻す。速さはそのまま、あとは自然に減速する
	if (ASteelBallPawn* Ball = GetBall())
	{
		Ball->ClearSpeedCapMultiplier(SpeedBoosterCapSource);
	}
	ActiveTime = 0.f;
	SetRamming(false);
	StopChargeSound(); // [Claude 12/6]
}

void USpeedBoosterComponent::ResetActiveTime()
{
	ActiveTime = 0.f;
	SetRamming(false);
}

ASteelBallPawn* USpeedBoosterComponent::GetBall() const
{
	return Cast<ASteelBallPawn>(GetOwner());
}

FVector USpeedBoosterComponent::GetBoostDirection(const ASteelBallPawn* Ball, const FVector& Velocity) const
{
	const FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
	if (Horizontal.Size() >= TuningData->SBMinDirectionSpeed && !Horizontal.IsNearlyZero())
	{
		return Horizontal.GetSafeNormal();
	}
	// 止まりかけのときはカメラの前方向
	if (const APlayerController* PC = Cast<APlayerController>(Ball->GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			const FRotator YawRotation(0.f, PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.f);
			return FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		}
	}
	return Horizontal.GetSafeNormal();
}

void USpeedBoosterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ASteelBallPawn* Ball = GetBall();
	if (Ball == nullptr || TuningData == nullptr) return;
	UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Ball->GetRootComponent());
	if (Body == nullptr || !Body->IsSimulatingPhysics()) return;

	const float TargetSpeed = TuningData->MaxSpeed * TuningData->SBMaxSpeedRate;
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	VelocityBeforePhysics = Velocity;
	const float HorizontalSpeed = FVector(Velocity.X, Velocity.Y, 0.f).Size();
	const bool bGrounded = Ball->IsGrounded();
	float AppliedAccel = 0.f;

	if (bIsActive)
	{
		ActiveTime += DeltaTime;
	}
	// 突進の状態が変わったときだけイベントを出す（速さが閾値を超えたことは、毎フレーム比べないと分からない）
	SetRamming(CanBreakWall());

	if (bIsActive && !Ball->IsDead())
	{
		// 速度の上限を上げる（カーソルの力の上限、坂の下る速さの上限にも効く）
		Ball->SetSpeedCapMultiplier(SpeedBoosterCapSource, TuningData->SBMaxSpeedRate);

		// 空中では加速しない（Move と同じ決まり）。SB の最高速度に達したら加速をやめる
		if (bGrounded && TargetSpeed > 0.f && HorizontalSpeed < TargetSpeed)
		{
			const float SpeedRatio = FMath::Clamp(HorizontalSpeed / TargetSpeed, 0.f, 1.f);
			const float CurveRate = TuningData->SBAccelerationCurve.GetRichCurveConst()->Eval(SpeedRatio, 1.f);
			AppliedAccel = TuningData->SBAcceleration * FMath::Max(0.f, CurveRate);
			const FVector Direction = GetBoostDirection(Ball, Velocity);
			// 加速度として加えるので、鉄球の重さに関係なく同じ加速になる
			// 自力で登れない坂の上では、坂を登る向きの加速を取り除く
			Body->AddForce(Ball->RemoveBlockedUphillForce(Direction * AppliedAccel), NAME_None, /*bAccelChange=*/true);
		}
	}

#if WITH_EDITOR
	if (bShowDebug)
	{
		SB_SCREEN(FColor::Orange, FString::Printf(TEXT("SB: %s  Speed: %.0f / %.0f  Accel: %.0f  Time: %.1f%s%s"),
			!IsAbilityUsable() ? TEXT("LOCKED") : (bIsActive ? TEXT("ON") : TEXT("OFF")),
			HorizontalSpeed, TargetSpeed, AppliedAccel, ActiveTime,
			(bIsActive && !bGrounded) ? TEXT(" (Air)") : TEXT(""), bIsRamming ? TEXT("  RAM!") : TEXT("")));
	}
#endif
}
