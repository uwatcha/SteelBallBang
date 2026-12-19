// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// SB の勢いを止めるダンパー。当たった鉄球の速度を ReboundVelocity（ローカル空間）に書き換え、前の板を奥へ沈ませてバネのように戻す。

#include "BallDamper.h"

#include "BallBumper.h" // FBumperLookMesh（見た目のメッシュを組み立てる入れ物）
#include "SpeedBoosterComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 DamperTubeSegments = 24;
	constexpr int32 DamperSpringRingSegments = 8;
	constexpr int32 DamperSpringStepsPerCoil = 20;

	// X 軸に沿った輪（YZ 平面の円）
	TArray<FVector> DamperRingX(float X, float Y, float Z, float R, int32 Segments)
	{
		TArray<FVector> Ring;
		Ring.Reserve(Segments);
		for (int32 k = 0; k < Segments; ++k)
		{
			const float A = 2.f * PI * k / Segments;
			Ring.Add(FVector(X, Y + FMath::Cos(A) * R, Z + FMath::Sin(A) * R));
		}
		return Ring;
	}

	// X 軸に沿った円柱（X0〜X1、中心 (Y, Z)、半径 R）
	void DamperAddTubeX(FBumperLookMesh& M, float X0, float X1, float Y, float Z, float R)
	{
		TArray<TArray<FVector>> Rings = { DamperRingX(X0, Y, Z, R, DamperTubeSegments), DamperRingX(X1, Y, Z, R, DamperTubeSegments) };
		TArray<FVector> Centers = { FVector(X0, Y, Z), FVector(X1, Y, Z) };
		M.AddLoft(Rings, Centers, FBumperLookMesh::ESmooth::AroundRing, true, true);
	}

	// X 軸に沿ったつる巻きバネ（X = 0〜Length、中心 (Y, Z)、巻きの半径 CoilR、針金の半径 WireR）
	void DamperAddSpringX(FBumperLookMesh& M, float Length, float Y, float Z, float CoilR, float WireR, int32 Coils)
	{
		const int32 Steps = FMath::Max(Coils, 1) * DamperSpringStepsPerCoil;
		TArray<TArray<FVector>> Rings;
		TArray<FVector> Centers;
		Rings.Reserve(Steps + 1);
		Centers.Reserve(Steps + 1);
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float T = static_cast<float>(i) / Steps;
			const float A = 2.f * PI * Coils * T;
			const FVector C(Length * T, Y + FMath::Cos(A) * CoilR, Z + FMath::Sin(A) * CoilR);
			// 針金の断面: バネの軸から外向き（N）と X 軸（B）が張る面の円
			const FVector N(0.f, FMath::Cos(A), FMath::Sin(A));
			const FVector B(1.f, 0.f, 0.f);
			TArray<FVector> Ring;
			Ring.Reserve(DamperSpringRingSegments);
			for (int32 k = 0; k < DamperSpringRingSegments; ++k)
			{
				const float W = 2.f * PI * k / DamperSpringRingSegments;
				Ring.Add(C + (N * FMath::Cos(W) + B * FMath::Sin(W)) * WireR);
			}
			Rings.Add(MoveTemp(Ring));
			Centers.Add(C);
		}
		M.AddLoft(Rings, Centers, FBumperLookMesh::ESmooth::AroundRing, true, true);
	}

	void DamperCreateSection(UProceduralMeshComponent* Comp, int32 Index, const FBumperLookMesh& M, UMaterialInterface* Mat)
	{
		if (M.Verts.Num() == 0)
		{
			return;
		}
		Comp->CreateMeshSection_LinearColor(Index, M.Verts, M.Tris, M.Normals, M.UVs,
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (Mat)
		{
			Comp->SetMaterial(Index, Mat);
		}
	}
}

