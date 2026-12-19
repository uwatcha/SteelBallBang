// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// スピードブースター（SB）の勢いを止めるダンパー（緩衝装置）。鉄球が当たると音を鳴らし、鉄球の速度を決まった速度に書き換える。
// 見た目は「前の板 ＋ 裏のシリンダー（外側にバネを巻く）＋ 後ろの台板」。正面から当たると板が奥へ沈み、バネのように揺れながら戻る。
// 書き換える速度（ReboundVelocity）はダンパーのローカル空間で指定する（X = 正面、Z = 上）。
// 裏から当たったときは X を反転して、当たった側へ返す。SB の押し続けた秒数もリセットするので、突進はいったん終わる。
// クラス名は配置済みのアクターを壊さないよう、以前の銅鑼（Gong）のまま。エディタでは「Ball Damper」と表示する。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallBumper.h" // FBumperSurface（質感の設定）
#include "BallGong.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USoundBase;

UCLASS(PrioritizeCategories=("Damper"), meta=(DisplayName="Ball Damper"))
class STEELBALLBANG_API ABallGong : public AActor
{
	GENERATED_BODY()

public:
	ABallGong();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostActorCreated() override;
	virtual void PostLoad() override;
	virtual void PostRegisterAllComponents() override;

protected:
	virtual void BeginPlay() override;

	// 当たったときに Blueprint で演出（エフェクトなど）を足すためのイベント
	UFUNCTION(BlueprintImplementableEvent, Category="Damper")
	void OnGongHit(AActor* HitActor);

	// ===== 形 =====

	// 板の横幅 (cm)（ローカル Y）。アクターの位置 = 板の下の辺の中央（床に立てる）。
	// 配置済みの値を引き継ぐため、変数名は以前の Diameter のまま
	UPROPERTY(EditAnywhere, Category="Damper", meta=(DisplayName="Plate Width", ClampMin="1.0", Units="cm"))
	float Diameter = 300.f;

	// 板の縦幅 (cm)（ローカル Z）
	UPROPERTY(EditAnywhere, Category="Damper", meta=(ClampMin="1.0", Units="cm"))
	float PlateHeight = 300.f;

	// ダンパー全体の奥行き (cm)（ローカル X。前の板の表〜後ろの台板の裏）。当たり判定の箱もこの奥行き。
	// 配置済みの値を引き継ぐため、変数名は以前の Thickness のまま
	UPROPERTY(EditAnywhere, Category="Damper", meta=(DisplayName="Depth", ClampMin="1.0", Units="cm"))
	float Thickness = 80.f;

	// ===== 当たったとき =====

	// 当たった鉄球の速度を、この速度に書き換える (cm/s)。ダンパーのローカル空間（X = 正面、Y = 右、Z = 上）。
	// 初期値は、正面へ少しだけ返して、少しだけ上に弾く
	UPROPERTY(EditAnywhere, Category="Damper|Hit", meta=(ForceUnits="cm/s"))
	FVector ReboundVelocity = FVector(200.f, 0.f, 300.f);

	// 裏から当たったときは ReboundVelocity の X を反転する（当たった側へ返す）
	UPROPERTY(EditAnywhere, Category="Damper|Hit")
	bool bMirrorOnBackHit = true;

	// 回転も止める（転がりの勢いで、また進み出さないようにする）
	UPROPERTY(EditAnywhere, Category="Damper|Hit")
	bool bStopSpin = true;

	// SB の押し続けた秒数をリセットして、突進をいったん終わらせる
	UPROPERTY(EditAnywhere, Category="Damper|Hit")
	bool bResetSpeedBooster = true;

	// 一度当たってから、次に反応するまでの秒数（連続ヒット防止）
	UPROPERTY(EditAnywhere, Category="Damper|Hit", meta=(ClampMin="0.0", Units="s"))
	float Cooldown = 0.2f;

	// 当たったときに鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Damper|Sound")
	TObjectPtr<USoundBase> HitSound;

	UPROPERTY(EditAnywhere, Category="Damper|Sound", meta=(ClampMin="0.0"))
	float HitSoundVolume = 1.f;

	// ===== 沈む動き =====

	// 当たったときに板が奥へ沈む深さ (cm)。板がシリンダーにぶつかる深さまでに抑える（実際の値は Effective Sink Depth）。
	// もっと深く沈ませたいときは Depth（奥行き）を大きくする
	UPROPERTY(EditAnywhere, Category="Damper|Motion", meta=(ClampMin="0.0", Units="cm"))
	float SinkDepth = 20.f;

	// 実際に沈む深さ (cm)（読み取り専用。Sink Depth を奥行きで抑えた値）
	UPROPERTY(VisibleAnywhere, Transient, Category="Damper|Motion", meta=(Units="cm"))
	float EffectiveSinkDepth = 0.f;

	// 沈みきるまでの秒数（短いほど「ドン」と受け止める感じ）
	UPROPERTY(EditAnywhere, Category="Damper|Motion", meta=(ClampMin="0.01", Units="s"))
	float SinkTime = 0.06f;

	// 戻るときの揺れの速さ（1 秒に何回行き来するか）。大きいほど硬いバネ
	UPROPERTY(EditAnywhere, Category="Damper|Motion", meta=(ClampMin="0.1"))
	float ReturnFrequency = 2.5f;

	// 戻るときの揺れの収まりやすさ。大きいほど揺れずにすっと戻る（目安: 3 でよく揺れる、10 でほぼ揺れない）
	UPROPERTY(EditAnywhere, Category="Damper|Motion", meta=(ClampMin="0.0"))
	float ReturnDamping = 6.f;

