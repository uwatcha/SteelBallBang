// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 床と4枚の壁（と天井）を数値から自動で組み立てる部屋。扉や通路の穴は Openings で指定する。
// アクターの位置 = 床の上面の中心。壁は部屋の境界線の上に立つ（厚さの半分ずつ内側と外側）ので、
// RoomSize の間隔で並べると隣の部屋と壁の位置がぴったり重なる。重なる壁はどちらか片方を消す。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallRoom.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ABallDoor;
class UDynamicMeshComponent;
class UDynamicMesh;
class UChildActorComponent;
class UBoxComponent;

// 壁の面（アクターのローカル座標で見た向き）
UENUM(BlueprintType)
enum class ERoomSide : uint8
{
	PlusX  UMETA(DisplayName="+X（赤い矢印の先）"),
	MinusX UMETA(DisplayName="-X（赤い矢印の逆）"),
	PlusY  UMETA(DisplayName="+Y（緑の矢印の先）"),
	MinusY UMETA(DisplayName="-Y（緑の矢印の逆）"),
};

// 壁にあける穴（扉・通路用）
USTRUCT(BlueprintType)
struct FRoomOpening
{
	GENERATED_BODY()

	// どの面の壁にあけるか
	UPROPERTY(EditAnywhere, Category="Opening")
	ERoomSide Side = ERoomSide::PlusX;

	// 穴の中心の位置 (cm)。部屋の中心から、壁に沿った方向にずらす量
	// （+X/-X の壁なら Y 方向、+Y/-Y の壁なら X 方向）
	UPROPERTY(EditAnywhere, Category="Opening")
	float Offset = 0.f;

	// 穴の幅 (cm)。「あ」の部屋の入口（テンプレートの円柱の直径 500）に合わせてある
	UPROPERTY(EditAnywhere, Category="Opening", meta=(ClampMin="0.0"))
	float Width = 500.f;

	// オンなら Height の高さまで穴をあける。オフなら壁の上端まで全部抜ける
	UPROPERTY(EditAnywhere, Category="Opening", meta=(InlineEditConditionToggle))
	bool bUseHeight = false;

	// 穴の高さ (cm)。左のチェックをオンにしたときだけ使う。扉 BP_BallDoor の高さは 300
	UPROPERTY(EditAnywhere, Category="Opening", meta=(ClampMin="0.0", EditCondition="bUseHeight"))
	float Height = 300.f;

	// 穴の下端の高さ (cm)。床の上面からの高さ。0 なら床から
	UPROPERTY(EditAnywhere, Category="Opening", meta=(ClampMin="0.0"))
	float Bottom = 0.f;

	// この穴に置く扉（スポイトでレベル上の BP_BallDoor を選ぶ）。
	// 部屋が扉をこの穴の位置・向き・大きさ（幅・高さ・壁の厚さ）に自動で合わせる。
	// 扉のある穴は、穴の下の壁（床の厚さぶん）を作らない。沈みきった扉の上面がそこの床になる。
	// 2部屋で共有する壁の扉は、穴を持っている方の部屋にだけ登録する
	UPROPERTY(EditInstanceOnly, Category="Opening")
	TObjectPtr<ABallDoor> Door;
};

// 床にあける角丸の四角い穴（鉄球が落ちる穴）
USTRUCT(BlueprintType)
struct FRoomFloorHole
{
	GENERATED_BODY()

	// 穴の中心の位置 (cm)。アクターの位置（ギズモの位置）から見た X, Y。
	// 平らな部屋では部屋の中心から、坂の部屋では始点から測る
	UPROPERTY(EditAnywhere, Category="FloorHole")
	FVector2D Position = FVector2D(0.f, 0.f);

	// 穴の大きさ (cm)。X = 赤い矢印方向、Y = 緑の矢印方向（真上から見た大きさ）
	UPROPERTY(EditAnywhere, Category="FloorHole")
	FVector2D Size = FVector2D(400.f, 400.f);

	// オンなら完全な円の穴にする。直径は Size の X（Y は X と同じ値に自動でそろう）。Corner Radius は使わない
	UPROPERTY(EditAnywhere, Category="FloorHole")
	bool bCircle = false;

