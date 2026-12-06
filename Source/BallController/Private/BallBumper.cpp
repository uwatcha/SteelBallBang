// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 当たった鉄球を、中心から外向きに弾き飛ばす円柱のバンパー。

#include "BallBumper.h"

#include "BallLog.h"
#include "MyPrimaryDataAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ABallBumper::ABallBumper()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// 当たったときに OnComponentHit を呼ぶ
	Mesh->SetNotifyRigidBodyCollision(true);

	// エンジン標準の Cylinder は直径 100cm・高さ 100cm で中心が原点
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

	// 見た目だけのメッシュ（当たり判定は Mesh が受け持つ）
	LookMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LookMesh"));
	LookMesh->SetupAttachment(Root);
	LookMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LookMesh->SetGenerateOverlapEvents(false);
	LookMesh->bUseAsyncCooking = true;

	// 質感つきのマテリアル（Scripts/MakeBumperMaterial.py で作る）。なければ BaseMaterial を使う
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LookMat(TEXT("/Game/Materials/Bumper/M_BumperLook.M_BumperLook"));
	if (LookMat.Succeeded())
	{
		LookMaterial = LookMat.Object;
	}
}

void ABallBumper::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UpdateMeshShape();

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

	BuildLook();
}

float ABallBumper::GetBounceSpeed() const
{
	if (bOverrideBounceSpeed)
	{
		return BounceSpeed;
	}
	return TuningData ? TuningData->BumperBounceSpeed : 0.f;
}

void ABallBumper::UpdateMeshShape()
{
	Mesh->SetRelativeScale3D(FVector(Diameter, Diameter, Height) / 100.f);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, Height * 0.5f));
}

void ABallBumper::BeginPlay()
{
	Super::BeginPlay();

	Mesh->OnComponentHit.AddDynamic(this, &ABallBumper::HandleHit);

	// パッケージ版では配置済みアクターの OnConstruction が走らないので、ここでも見た目を作る
	BuildLook();

	if (!TuningData)
	{
		SB_LOG(LogTemp, Warning, TEXT("%s: TuningData が空なので弾きません"), *GetName());
	}
}

void ABallBumper::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!TuningData || !OtherComp || !OtherComp->IsSimulatingPhysics())
	{
		return;
	}

	// 弾かない当たり方（片面バンパーの裏など）ではクールダウンも使わない
	FVector NewVelocity;
	if (!ComputeBounceVelocity(OtherComp, Hit, NewVelocity))
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastBounceTime < TuningData->BumperCooldown)
	{
		return;
	}
	LastBounceTime = Now;

	OtherComp->SetPhysicsLinearVelocity(NewVelocity);

	// [Claude 12/6] 弾いたときの音
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Hit.ImpactPoint, HitSoundVolume);
	}
}

bool ABallBumper::ComputeBounceVelocity(UPrimitiveComponent* OtherComp, const FHitResult& Hit, FVector& OutVelocity) const
{
	// バンパーの中心から相手への水平な向き
	FVector Dir = OtherComp->GetComponentLocation() - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.Normalize())
	{
		Dir = -Hit.ImpactNormal;
		Dir.Z = 0.f;
		Dir.Normalize();
	}

	// 水平方向の速さを BumperBounceSpeed に置き換える（上下の速さはそのまま）
	const FVector Vel = OtherComp->GetPhysicsLinearVelocity();
	OutVelocity = Dir * GetBounceSpeed() + FVector(0.f, 0.f, Vel.Z);
	return true;
}

// ===================== 見た目 =====================

namespace
{
	const FName BumperLookColorParamName(TEXT("Color"));
	constexpr int32 BumperLookCircleSegments = 48;

	FVector BumperLookDir(float Deg)
	{
		const float Rad = FMath::DegreesToRadians(Deg);
		return FVector(FMath::Cos(Rad), FMath::Sin(Rad), 0.f);
	}

	TArray<FVector> BumperLookCircle(float R, float Z, int32 Segments)
	{
		TArray<FVector> Ring;
		Ring.Reserve(Segments);
		for (int32 k = 0; k < Segments; ++k)
		{
			Ring.Add(BumperLookDir(360.f * k / Segments) * R + FVector(0.f, 0.f, Z));
		}
		return Ring;
	}
}

