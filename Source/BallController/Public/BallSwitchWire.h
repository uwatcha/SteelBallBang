// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// スイッチから扉まで、スプラインに沿って線を引くアクター（どのスイッチがどの扉に効くかを見せる。12/6）。
// 両端はスイッチと扉に自動でくっつき、途中の曲がり角はエディタでスプラインの点を動かして決める。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallSwitchWire.generated.h"

class ABallSwitch;
class ABallDoor;
class USplineComponent;
class ULineBatchComponent;

UCLASS(PrioritizeCategories=("Wire"))
class BALLCONTROLLER_API ABallSwitchWire : public AActor
{
	GENERATED_BODY()

public:
	ABallSwitchWire();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	// ===== エディタで設定する値 =====

	// 線の始まりのスイッチ。入れると、スプラインの最初の点がスイッチの位置にくっつく。押されると線の色が変わる
	UPROPERTY(EditInstanceOnly, Category="Wire")
	TObjectPtr<ABallSwitch> Switch;

	// 線の終わりの扉（なくてもよい）。入れると、スプラインの最後の点が扉の足元にくっつく
	UPROPERTY(EditInstanceOnly, Category="Wire")
	TObjectPtr<AActor> Door;

	// スイッチが押されていないときの線の色
	UPROPERTY(EditAnywhere, Category="Wire")
	FLinearColor WireColor = FLinearColor(0.1f, 0.3f, 1.f);

	// スイッチが押されているときの線の色
	UPROPERTY(EditAnywhere, Category="Wire")
	FLinearColor WireActiveColor = FLinearColor(1.f, 0.8f, 0.1f);

	// 線の太さ (cm)
	UPROPERTY(EditAnywhere, Category="Wire", meta=(ClampMin="0.0"))
	float WireThickness = 2.f;

	// スイッチ・扉にくっつけた両端を、床から浮かせる高さ (cm)
	UPROPERTY(EditAnywhere, Category="Wire")
	float EndHeight = 10.f;

	// [Claude 12/6] 同じ扉に線が何本もくっつくとき、扉側の終点を扉の幅の方向にこの間隔 (cm) で並べる
	UPROPERTY(EditAnywhere, Category="Wire", meta=(ClampMin="0.0"))
	float DoorEndSpacing = 40.f;

	// [Claude 12/6] オン: 終点の1つ手前の点を、扉の幅の方向だけ終点にそろえる（扉に入る最後の線が扉と直角になる）。
	// その点は扉に近づける・遠ざける向きにだけ動かせるようになる
	UPROPERTY(EditAnywhere, Category="Wire")
	bool bStraightIntoDoor = true;

	// オン: 曲がり角をカクッと折る（スプラインの点を全部 Linear にする）/ オフ: なめらかなカーブ
	UPROPERTY(EditAnywhere, Category="Wire")
	bool bSharpCorners = true;

	// [Claude 12/6] 線が重なったときのチラつき防止。線ごとに少しずつ高さをずらす量 (cm)。
	// 今の色が赤っぽい線（R が G・B より大きい）は、さらに Red Lift だけ上げて、ほかの線より上に見せる
	UPROPERTY(EditAnywhere, Category="Wire|Overlap", meta=(ClampMin="0.0"))
	float OverlapStep = 0.3f;

	// 赤っぽい線を持ち上げる量 (cm)。0 なら赤を優先しない
	UPROPERTY(EditAnywhere, Category="Wire|Overlap", meta=(ClampMin="0.0"))
	float RedLift = 2.f;

	// オン: 壁などに隠れても、線を手前に描く
	UPROPERTY(EditAnywhere, Category="Wire")
	bool bDrawOnTop = false;

	// カーブを何 cm ごとの直線で描くか（bSharpCorners がオフのとき）
	UPROPERTY(EditAnywhere, Category="Wire", meta=(ClampMin="1.0", EditCondition="!bSharpCorners"))
	float CurveStep = 20.f;

	// ===== コンポーネント =====

	// 線の形。エディタで点をドラッグして曲げる（Alt を押しながらドラッグで点を増やす）
	UPROPERTY(VisibleAnywhere, Category="Wire")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(VisibleAnywhere, Category="Wire")
	TObjectPtr<ULineBatchComponent> Lines;

private:
	UFUNCTION()
	void HandleSwitchChanged(ABallSwitch* InSwitch, bool bPressed);

	// 両端をスイッチと扉にくっつける
	void SnapEnds();

	// [Claude 12/6] 同じ扉にくっつく線の中で、扉側の終点を扉の中心からどれだけずらすか (cm)
	float GetDoorEndOffset() const;

	// [Claude 12/6] 重なり防止のための高さのずらし (cm)
	float GetOverlapLift(const FLinearColor& Color) const;

	// 終点の1つ手前の点（並べる順番を決めるのに使う）
	FVector GetPointBeforeEnd() const;

	// スプラインに沿って線を描き直す
	void DrawWire();
};
