// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 表の面（+X）に当たったときだけ鉄球を弾く板のバンパー。

#include "BallPlateBumper.h"

#include "MyPrimaryDataAsset.h"
#include "Components/ArrowComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ABallPlateBumper::ABallPlateBumper()
{
	// エンジン標準の Cube は 100cm 角で中心が原点
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	FaceArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FaceArrow"));
	FaceArrow->SetupAttachment(Root);
	FaceArrow->ArrowColor = FColor::Cyan;
	FaceArrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

#if WITH_EDITOR
bool ABallPlateBumper::CanEditChange(const FProperty* InProperty) const
{
	if (InProperty)
	{
		const FName Name = InProperty->GetFName();
		if (Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, Diameter)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, SideBandCount)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, SideBandGapAngle)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, SideBandThickness)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, SideBandRaise)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, SideBandEndCut)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, CenterCapRatio)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, CenterCapHeight)
			|| Name == GET_MEMBER_NAME_CHECKED(ABallPlateBumper, StarPoints))
		{
			return false;
		}
	}
	return Super::CanEditChange(InProperty);
}
#endif

void ABallPlateBumper::UpdateMeshShape()
{
	// アクターの位置 = 板の底面の中心
	Mesh->SetRelativeScale3D(FVector(Thickness, Width, Height) / 100.f);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, Height * 0.5f));

	if (FaceArrow)
	{
		FaceArrow->SetRelativeLocation(FVector(Thickness * 0.5f, 0.f, Height * 0.5f));
		FaceArrow->SetRelativeRotation(FRotator::ZeroRotator);
		FaceArrow->ArrowSize = FMath::Max(Height, 100.f) / 100.f;
		FaceArrow->SetHiddenInGame(!bShowArrowInGame);
	}
}

bool ABallPlateBumper::ComputeBounceVelocity(UPrimitiveComponent* OtherComp, const FHitResult& Hit, FVector& OutVelocity) const
{
	// 鉄球の中心が板の中心より表側（ローカル +X）にあるときだけ弾く
	const FVector LocalPos = GetActorTransform().InverseTransformPosition(OtherComp->GetComponentLocation());
	if (LocalPos.X <= 0.f)
	{
		return false;
	}

	FVector Dir = GetActorForwardVector();
	if (bHorizontalOnly)
	{
		Dir.Z = 0.f;
		if (!Dir.Normalize())
		{
			// 表の面が真上・真下を向いているときは水平な向きがないので、そのまま面の向きに弾く
			Dir = GetActorForwardVector();
		}
	}

	const FVector Vel = OtherComp->GetPhysicsLinearVelocity();
	const float Speed = GetBounceSpeed();

	if (bKeepSpeedAlongFace)
	{
		// 面の向きの成分だけ置き換え、面に沿った成分（と bHorizontalOnly なら上下）は残す
		OutVelocity = Vel - Dir * FVector::DotProduct(Vel, Dir) + Dir * Speed;
	}
	else if (bHorizontalOnly)
	{
		OutVelocity = Dir * Speed + FVector(0.f, 0.f, Vel.Z);
	}
	else
	{
		OutVelocity = Dir * Speed;
	}
	return true;
}