ABallDamper::ABallDamper()
{
	// 板が揺れているあいだだけ Tick する
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 当たり判定の箱。見えなくしても当たり判定は残る
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// 当たったときに OnComponentHit を呼ぶ
	Mesh->SetNotifyRigidBodyCollision(true);
	Mesh->SetVisibility(false);
	Mesh->SetCastShadow(false);

	// エンジン標準の Cube（一辺 100cm、中心が原点）
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMat.Succeeded())
	{
		BaseMaterial = BasicMat.Object;
	}
	// 台板・シリンダーは鉄球と同じ金属のマテリアル
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SteelMat(TEXT("/Game/Fab/Megascans/Surfaces/Scratched_Painted_Metal_teeaccoc/Medium/teeaccoc_tier_2/Materials/MI_teeaccoc.MI_teeaccoc"));
	if (SteelMat.Succeeded())
	{
		FrameMaterialOverride = SteelMat.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LookMat(TEXT("/Game/Materials/Bumper/M_BumperLook.M_BumperLook"));
	if (LookMat.Succeeded())
	{
		LookMaterial = LookMat.Object;
	}

	auto MakeLook = [this](const TCHAR* Name)
	{
		// 頂点データが大きいので、保存しない（bTransient）・コピーの文字データにも書き出さない（RF_TextExportTransient）。
		// 書き出すと複製のたびに数十 MB の文字を読み書きして UE が固まる。形は OnConstruction / BeginPlay で毎回作り直す
		UProceduralMeshComponent* Comp = CreateDefaultSubobject<UProceduralMeshComponent>(Name, true);
		Comp->SetFlags(RF_TextExportTransient);
		Comp->SetupAttachment(Root);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->bUseAsyncCooking = true;
		return Comp;
	};
	FrameLook = MakeLook(TEXT("FrameLook"));
	PlateLook = MakeLook(TEXT("PlateLook"));
	SpringLook = MakeLook(TEXT("SpringLook"));
}

void ABallDamper::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 当たり判定の箱: 奥行き × 板の大きさ × 板の大きさ。アクターの位置 = 下の辺の中央
	Mesh->SetRelativeRotation(FRotator::ZeroRotator);
	Mesh->SetRelativeScale3D(FVector(Thickness, Diameter, PlateHeight) / 100.f);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, PlateHeight * 0.5f));
	Mesh->SetVisibility(false);

	BuildLook();
}

void ABallDamper::PostActorCreated()
{
	Super::PostActorCreated();
	// 新しく置いたダンパーは最初から縦幅を持つ
	DamperLayoutVersion = 1;
}

void ABallDamper::PostLoad()
{
	Super::PostLoad();
	// 縦幅を足す前に置いたダンパーは、縦幅 = 横幅（以前の正方形の大きさ）にする
	if (DamperLayoutVersion < 1 && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && !IsTemplate())
	{
		PlateHeight = Diameter;
		DamperLayoutVersion = 1;
	}
}

void ABallDamper::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// 見た目のメッシュは保存しないので、読み込んだ直後でまだ空なら作る
	if (PlateLook && PlateLook->GetNumSections() == 0 && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		BuildLook();
	}
}

void ABallDamper::BeginPlay()
{
	Super::BeginPlay();
	Mesh->OnComponentHit.AddDynamic(this, &ABallDamper::HandleHit);

	// パッケージ版では配置済みアクターの OnConstruction が走らないので、ここでも見た目を作る
	BuildLook();
}

