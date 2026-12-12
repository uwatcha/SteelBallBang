// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照。メンバーごとの作者は「// --- [User] ---」「// --- [Claude] ---」の区切りを参照）
// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MyPrimaryDataAsset.h" // ESteelBallDampType を UPROPERTY で使うため
// UPROPATYなどのUE専用の記述をコンパイルできるようにするためのもの
// StudyMemo: ~~.generated.hは最後にincludeする必要がある
#include "SteelBallPawn.generated.h"

class UInputMappingContext;
class UInputAction;
class UMyPrimaryDataAsset;

// [User + Claude] クラスは User。UCLASS の PrioritizeCategories は Claude
UCLASS(PrioritizeCategories=("Parameter"))
class BALLCONTROLLER_API ASteelBallPawn : public APawn
{
	GENERATED_BODY()

public:
	// --- [User] ---
	ASteelBallPawn();

private:
	// --- [User] ---
	UPROPERTY()
	UPrimitiveComponent* SphereMesh;
	
	// MaxSpeedに至っている間は、入力から進行方向に加速させる成分を取り除く
	FVector2D RemoveAccelerationAtMaxSpeed(FVector2D InputVector) const;
	
	// SphereMeshのSpeedを取得する手順を関数化
	float GetSphereMeshSpeed() const;
	
	// SwitchDamp()で変更する前のDampingを定数として確保しておく
	const float INITIAL_LINEAR_DAMPING = 0.01f;
	const float INITIAL_ANGULAR_DAMPING = 0.f;
	
	// カーソルが中心点にある時にForceを0にするためのフラグ
	bool bIsForceEnabled;
	
	// --- [Claude] ---
	// [Claude] 速度の上限を MaxSpeed の何倍にするか。SetMaxSpeedRate() で設定する
	float MaxSpeedRate = 1.f;
	
	// [Claude] 能力などが速度の上限にかける倍率。かけた側の名前ごとに覚え、全部を掛け合わせる（SetSpeedCapMultiplier）
	TMap<FName, float> SpeedCapMultipliers;
	// [Claude] BlockUphillForce で受け取った坂を登る向きと、受け取った時刻
	FVector BlockedUphillDir = FVector::ZeroVector;
	float BlockedUphillTime = -1000.f;
	bool bBlockedUp = false;
	bool bBlockedDown = false;
	// [Claude 12/6] 金属レール（ABallMagnetRail）が SetRailRiding を最後に呼んだ時刻
	float RailRidingTime = -1000.f;
	// [Claude 12/12] 着地の弾みを消す処理（DataAsset の bSuppressLandingBounce）。前のフレームの上下の速度と、設定値のコピー
	void SuppressLandingBounce(float DeltaTime);
	float PrevVelocityZ = 0.f;
	float BounceWatchRemaining = 0.f; // 弾みを消すのを待つ残り時間 (秒)
	bool bSuppressLandingBounce = true;
	float LandingBounceMinFallSpeed = 3000.f;
	float LandingBounceSpeed = 300.f;
	
	// --- [User] ---
	// 調整値をまとめたDataAsset (ForceVectorScale, UseAcceleration, Mass など)
	// パラメータは全てDataAssetで調整し、ApplyTuningData() で下のフィールドにコピーされる
	UPROPERTY(EditAnywhere, Category="Parameter")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;
	
	// ====== TuningDataから反映される値 ======
	// このクラスでは編集せず、DataAsset側で編集する
	
	// 鉄球に加える力の倍数
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float ForceVectorScale = 100.f;
	
	// 加える力を、true: 加速度, false: 力 として扱う。
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	bool UseAcceleration = false;
	
	// SteelBallの質量(kg)
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float Mass = 500.f;
	
	// SteelBallの最高速度
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float MaxSpeed = 1000.f;
	