	// 角の丸の半径 (cm)。0 で角ばった四角。短い辺の半分まで（それ以上は半分として扱う）。円のときは使わない
	UPROPERTY(EditAnywhere, Category="FloorHole", meta=(ClampMin="0.0", EditCondition="!bCircle"))
	float CornerRadius = 100.f;
};

UCLASS(PrioritizeCategories=("Room"), HideCategories=(Rendering, Replication, Collision, HLOD, Input, LOD, Cooking, Physics, Networking, Navigation, Tags, Activation, "Actor Tick"))
class BALLCONTROLLER_API ABallRoom : public AActor
{
	GENERATED_BODY()

public:
	ABallRoom();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;
	// エディタのビューポートでも Tick する（選んでいる坂の部屋の生存範囲を線で描くため）
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	// WorldLocation が、この部屋の生存範囲の中にあるか。GameMode が、どの部屋の中にもいなければ鉄球を死なせる
	bool IsInsideSafeZone(const FVector& WorldLocation) const;

	// この部屋の一番低い床の下面の高さ（ワールド座標の Z）。GameMode が、果てのない落下死の判定の高さを決めるのに使う
	float GetLowestFloorBottomWorldZ() const;

	// チェックポイントの位置と向きを、Checkpoint Opening Index 番目の穴（扉・通路）を通ったすぐ内側に合わせる
	UFUNCTION(CallInEditor, Category="Room|Checkpoint")
	void SetCheckpointToOpening();

	// 部屋の真ん中に、完全な円の床の穴を1つ追加する（直径は Default Hole Size の X）
	UFUNCTION(CallInEditor, Category="Room|FloorHoles")
	void AddCircleHole();

#if WITH_EDITOR
	// Floor Holes の＋で穴を増やしたとき、この部屋のデフォルト値（Default Hole …）を入れる
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void BeginPlay() override;

	// ===== 寸法（既定値が全部屋の標準。変えたい部屋だけ詳細パネルで上書きする） =====

	// 部屋の大きさ (cm)。X = 赤い矢印方向、Y = 緑の矢印方向。壁の中心線どうしの距離
	UPROPERTY(EditAnywhere, Category="Room|Size")
	FVector2D RoomSize = FVector2D(4000.f, 4000.f);

	// 壁の高さ (cm)。床の上面から測る
	UPROPERTY(EditAnywhere, Category="Room|Size", meta=(ClampMin="0.0"))
	float WallHeight = 400.f;

	// 壁の厚さ (cm)
	UPROPERTY(EditAnywhere, Category="Room|Size", meta=(ClampMin="1.0"))
	float WallThickness = 100.f;

	// 床の厚さ (cm)
	UPROPERTY(EditAnywhere, Category="Room|Size", meta=(ClampMin="1.0"))
	float FloorThickness = 50.f;

	// 天井の厚さ (cm)
	UPROPERTY(EditAnywhere, Category="Room|Size", meta=(ClampMin="1.0"))
	float CeilingThickness = 50.f;

	// ===== どこを作るか =====

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bFloor = true;

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bCeiling = false;

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bWallPlusX = true;

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bWallMinusX = true;

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bWallPlusY = true;

	UPROPERTY(EditAnywhere, Category="Room|Parts")
	bool bWallMinusY = true;

	// 壁の穴。＋ボタンで増やす
	UPROPERTY(EditAnywhere, Category="Room|Openings")
	TArray<FRoomOpening> Openings;

	// 床の穴。＋ボタンで増やす。1つでもあると、床を Geometry Script のブーリアン（差分）で作る
	UPROPERTY(EditAnywhere, Category="Room|FloorHoles")
	TArray<FRoomFloorHole> FloorHoles;

	// ＋で増やした床の穴の、最初の大きさ (cm)。円のときは X が直径
	UPROPERTY(EditAnywhere, Category="Room|FloorHoles")
	FVector2D DefaultHoleSize = FVector2D(400.f, 400.f);

	// ＋で増やした床の穴の、最初の角の丸の半径 (cm)
	UPROPERTY(EditAnywhere, Category="Room|FloorHoles", meta=(ClampMin="0.0"))
	float DefaultHoleCornerRadius = 100.f;

	// オンなら、＋で増やした床の穴を最初から完全な円にする
	UPROPERTY(EditAnywhere, Category="Room|FloorHoles")
	bool bDefaultHoleCircle = false;