void ABallBumper::BuildLook()
{
	if (!LookMesh)
	{
		return;
	}

	// Mesh は当たり判定のために残し、見えなくするだけ（非表示でもぶつかる）
	Mesh->SetVisibility(!bUseLook);
	LookMesh->ClearAllMeshSections();
	if (!bUseLook)
	{
		return;
	}

	TArray<FBumperLookMesh> Sections;
	Sections.SetNum(LookSectionNum);
	BuildLookMeshes(Sections);

	const FLinearColor Colors[LookSectionNum] = { Color, MetalColor, BaseColor, AccentColor, PatternColor };
	const FBumperSurface* Surfaces[LookSectionNum] = { &BodySurface, &MetalSurface, &BaseSurface, &AccentSurface, &AccentSurface };
	UMaterialInterface* DefaultParent = LookMaterial ? LookMaterial.Get() : BaseMaterial.Get();
	LookMaterials.SetNum(LookSectionNum);
	for (int32 i = 0; i < LookSectionNum; ++i)
	{
		const FBumperLookMesh& Section = Sections[i];
		if (Section.Verts.Num() == 0)
		{
			continue;
		}
		LookMesh->CreateMeshSection_LinearColor(i, Section.Verts, Section.Tris, Section.Normals, Section.UVs,
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);

		UMaterialInterface* Parent = (i == LookMetal && MetalMaterial) ? MetalMaterial.Get() : DefaultParent;
		if (!Parent)
		{
			continue;
		}
		if (!LookMaterials[i] || LookMaterials[i]->Parent != Parent)
		{
			LookMaterials[i] = UMaterialInstanceDynamic::Create(Parent, this);
		}
		UMaterialInstanceDynamic* MID = LookMaterials[i];
		MID->SetVectorParameterValue(BumperLookColorParamName, Colors[i]);
		const FBumperSurface& Surf = *Surfaces[i];
		MID->SetScalarParameterValue(TEXT("Metallic"), Surf.Metallic);
		MID->SetScalarParameterValue(TEXT("Roughness"), Surf.Roughness);
		MID->SetScalarParameterValue(TEXT("RoughnessVariation"), Surf.RoughnessVariation);
		MID->SetScalarParameterValue(TEXT("ColorVariation"), Surf.ColorVariation);
		MID->SetScalarParameterValue(TEXT("StreakAmount"), Surf.StreakAmount);
		LookMesh->SetMaterial(i, MID);
	}
}

void ABallBumper::BuildLookMeshes(TArray<FBumperLookMesh>& Sections) const
{
	const float R = Diameter * 0.5f;
	const float H = Height;
	const float BaseH = FMath::Clamp(BaseHeight, 0.f, H * 0.5f);
	const float BandT = FMath::Clamp(SideBandThickness, 1.f, R * 0.6f);
	const int32 Seg = BumperLookCircleSegments;

	// 土台（いちばん下。外周は円柱と同じ。上の縁を少し面取り）
	if (BaseH > KINDA_SMALL_NUMBER)
	{
		Sections[LookBase].AddChamferCylinder(R, 0.f, BaseH, FMath::Min(2.f, BaseH * 0.3f), Seg, true);
	}

	// 本体（ピンク）。金属の帯の内側にぴったり収める（帯とは重ならない）
	const float BodyR = FMath::Max(R - BandT, 1.f);
	Sections[LookBody].AddChamferCylinder(BodyR, BaseH, H, 0.f, Seg, BaseH <= KINDA_SMALL_NUMBER);

	// 側面の金属の帯（本体の外側に付ける。上面より少し上まで出して、上からも輪に見える）
	const int32 BandNum = FMath::Max(SideBandCount, 1);
	const float Span = 360.f / BandNum;
	const float Gap = FMath::Clamp(SideBandGapAngle, 0.f, Span - 1.f);
	for (int32 i = 0; i < BandNum; ++i)
	{
		const float A0 = 90.f + i * Span + Gap * 0.5f;
		const float A1 = 90.f + (i + 1) * Span - Gap * 0.5f;
		const int32 BandSeg = FMath::Max(6, FMath::CeilToInt(Seg * 1.5f * (A1 - A0) / 360.f));
		Sections[LookMetal].AddBand(BodyR, R, A0, A1, BaseH, H + SideBandRaise, MetalBevel, SideBandEndCut, BandSeg);
	}

	// 上面: 明るいピンクの星形 → 中のピンクの円 → 金属のふた（円の上に載せる）
	const float StarOuter = BodyR - 1.f;
	const float CapR = FMath::Clamp(Diameter * CenterCapRatio * 0.5f, 1.f, BodyR);
	float CapBottom = H;
	if (StarOuter > CapR + 2.f)
	{
		const float StarInner = FMath::Max(StarOuter * 0.82f, CapR + 1.f);
		Sections[LookAccent].AddStar(StarOuter, StarInner, StarPoints, H + 0.3f);
		const float DiskR = FMath::Lerp(CapR, StarInner, 0.6f);
		Sections[LookBody].AddChamferCylinder(DiskR, H, H + 0.6f, 0.f, Seg, false);
		CapBottom = H + 0.6f;
	}
	if (CenterCapHeight > KINDA_SMALL_NUMBER)
	{
		Sections[LookMetal].AddChamferCylinder(CapR, CapBottom, CapBottom + CenterCapHeight, MetalBevel, Seg, false);
	}
}

