// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// スイッチから扉まで、スプラインに沿って線を引くアクター（12/6）。

#include "BallSwitchWire.h"

#include "BallSwitch.h"
#include "Components/LineBatchComponent.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"

ABallSwitchWire::ABallSwitchWire()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);

	Lines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Lines"));
	Lines->SetupAttachment(Spline);
	Lines->bCalculateAccurateBounds = true;
}

void ABallSwitchWire::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SnapEnds();
	DrawWire();

	// [Claude 12/6] 同じ扉の線は、終点の並びが変わるので一緒に描き直す（描き直しの連鎖はしない）
	static bool bUpdatingSiblings = false;
	if (Door && !bUpdatingSiblings && GetWorld())
	{
		TGuardValue<bool> Guard(bUpdatingSiblings, true);
		for (TActorIterator<ABallSwitchWire> It(GetWorld()); It; ++It)
		{
			if (*It != this && It->Door == Door)
			{
				It->SnapEnds();
				It->DrawWire();
			}
		}
	}
}

float ABallSwitchWire::GetOverlapLift(const FLinearColor& Color) const
{
	// 線ごとに違う高さにする（名前順の番号で、OverlapStep ずつ 0〜4 段）
	int32 Rank = 0;
	if (GetWorld())
	{
		for (TActorIterator<ABallSwitchWire> It(GetWorld()); It; ++It)
		{
			if (It->GetName() < GetName())
			{
				++Rank;
			}
		}
	}
	float Lift = (Rank % 5) * OverlapStep;
	// 赤っぽい色は、ほかのどの線よりも上にする
	const bool bReddish = Color.R > 0.3f && Color.R > Color.G * 1.5f && Color.R > Color.B * 1.5f;
	if (bReddish)
	{
		Lift += 5 * OverlapStep + RedLift;
	}
	return Lift;
}

FVector ABallSwitchWire::GetPointBeforeEnd() const
{
	const int32 Num = Spline->GetNumberOfSplinePoints();
	return Spline->GetLocationAtSplinePoint(FMath::Max(0, Num - 2), ESplineCoordinateSpace::World);
}

float ABallSwitchWire::GetDoorEndOffset() const
{
	if (Door == nullptr || GetWorld() == nullptr)
	{
		return 0.f;
	}
	// 同じ扉の線を、終点の1つ手前の点が扉の幅の方向（右）のどこにあるかで並べる（線が交差しにくい）
	const FVector Right = Door->GetActorRightVector();
	const FVector DoorLoc = Door->GetActorLocation();
	TArray<const ABallSwitchWire*> Wires;
	for (TActorIterator<ABallSwitchWire> It(GetWorld()); It; ++It)
	{
		if (It->Door == Door)
		{
			Wires.Add(*It);
		}
	}
	if (Wires.Num() <= 1)
	{
		return 0.f;
	}
	Wires.Sort([&](const ABallSwitchWire& A, const ABallSwitchWire& B)
	{
		const float PA = FVector::DotProduct(A.GetPointBeforeEnd() - DoorLoc, Right);
		const float PB = FVector::DotProduct(B.GetPointBeforeEnd() - DoorLoc, Right);
		// 同じ位置なら名前で決める（順番が毎回変わらないように）
		return PA != PB ? PA < PB : A.GetName() < B.GetName();
	});
	const int32 Index = Wires.IndexOfByKey(this);
	return (Index - (Wires.Num() - 1) * 0.5f) * DoorEndSpacing;
}

void ABallSwitchWire::BeginPlay()
{
	Super::BeginPlay();

	if (Switch)
	{
		Switch->OnPressedChanged.AddDynamic(this, &ABallSwitchWire::HandleSwitchChanged);
	}
	DrawWire();
}

void ABallSwitchWire::HandleSwitchChanged(ABallSwitch* InSwitch, bool bPressed)
{
	DrawWire();
}

void ABallSwitchWire::SnapEnds()
{
	if (Spline->GetNumberOfSplinePoints() < 2)
	{
		Spline->AddSplinePoint(Spline->GetComponentLocation() + FVector(100.f, 0.f, 0.f), ESplineCoordinateSpace::World, false);
	}
	const FVector Up = FVector::UpVector * EndHeight;
	if (Switch)
	{
		Spline->SetLocationAtSplinePoint(0, Switch->GetActorLocation() + Up, ESplineCoordinateSpace::World, false);
	}
	if (Door)
	{
		const FVector Side = Door->GetActorRightVector() * GetDoorEndOffset();
		Spline->SetLocationAtSplinePoint(Spline->GetNumberOfSplinePoints() - 1, Door->GetActorLocation() + Side + Up, ESplineCoordinateSpace::World, false);

		// [Claude 12/6] 手前の点を、扉の幅の方向だけ終点にそろえる（スイッチにくっつく始点は動かさない）
		const int32 BeforeEnd = Spline->GetNumberOfSplinePoints() - 2;
		if (bStraightIntoDoor && BeforeEnd >= 1)
		{
			const FVector End = Door->GetActorLocation() + Side + Up;
			const FVector Before = Spline->GetLocationAtSplinePoint(BeforeEnd, ESplineCoordinateSpace::World);
			const FVector Right = Door->GetActorRightVector();
			const FVector Aligned = Before + Right * FVector::DotProduct(End - Before, Right);
			Spline->SetLocationAtSplinePoint(BeforeEnd, Aligned, ESplineCoordinateSpace::World, false);
		}
	}
	if (bSharpCorners)
	{
		for (int32 i = 0; i < Spline->GetNumberOfSplinePoints(); ++i)
		{
			Spline->SetSplinePointType(i, ESplinePointType::Linear, false);
		}
	}
	Spline->UpdateSpline();
}

void ABallSwitchWire::DrawWire()
{
	Lines->Flush();

	const bool bOn = Switch && Switch->IsPressed();
	const FLinearColor Color = bOn ? WireActiveColor : WireColor;
	const uint8 Depth = bDrawOnTop ? SDPG_Foreground : SDPG_World;

	TArray<FVector> Points;
	if (bSharpCorners)
	{
		for (int32 i = 0; i < Spline->GetNumberOfSplinePoints(); ++i)
		{
			Points.Add(Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::World));
		}
	}
	else
	{
		const float Length = Spline->GetSplineLength();
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / CurveStep));
		for (int32 i = 0; i <= Steps; ++i)
		{
			Points.Add(Spline->GetLocationAtDistanceAlongSpline(Length * i / Steps, ESplineCoordinateSpace::World));
		}
	}

	// [Claude 12/6] 重なったときにチラつかないよう、線ごとに高さを少しずらす（赤は一番上）
	const FVector Lift = FVector::UpVector * GetOverlapLift(Color);

	// 寿命 0 = Flush するまで消えない
	for (int32 i = 0; i + 1 < Points.Num(); ++i)
	{
		Lines->DrawLine(Points[i] + Lift, Points[i + 1] + Lift, Color, Depth, WireThickness, 0.f);
	}
}