void ABallDamper::BuildLook()
{
	if (!FrameLook || !PlateLook || !SpringLook)
	{
		return;
	}

	// ----- マテリアル -----
	UMaterialInterface* Parent = LookMaterial ? LookMaterial.Get() : BaseMaterial.Get();
	auto MakeMID = [this, Parent](TObjectPtr<UMaterialInstanceDynamic>& MID, const FLinearColor& InColor, const FBumperSurface& Surf)
	{
		if (!Parent)
		{
			return;
		}
		if (!MID || MID->Parent != Parent)
		{
			MID = UMaterialInstanceDynamic::Create(Parent, this);
		}
		MID->SetVectorParameterValue(TEXT("Color"), InColor);
		MID->SetScalarParameterValue(TEXT("Metallic"), Surf.Metallic);
		MID->SetScalarParameterValue(TEXT("Roughness"), Surf.Roughness);
		MID->SetScalarParameterValue(TEXT("RoughnessVariation"), Surf.RoughnessVariation);
		MID->SetScalarParameterValue(TEXT("ColorVariation"), Surf.ColorVariation);
		MID->SetScalarParameterValue(TEXT("StreakAmount"), Surf.StreakAmount);
	};
	MakeMID(PlateMaterial, Color, PlateSurface);
	MakeMID(FrameMaterial, FrameColor, FBumperSurface(0.5f, 0.7f, 0.3f, 0.25f, 0.2f));
	MakeMID(MetalMaterialInst, MetalColor, MetalSurface);
	// 台板・外筒は鉄球と同じマテリアルをそのまま貼る（空なら FrameColor の色）
	UMaterialInterface* FrameMat = FrameMaterialOverride ? FrameMaterialOverride.Get() : FrameMaterial.Get();

	// ----- 寸法（X: 台板の裏 -D/2 〜 板の表 +D/2） -----
	const float W = Diameter;
	const float H = PlateHeight;
	const float HalfW = W * 0.5f;
	const float HalfH = H * 0.5f;
	const float D = Thickness;
	const float FrontT = FMath::Clamp(PlateThickness, 1.f, D * 0.4f);
	const float BackT = FMath::Clamp(BackPlateThickness, 1.f, D * 0.4f);
	const float Inner = FMath::Max(D - FrontT - BackT, 2.f);
	const float HousingLen = Inner * FMath::Clamp(HousingLengthRatio, 0.1f, 0.8f);
	const float BackFace = -D * 0.5f;
	const float HousingBack = BackFace + BackT;
	const float HousingFront = HousingBack + HousingLen;
	PlateRestX = D * 0.5f - FrontT;
	SpringRestLength = FMath::Max(PlateRestX - HousingBack, 1.f);
	const float Gap = FMath::Max(PlateRestX - HousingFront, 0.f); // 板の裏とシリンダーの先のすき間

	const float Rh = FMath::Clamp(DamperRadius, 1.f, FMath::Min(W, H) * 0.25f);
	const float RodR = Rh * 0.45f;
	// ロッドは静止時に外筒の中へ 4 割入れておく（戻りすぎて前に出ても抜けない）
	const float RodInside = HousingLen * 0.4f;
	MaxForwardOffset = FMath::Max(RodInside - 1.f, 0.f);

	// バネは外筒の外側に巻く。針金の太さはシリンダーの太さと別に決める
	const float WireR = FMath::Max(SpringWireRadius, 0.5f);
	const float CoilR = Rh + FMath::Max(SpringClearance, 0.f) + WireR;
	// 巻きどうしのすき間が針金の太さ以上になるように、巻き数を抑える
	const int32 MaxCoils = FMath::Max(FMath::FloorToInt(SpringRestLength / (WireR * 4.f)), 1);
	EffectiveSpringCoils = FMath::Clamp(SpringCoils, 1, MaxCoils);

	// 沈む深さの上限: 板がシリンダーに当たる手前 / ロッドが台板の裏へ突き抜けない / バネが詰まりきらない
	const float RodLimit = HousingLen - RodInside + BackT - 1.f;
	const float SolidLimit = SpringRestLength - EffectiveSpringCoils * WireR * 2.5f;
	EffectiveSinkDepth = FMath::Max(FMath::Min3(FMath::Min(SinkDepth, Gap - 1.f), RodLimit, SolidLimit), 0.f);

	// シリンダーの位置（Y, Z）
	TArray<FVector2D> Spots;
	const int32 Cols = FMath::Clamp(DamperColumns, 1, 4);
	const int32 Rows = FMath::Clamp(DamperRows, 1, 4);
	const float Spread = FMath::Clamp(DamperSpread, 0.f, 1.f);
	const float HalfY = HalfW * Spread;
	const float HalfZ = HalfH * Spread;
	for (int32 c = 0; c < Cols; ++c)
	{
		for (int32 r = 0; r < Rows; ++r)
		{
			const float Y = Cols == 1 ? 0.f : FMath::Lerp(-HalfY, HalfY, static_cast<float>(c) / (Cols - 1));
			const float Z = HalfH + (Rows == 1 ? 0.f : FMath::Lerp(-HalfZ, HalfZ, static_cast<float>(r) / (Rows - 1)));
			Spots.Add(FVector2D(Y, Z));
		}
	}

	// ----- 動かない部分: 台板・外筒（アクターの空間そのまま） -----
	{
		FBumperLookMesh Frame, Housings;
		Frame.AddBox(FVector(BackFace, -HalfW, 0.f), FVector(HousingBack, HalfW, H));
		for (const FVector2D& P : Spots)
		{
			DamperAddTubeX(Housings, HousingBack, HousingFront, P.X, P.Y, Rh);
		}
		FrameLook->ClearAllMeshSections();
		FrameLook->SetRelativeLocation(FVector::ZeroVector);
		DamperCreateSection(FrameLook, 0, Frame, FrameMat);
		DamperCreateSection(FrameLook, 1, Housings, FrameMat);
	}

	// ----- 沈む部分: 前の板・ロッド（X = 0 が静止時の板の裏面） -----
	{
		FBumperLookMesh Plate, Rods;
		Plate.AddChamferSlabX(FVector(0.f, -HalfW, 0.f), FVector(FrontT, HalfW, H), PlateBevel);
		for (const FVector2D& P : Spots)
		{
			DamperAddTubeX(Rods, -(Gap + RodInside), 0.f, P.X, P.Y, RodR);
		}
		PlateLook->ClearAllMeshSections();
		DamperCreateSection(PlateLook, 0, Plate, PlateMaterial);
		DamperCreateSection(PlateLook, 1, Rods, MetalMaterialInst);
	}

	// ----- バネ（X = 0 が台板の表、X = SpringRestLength が板の裏面。X 方向に縮める） -----
	{
		FBumperLookMesh Springs;
		for (const FVector2D& P : Spots)
		{
			DamperAddSpringX(Springs, SpringRestLength, P.X, P.Y, CoilR, WireR, EffectiveSpringCoils);
		}
		SpringLook->ClearAllMeshSections();
		SpringLook->SetRelativeLocation(FVector(HousingBack, 0.f, 0.f));
		DamperCreateSection(SpringLook, 0, Springs, MetalMaterialInst);
	}

	SinkElapsed = -1.f;
	SetActorTickEnabled(false);
	ApplySink(0.f);
}