// ----- FBumperLookMesh -----

void FBumperLookMesh::AddTriN(const FVector& A, const FVector& B, const FVector& C, const FVector& NA, const FVector& NB, const FVector& NC)
{
	const int32 First = Verts.Num();
	const FVector Ps[3] = { A, B, C };
	const FVector Ns[3] = { NA, NB, NC };
	for (int32 i = 0; i < 3; ++i)
	{
		Verts.Add(Ps[i]);
		Normals.Add(Ns[i]);
		UVs.Add(FVector2D(Ps[i].X + Ps[i].Z, Ps[i].Y + Ps[i].Z) * 0.01f);
	}
	// 両面を張る（巻き順を気にしなくてよい。法線は外向きの値を使う）
	Tris.Append({ First, First + 1, First + 2, First, First + 2, First + 1 });
}

void FBumperLookMesh::AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& N)
{
	AddTri(P0, P1, P2, N);
	AddTri(P0, P2, P3, N);
}

void FBumperLookMesh::AddBox(const FVector& Min, const FVector& Max)
{
	const FVector& a = Min;
	const FVector& b = Max;
	AddQuad(FVector(b.X, a.Y, a.Z), FVector(b.X, b.Y, a.Z), FVector(b.X, b.Y, b.Z), FVector(b.X, a.Y, b.Z), FVector::ForwardVector);  // +X
	AddQuad(FVector(a.X, a.Y, a.Z), FVector(a.X, b.Y, a.Z), FVector(a.X, b.Y, b.Z), FVector(a.X, a.Y, b.Z), FVector::BackwardVector); // -X
	AddQuad(FVector(a.X, b.Y, a.Z), FVector(b.X, b.Y, a.Z), FVector(b.X, b.Y, b.Z), FVector(a.X, b.Y, b.Z), FVector::RightVector);    // +Y
	AddQuad(FVector(a.X, a.Y, a.Z), FVector(b.X, a.Y, a.Z), FVector(b.X, a.Y, b.Z), FVector(a.X, a.Y, b.Z), FVector::LeftVector);     // -Y
	AddQuad(FVector(a.X, a.Y, b.Z), FVector(b.X, a.Y, b.Z), FVector(b.X, b.Y, b.Z), FVector(a.X, b.Y, b.Z), FVector::UpVector);       // +Z
	AddQuad(FVector(a.X, a.Y, a.Z), FVector(b.X, a.Y, a.Z), FVector(b.X, b.Y, a.Z), FVector(a.X, b.Y, a.Z), FVector::DownVector);     // -Z
}

