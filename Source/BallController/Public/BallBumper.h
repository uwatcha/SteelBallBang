// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 当たった鉄球（物理で動くもの）を、中心から外向きに弾き飛ばす円柱のバンパー。
// 弾く速さはデータアセット（UMyPrimaryDataAsset の Gimmick|Bumper）で調整する。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallBumper.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMyPrimaryDataAsset;
class UProceduralMeshComponent;
class USoundBase;

// 見た目の質感（M_BumperLook のパラメータ）
USTRUCT(BlueprintType)
struct FBumperSurface
{
	GENERATED_BODY()

	// 金属っぽさ（0 = 塗装・プラスチック、1 = 金属）
	UPROPERTY(EditAnywhere, meta=(ClampMin="0.0", ClampMax="1.0"))
	float Metallic = 0.f;

	// ざらつき（0 = つるつるで映り込む、1 = ざらざら）
	UPROPERTY(EditAnywhere, meta=(ClampMin="0.0", ClampMax="1.0"))
	float Roughness = 0.45f;

	// ざらつきのムラの強さ
	UPROPERTY(EditAnywhere, meta=(ClampMin="0.0", ClampMax="1.0"))
	float RoughnessVariation = 0.25f;

	// 色のムラの強さ（0 でベタ塗り）
	UPROPERTY(EditAnywhere, meta=(ClampMin="0.0", ClampMax="1.0"))
	float ColorVariation = 0.12f;

	// 細い横筋（ヘアライン）の混ぜ具合。0 でまだらだけ、1 で筋だけ
	UPROPERTY(EditAnywhere, meta=(ClampMin="0.0", ClampMax="1.0"))
	float StreakAmount = 0.3f;

	FBumperSurface() = default;
	FBumperSurface(float InMetallic, float InRoughness, float InRoughnessVariation, float InColorVariation, float InStreakAmount)
		: Metallic(InMetallic), Roughness(InRoughness), RoughnessVariation(InRoughnessVariation), ColorVariation(InColorVariation), StreakAmount(InStreakAmount) {}
};

// 見た目のメッシュを組み立てるための頂点・三角形の入れ物（ProceduralMesh の 1 セクション分）
struct FBumperLookMesh
{
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;

	// 法線をなめらかにする向き
	enum class ESmooth : uint8 { None, AlongLoft, AroundRing };

	// 三角形を 1 枚足す（両面。法線 N は外向きを渡す）
	void AddTri(const FVector& A, const FVector& B, const FVector& C, const FVector& N) { AddTriN(A, B, C, N, N, N); }
	// 頂点ごとに法線を変える版（曲面をなめらかに見せる）
	void AddTriN(const FVector& A, const FVector& B, const FVector& C, const FVector& NA, const FVector& NB, const FVector& NC);
	// 四角形を 1 枚足す（P0→P1→P2→P3 の順に外周を回る）
	void AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& N);
	// 箱（Min〜Max）
	void AddBox(const FVector& Min, const FVector& Max);
	// 同じ点数の輪（閉じた多角形）を順につないだ立体。Centers は各輪の中心（法線を外向きにするのに使う）
	void AddLoft(const TArray<TArray<FVector>>& Rings, const TArray<FVector>& Centers, ESmooth Smooth, bool bCapStart, bool bCapEnd);
	// Z 軸まわりの円柱。上の縁を Bevel (cm) だけ 45度に面取りする
	void AddChamferCylinder(float R, float Z0, float Z1, float Bevel, int32 Segments, bool bBottomCap);
	// Z 軸まわりの扇形の帯（内半径 RIn〜外半径 ROut、角度 A0〜A1 度、高さ Z0〜Z1）。
	// 上の縁を Bevel (cm) 面取りし、両端は上から見て外側ほど EndCut (cm) 短くなるように斜めに切る
	void AddBand(float RIn, float ROut, float A0Deg, float A1Deg, float Z0, float Z1, float Bevel, float EndCut, int32 Segments);
	// +X を向いた板（Min〜Max）。+X の面の縁を Bevel (cm) 面取りする
	void AddChamferSlabX(const FVector& Min, const FVector& Max, float Bevel);
	// Z 軸まわりの円すい台（下の半径 R0、上の半径 R1）。中心は原点の真上
	void AddFrustum(float R0, float R1, float Z0, float Z1, int32 Segments, bool bTopCap, bool bBottomCap);
	// 高さ Z の水平な星形（上向き）。Points 個のとげ
	void AddStar(float ROuter, float RInner, int32 Points, float Z);
};

