// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照。関数ごとの作者は各関数直前の [User]/[Claude] を参照）
// Fill out your copyright notice in the Description page of Project Settings.

#include "SteelBallPawn.h"
#include "BallDebug.h" // [Claude] 画面のデバッグ表示を sbb.Debug で出し分ける

#include "CursorController.h"
#include "MyPrimaryDataAsset.h"
#include "Components/SphereComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h" // [Claude] SwitchDamp の DampPhysMaterial
#include "Components/StaticMeshComponent.h" // [Claude] ApplyBallSize
#include "Engine/StaticMesh.h" // [Claude] ApplyBallSize（単独コンパイルでも通るように）
#include "GameFramework/SpringArmComponent.h" // [Claude] ApplyCameraArmLength
#include "Camera/CameraComponent.h" // [Claude] Die のカメラ

#include "Engine/LocalPlayer.h"
#include "BallLog.h"
#include "ABallGameMode.h" // [Claude] FellOutOfWorld
#include "BallAbilityComponent.h" // [Claude] SetupPlayerInputComponent
#include "EnhancedInputComponent.h" // [Claude] SetupPlayerInputComponent

/* StudyMemo ===============
キー入力
↓
PlayerController
↓
InputComponent
↓
登録された関数を呼ぶ
=============================*/

// Sets default values
// [User]
ASteelBallPawn::ASteelBallPawn()
{
	PrimaryActorTick.bCanEverTick = true;
}

// [User]
void ASteelBallPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	
	// SphereMeshの取得
	if (!((SphereMesh = Cast<UPrimitiveComponent>(this->GetRootComponent()))))
	{
		SB_LOG(LogTemp, Error, TEXT("SphereMeshの取得に失敗"));
	}
	
	bIsForceEnabled = true;
	
	ApplyTuningData();
}

// [User]
void ASteelBallPawn::BeginPlay()
{
	Super::BeginPlay();
	ApplyTuningData();
	if (TuningData == nullptr) SB_LOG(LogTemp, Warning, TEXT("SteelBallPawn: TuningDataが未設定です。既定値を使います。"));
}

// [User]
void ASteelBallPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyTuningData();
}

// [Claude] ここから「ここまで」まで Claude が実装（2026-11-29、BlockUphillForce / RemoveBlockedUphillForce は 12/5）
void ASteelBallPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	// 鉄球が操作されるたび（リスポーンのたび）に呼ばれる。InputComponent は鉄球と一緒に消えるので、解除は要らない
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	APlayerController* PC = Cast<APlayerController>(GetController());
	TArray<UBallAbilityComponent*> Abilities;
	GetComponents(Abilities);
	for (UBallAbilityComponent* Ability : Abilities)
	{
		Ability->BindAbilityInput(EIC, PC);
	}
}

// [Claude]
void ASteelBallPawn::SetSpeedCapMultiplier(FName Source, float Multiplier)
{
	SpeedCapMultipliers.Add(Source, FMath::Max(0.f, Multiplier));
}

// [Claude]
void ASteelBallPawn::ClearSpeedCapMultiplier(FName Source)
{
	SpeedCapMultipliers.Remove(Source);
}

// [Claude]
float ASteelBallPawn::GetSpeedCapMultiplier() const
{
	float Result = 1.f;
	for (const TPair<FName, float>& Pair : SpeedCapMultipliers)
	{
		Result *= Pair.Value;
	}
	return Result;
}

// [Claude]
void ASteelBallPawn::ApplySlopeSpeedLimit(const FVector& DownhillDir, bool bLimit, float MaxDownhillSpeed, bool bNoReverse)
{
	if (SphereMesh == nullptr || !SphereMesh->IsSimulatingPhysics()) return;
	FVector Velocity = SphereMesh->GetPhysicsLinearVelocity();
	const float Along = FVector::DotProduct(Velocity, DownhillDir);
	float NewAlong = Along;
	if (bNoReverse)
	{
		// 登る向きの速さは消す
		NewAlong = FMath::Max(NewAlong, 0.f);
	}
	if (bLimit)
	{
		NewAlong = FMath::Min(NewAlong, MaxDownhillSpeed * GetSpeedCapMultiplier());
	}
	if (!FMath::IsNearlyEqual(NewAlong, Along))
	{
		// 坂に沿った成分だけを置き換える（横方向の速さはそのまま）
		Velocity += DownhillDir * (NewAlong - Along);
		SphereMesh->SetPhysicsLinearVelocity(Velocity);
	}
}