void ABallPlateBumper::BuildLookMeshes(TArray<FBumperLookMesh>& Sections) const
{
	// 当たり判定の箱（X: -HX〜HX、Y: -HY〜HY、Z: 0〜H）の中に収める。表の面は +X
	const float HX = Thickness * 0.5f;
	const float HY = Width * 0.5f;
	const float H = Height;
	const float BaseH = FMath::Clamp(BaseHeight, 0.f, H * 0.5f);
	const float MetalT = FMath::Clamp(MetalPlateThickness, 1.f, Thickness * 0.8f);
	const float Inset = FMath::Clamp(MetalPlateInset, 0.f, FMath::Max(FMath::Min(HY, (H - BaseH) * 0.5f) - 1.f, 0.f));

	// 土台（いちばん下。箱の底いっぱい）
	if (BaseH > KINDA_SMALL_NUMBER)
	{
		Sections[LookBase].AddBox(FVector(-HX, -HY, 0.f), FVector(HX, HY, BaseH));
	}

	// 本体（ピンク）。表側は金属の板の厚さぶん下げて、板が出っ張って見えるようにする
	Sections[LookBody].AddBox(FVector(-HX, -HY, BaseH), FVector(HX - MetalT, HY, H));

	// 表の面の金属の板（本体の表にぴったり載せる）。上下左右の縁を斜めに落として、横から見ても上から見ても台形にする
	const float Slant = MetalPlateSlant > KINDA_SMALL_NUMBER ? MetalPlateSlant : MetalBevel;
	Sections[LookMetal].AddChamferSlabX(FVector(HX - MetalT, -HY + Inset, BaseH + Inset), FVector(HX, HY - Inset, H - Inset), Slant);

	// 本体の各面に三角の模様（裏・上・左右。表は金属の板、底は土台で隠れる）
	if (bFacePattern)
	{
		const float BX0 = -HX;
		const float BX1 = HX - MetalT;
		const float BZ0 = BaseH;
		const float BZ1 = H;
		const float Period = FMath::Max(PatternPeriod, 2.f);
		const float Lift = 0.3f; // 面から少し浮かせてちらつきを防ぐ

		// 周期 P に一番近い「長さ ÷ 整数」の個数
		auto CountFor = [](float Length, float P) { return FMath::Max(1, FMath::RoundToInt(Length / P)); };
		// 合わせるモードでは横幅で決めた周期をほかの面にも使う
		const float SharedPeriod = Width / CountFor(Width, Period);
		const float UsePeriod = PatternMatch == EPlateBumperPatternMatch::MatchAdjacent ? SharedPeriod : Period;

		// 面に三角を並べる。O は底辺側の辺の始点、U は並べる向き（長さ LU）、V は底辺から先端への向き（長さ LV）、N は面の外向き
		auto AddPatternFace = [&](const FVector& O, const FVector& U, float LU, const FVector& V, float LV, const FVector& N)
		{
			if (LU <= KINDA_SMALL_NUMBER || LV <= KINDA_SMALL_NUMBER)
			{
				return;
			}
			const int32 Count = CountFor(LU, UsePeriod);
			const float P = LU / Count;
			const FVector Base = O + N * Lift;
			for (int32 i = 0; i < Count; ++i)
			{
				Sections[LookPattern].AddTri(Base + U * (P * i), Base + U * (P * (i + 1)), Base + U * (P * (i + 0.5f)) + V * LV, N);
			}
		};

		const float LX = BX1 - BX0;
		const float LZ = BZ1 - BZ0;
		// 裏の面（横幅の向きに並べる。底辺は下、先端は上の辺）
		AddPatternFace(FVector(BX0, -HY, BZ0), FVector::RightVector, Width, FVector::UpVector, LZ, -FVector::ForwardVector);
		// 上の面（横幅の向きに並べる。底辺は表側、先端は裏側の辺 = 裏の面の三角の先とそろう）
		AddPatternFace(FVector(BX1, -HY, BZ1), FVector::RightVector, Width, -FVector::ForwardVector, LX, FVector::UpVector);
		// 左右の面（長い方の向きに並べる）
		for (const float Side : { -1.f, 1.f })
		{
			const float Y = HY * Side;
			const FVector N = FVector::RightVector * Side;
			if (LZ >= LX)
			{
				// 縦に並べる。底辺は表側、先端は裏側
				AddPatternFace(FVector(BX1, Y, BZ0), FVector::UpVector, LZ, -FVector::ForwardVector, LX, N);
			}
			else
			{
				// 横に並べる。底辺は下、先端は上
				AddPatternFace(FVector(BX1, Y, BZ0), -FVector::ForwardVector, LX, FVector::UpVector, LZ, N);
			}
		}
	}
	else
	{
		// 上面に明るいピンクの線（円柱のバンパーの星形と同じ色で、仲間だとわかるように）
		const float StripeHalfY = HY - Inset;
		const float StripeX0 = -HX + FMath::Min(Inset, HX * 0.5f);
		const float StripeX1 = HX - MetalT - FMath::Min(Inset, HX * 0.5f);
		if (StripeHalfY > 1.f && StripeX1 > StripeX0 + 1.f)
		{
			Sections[LookAccent].AddBox(FVector(StripeX0, -StripeHalfY, H), FVector(StripeX1, StripeHalfY, H + 0.5f));
		}
	}
}