UCLASS(PrioritizeCategories=("Bumper"))
class BALLCONTROLLER_API ABallBumper : public AActor
{
	GENERATED_BODY()

public:
	ABallBumper();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	// 弾く速さなどを読むデータアセット（鉄球と同じ MyPrimaryDataAsset を入れる）
	UPROPERTY(EditAnywhere, Category="Bumper")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// チェックを入れると、このバンパーだけ弾く速さを下の値にする（外すとデータアセットの BumperBounceSpeed）
	UPROPERTY(EditAnywhere, Category="Bumper", meta=(InlineEditConditionToggle))
	bool bOverrideBounceSpeed = false;

	// このバンパーの弾く速さ (cm/s)
	UPROPERTY(EditAnywhere, Category="Bumper", meta=(EditCondition="bOverrideBounceSpeed", ClampMin="0.0", ForceUnits="cm/s"))
	float BounceSpeed = 1500.f;

	// 円柱の直径 (cm)
	UPROPERTY(EditAnywhere, Category="Bumper", meta=(ClampMin="1.0"))
	float Diameter = 200.f;

	// 円柱の高さ (cm)。アクターの位置 = 底面の中心
	UPROPERTY(EditAnywhere, Category="Bumper", meta=(ClampMin="1.0"))
	float Height = 100.f;

	// [Claude 12/6] 鉄球を弾いた瞬間に、当たった位置で鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Bumper|Sound")
	TObjectPtr<USoundBase> HitSound;

	UPROPERTY(EditAnywhere, Category="Bumper|Sound", meta=(ClampMin="0.0"))
	float HitSoundVolume = 1.f;