// [Claude]
void ASteelBallPawn::BlockUphillForce(const FVector& UphillDir, bool bBlockUp, bool bBlockDown)
{
	BlockedUphillDir = UphillDir.GetSafeNormal();
	bBlockedUp = bBlockUp;
	bBlockedDown = bBlockDown;
	BlockedUphillTime = GetWorld()->GetTimeSeconds();
}

// [Claude]
FVector ASteelBallPawn::RemoveBlockedUphillForce(const FVector& Force) const
{
	// [Claude 12/6] 金属レールに乗っている間は、坂の部屋の制限を受けない
	if (IsRailRiding()) return Force;
	// 坂の部屋が最近（0.1 秒以内に）呼んでいなければ、坂の上にはいない
	if (GetWorld()->GetTimeSeconds() - BlockedUphillTime > 0.1f || BlockedUphillDir.IsNearlyZero())
	{
		return Force;
	}
	const float Along = FVector::DotProduct(Force, BlockedUphillDir);
	if ((Along > 0.f && bBlockedUp) || (Along < 0.f && bBlockedDown))
	{
		return Force - BlockedUphillDir * Along;
	}
	return Force;
}
// [Claude] ここまで

// [User + Claude] DampType 以降の値のコピーと ApplyBallSize / ApplyCameraArmLength の呼び出しは Claude
void ASteelBallPawn::ApplyTuningData()
{
	// 未設定なら既定値のまま (警告はBeginPlayで1回だけ出す)
	if (TuningData == nullptr) return;
	ForceVectorScale = TuningData->ForceVectorScale;
	UseAcceleration = TuningData->UseAcceleration;
	MaxSpeed = TuningData->MaxSpeed;
	Mass = TuningData->Mass;
	LinearDamping = TuningData->LinearDamping;
	AngularDamping = TuningData->AngularDamping;
	DampType = TuningData->DampType;
	DampPhysMaterial = TuningData->DampPhysMaterial; // [Claude]
	GroundCheckMargin = TuningData->GroundCheckMargin; // [Claude]
	bSuppressLandingBounce = TuningData->bSuppressLandingBounce; // [Claude 12/12]
	LandingBounceMinFallSpeed = TuningData->LandingBounceMinFallSpeed; // [Claude 12/12]
	LandingBounceSpeed = TuningData->LandingBounceSpeed; // [Claude 12/12]
	MaxGroundAngle = TuningData->MaxGroundAngle; // [Claude]
	GravityZ = TuningData->GravityZ; // [Claude]
	DeathCameraTurnSpeed = TuningData->DeathCameraTurnSpeed; // [Claude]
	RespawnDelay = TuningData->RespawnDelay; // [Claude]
	WorldKillDepth = TuningData->WorldKillDepth; // [Claude]
	ApplySphereMeshMass();
	ApplyBallSize();        // [Claude]
	ApplyCameraArmLength(); // [Claude]
}