	// 床の穴の、角の丸1つあたりの分割数。多いほどなめらか
	UPROPERTY(EditAnywhere, Category="Room|FloorHoles", meta=(ClampMin="1", ClampMax="32"))
	int32 HoleCornerSegments = 8;

	// ===== チェックポイント（死んだらここで復活。部屋に入るとここが今のチェックポイントになる） =====

	// オンなら、この部屋にチェックポイント（BallCheckpoint）を置く
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint")
	bool bCheckpoint = true;

	// 部屋の名前（A, B, C …）。チェックポイントの Player Start Tag になり、Shift + このキーでワープできる
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint"))
	FName RoomTag;

	// チェックポイントの位置 (cm)。部屋の中心から見た X, Y（坂の部屋でも、始点ではなく部屋の中心から測る）。
	// 0, 0 なら部屋の真ん中。Set Checkpoint To Opening のボタンで穴の位置に合わせられる
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint"))
	FVector2D CheckpointPosition = FVector2D(0.f, 0.f);

	// チェックポイントの、床の上面からの高さ (cm)。鉄球はこの高さに出てくる
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint"))
	float CheckpointHeight = 100.f;

	// チェックポイントの向き (度)。復活したときにカメラが向く方向。0 = 赤い矢印の方向
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint"))
	float CheckpointYaw = 0.f;

	// 「Set Checkpoint To Opening」で使う穴の番号（Openings の何番目か。0 から数える）
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint", ClampMin="0"))
	int32 CheckpointOpeningIndex = 0;

	// 「Set Checkpoint To Opening」で、壁の中心線から部屋の内側へどれだけ入った位置にするか (cm)
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint", ClampMin="0.0"))
	float CheckpointInset = 300.f;

	// ===== 生存範囲（ここから出たら死ぬ） =====
	// 部屋を覆う箱（水色）。鉄球が、どの BallRoom の生存範囲にも入っていないと死ぬ（判定は GameMode が行う）。
	// 隣の部屋の生存範囲とは重なってよい。部屋から横や下に飛び出して範囲を出ると、その瞬間に死ぬ

	// 生存範囲を、部屋の大きさ（壁の中心線どうしの範囲）から横にどれだけ広げるか (cm)。
	// 隣の部屋との間にすき間があると、扉を通るときにどちらの範囲にも入らず死ぬので、すき間より大きくしておく
	// （今のレベルは隣の部屋の壁と 50cm 離れているので、初期値 100）
	UPROPERTY(EditAnywhere, Category="Room|SafeZone", meta=(ClampMin="0.0"))
	float SafeZoneMargin = 100.f;

	// 生存範囲の下面を、床の下面からどれだけ下にするか (cm)。床の穴から落ちてから死ぬまでの深さ。
	// 坂の部屋では、鉄球の真下の床から測るので、下面も坂に沿って斜めになる
	UPROPERTY(EditAnywhere, Category="Room|SafeZone", meta=(ClampMin="0.0"))
	float SafeZoneDepth = 1000.f;

	// 生存範囲の上面を、壁の上端からどれだけ上にするか (cm)。バンパーで跳ねても死なないように。坂の部屋では上面も坂に沿う
	UPROPERTY(EditAnywhere, Category="Room|SafeZone", meta=(ClampMin="0.0"))
	float SafeZoneTopMargin = 1000.f;

	// ===== 見た目 =====

	UPROPERTY(EditAnywhere, Category="Room|Color")
	FLinearColor FloorColor = FLinearColor(0.35f, 0.35f, 0.35f);