	// 本体の色（ピンクの部分）
	UPROPERTY(EditAnywhere, Category="Bumper|Color")
	FLinearColor Color = FLinearColor(1.f, 0.25f, 0.4f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）
	UPROPERTY(EditAnywhere, Category="Bumper|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(VisibleAnywhere, Category="Bumper")
	TObjectPtr<USceneComponent> Root;

	// ----- 見た目（当たり判定は Mesh のまま。見た目は LookMesh に作り、Mesh は隠す） -----

	// オンで、金属の跳ね返し機構つきの見た目にする。オフで以前の単色の円柱（板）
	UPROPERTY(EditAnywhere, Category="Bumper|Look")
	bool bUseLook = true;

	// 見た目のマテリアル（M_BumperLook。"Color" "Metallic" "Roughness" などのパラメータを持つ）。空なら BaseMaterial
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	TObjectPtr<UMaterialInterface> LookMaterial;

	// 金属の部分（弾く部分）の色。鉄色
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	FLinearColor MetalColor = FLinearColor(0.26f, 0.27f, 0.29f);

	// 土台（いちばん下の台）の色
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	FLinearColor BaseColor = FLinearColor(0.04f, 0.04f, 0.05f);

	// 上面の星形の模様の色（本体より明るいピンク）
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	FLinearColor AccentColor = FLinearColor(1.f, 0.65f, 0.75f);

	// 板のバンパーの面に入れる三角の模様の色（円柱のバンパーでは使わない）
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	FLinearColor PatternColor = FLinearColor(0.9f, 0.9f, 0.9f);

	// 金属の部分だけ別のマテリアルにしたいとき（空なら LookMaterial）
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook"))
	TObjectPtr<UMaterialInterface> MetalMaterial;

	// 質感（本体・金属・土台・模様）
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Surface", meta=(EditCondition="bUseLook"))
	FBumperSurface BodySurface = FBumperSurface(0.f, 0.35f, 0.2f, 0.1f, 0.15f);

	UPROPERTY(EditAnywhere, Category="Bumper|Look|Surface", meta=(EditCondition="bUseLook"))
	FBumperSurface MetalSurface = FBumperSurface(1.f, 0.38f, 0.3f, 0.15f, 0.7f);

	UPROPERTY(EditAnywhere, Category="Bumper|Look|Surface", meta=(EditCondition="bUseLook"))
	FBumperSurface BaseSurface = FBumperSurface(0.5f, 0.7f, 0.3f, 0.25f, 0.2f);

	UPROPERTY(EditAnywhere, Category="Bumper|Look|Surface", meta=(EditCondition="bUseLook"))
	FBumperSurface AccentSurface = FBumperSurface(0.f, 0.35f, 0.2f, 0.08f, 0.15f);

	// 金属の部分の縁を斜めに削る幅 (cm)
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float MetalBevel = 4.f;

	// 土台の高さ (cm)
	UPROPERTY(EditAnywhere, Category="Bumper|Look", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float BaseHeight = 12.f;

	// 側面の金属の帯の数（円柱のバンパー）
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="1", ClampMax="12"))
	int32 SideBandCount = 3;

	// 帯と帯のすき間の角度（度）。すき間から本体のピンクが見える
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="0.0", ClampMax="90.0", ForceUnits="deg"))
	float SideBandGapAngle = 30.f;

	// 帯の両端を、上から見て斜めに切る量 (cm)。外側ほど短くなる。帯の厚さと同じで 45度
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float SideBandEndCut = 18.f;

	// 帯の厚さ (cm)。外側の面は円柱の外周と同じ（当たり判定からはみ出さない）。本体はこの厚さぶん内側にある
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="1.0", ForceUnits="cm"))
	float SideBandThickness = 18.f;

	// 帯が上面より上に出る高さ (cm)。上から見ても金属の輪が見える
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float SideBandRaise = 6.f;

	// 中央の金属のふたの直径（バンパーの直径に対する割合）
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="0.05", ClampMax="0.9"))
	float CenterCapRatio = 0.4f;

	// 中央の金属のふたの高さ (cm)
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="0.0", ForceUnits="cm"))
	float CenterCapHeight = 10.f;

	// 上面の星形のとげの数
	UPROPERTY(EditAnywhere, Category="Bumper|Look|Cylinder", meta=(EditCondition="bUseLook", ClampMin="3", ClampMax="64"))
	int32 StarPoints = 16;

	UPROPERTY(VisibleAnywhere, Category="Bumper")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 見た目だけのメッシュ（当たり判定なし）
	UPROPERTY(VisibleAnywhere, Category="Bumper")
	TObjectPtr<UProceduralMeshComponent> LookMesh;

	// 見た目のセクション番号（色ごとに分ける）
	enum ELookSection : int32 { LookBody = 0, LookMetal = 1, LookBase = 2, LookAccent = 3, LookPattern = 4, LookSectionNum = 5 };

	// 見た目を作り直す（OnConstruction と BeginPlay から呼ぶ）
	void BuildLook();

	// 各セクションのメッシュを作る（子クラスで形を差し替える）
	virtual void BuildLookMeshes(TArray<FBumperLookMesh>& Sections) const;

	// 弾く速さ（個別の値があればそれ、なければデータアセットの値）
	float GetBounceSpeed() const;

	// メッシュの大きさ・位置を合わせる（子クラスで形を差し替える。OnConstruction から呼ぶ）
	virtual void UpdateMeshShape();

	// 弾いた後の速度を決める。false を返すと弾かない（子クラスで弾く向きを差し替える）
	virtual bool ComputeBounceVelocity(UPrimitiveComponent* OtherComp, const FHitResult& Hit, FVector& OutVelocity) const;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 最後に弾いた時刻（連続ヒット防止）
	float LastBounceTime = -1000.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MeshMaterial;

	// 見た目のセクションごとのマテリアル
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LookMaterials;
};