// [Claude] ここから ApplyCameraArmLength() まで Claude が実装
void ASteelBallPawn::ApplyBallSize()
{
	// ルートの StaticMesh を拡大縮小すると、Mesh の当たり判定 (Simple Collision) も一緒に拡大縮小される
	const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(GetRootComponent());
	if (Mesh == nullptr || Mesh->GetStaticMesh() == nullptr) return;
	
	// 拡大率 1 の時の直径。/Engine/BasicShapes/Sphere なら 100cm
	const float BaseDiameter = Mesh->GetStaticMesh()->GetBounds().BoxExtent.Z * 2.f;
	if (BaseDiameter <= UE_KINDA_SMALL_NUMBER) return;
	
	const float TargetScale = TuningData->BallDiameter / BaseDiameter;
	const float CurrentScale = GetActorScale3D().Z;
	// 毎フレーム呼ばれるので、大きさが変わった時だけ処理する
	if (FMath::IsNearlyEqual(TargetScale, CurrentScale, 1.e-4f)) return;
	
	// 中心を基準に拡大すると底が床にめり込むので、半径が増えた分だけ上に (減った分だけ下に) ずらして底の高さを保つ
	const float DeltaRadius = (TargetScale - CurrentScale) * BaseDiameter * 0.5f;
	AddActorWorldOffset(FVector(0.f, 0.f, DeltaRadius), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorScale3D(FVector(TargetScale));
	// 質量は SetMassOverrideInKg で固定しているので、大きさを変えても Mass のまま
}

// [Claude]
void ASteelBallPawn::ApplyCameraArmLength()
{
	// 0 の時は BP の SpringArm の値をそのまま使う
	if (TuningData->CameraArmLength <= 0.f) return;
	// 値が変わった時だけ反映する (デバッグズーム中の長さを毎フレーム戻さないため)
	if (FMath::IsNearlyEqual(LastAppliedCameraArmLength, TuningData->CameraArmLength)) return;
	
	// SpringArm は BP_SteelBallPawn にだけあるので、型で探す
	USpringArmComponent* SpringArm = FindComponentByClass<USpringArmComponent>();
	if (SpringArm == nullptr) return;
	SpringArm->TargetArmLength = TuningData->CameraArmLength;
	LastAppliedCameraArmLength = TuningData->CameraArmLength;
}
// [Claude] ここまで

// [User]
void ASteelBallPawn::ApplySphereMeshMass() const
{
	if (SphereMesh == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("SphereMeshを取得できていません。"));
		return;
	}
	SphereMesh->SetMassOverrideInKg(NAME_None, Mass, true);
	SB_SCREEN(FColor::Blue, "Mass: "+FString::FromInt(SphereMesh->GetMass())+"kg");
}

// [User + Claude] ApplyGravity / UpdateDeathCamera の呼び出しと Velocity・Current の画面表示は Claude
void ASteelBallPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	ApplyGravity(); // [Claude]
	SuppressLandingBounce(DeltaTime); // [Claude 12/12]
	UpdateDeathCamera(DeltaTime); // [Claude]
	
#if WITH_EDITOR
	// エディタではプレイ中にDataAssetを編集しても即反映されるよう、毎フレームコピーする
	ApplyTuningData();
	
	// 速度の画面表示
	if (SphereMesh == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("SphereMeshを取得できていません。"));
		return;
	}
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("Speed: %f"), GetSphereMeshSpeed()));
	// [Claude] 速度のベクトルと大きさ (cm/s)
	const FVector Velocity = SphereMesh->GetPhysicsLinearVelocity();
	SB_SCREEN(FColor::Yellow, FString::Printf(TEXT("Velocity: %s  Size: %.1f"),
		*Velocity.ToCompactString(), Velocity.Size()));
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("MaxSpeed: %f (Current %f)"), MaxSpeed, GetCurrentMaxSpeed())); // [Claude] Current を追加
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("AngularDamping: %f"), AngularDamping));
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("IsForceEnable: %s"), bIsForceEnabled ? TEXT("True") : TEXT("False")));
	// SB_SCREEN(FColor::Blue, FString::Printf(TEXT("AngularDamping: %f"), AngularDamping));
#endif
}

// [User + Claude] 死んでいる間の分岐、空中で Force を 0 にする分岐、坂を登る力の除去、Force の画面表示は Claude
/**
 * SteelBallを加速度を与えることで動かす
 * @param InputVector ACursorController::GetCursorVector()で取得する、カーソルによる鉄球の入力ベクトル
 */
