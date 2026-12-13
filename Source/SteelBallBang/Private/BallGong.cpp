// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// SB の勢いを止める銅鑼。当たった鉄球の速度を ReboundVelocity（ローカル空間）に書き換える。

#include "BallGong.h"

#include "SpeedBoosterComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ABallGong::ABallGong()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// 当たったときに OnComponentHit を呼ぶ
	Mesh->SetNotifyRigidBodyCollision(true);

	// エンジン標準の Cylinder（直径 100cm・高さ 100cm、中心が原点）を横に倒して円盤にする
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		BaseMaterial = BasicMat.Object;
	}
}

void ABallGong::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 円柱の軸（ローカル Z）をアクターの X（正面）に向ける
	Mesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	// 回転後のスケールは (直径, 直径, 厚さ) のまま、円柱のローカル軸に掛かる
	Mesh->SetRelativeScale3D(FVector(Diameter, Diameter, Thickness) / 100.f);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, Diameter * 0.5f));

	if (BaseMaterial)
	{
		if (!MeshMaterial || MeshMaterial->Parent != BaseMaterial)
		{
			MeshMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		}
		MeshMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		if (Mesh->GetMaterial(0) != MeshMaterial)
		{
			Mesh->SetMaterial(0, MeshMaterial);
		}
	}
}

void ABallGong::BeginPlay()
{
	Super::BeginPlay();
	Mesh->OnComponentHit.AddDynamic(this, &ABallGong::HandleHit);
}

void ABallGong::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherComp || !OtherComp->IsSimulatingPhysics())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastHitTime < Cooldown)
	{
		return;
	}
	LastHitTime = Now;

	// 裏から当たったら X を反転して、当たった側へ返す
	FVector LocalVelocity = ReboundVelocity;
	if (bMirrorOnBackHit)
	{
		const FVector LocalPos = GetActorTransform().InverseTransformPosition(OtherComp->GetComponentLocation());
		if (LocalPos.X < 0.f)
		{
			LocalVelocity.X = -LocalVelocity.X;
		}
	}

	// 速度を強制的に書き換える（重さに関係なく同じ）
	OtherComp->SetPhysicsLinearVelocity(GetActorTransform().TransformVectorNoScale(LocalVelocity));
	if (bStopSpin)
	{
		OtherComp->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}

	if (bResetSpeedBooster && OtherActor)
	{
		if (USpeedBoosterComponent* SB = OtherActor->FindComponentByClass<USpeedBoosterComponent>())
		{
			SB->ResetActiveTime();
		}
	}

	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Hit.ImpactPoint, HitSoundVolume);
	}

	OnGongHit(OtherActor);
}