void FBumperLookMesh::AddLoft(const TArray<TArray<FVector>>& Rings, const TArray<FVector>& Centers, ESmooth Smooth, bool bCapStart, bool bCapEnd)
{
	const int32 NR = Rings.Num();
	if (NR < 2 || Centers.Num() != NR)
	{
		return;
	}
	const int32 NP = Rings[0].Num();
	if (NP < 3)
	{
		return;
	}

	// 四角形ごとの外向きの法線
	TArray<FVector> QN;
	QN.SetNum((NR - 1) * NP);
	auto Q = [&](int32 i, int32 j) -> FVector& { return QN[i * NP + ((j % NP) + NP) % NP]; };
	for (int32 i = 0; i < NR - 1; ++i)
	{
		for (int32 j = 0; j < NP; ++j)
		{
			const int32 j2 = (j + 1) % NP;
			const FVector& A = Rings[i][j];
			const FVector& B = Rings[i][j2];
			const FVector& C = Rings[i + 1][j2];
			const FVector& D = Rings[i + 1][j];
			FVector N = FVector::CrossProduct(C - A, D - B).GetSafeNormal();
			const FVector Mid = (A + B + C + D) * 0.25f;
			const FVector Ctr = (Centers[i] + Centers[i + 1]) * 0.5f;
			if (FVector::DotProduct(N, Mid - Ctr) < 0.f)
			{
				N = -N;
			}
			Q(i, j) = N;
		}
	}

	for (int32 i = 0; i < NR - 1; ++i)
	{
		for (int32 j = 0; j < NP; ++j)
		{
			const int32 j2 = (j + 1) % NP;
			// 角 (RingIdx, PointIdx) の法線
			auto CornerN = [&](int32 RingIdx, int32 PointIdx) -> FVector
			{
				switch (Smooth)
				{
				case ESmooth::AlongLoft:
				{
					const int32 Lo = FMath::Clamp(RingIdx - 1, 0, NR - 2);
					const int32 Hi = FMath::Clamp(RingIdx, 0, NR - 2);
					return (Q(Lo, j) + Q(Hi, j)).GetSafeNormal();
				}
				case ESmooth::AroundRing:
					return (Q(i, PointIdx - 1) + Q(i, PointIdx)).GetSafeNormal();
				default:
					return Q(i, j);
				}
			};
			const FVector NA = CornerN(i, j), NB = CornerN(i, j2), NC = CornerN(i + 1, j2), ND = CornerN(i + 1, j);
			AddTriN(Rings[i][j], Rings[i][j2], Rings[i + 1][j2], NA, NB, NC);
			AddTriN(Rings[i][j], Rings[i + 1][j2], Rings[i + 1][j], NA, NC, ND);
		}
	}

	// 両端のふた（輪の中心から扇形に張る）
	auto AddCap = [&](int32 RingIdx, int32 NeighborIdx)
	{
		const TArray<FVector>& Ring = Rings[RingIdx];
		FVector C = FVector::ZeroVector;
		FVector N = FVector::ZeroVector;
		for (int32 j = 0; j < NP; ++j)
		{
			C += Ring[j];
			N += FVector::CrossProduct(Ring[j], Ring[(j + 1) % NP]);
		}
		C /= NP;
		N = N.GetSafeNormal();
		if (FVector::DotProduct(N, Centers[RingIdx] - Centers[NeighborIdx]) < 0.f)
		{
			N = -N;
		}
		for (int32 j = 0; j < NP; ++j)
		{
			AddTri(C, Ring[j], Ring[(j + 1) % NP], N);
		}
	};
	if (bCapStart)
	{
		AddCap(0, 1);
	}
	if (bCapEnd)
	{
		AddCap(NR - 1, NR - 2);
	}
}

void FBumperLookMesh::AddChamferCylinder(float R, float Z0, float Z1, float Bevel, int32 Segments, bool bBottomCap)
{
	Segments = FMath::Max(Segments, 3);
	const float B = FMath::Clamp(Bevel, 0.f, FMath::Min(R * 0.5f, (Z1 - Z0) * 0.9f));
	TArray<TArray<FVector>> Rings;
	TArray<FVector> Centers;
	Rings.Add(BumperLookCircle(R, Z0, Segments));
	Centers.Add(FVector(0.f, 0.f, Z0));
	if (B > KINDA_SMALL_NUMBER)
	{
		Rings.Add(BumperLookCircle(R, Z1 - B, Segments));
		Centers.Add(FVector(0.f, 0.f, Z1 - B));
		Rings.Add(BumperLookCircle(R - B, Z1, Segments));
		Centers.Add(FVector(0.f, 0.f, Z1));
	}
	else
	{
		Rings.Add(BumperLookCircle(R, Z1, Segments));
		Centers.Add(FVector(0.f, 0.f, Z1));
	}
	AddLoft(Rings, Centers, ESmooth::AroundRing, bBottomCap, true);
}

