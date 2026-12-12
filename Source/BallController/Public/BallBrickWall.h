// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）で突進したときだけ壊れるレンガの壁。部屋の穴（Openings）の Door 欄にも置ける。
// 壁の Object Type は衝突チャンネル Breakable（BallCollision.h）。突進中の鉄球は Breakable を Overlap にする（SpeedBoosterComponent）ので、
// 物理で跳ね返らずに壁に重なり、実際に触れた瞬間に壊れる（鉄球は減速せずに突き抜ける）。突進中でなければ普通の壁として Block する。
// 壊れると小さい箱に分かれて飛び散り、数秒で消える。
// 突進の閾値（秒数・速さ）は鉄球側の DataAsset が持つ。一度壊れたら、鉄球が復活しても壊れたまま。

#pragma once

#include "CoreMinimal.h"
#include "BallOpeningActor.h"
#include "BallSaveable.h" // [Claude 12/12]
#include "BallBrickWall.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class USpeedBoosterComponent;

UCLASS(PrioritizeCategories=("BrickWall"))
class BALLCONTROLLER_API ABallBrickWall : public ABallOpeningActor, public IBallSaveable
{
	GENERATED_BODY()

public:
	ABallBrickWall();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void FitSize(float Width, float Height, float Thickness) override;

	// 壊れたか
	UFUNCTION(BlueprintPure, Category="BrickWall")
	bool IsBroken() const { return bBroken; }

	// [Claude 12/12] セーブ: 壊れたか。復元では演出なしで壊れた状態にする
	virtual bool BallSave(FBallSavedActor& Out) const override { Out.bFlag = bBroken; return true; }
	virtual void BallLoad(const FBallSavedActor& In) override;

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

	// 壁の本体（Object Type は Breakable。突進中の鉄球とだけ重なり、それ以外は Block）
	UPROPERTY(VisibleAnywhere, Category="BrickWall")
	TObjectPtr<UStaticMeshComponent> WallMesh;

private:
	// 突進中の鉄球が壁に重なったとき（＝実際に触れたとき）に壊す
	UFUNCTION()
	void HandleWallOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	// 念のため: 突進中なのに Block されてぶつかったとき（すり抜けの切り替えが間に合わなかった場合）
	UFUNCTION()
	void HandleWallHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	static USpeedBoosterComponent* FindBooster(AActor* Actor);
	void BreakBy(USpeedBoosterComponent* Booster, bool bRestoreVelocity);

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
};