	// カーソルがReticleの中心点にある時の減衰力
	// ゲーム開発中は、この2種類を用意する。最終的にどちらかに決める。
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float LinearDamping = 10;
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float AngularDamping = 10;
	// --- [Claude] ---
	// 中心点にある時に使うDampingの種類
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	ESteelBallDampType DampType = ESteelBallDampType::Angular;
	// [Claude] Damp中だけ球に適用するフィジカルマテリアル（DataAsset の DampPhysMaterial）
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	TObjectPtr<class UPhysicalMaterial> DampPhysMaterial = nullptr;
	// [Claude] 接地判定で、鉄球の表面と床のすき間がこの距離以内なら接地(cm)。DataAsset の GroundCheckMargin
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float GroundCheckMargin = 5.f;
	// [Claude] 接地とみなす床の最大の傾き(度)。DataAsset の MaxGroundAngle
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float MaxGroundAngle = 60.f;
	// [Claude] 鉄球にかかる重力加速度 (cm/s²)。DataAsset の GravityZ
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float GravityZ = -980.f;
	
	// --- [User] ---
	// TuningDataの値を上のフィールドにコピーする
	void ApplyTuningData();
	
	// Meshにエディタでのパラメータの変更を適用する
	void ApplySphereMeshMass() const;
	
	// --- [Claude] ---
	// [Claude] DataAssetの BallDiameter に合わせて鉄球を拡大縮小する。底の高さは保つ
	void ApplyBallSize();
	
	// [Claude] DataAssetの CameraArmLength を SpringArm に反映する
	void ApplyCameraArmLength();
	// [Claude] 最後に反映した CameraArmLength。値が変わった時だけ反映し、デバッグズームを毎フレーム上書きしないため
	float LastAppliedCameraArmLength = -1.f;
	
	// [Claude] ワールドの重力を切り、DataAsset の GravityZ を毎フレーム加速度として加える (鉄球だけの重力)
	void ApplyGravity() const;
	
	// [Claude] 死んでいるか。死んだ後も鉄球は消さずに落とし続け、リスポーンのときに GameMode が消す
	bool bIsDead = false;
	
	// [Claude] DataAsset の DeathCameraTurnSpeed
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float DeathCameraTurnSpeed = 8.f;
	
	// [Claude] DataAsset の RespawnDelay
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float RespawnDelay = 1.f;
	
	// [Claude] DataAsset の WorldKillDepth
	UPROPERTY(VisibleAnywhere, Category="Parameter|FromTuningData")
	float WorldKillDepth = 5000.f;
	
	// [Claude] 死んだときに鉄球から切り離して、その場に残したカメラ
	UPROPERTY()
	TObjectPtr<class UCameraComponent> DeathCamera;
	
	// [Claude] 残したカメラを、落ちていく鉄球の方へ向ける
	void UpdateDeathCamera(float DeltaTime) const;

	
protected:
	// --- [User] ---
	virtual void PossessedBy(AController*) override;
	
	virtual void BeginPlay() override;
	
	// エディタ上で配置・変更された時にも呼ばれる。詳細パネルの表示に反映するため
	virtual void OnConstruction(const FTransform& Transform) override;
	
	// --- [Claude] ---
	// [Claude] UE 標準の入力の登録場所。鉄球に付いている能力（UBallAbilityComponent）のキーをここで登録する
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

public:	
	// --- [User] ---
	virtual void Tick(float DeltaTime) override;
	
	void Move(const FVector2D& InputVector) const;
	
	/// @param bIsActive true: 速度を減衰させる、false: 減衰状態を解除する
	/// カーソルが中心点から出た時 or 入った時に呼び出されるように、デリゲートに登録する想定
	void SwitchDamp(bool bIsActive);
	
	/// bIsForceEnabled: {true: Forceをそのまま渡す、false: Forceを0にする} この分岐のためのフラグ
	/// カーソルが中心点から出た時 or 入った時に呼び出されるように、デリゲートに登録する想定
	void SetIsForceEnabled(bool bIsEnabled) { bIsForceEnabled = bIsEnabled; }
	
