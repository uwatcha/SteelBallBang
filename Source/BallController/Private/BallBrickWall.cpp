// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// SB で突進したときだけ壊れるレンガの壁。

#include "BallBrickWall.h"

#include "BallLog.h"
#include "SpeedBoosterComponent.h"
#include "SteelBallPawn.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// エンジン標準の BasicShapeMaterial の色のパラメータ
	const FName BrickWallColorParamName(TEXT("Color"));
	// 飛び散るレンガの数の上限（多すぎると重くなるので、超えるときはレンガを大きくする）
	constexpr int32 BrickWallMaxDebris = 150;
}

ABallBrickWall::ABallBrickWall()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	WallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WallMesh"));
	WallMesh->SetupAttachment(Root);
	WallMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// 判定をすり抜けて直接ぶつかったときも分かるように、物理の衝突イベント（Hit）を出す
	WallMesh->SetNotifyRigidBodyCollision(true);

	// 鉄球（PhysicsActor = PhysicsBody）とだけ重なりを調べる。鉄箱なども引っかかるが、鉄球かどうかは処理の中で見分ける
	BreakTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("BreakTrigger"));
	BreakTrigger->SetupAttachment(Root);
	BreakTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BreakTrigger->SetCollisionObjectType(ECC_WorldDynamic);
	BreakTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	BreakTrigger->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	BreakTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	BreakTrigger->SetGenerateOverlapEvents(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		WallMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		BaseMaterial = BasicMat.Object;
	}
}

void ABallBrickWall::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySize();
	ApplyColor();
}

void ABallBrickWall::FitSize(float Width, float Height, float Thickness)
{
	WallWidth = FMath::Max(Width, 1.f);
	WallHeight = FMath::Max(Height, 1.f);
	WallThickness = FMath::Max(Thickness, 1.f);
	ApplySize();
}

void ABallBrickWall::ApplySize()
{
	// エンジン標準の Cube は 100cm 角で中心が原点。足元から上に立てる
	const FVector Size(WallThickness, WallWidth, WallHeight);
	WallMesh->SetRelativeScale3D(Size / 100.f);
	WallMesh->SetRelativeLocation(FVector(0.f, 0.f, WallHeight * 0.5f));
	BreakTrigger->SetBoxExtent(Size * 0.5f + FVector(BreakTriggerMargin));
	BreakTrigger->SetRelativeLocation(FVector(0.f, 0.f, WallHeight * 0.5f));
}

void ABallBrickWall::ApplyColor()
{
	if (BrickMaterial == nullptr || BrickMaterial->Parent != BaseMaterial)
	{
		BrickMaterial = BaseMaterial ? UMaterialInstanceDynamic::Create(BaseMaterial, this) : nullptr;
	}
	if (BrickMaterial)
	{
		BrickMaterial->SetVectorParameterValue(BrickWallColorParamName, BrickColor);
		WallMesh->SetMaterial(0, BrickMaterial);
	}
}

void ABallBrickWall::BeginPlay()
{
	Super::BeginPlay();
	ApplySize();
	ApplyColor();
	BreakTrigger->OnComponentBeginOverlap.AddDynamic(this, &ABallBrickWall::HandleTriggerOverlap);
	BreakTrigger->OnComponentEndOverlap.AddDynamic(this, &ABallBrickWall::HandleTriggerEndOverlap);
	WallMesh->OnComponentHit.AddDynamic(this, &ABallBrickWall::HandleWallHit);
}

USpeedBoosterComponent* ABallBrickWall::FindBooster(AActor* Actor)
{
	if (Cast<ASteelBallPawn>(Actor) == nullptr) return nullptr;
	return Cast<USpeedBoosterComponent>(UBallAbilityComponent::FindAbility(Actor, EBallAbility::SpeedBooster));
}

void ABallBrickWall::BreakBy(USpeedBoosterComponent* Booster, bool bRestoreVelocity)
{
	UPrimitiveComponent* Body = Booster->GetOwner() ? Cast<UPrimitiveComponent>(Booster->GetOwner()->GetRootComponent()) : nullptr;
	// ぶつかって落ちた速さは使わず、物理の計算の前の速度を使う
	const FVector Velocity = bRestoreVelocity ? Booster->GetVelocityBeforePhysics()
		: (Body ? Body->GetPhysicsLinearVelocity() : FVector::ZeroVector);
	StopWatching();
	Break(Velocity.GetSafeNormal());
	if (bRestoreVelocity && Body && Body->IsSimulatingPhysics())
	{
		Body->SetPhysicsLinearVelocity(Velocity);
	}
}

void ABallBrickWall::StopWatching()
{
	if (USpeedBoosterComponent* Booster = WatchedBooster.Get())
	{
		Booster->OnRammingChanged.RemoveDynamic(this, &ABallBrickWall::HandleRammingChanged);
	}
	WatchedBooster.Reset();
}

