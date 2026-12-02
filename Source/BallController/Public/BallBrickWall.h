// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）で突進したときだけ壊れるレンガの壁。部屋の穴（Openings）の Door 欄にも置ける。
// 壁より一回り大きい判定（BreakTrigger）に鉄球が触れた瞬間に、鉄球の SpeedBoosterComponent::CanBreakWall() を聞き、
// 突進中なら、ぶつかる前に壁の当たり判定を消す（鉄球は減速せずに突き抜ける）。壊れると小さい箱に分かれて飛び散り、数秒で消える。
// 突進の閾値（秒数・速さ）は鉄球側の DataAsset が持つ。一度壊れたら、鉄球が復活しても壊れたまま。

#pragma once

#include "CoreMinimal.h"
#include "BallOpeningActor.h"
#include "BallBrickWall.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class USpeedBoosterComponent;

UCLASS(PrioritizeCategories=("BrickWall"))
class BALLCONTROLLER_API ABallBrickWall : public ABallOpeningActor
{
	GENERATED_BODY()

public:
	ABallBrickWall();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void FitSize(float Width, float Height, float Thickness) override;

	// 壊れたか
	UFUNCTION(BlueprintPure, Category="BrickWall")
	bool IsBroken() const { return bBroken; }

	// 壊す（鉄球の向きは Direction。ゼロなら壁の厚さの向き）
	UFUNCTION(BlueprintCallable, Category="BrickWall")
	void Break(FVector Direction);

protected:
	virtual void BeginPlay() override;

	// 壊れたときに Blueprint で演出を足すためのイベント
	UFUNCTION(BlueprintImplementableEvent, Category="BrickWall")
	void OnBroken();

	// ===== 大きさ（部屋の穴に置くと、部屋が自動で合わせる） =====

	// 壁に沿った幅 (cm)（ローカル Y）
	UPROPERTY(EditAnywhere, Category="BrickWall", meta=(ClampMin="1.0", Units="cm"))
	float WallWidth = 500.f;

	// 高さ (cm)。足元（アクターの位置）から上に立つ
	UPROPERTY(EditAnywhere, Category="BrickWall", meta=(ClampMin="1.0", Units="cm"))
	float WallHeight = 300.f;

	// 厚さ (cm)（ローカル X）
	UPROPERTY(EditAnywhere, Category="BrickWall", meta=(ClampMin="1.0", Units="cm"))
	float WallThickness = 50.f;

	// 壊れるかを判定する範囲を、壁からどれだけ外に広げるか (cm)。
	// 鉄球が1フレームで進む距離より大きくする（3000 cm/s・60fps なら 50cm）。小さいと判定をすり抜けて壁に先に当たる
	UPROPERTY(EditAnywhere, Category="BrickWall", meta=(ClampMin="0.0", Units="cm"))
	float BreakTriggerMargin = 100.f;

	// ===== 壊れたとき =====

	// 壊れたときに鳴らす音
	UPROPERTY(EditAnywhere, Category="BrickWall|Break")
	TObjectPtr<USoundBase> BreakSound;

	// 飛び散るレンガ1個の大きさ (cm)。壁をこの大きさの箱に分ける（多すぎるときは自動で大きくする）
	UPROPERTY(EditAnywhere, Category="BrickWall|Break", meta=(ClampMin="10.0", Units="cm"))
	float BrickSize = 60.f;

	// レンガが飛び散る速さ (cm/s)。鉄球の進む向きに飛ぶ
	UPROPERTY(EditAnywhere, Category="BrickWall|Break", meta=(ClampMin="0.0"))
	float DebrisSpeed = 600.f;

	// 飛ぶ向きのばらつき (cm/s)。上下左右にランダムに足す
	UPROPERTY(EditAnywhere, Category="BrickWall|Break", meta=(ClampMin="0.0"))
	float DebrisSpread = 300.f;

	// レンガが消えるまでの秒数
	UPROPERTY(EditAnywhere, Category="BrickWall|Break", meta=(ClampMin="0.1", Units="s"))
	float DebrisLifetime = 3.f;

	// ===== 見た目 =====

	UPROPERTY(EditAnywhere, Category="BrickWall|Color")
	FLinearColor BrickColor = FLinearColor(0.6f, 0.2f, 0.1f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）
	UPROPERTY(EditAnywhere, Category="BrickWall|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	// ===== コンポーネント =====

	UPROPERTY(VisibleAnywhere, Category="BrickWall")
	TObjectPtr<USceneComponent> Root;

	// 壁の本体（当たり判定あり）
	UPROPERTY(VisibleAnywhere, Category="BrickWall")
	TObjectPtr<UStaticMeshComponent> WallMesh;

	// 壊れるかを判定する、一回り大きい範囲（鉄球とだけ重なる）
	UPROPERTY(VisibleAnywhere, Category="BrickWall")
	TObjectPtr<UBoxComponent> BreakTrigger;

private:
	UFUNCTION()
	void HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	// 判定の中にいる間に突進中になったとき（判定に入ったときはまだ突進中でなかった場合）
	UFUNCTION()
	void HandleRammingChanged(bool bIsRamming);

	// 判定をすり抜けて壁に直接ぶつかったとき（速くて1フレームで判定を越えた場合）
	UFUNCTION()
	void HandleWallHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	static USpeedBoosterComponent* FindBooster(AActor* Actor);
	void BreakBy(USpeedBoosterComponent* Booster, bool bRestoreVelocity);
	void StopWatching();

	void ApplySize();
	void ApplyColor();
	void SpawnDebris(const FVector& Direction);
	void DestroyDebris();

	bool bBroken = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BrickMaterial;

	// 飛び散っているレンガ
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Debris;

	FTimerHandle DebrisTimer;

	// 判定の中にいて、まだ突進中でない鉄球の SB（突進中になるのを待つ）
	TWeakObjectPtr<USpeedBoosterComponent> WatchedBooster;
};
