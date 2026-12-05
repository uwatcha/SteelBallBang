// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 能力（マグネティックフォース・スピードブースター・ベクトルシフターなど）の共通の親クラス。鉄球の BP に付ける。
// 取得済みかの確認、キーを押した・離したの受け取り、ほかの能力を探す処理をまとめている。
// 入力は UE の標準どおり、鉄球（Pawn）の SetupPlayerInputComponent から BindAbilityInput で登録される。
// 新しい能力は、この子クラスを作り、コンストラクタで AbilityType を決めて、OnAbilityStarted / OnAbilityCompleted を書くだけでよい。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BallAbilitySubsystem.h"
#include "BallAbilityComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class APlayerController;

UCLASS(Abstract, ClassGroup=(Ability))
class BALLCONTROLLER_API UBallAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBallAbilityComponent();

	// 今この能力を使えるか（取得アイテムで手に入れたか、bUsableWithoutPickup がオン）
	UFUNCTION(BlueprintPure, Category="Ability")
	bool IsAbilityUsable() const;

	// 発動中か（キーを押している間 true）
	UFUNCTION(BlueprintPure, Category="Ability")
	bool IsAbilityActive() const { return bIsActive; }

	EBallAbility GetAbilityType() const { return AbilityType; }

	// 発動に使う Input Action（画面左下のキー表示 BallAbilityHUDComponent が、割り当てられたキーを調べるのに使う）
	const UInputAction* GetInputAction() const { return IA_Ability; }

	// 鉄球の SetupPlayerInputComponent から呼ぶ。IA を登録し、IMC をプレイヤーに追加する
	void BindAbilityInput(UEnhancedInputComponent* EIC, APlayerController* PC);

	// Owner に付いている、種類が Type の能力を返す（能力どうしを組み合わせるときに使う）。なければ nullptr
	static UBallAbilityComponent* FindAbility(const AActor* Owner, EBallAbility Type);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// キーを押したとき（使えるときだけ呼ばれる）
	virtual void OnAbilityStarted() {}
	// キーを離したとき（発動中だったときだけ呼ばれる）
	virtual void OnAbilityCompleted() {}

	// この能力の種類。子クラスのコンストラクタで決める
	UPROPERTY(VisibleAnywhere, Category="Ability")
	EBallAbility AbilityType = EBallAbility::MagneticForce;

	// オン: 取得アイテムがなくても最初から使える（テスト用）。オフ: 取得アイテムに触れるまで使えない
	UPROPERTY(EditAnywhere, Category="Ability")
	bool bUsableWithoutPickup = false;

	// 発動する Input Action（値の型: Digital (bool)）。押している間だけ発動する
	UPROPERTY(EditAnywhere, Category="Ability|Input")
	TObjectPtr<UInputAction> IA_Ability;

	// IA_Ability にキーを割り当てた Input Mapping Context（能力どうしで同じものを使ってよい）
	UPROPERTY(EditAnywhere, Category="Ability|Input")
	TObjectPtr<UInputMappingContext> IMC_Ability;

	// IMC_Ability の優先度（IMC_Debug は 0）
	UPROPERTY(EditAnywhere, Category="Ability|Input")
	int32 IMCPriority = 1;

	bool bIsActive = false;

private:
	void HandleStarted();
	void HandleCompleted();

	// IMC を追加したプレイヤー（EndPlay で外すため）
	TWeakObjectPtr<APlayerController> MappedController;
};