void ABallDamper::ApplySink(float Offset)
{
	// Offset > 0 で奥へ沈む。負（戻りすぎ）は前に出る（ロッドが外筒から抜けない量まで）
	Offset = FMath::Max(Offset, -MaxForwardOffset);
	PlateLook->SetRelativeLocation(FVector(PlateRestX - Offset, 0.f, 0.f));
	const float Scale = FMath::Max((SpringRestLength - Offset) / SpringRestLength, 0.05f);
	SpringLook->SetRelativeScale3D(FVector(Scale, 1.f, 1.f));
}

void ABallDamper::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (SinkElapsed < 0.f)
	{
		SetActorTickEnabled(false);
		return;
	}
	SinkElapsed += DeltaSeconds;

	float Offset;
	const float Sink = FMath::Max(SinkTime, 0.01f);
	if (SinkElapsed < Sink)
	{
		// 沈む: 最初が速く、奥で止まる
		const float A = SinkElapsed / Sink;
		Offset = CurrentSinkDepth * (1.f - (1.f - A) * (1.f - A));
	}
	else
	{
		// 戻る: 減衰しながら揺れる（バネ）
		const float T = SinkElapsed - Sink;
		const float Envelope = FMath::Exp(-ReturnDamping * T);
		Offset = CurrentSinkDepth * Envelope * FMath::Cos(2.f * PI * ReturnFrequency * T);
		if (Envelope < 0.01f)
		{
			SinkElapsed = -1.f;
			Offset = 0.f;
			SetActorTickEnabled(false);
		}
	}
	ApplySink(Offset);
}

void ABallDamper::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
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
	const FVector LocalPos = GetActorTransform().InverseTransformPosition(OtherComp->GetComponentLocation());
	const bool bBackHit = LocalPos.X < 0.f;
	FVector LocalVelocity = ReboundVelocity;
	if (bMirrorOnBackHit && bBackHit)
	{
		LocalVelocity.X = -LocalVelocity.X;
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

	// 板を奥へ沈ませる（Tick で戻す）
	if (!bBackHit || bSinkOnBackHit)
	{
		CurrentSinkDepth = EffectiveSinkDepth;
		SinkElapsed = 0.f;
		SetActorTickEnabled(true);
	}

	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Hit.ImpactPoint, HitSoundVolume);
	}

	OnDamperHit(OtherActor);
}