void ASteelBallPawn::Move(const FVector2D& InputVector) const
{
	// [Claude] 死んでいる間は操作できない
	if (bIsDead) return;
	
	// コントローラーの取得に失敗した時の処理
	if (Controller == nullptr)
	{
		SB_SCREEN(FColor::Red, TEXT("Controllerが無効です。"));
		return;
	}
	
	// Controller->Pawn->ルートのコンポーネントからSteelBallのモデルを取得。問題があれば関数を即終了
	// UPrimitiveComponent* SphereMesh = Cast<UPrimitiveComponent>(Controller->GetPawn()->GetRootComponent());
	if (SphereMesh == nullptr || !SphereMesh->IsSimulatingPhysics()) return;
	
	// カメラのYaw角 (垂直軸に対する回転角度) を取得する。移動方向ベクトルを求めるときの基準に用いる
	const APlayerController* PC = Cast<APlayerController>(Controller);
	if (PC == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("PlayerControllerの取得に失敗"));
		return;
	}
	const APlayerCameraManager* PCM = PC->PlayerCameraManager;
	if (PCM == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("PlayerCameraManagerの取得に失敗"));
		return;
	}	
	const FRotator CameraRotation = PCM->GetCameraRotation();
	const FRotator YawRotation = FRotator(0, CameraRotation.Yaw, 0);
	
	// カメラから見た、X, Y軸方向の基準となるベクトルを作成する
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	
	FVector ForceVector;
	// [Claude] 空中 (IsGrounded() が false) の時は Force を渡さない
	const bool bIsGrounded = IsGrounded();
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("IsGrounded: %s"), bIsGrounded ? TEXT("True") : TEXT("False")));
	if (bIsForceEnabled && bIsGrounded)
	{
		// ワールドでは前方がX、右方向がYなので、入力ベクトルを調整してからForceを加えるVectorを作成する
		const FVector2D WorldInputVector = FVector2D(-InputVector.Y, InputVector.X);
	
		const FVector2D CutVector = RemoveAccelerationAtMaxSpeed(WorldInputVector);
	
		ForceVector = (ForwardDirection * CutVector.X) + (RightDirection * CutVector.Y);
		// [Claude] 自力で登れない坂の上では、坂を登る向きの力を取り除く
		ForceVector = RemoveBlockedUphillForce(ForceVector);
	}
	else
	{
		ForceVector = FVector(0,0,0);
	}
	
	SphereMesh->AddForce(ForceVector * ForceVectorScale, NAME_None, UseAcceleration);
	
	SB_SCREEN(FColor::Blue, "ForceVector: "+ForceVector.ToString());
	// [Claude] 実際に AddForce に渡した値 (ForceVector × ForceVectorScale) のベクトルと大きさ
	const FVector AppliedForce = ForceVector * ForceVectorScale;
	SB_SCREEN(FColor::Yellow, FString::Printf(TEXT("Force: %s  Size: %.1f%s"),
		*AppliedForce.ToCompactString(), AppliedForce.Size(), UseAcceleration ? TEXT(" (Accel)") : TEXT("")));
}

// [Claude 12/6]
void ASteelBallPawn::SetRailRiding()
{
	RailRidingTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

// [Claude 12/6]
bool ASteelBallPawn::IsRailRiding() const
{
	return GetWorld() != nullptr && GetWorld()->GetTimeSeconds() - RailRidingTime <= 0.1f;
}

// [Claude] IsGrounded() は Claude が実装
bool ASteelBallPawn::IsGrounded() const
{
	if (SphereMesh == nullptr) return false;
	// [Claude 12/6] 金属レールに乗っている間は接地中（レールの上でも操作の力が効くように）
	if (IsRailRiding()) return true;
	
	// Bounds は拡大縮小後の大きさなので、DataAsset で直径を変えても半径が追従する
	const FVector Center = SphereMesh->Bounds.Origin;
	const float Radius = SphereMesh->Bounds.SphereRadius;
	
	// 鉄球より少しだけ小さい球で探す（始めから床や壁にめり込んだ状態にならないように）
	const float Shrink = FMath::Min(2.f, Radius * 0.1f);
	const float ProbeRadius = Radius - Shrink;
	
	// 一番急な坂 (MaxGroundAngle) でも、すき間 GroundCheckMargin の床まで届く距離だけ真下に動かす
	// （坂では真下に d 動かすと、面に垂直な方向には d × cosθ しか近づかないため）
	const float CosMaxAngle = FMath::Cos(FMath::DegreesToRadians(MaxGroundAngle));
	const float SweepDistance = (Shrink + GroundCheckMargin) / FMath::Max(CosMaxAngle, 0.1f);
	const FVector End = Center - FVector(0.f, 0.f, SweepDistance);
	
	// 自分自身の当たり判定には当たらないようにする
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SteelBallGroundCheck), false, this);
	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Center, End, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(ProbeRadius), Params);
	if (!bHit) return false;
	
	// 始めからめり込んでいた時は、押し戻される向きが上向きなら接地とみなす
	if (Hit.bStartPenetrating)
	{
		return Hit.Normal.Z >= CosMaxAngle;
	}
	
	// 当たった面が急すぎる (壁など) なら接地ではない
	if (Hit.ImpactNormal.Z < CosMaxAngle) return false;
	
	// 鉄球の表面と、当たった面のすき間を、面に垂直な方向で測る
	// 平らな床では今までの「真下の線」と同じ結果になり、坂でも同じ感覚になる
	const float Gap = FVector::DotProduct(Center - Hit.ImpactPoint, Hit.ImpactNormal) - Radius;
	return Gap <= GroundCheckMargin;
}