void ABallBrickWall::HandleTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (WatchedBooster.IsValid() && WatchedBooster->GetOwner() == OtherActor)
	{
		StopWatching();
	}
}

void ABallBrickWall::HandleRammingChanged(bool bIsRamming)
{
	USpeedBoosterComponent* Booster = WatchedBooster.Get();
	if (bBroken || !bIsRamming || Booster == nullptr) return;
	SB_LOG(LogTemp, Log, TEXT("%s: 判定の中で突進中になったので壊す"), *GetName());
	BreakBy(Booster, false);
}

void ABallBrickWall::HandleWallHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bBroken) return;
	USpeedBoosterComponent* Booster = FindBooster(OtherActor);
	// Hit の時点では速さが落ちているので、このフレームのはじめに判定した「突進中」の状態で決める
	if (Booster == nullptr || !Booster->IsRamming()) return;
	SB_LOG(LogTemp, Log, TEXT("%s: 判定をすり抜けて直接ぶつかったので、壊して速度を戻す"), *GetName());
	BreakBy(Booster, true);
}

void ABallBrickWall::HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bBroken) return;
	USpeedBoosterComponent* Booster = FindBooster(OtherActor);
	if (Booster == nullptr) return;
	// 突進中かは鉄球側が決める（閾値は鉄球の DataAsset）。まだ壁にぶつかる前なので、速さは落ちていない
	if (Booster->CanBreakWall())
	{
		BreakBy(Booster, false);
		return;
	}
	// まだ突進中でないなら、判定の中にいる間に突進中になるのを待つ（イベントで知らせてもらう）
	const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(OtherActor->GetRootComponent());
	SB_LOG(LogTemp, Log, TEXT("%s: 突進中ではない（SB の秒数 %.2f、速さ %.0f）"), *GetName(),
		Booster->GetActiveTime(), Body ? Body->GetComponentVelocity().Size() : 0.f);
	StopWatching();
	WatchedBooster = Booster;
	Booster->OnRammingChanged.AddUniqueDynamic(this, &ABallBrickWall::HandleRammingChanged);
}

void ABallBrickWall::Break(FVector Direction)
{
	if (bBroken) return;
	bBroken = true;

	// ぶつかる前に当たり判定を消すので、鉄球は減速せずに抜ける
	WallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WallMesh->SetVisibility(false);
	BreakTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector();
	}
	SpawnDebris(Direction);

	if (BreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BreakSound, WallMesh->GetComponentLocation());
	}
	SB_LOG(LogTemp, Log, TEXT("%s: 壊れた"), *GetName());
	OnBroken();
}

void ABallBrickWall::SpawnDebris(const FVector& Direction)
{
	UStaticMesh* Cube = WallMesh->GetStaticMesh();
	if (Cube == nullptr) return;

	// 壁を幅 × 高さの格子に分ける（厚さ方向は1個）。数が多すぎるときはレンガを大きくする
	float Brick = FMath::Max(BrickSize, 10.f);
	int32 NY = 1, NZ = 1;
	for (;;)
	{
		NY = FMath::Max(1, FMath::CeilToInt(WallWidth / Brick));
		NZ = FMath::Max(1, FMath::CeilToInt(WallHeight / Brick));
		if (NY * NZ <= BrickWallMaxDebris) break;
		Brick *= 1.25f;
	}
	const FVector PieceSize(WallThickness, WallWidth / NY, WallHeight / NZ);
	const FTransform WallTM = GetActorTransform();

	for (int32 iy = 0; iy < NY; ++iy)
	{
		for (int32 iz = 0; iz < NZ; ++iz)
		{
			const FVector Local(0.f, -WallWidth * 0.5f + PieceSize.Y * (iy + 0.5f), PieceSize.Z * (iz + 0.5f));
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
			Piece->SetStaticMesh(Cube);
			Piece->SetWorldTransform(FTransform(WallTM.GetRotation(), WallTM.TransformPosition(Local), PieceSize * 0.9f / 100.f));
			if (BrickMaterial)
			{
				Piece->SetMaterial(0, BrickMaterial);
			}
			// 床や壁（WorldStatic）にだけ当たる。鉄球には当たらない（当たると減速するため）。レンガどうしも当たらない
			Piece->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
			Piece->SetCollisionObjectType(ECC_PhysicsBody);
			Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
			Piece->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
			Piece->SetGenerateOverlapEvents(false);
			Piece->SetCastShadow(false);
			Piece->RegisterComponent();
			Piece->SetSimulatePhysics(true);

			const FVector Random(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(0.f, 1.f));
			Piece->SetPhysicsLinearVelocity(Direction * DebrisSpeed + Random * DebrisSpread);
			Piece->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 360.f);
			Debris.Add(Piece);
		}
	}

	GetWorldTimerManager().SetTimer(DebrisTimer, this, &ABallBrickWall::DestroyDebris, DebrisLifetime, false);
}

void ABallBrickWall::DestroyDebris()
{
	for (UStaticMeshComponent* Piece : Debris)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Debris.Reset();
}
