// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）の勢いを止める銅鑼。鉄球が当たると音を鳴らし、鉄球の速度を決まった速度に書き換える。
// 書き換える速度（ReboundVelocity）は銅鑼のローカル空間で指定する（X = 銅鑼の正面、Z = 上）。
// 裏から当たったときは X を反転して、当たった側へ返す。SB の押し続けた秒数もリセットするので、突進はいったん終わる。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallGong.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;

UCLASS(PrioritizeCategories=("Gong"))
class BALLCONTROLLER_API ABallGong : public AActor
{
	GENERATED_BODY()

public:
	ABallGong();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	// 鳴ったときに Blueprint で演出（エフェクトなど）を足すためのイベント
	UFUNCTION(BlueprintImplementableEvent, Category="Gong")
	void OnGongHit(AActor* HitActor);

	// ===== 形 =====

	// 銅鑼（円盤）の直径 (cm)。アクターの位置 = 円盤の真下（床に立てる）
	UPROPERTY(EditAnywhere, Category="Gong", meta=(ClampMin="1.0", Units="cm"))
	float Diameter = 300.f;

	// 円盤の厚さ (cm)（ローカル X）
	UPROPERTY(EditAnywhere, Category="Gong", meta=(ClampMin="1.0", Units="cm"))
	float Thickness = 30.f;

	// ===== 当たったとき =====

	// 当たった鉄球の速度を、この速度に書き換える (cm/s)。銅鑼のローカル空間（X = 正面、Y = 右、Z = 上）。
	// 初期値は、正面へ少しだけ返して、少しだけ上に弾く
	UPROPERTY(EditAnywhere, Category="Gong|Hit", meta=(ForceUnits="cm/s"))
	FVector ReboundVelocity = FVector(200.f, 0.f, 300.f);

	// 裏から当たったときは ReboundVelocity の X を反転する（当たった側へ返す）
	UPROPERTY(EditAnywhere, Category="Gong|Hit")
	bool bMirrorOnBackHit = true;

	// 回転も止める（転がりの勢いで、また進み出さないようにする）
	UPROPERTY(EditAnywhere, Category="Gong|Hit")
	bool bStopSpin = true;

	// SB の押し続けた秒数をリセットして、突進をいったん終わらせる
	UPROPERTY(EditAnywhere, Category="Gong|Hit")
	bool bResetSpeedBooster = true;

	// 一度鳴ってから、次に反応するまでの秒数（連続ヒット防止）
	UPROPERTY(EditAnywhere, Category="Gong|Hit", meta=(ClampMin="0.0", Units="s"))
	float Cooldown = 0.2f;

	// 当たったときに鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Gong|Sound")
	TObjectPtr<USoundBase> HitSound;

	UPROPERTY(EditAnywhere, Category="Gong|Sound", meta=(ClampMin="0.0"))
	float HitSoundVolume = 1.f;

	// ===== 色 =====

	UPROPERTY(EditAnywhere, Category="Gong|Color")
	FLinearColor Color = FLinearColor(0.8f, 0.6f, 0.1f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）
	UPROPERTY(EditAnywhere, Category="Gong|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(VisibleAnywhere, Category="Gong")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Gong")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	float LastHitTime = -1000.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MeshMaterial;
};
