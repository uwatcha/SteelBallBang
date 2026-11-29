// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 鉄球や鉄箱（物理シミュレーション中のアクター）が乗ると押されるスイッチ。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallSwitch.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// 押し方の種類
UENUM(BlueprintType)
enum class EBallSwitchMode : uint8
{
	Once UMETA(DisplayName="Once（一度押せばON のまま）"),
	Keep UMETA(DisplayName="Keep（押している間だけON）"),
};

// 何で押されるか
UENUM(BlueprintType)
enum class EBallSwitchTrigger : uint8
{
	Press UMETA(DisplayName="Press（上に乗ると押される）"),
	Hit   UMETA(DisplayName="Hit（物が当たると押される。壁のスイッチ用）"),
};

class ABallSwitch;

// スイッチの効果（扉を開けるかどうか）が切り替わったときの通知。
// グループに入っているスイッチは、グループ全体の状態（全部押されたか）を通知する。
// 扉はどれか1つのスイッチにバインドすればよい。
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBallSwitchActiveChanged, ABallSwitch*, Switch, bool, bActive);

UCLASS(PrioritizeCategories=("Switch"))
class BALLCONTROLLER_API ABallSwitch : public AActor
{
	GENERATED_BODY()

public:
	ABallSwitch();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	// 効果が出ているか（単体なら押されているか、グループなら全員が押されているか）
	UFUNCTION(BlueprintPure, Category="Switch")
	bool IsActive() const { return bActive; }

	// このスイッチ自体が「押された扱い」か（Once は一度押したら true のまま）
	UFUNCTION(BlueprintPure, Category="Switch")
	bool IsPressed() const { return bPressed; }

	// グループ名（扉が名前でスイッチを探すときに使う）
	FName GetGroupName() const { return GroupName; }

	// 効果が切り替わったときに呼ばれる（扉側でバインドする）
	UPROPERTY(BlueprintAssignable, Category="Switch")
	FOnBallSwitchActiveChanged OnActiveChanged;

protected:
	virtual void BeginPlay() override;

	// ===== エディタで設定する値 =====

	// Once: 一度押せば ON のまま / Keep: 押している間だけ ON
	UPROPERTY(EditAnywhere, Category="Switch")
	EBallSwitchMode Mode = EBallSwitchMode::Once;

	// Press: 箱（PressArea）の中に物理の物が入ると押される / Hit: 板（PlateMesh）に物理の物が当たると押される。
	// Hit のときは板に当たり判定が付く。壁に付けるときはアクターを回して、板を壁の面に合わせる
	UPROPERTY(EditAnywhere, Category="Switch")
	EBallSwitchTrigger Trigger = EBallSwitchTrigger::Press;

	// Hit のとき、この速さ (cm/s) 以上で当たったときだけ押される。0 ならそっと触れても押される
	UPROPERTY(EditAnywhere, Category="Switch", meta=(ClampMin="0.0", Units="cm/s", EditCondition="Trigger == EBallSwitchTrigger::Hit"))
	float MinHitSpeed = 0.f;

	// Hit で Keep のとき、当たってから押されたままにしておく秒数
	UPROPERTY(EditAnywhere, Category="Switch", meta=(ClampMin="0.0", Units="s", EditCondition="Trigger == EBallSwitchTrigger::Hit && Mode == EBallSwitchMode::Keep"))
	float HitKeepSeconds = 1.f;

	// 同じ名前を入れたスイッチ同士が1つのグループになり、全部押されると効果が出る。
	// None（空）なら単体のスイッチ。
	UPROPERTY(EditAnywhere, Category="Switch")
	FName GroupName = NAME_None;

	// この質量(kg)以上の物理アクターが乗ったときだけ押される。0 なら何でも押せる
	UPROPERTY(EditAnywhere, Category="Switch")
	float MinMassKg = 0.f;

	// 押されていない
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorReleased = FLinearColor::Red;

	// 押されているが、グループにまだ押されていないスイッチがある
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorWaitingGroup = FLinearColor::Yellow;

	// 効果が出ている（単体で押されている / グループ全員が押されている）
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorActive = FLinearColor::Green;

	// ===== コンポーネント =====

	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<USceneComponent> Root;

	// 見た目の板（当たり判定なし。色が変わる）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<UStaticMeshComponent> PlateMesh;

	// この箱の中に物理アクターが入ると押される（大きさはエディタで変えてよい）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<UBoxComponent> PressArea;

private:
	// 箱の中に、押せる物理アクターがいるか調べる
	bool CheckPressedNow() const;

	// Hit のとき、板に物が当たった
	UFUNCTION()
	void HandlePlateHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 押されたかどうかを変えて、グループに知らせる
	void SetPressed(bool bNewPressed);

	// Hit で最後に押された時刻
	float LastHitTime = -1000.f;

	// 自分の押下状態が変わったとき、グループ全員の状態を計算し直す
	void RefreshGroup();

	// グループ全体の結果を受け取って、色と通知を更新する
	void ApplyGroupState(bool bGroupAllPressed);

	void UpdateColor();

	bool bPressed = false;
	bool bActive = false;

	// 自分を含むグループのメンバー（単体なら自分だけ）
	TArray<TWeakObjectPtr<ABallSwitch>> GroupMembers;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlateMaterial;
};