	UPROPERTY(EditAnywhere, Category="Room|Color")
	FLinearColor WallColor = FLinearColor(0.6f, 0.6f, 0.6f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）。空なら色は付かない
	UPROPERTY(EditAnywhere, Category="Room|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	// ===== コンポーネント =====

	// コンポーネントは数値から自動で作るので、詳細パネルには出さない
	// （出すと、コンポーネントの位置・メッシュ・コリジョンなどの項目が大量に並んで Room が下に埋もれる）
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	// 床と天井
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FloorBoxes;

	// 壁
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> WallBoxes;

	// 床の穴があるときの床（穴をくり抜いたメッシュ）
	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> FloorMesh;

	// 部屋のチェックポイント（BallCheckpoint を子アクターとして持つ）
	UPROPERTY()
	TObjectPtr<UChildActorComponent> CheckpointActor;

	// 生存範囲の表示（当たり判定はなく、ゲーム中は見えない。判定は GameMode が IsInsideSafeZone で計算する）
	UPROPERTY()
	TObjectPtr<UBoxComponent> SafeArea;

	// 床の板を1枚追加する（ローカル座標）。床の穴があるときは FloorMesh に、ないときは FloorBoxes に入る。
	// BuildFloor の中では AddBox ではなくこちらを使う
	void AddFloorBox(const FVector& Center, const FVector& Size, const FQuat& Rotation = FQuat::Identity);

	// 床を作る。坂などの子クラスはここを差し替える（壁・穴・扉の処理はそのまま使える）
	virtual void BuildFloor();

	// 天井を作る。坂の部屋などは差し替える
	virtual void BuildCeiling();

	// ===== 子クラス（坂の部屋 BallSlopeRoom など）用のフック。平らな部屋では全部 0 =====

	// 部屋の中心から X 方向に LocalX の位置での、床の上面の高さ (cm)。
	// 壁・穴・扉の高さは、この高さを基準にする
	virtual float GetFloorZ(float LocalX) const { return 0.f; }

	// 壁の1ピース（穴で区切られた区間 U0〜U1、高さ ZFrom〜ZTo）を追加する。高さはその場所の床の上面から。
	// bAlongX = X 方向に伸びる壁（±Y の面）、Normal = 壁の中心線の位置。坂の部屋は斜めの形に差し替える
	virtual void AddWallPiece(bool bAlongX, float Normal, float U0, float U1, float ZFrom, float ZTo);

	// 床の上面から、壁の下端までの深さ (cm)。床の縁を壁で覆うため
	virtual float GetWallBottomDepth() const { return FloorThickness; }

	// アクターの位置から見た、部屋の中心の位置 (cm)。坂の部屋は始点をアクターの位置にするためにずらす
	virtual FVector GetCenterOffset() const { return FVector::ZeroVector; }

	// 中心とサイズ (cm) と向きを指定して箱を1つ追加する（ローカル座標）
	static void AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, const FQuat& Rotation = FQuat::Identity);

private:
	void Rebuild();

	// チェックポイントを置く・消す、位置・名前・部屋の範囲を合わせる
	void ApplyCheckpoint();

	// 生存範囲の表示を合わせる
	void ApplySafeArea();

	// 生存範囲を全部含む箱（部屋の中心を原点にしたローカル座標の中心と、半分の大きさ）。表示用
	void GetSafeZoneBox(FVector& OutCenter, FVector& OutHalfExtent) const;

	// 部屋の中心から X 方向に LocalX の位置での、生存範囲の下面と上面の高さ（部屋の中心を原点にしたローカル座標）
	void GetSafeZoneZRange(float LocalX, float& OutBottom, float& OutTop) const;

	// 床が斜めか（坂の部屋）。斜めなら水色の箱を消し、選んだときに線で描く
	bool IsFloorSloped() const;

	// 部屋の床の一番低い高さと高い高さ（部屋の中心を原点にしたローカル座標）
	void GetFloorZRange(float& OutMin, float& OutMax) const;

	// 穴に登録された扉を、穴の位置・向き・大きさに合わせる（エディタ上だけ）
	void FitDoors();

	// 1面ぶんの壁を、穴を避けて箱に分けて追加する
	void BuildWall(ERoomSide Side);

	// FloorMesh から床の穴をくり抜く
	void CutFloorHoles();

	// この部屋のデフォルト値で作った床の穴（位置は部屋の真ん中）
	FRoomFloorHole MakeDefaultHole() const;

	// 今の Rebuild で、床を FloorMesh に作っているか
	bool bFloorToMesh = false;

	// 穴の形を作る作業用のメッシュ
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMesh> HoleToolMesh;

	void ApplyColor(UInstancedStaticMeshComponent* ISM, const FLinearColor& Color, TObjectPtr<UMaterialInstanceDynamic>& MID);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FloorMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WallMaterial;
};