// [Claude 12/12] 高速で着地した時の弾みを消す。Tick（物理の前）で呼ばれるので、読む速度は前のフレームの物理の結果
// 速い落下を見たら 0.2 秒覚えておき、その間に上向きになったら上向きの速度を LandingBounceSpeed にする
// 着地で数フレームかけて減速したり、もう床から浮いていたりしても効くように、接地の判定はしない
void ASteelBallPawn::SuppressLandingBounce(float DeltaTime)
{
	if (SphereMesh == nullptr || !SphereMesh->IsSimulatingPhysics()) return;
	FVector Velocity = SphereMesh->GetPhysicsLinearVelocity();
	
	BounceWatchRemaining = FMath::Max(BounceWatchRemaining - DeltaTime, 0.f);
	if (PrevVelocityZ < -LandingBounceMinFallSpeed) BounceWatchRemaining = 0.2f;
	
	if (bSuppressLandingBounce && !bIsDead && BounceWatchRemaining > 0.f && Velocity.Z > 0.f)
	{
		SB_LOG(LogTemp, Display, TEXT("Landing bounce: %.0f -> %.0f cm/s"), Velocity.Z, LandingBounceSpeed);
		Velocity.Z = LandingBounceSpeed;
		SphereMesh->SetPhysicsLinearVelocity(Velocity);
		BounceWatchRemaining = 0.f;
	}
	PrevVelocityZ = Velocity.Z;
}

// [Claude] ApplyGravity() は Claude が実装
void ASteelBallPawn::ApplyGravity() const
{
	if (SphereMesh == nullptr || !SphereMesh->IsSimulatingPhysics()) return;
	
	// ワールドの重力は使わず、DataAsset の重力だけをかける
	if (SphereMesh->IsGravityEnabled())
	{
		SphereMesh->SetEnableGravity(false);
	}
	// 加速度として加えるので、重さに関係なく GravityZ で落ちる (普通の重力と同じ)
	SphereMesh->AddForce(FVector(0.f, 0.f, GravityZ), NAME_None, /*bAccelChange=*/true);
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("GravityZ: %f"), GravityZ));
}

// [User + Claude] 関数と SB_LOG の1行は User。中身（カメラを残して落とし続ける）は Claude が書き直し
void ASteelBallPawn::Die()
{
	// [Claude] ここから Die() の終わりまで Claude が書き直し
	if (bIsDead) return;
	bIsDead = true;
	// 呼ばれたことを画面に3秒だけ表示する
	SB_SCREEN_MSG(3.f, FColor::Red, TEXT("Die"));
	SB_LOG(LogTemp, Display, TEXT("DIE!!"));
	
	// カメラを SpringArm から外して、今の位置と向きのまま空中に残す。
	// 鉄球は消さないので、View Target は鉄球のまま、このカメラの映像になる
	DeathCamera = FindComponentByClass<UCameraComponent>();
	if (DeathCamera)
	{
		DeathCamera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		// コントローラーの向きに合わせる設定がオンだと向きを変えられないので切る（新しい鉄球には影響しない）
		DeathCamera->bUsePawnControlRotation = false;
	}
	// 鉄球は物理と Tick（重力）をそのまま動かして落とし続ける。操作の力だけ Move() で止める
}

// [Claude]
void ASteelBallPawn::UpdateDeathCamera(float DeltaTime) const
{
	if (!bIsDead || DeathCamera == nullptr || SphereMesh == nullptr) return;
	const FVector CameraLocation = DeathCamera->GetComponentLocation();
	const FRotator Target = (SphereMesh->GetComponentLocation() - CameraLocation).Rotation();
	const FRotator NewRotation = DeathCameraTurnSpeed > 0.f
		? FMath::RInterpTo(DeathCamera->GetComponentRotation(), Target, DeltaTime, DeathCameraTurnSpeed)
		: Target;
	DeathCamera->SetWorldRotation(NewRotation);
}