	// --- [Claude] ---
	/// [Claude] 速度の上限を MaxSpeed の何倍にするか (0〜1)。CursorController がカーソルの距離から毎フレーム設定する
	void SetMaxSpeedRate(float Rate) { MaxSpeedRate = FMath::Max(0.f, Rate); }
	/// [Claude] 今の速度の上限 (MaxSpeed * MaxSpeedRate * 能力などの倍率)
	float GetCurrentMaxSpeed() const { return MaxSpeed * MaxSpeedRate * GetSpeedCapMultiplier(); }
	
	// ====== [Claude] 鉄球の速さの決まりはここに集める ======
	// 鉄球の速さを変えたいもの（能力・坂の部屋など）は、速度を直接書き換えずにこの関数を使う。
	// そうすると、たとえばスピードブースターの倍率が、坂の下る速さの上限にも自動で効く
	
	/// 速度の上限に倍率をかける。Source はかけた側の名前（例: "SpeedBooster"）。同じ Source で呼び直すと上書き
	void SetSpeedCapMultiplier(FName Source, float Multiplier);
	/// SetSpeedCapMultiplier でかけた倍率を外す
	void ClearSpeedCapMultiplier(FName Source);
	/// 今かかっている倍率を全部掛け合わせたもの（何もなければ 1）
	float GetSpeedCapMultiplier() const;
	
	/// 坂の部屋が、鉄球が坂の上にいる間に毎フレーム呼ぶ。DownhillDir = 坂を下る向き（坂の面に沿った単位ベクトル）。
	/// bLimit なら下る速さを MaxDownhillSpeed × GetSpeedCapMultiplier() までに、bNoReverse なら登る向きの速さを 0 にする
	void ApplySlopeSpeedLimit(const FVector& DownhillDir, bool bLimit, float MaxDownhillSpeed, bool bNoReverse);

	/// [Claude] 坂の部屋（自力で登れない・下れない設定）が、鉄球が坂の上にいる間に毎フレーム呼ぶ。UphillDir = 坂を登る向き（坂の面に沿った単位ベクトル）。
	/// bBlockUp なら登る向き、bBlockDown なら下る向きの力を消す
	void BlockUphillForce(const FVector& UphillDir, bool bBlockUp = true, bool bBlockDown = false);
	/// [Claude] BlockUphillForce が効いている間は、力のうち消す向きの成分を取り除いて返す（操作の力・スピードブースターの力に使う）
	FVector RemoveBlockedUphillForce(const FVector& Force) const;
	
	// --- [User + Claude] Die() の宣言は User、説明と中身は Claude ---
	// [Claude] 死ぬ。カメラをその場に残し、鉄球は操作できないまま落ち続ける（消すのはリスポーンのとき）
	void Die();
	
	// --- [Claude] ---
	// [Claude] 死んでいるか
	bool IsDead() const { return bIsDead; }
	
	// [Claude] 接地判定。鉄球より少し小さい球を真下に動かして床を探し（Sphere Trace）、
	// 当たった面の傾きが MaxGroundAngle 以下で、鉄球の表面と面のすき間が GroundCheckMargin 以内なら接地中とみなす
	// （12/4 線の判定から変更。急な坂でも接地になるように）
	// （12/2 スピードブースターから使うため public に移動）
	bool IsGrounded() const;

	// [Claude 12/6] 金属レールに乗っている間、レールが毎フレーム呼ぶ。呼ばれてから 0.1 秒の間は、
	// 接地中とみなし（レールの上でも操作の力が効く）、坂で登る向きの力を消す処理（RemoveBlockedUphillForce）もしない
	void SetRailRiding();
	// [Claude 12/6] 金属レールに乗っているか（SetRailRiding から 0.1 秒以内）
	bool IsRailRiding() const;
	
	// [Claude] 果てのない落下死の判定の深さ（DataAsset の WorldKillDepth）
	float GetWorldKillDepth() const { return WorldKillDepth; }
	
	// [Claude] World Settings の Kill Z より下に落ちた（または Kill Z Volume に入った）ときにエンジンが呼ぶ。
	// 標準では Destroy するだけなので、Die() してから GameMode にリスポーンを頼む。死んだ後に呼ばれても何もしない
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;
};