void FBumperLookMesh::AddBand(float RIn, float ROut, float A0Deg, float A1Deg, float Z0, float Z1, float Bevel, float EndCut, int32 Segments)
{
	Segments = FMath::Max(Segments, 1);
	const float T = ROut - RIn;
	const float B = FMath::Clamp(Bevel, 0.f, FMath::Min(T * 0.5f - 0.5f, (Z1 - Z0) - 0.5f));

	// 断面（半径, 高さ）。上の外側・内側の縁を面取り
	TArray<FVector2D> Profile = {
		FVector2D(RIn, Z0), FVector2D(ROut, Z0), FVector2D(ROut, Z1 - B),
		FVector2D(ROut - B, Z1), FVector2D(RIn + B, Z1), FVector2D(RIn, Z1 - B) };
	if (B <= KINDA_SMALL_NUMBER)
	{
		Profile = { FVector2D(RIn, Z0), FVector2D(ROut, Z0), FVector2D(ROut, Z1), FVector2D(RIn, Z1) };
	}

	// 両端の斜めの切り方: 半径 r の点は、外側ほど EndCut だけ内側（帯の中央寄り）から始まる
	const float SpanDeg = A1Deg - A0Deg;
	auto CutDeg = [&](float r)
	{
		const float Frac = T > KINDA_SMALL_NUMBER ? FMath::Clamp((r - RIn) / T, 0.f, 1.f) : 0.f;
		const float Deg = FMath::RadiansToDegrees(EndCut * Frac / FMath::Max(r, 1.f));
		return FMath::Min(Deg, SpanDeg * 0.45f);
	};

	TArray<TArray<FVector>> Rings;
	TArray<FVector> Centers;
	const float RMid = (RIn + ROut) * 0.5f;
	const float ZMid = (Z0 + Z1) * 0.5f;
	for (int32 k = 0; k <= Segments; ++k)
	{
		const float t = float(k) / Segments;
		TArray<FVector> Ring;
		for (const FVector2D& P : Profile)
		{
			const float Cut = CutDeg(P.X);
			const float Deg = FMath::Lerp(A0Deg + Cut, A1Deg - Cut, t);
			Ring.Add(BumperLookDir(Deg) * P.X + FVector(0.f, 0.f, P.Y));
		}
		Rings.Add(Ring);
		const float CutMid = CutDeg(RMid);
		Centers.Add(BumperLookDir(FMath::Lerp(A0Deg + CutMid, A1Deg - CutMid, t)) * RMid + FVector(0.f, 0.f, ZMid));
	}
	AddLoft(Rings, Centers, ESmooth::AlongLoft, true, true);
}

void FBumperLookMesh::AddChamferSlabX(const FVector& Min, const FVector& Max, float Bevel)
{
	const FVector Size = Max - Min;
	const float B = FMath::Clamp(Bevel, 0.f, FMath::Min3(Size.X * 0.9f, Size.Y * 0.45f, Size.Z * 0.45f));
	auto Rect = [](float X, float Y0, float Y1, float Z0, float Z1)
	{
		return TArray<FVector>{ FVector(X, Y0, Z0), FVector(X, Y1, Z0), FVector(X, Y1, Z1), FVector(X, Y0, Z1) };
	};
	const float YC = (Min.Y + Max.Y) * 0.5f;
	const float ZC = (Min.Z + Max.Z) * 0.5f;
	TArray<TArray<FVector>> Rings;
	TArray<FVector> Centers;
	Rings.Add(Rect(Min.X, Min.Y, Max.Y, Min.Z, Max.Z));
	Centers.Add(FVector(Min.X, YC, ZC));
	if (B > KINDA_SMALL_NUMBER)
	{
		Rings.Add(Rect(Max.X - B, Min.Y, Max.Y, Min.Z, Max.Z));
		Centers.Add(FVector(Max.X - B, YC, ZC));
		Rings.Add(Rect(Max.X, Min.Y + B, Max.Y - B, Min.Z + B, Max.Z - B));
		Centers.Add(FVector(Max.X, YC, ZC));
	}
	else
	{
		Rings.Add(Rect(Max.X, Min.Y, Max.Y, Min.Z, Max.Z));
		Centers.Add(FVector(Max.X, YC, ZC));
	}
	AddLoft(Rings, Centers, ESmooth::None, true, true);
}

void FBumperLookMesh::AddFrustum(float R0, float R1, float Z0, float Z1, int32 Segments, bool bTopCap, bool bBottomCap)
{
	TArray<TArray<FVector>> Rings = { BumperLookCircle(R0, Z0, Segments), BumperLookCircle(R1, Z1, Segments) };
	TArray<FVector> Centers = { FVector(0.f, 0.f, Z0), FVector(0.f, 0.f, Z1) };
	AddLoft(Rings, Centers, ESmooth::AroundRing, bBottomCap, bTopCap);
}

void FBumperLookMesh::AddStar(float ROuter, float RInner, int32 Points, float Z)
{
	Points = FMath::Max(Points, 3);
	const FVector C(0.f, 0.f, Z);
	const int32 Num = Points * 2;
	for (int32 k = 0; k < Num; ++k)
	{
		const float A0 = 2.f * PI * k / Num;
		const float A1 = 2.f * PI * (k + 1) / Num;
		const float R0 = (k % 2 == 0) ? ROuter : RInner;
		const float R1 = (k % 2 == 0) ? RInner : ROuter;
		AddTri(C, C + FVector(FMath::Cos(A0), FMath::Sin(A0), 0.f) * R0, C + FVector(FMath::Cos(A1), FMath::Sin(A1), 0.f) * R1, FVector::UpVector);
	}
}