// [Claude] ここから
void ASteelBallPawn::FellOutOfWorld(const UDamageType& DmgType)
{
	// 死んだ後も落ち続けるので、何度も呼ばれる。2回目以降は何もしない
	if (bIsDead) return;
	AController* DeadController = Controller;
	Die();
	if (ABallGameMode* GameMode = GetWorld()->GetAuthGameMode<ABallGameMode>())
	{
		GameMode->RequestRespawn(DeadController, RespawnDelay);
	}
}
// [Claude] ここまで

// [User + Claude] 上限を GetCurrentMaxSpeed() で比べる部分は Claude
FVector2D ASteelBallPawn::RemoveAccelerationAtMaxSpeed(FVector2D InputVector) const
{
	const TCHAR* CutState;
	FVector2D ResultVector;
	if (GetSphereMeshSpeed() >= GetCurrentMaxSpeed()) // [Claude] MaxSpeed → カーソルの距離で変わる上限
	{
		// 現在の速度ベクトル
		const FVector CurrentVelocity = SphereMesh->GetPhysicsLinearVelocity();
		
		// InputVectorの、CurrentVelocityの成分を取り出す
		const FVector InputAlongVelocityVector = FVector(InputVector, 0.f).ProjectOnTo(CurrentVelocity);
		
		// InputVectorの進行方向成分の正負を判定するため、内積を計算する
		const float InnerProduct = FVector2D::DotProduct(FVector2D(CurrentVelocity).GetSafeNormal(), FVector2D(InputAlongVelocityVector).GetSafeNormal());
		
		// InputVector に進行方向の成分が含まれていれば、それを除去したものを入力としてMoveに渡す
		// 正規化したベクトルの内積は、2ベクトル間が0度なら1に、180度なら-1になる
		if (FMath::IsNearlyEqual(InnerProduct, 1.f, UE_KINDA_SMALL_NUMBER))
		{
			ResultVector = FVector2D(FVector::VectorPlaneProject(FVector(InputVector, 0), InputAlongVelocityVector.GetSafeNormal()));
		}
		else if (FMath::IsNearlyEqual(InnerProduct, -1.f, UE_KINDA_SMALL_NUMBER) || FMath::IsNearlyZero(InnerProduct, UE_KINDA_SMALL_NUMBER))
		{
			ResultVector = InputVector;
		}
		else
		{
			ResultVector = InputVector;
			SB_LOG(LogTemp, Error, TEXT("計算ミスってる"));
		}
		
		CutState = TEXT("CutState: enable");
	}
	else
	{
		ResultVector = InputVector;
		CutState = TEXT("CutState: disable");
	}
	SB_SCREEN(FColor::Blue, CutState);
	SB_SCREEN(FColor::Blue, FString::Printf(TEXT("AccelerationRemovedVector: %s"), *ResultVector.ToString()));
	return ResultVector;
}

// [User]
float ASteelBallPawn::GetSphereMeshSpeed() const
{
	if (SphereMesh == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("SphereMeshが取得できていません"));
		return 0.0f;
	}
	
	return SphereMesh->GetPhysicsLinearVelocity().Size();
}

// [User + Claude] DampType で Linear / Angular を切り替える部分は Claude（92ac226）
void ASteelBallPawn::SwitchDamp(bool bIsActive)
{
	if (SphereMesh == nullptr)
	{
		SB_LOG(LogTemp, Error, TEXT("SphereMeshが取得できていません"));
		return;
	}
	// DampTypeで選ばれた方だけを強め、もう片方は常に初期値に戻す
	// (プレイ中にDampTypeを切り替えても、前の種類の減衰が残らないようにするため)
	const bool bUseLinear = (DampType == ESteelBallDampType::Linear);
	SphereMesh->SetLinearDamping((bIsActive && bUseLinear) ? LinearDamping : INITIAL_LINEAR_DAMPING);
	SphereMesh->SetAngularDamping((bIsActive && !bUseLinear) ? AngularDamping : INITIAL_ANGULAR_DAMPING);
	// [Claude] Damp中だけ摩擦の強いフィジカルマテリアルに差し替える（nullptrで元のマテリアルに戻る）
	if (DampPhysMaterial != nullptr)
	{
		SphereMesh->SetPhysMaterialOverride(bIsActive ? DampPhysMaterial.Get() : nullptr);
	}
}