	// 裏から当たったときも板を沈ませる（オフなら正面から当たったときだけ）
	UPROPERTY(EditAnywhere, Category="Damper|Motion")
	bool bSinkOnBackHit = false;

	// ===== 見た目の寸法 =====

	// 前の板の厚さ (cm)
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1.0", Units="cm"))
	float PlateThickness = 14.f;

	// 後ろの台板の厚さ (cm)
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1.0", Units="cm"))
	float BackPlateThickness = 10.f;

	// 前の板の表の縁を斜めに削る幅 (cm)
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="0.0", Units="cm"))
	float PlateBevel = 4.f;

	// シリンダーの横の本数・縦の本数（2 × 2 で四隅に 4 本）
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1", ClampMax="4"))
	int32 DamperColumns = 2;

	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1", ClampMax="4"))
	int32 DamperRows = 2;

	// シリンダーを並べる広さ（板の大きさに対する割合）。1 でシリンダーの中心が板の端（バネが板からはみ出して見える）
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="0.0", ClampMax="1.0"))
	float DamperSpread = 0.75f;

	// シリンダー（外筒）の半径 (cm)
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1.0", Units="cm"))
	float DamperRadius = 16.f;

	// シリンダー（外筒）の長さ（板と台板のあいだの奥行きに対する割合）。残りが板の沈めるすき間
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="0.1", ClampMax="0.8"))
	float HousingLengthRatio = 0.5f;

	// バネの巻き数。巻きどうしがくっつく数は自動で減らす（実際の値は Effective Spring Coils）
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="1", ClampMax="20"))
	int32 SpringCoils = 5;

	// 実際の巻き数（読み取り専用）
	UPROPERTY(VisibleAnywhere, Transient, Category="Damper|Look")
	int32 EffectiveSpringCoils = 0;

	// バネの針金の太さ（半径, cm）。シリンダーの太さとは別に決める
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="0.5", Units="cm"))
	float SpringWireRadius = 3.f;

	// シリンダーの外面とバネの内側のすき間 (cm)。バネはシリンダーの外側に巻く
	UPROPERTY(EditAnywhere, Category="Damper|Look", meta=(ClampMin="0.0", Units="cm"))
	float SpringClearance = 3.f;

	// ===== 色 =====

	// 前の板の色
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	FLinearColor Color = FLinearColor(0.8f, 0.6f, 0.1f);

	// 後ろの台板の色
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	FLinearColor FrameColor = FLinearColor(0.05f, 0.05f, 0.06f);

	// シリンダー・ロッド・バネの色（金属）
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	FLinearColor MetalColor = FLinearColor(0.35f, 0.36f, 0.38f);

	// 見た目のマテリアル（M_BumperLook。"Color" "Metallic" "Roughness" を持つ）。空なら BaseMaterial
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	TObjectPtr<UMaterialInterface> LookMaterial;

	// 台板・シリンダーのマテリアル（そのまま貼る）。初期値は鉄球と同じ MI_teeaccoc。空なら FrameColor で塗る
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	TObjectPtr<UMaterialInterface> FrameMaterialOverride;

	// 前の板の質感（初期値はつやのあるプラスチック）
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	FBumperSurface PlateSurface = FBumperSurface(0.f, 0.22f, 0.05f, 0.03f, 0.f);

	// ロッド・バネの質感
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	FBumperSurface MetalSurface = FBumperSurface(1.f, 0.3f, 0.2f, 0.1f, 0.5f);

	// 予備のマテリアル（"Color" ベクトルパラメータを持つもの）
	UPROPERTY(EditAnywhere, Category="Damper|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(VisibleAnywhere, Category="Damper")
	TObjectPtr<USceneComponent> Root;

	// 当たり判定の箱（見えない。板が沈んでも動かない）
	UPROPERTY(VisibleAnywhere, Category="Damper")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// ----- 見た目のメッシュ（3つとも保存・コピーしない。毎回 BuildLook で作り直す） -----
	// メッシュの頂点データを保存やコピー（Ctrl+C / Ctrl+D）の文字データに含めると、数十 MB になり UE が固まるため

	// 動かない部分（後ろの台板・シリンダーの外筒）
	UPROPERTY(VisibleAnywhere, Transient, Category="Damper")
	TObjectPtr<UProceduralMeshComponent> FrameLook;

	// 沈む部分（前の板・ロッド）
	UPROPERTY(VisibleAnywhere, Transient, Category="Damper")
	TObjectPtr<UProceduralMeshComponent> PlateLook;

	// 縮むバネ（X 方向に縮める）
	UPROPERTY(VisibleAnywhere, Transient, Category="Damper")
	TObjectPtr<UProceduralMeshComponent> SpringLook;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 見た目のメッシュを作り直す（OnConstruction と BeginPlay から呼ぶ）
	void BuildLook();

	// 板の沈み量 Offset (cm) を見た目に反映する
	void ApplySink(float Offset);

	float LastHitTime = -1000.f;

	// 保存データの版。1 から縦幅（PlateHeight）がある。古いデータは 0 で読み込まれ、PostLoad で縦幅 = 横幅にする
	UPROPERTY()
	int32 DamperLayoutVersion = 0;

	// 沈む動きの経過秒数（負なら動いていない）
	float SinkElapsed = -1.f;
	// 今回の沈む深さ (cm)
	float CurrentSinkDepth = 0.f;

	// BuildLook で決めた寸法（ApplySink で使う）
	float PlateRestX = 0.f;       // 静止時の板の裏面の X
	float SpringRestLength = 1.f; // 静止時のバネの長さ（台板〜板の裏面）
	float MaxForwardOffset = 0.f; // 戻りすぎて前に出てよい量（ロッドが外筒から抜けない量）

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlateMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FrameMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MetalMaterialInst;
};
