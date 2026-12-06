// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 床と4枚の壁（と天井）を数値から自動で組み立てる部屋。扉や通路の穴は Openings で指定する。
// アクターの位置 = 床の上面の中心。Room Size = 壁の外側の面までの大きさ（壁は Room Size の内側に立つ）なので、
// 隣の部屋と Room Size の間隔で並べるとぴったり接する。接する面の壁が2枚重なるときは、どちらか片方を消す。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallRoom.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ABallOpeningActor;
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

// 隣の部屋につなげるときの、向きの回し方（基準の部屋から見た回転）
UENUM(BlueprintType)
enum class ERoomLinkYaw : uint8
{
	Yaw0   UMETA(DisplayName="0°（基準の部屋と同じ向き）"),
	Yaw90  UMETA(DisplayName="90°"),
	Yaw180 UMETA(DisplayName="180°"),
	Yaw270 UMETA(DisplayName="270°"),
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

	// この穴に置く扉かレンガの壁（スポイトでレベル上の BP_BallDoor / BallBrickWall を選ぶ）。
	// 部屋が扉をこの穴の位置・向き・大きさ（幅・高さ・壁の厚さ）に自動で合わせる。
	// 扉のある穴は、穴の下の壁（床の厚さぶん）を作らない。沈みきった扉の上面がそこの床になる（レンガの壁は作る）。
	// 2部屋で共有する壁の扉は、穴を持っている方の部屋にだけ登録する
	UPROPERTY(EditInstanceOnly, Category="Opening")
	TObjectPtr<ABallOpeningActor> Door;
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

	// 穴の回転（度）。真上から見て、穴の中心を軸に回す。0 で今までどおり（辺が X・Y にそろう）。円の穴では意味がない。
	// 細長い穴を道の左右に少し斜めに置くと、進むほど道幅が細くなる
	UPROPERTY(EditAnywhere, Category="FloorHole", meta=(ClampMin="-180.0", ClampMax="180.0", Units="deg"))
	float Yaw = 0.f;
};

UCLASS(PrioritizeCategories=("Room"), HideCategories=(Rendering, Replication, Collision, HLOD, Input, LOD, Cooking, Physics, Networking, Navigation, Tags, Activation, "Actor Tick"))
class BALLCONTROLLER_API ABallRoom : public AActor
{
	GENERATED_BODY()

public:
	ABallRoom();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostActorCreated() override;
	virtual void PostLoad() override;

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

	// 部屋の大きさ (cm)。X = 赤い矢印方向、Y = 緑の矢印方向。壁の外側の面どうしの距離（部屋の内側は壁の厚さぶん小さい）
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

	// 「Set Checkpoint To Opening」で、壁の厚さの真ん中から部屋の内側へどれだけ入った位置にするか (cm)
	UPROPERTY(EditAnywhere, Category="Room|Checkpoint", meta=(EditCondition="bCheckpoint", ClampMin="0.0"))
	float CheckpointInset = 300.f;

	// ===== 生存範囲（ここから出たら死ぬ） =====
	// 部屋を覆う箱（水色）。鉄球が、どの BallRoom の生存範囲にも入っていないと死ぬ（判定は GameMode が行う）。
	// 隣の部屋の生存範囲とは重なってよい。部屋から横や下に飛び出して範囲を出ると、その瞬間に死ぬ

	// 生存範囲を、部屋の大きさ（壁の外側の面どうしの範囲）から横にどれだけ広げるか (cm)。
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

	// ===== 透明の壁（鉄球が壁を飛び越えて部屋の外へ出ないようにする） =====
	// [12/6 Claude] 壁の真上に、生存範囲（Safe Area）の上面まで届く、見えない壁を立てる。
	// Openings の穴のうち壁の上端まで抜けている穴（Use Height がオフ、または穴の上端が壁の上端以上）の真上には作らない。
	// Room|Parts で壁をオフにした面には作らない（連結で隣の部屋が境目の壁と穴を持つときは、隣の部屋の透明の壁に穴があく）。
	// 天井がある部屋では作らない。高さは「壁の上端 〜 壁の上端 + Safe Zone Top Margin」

	// オンなら透明の壁を作る
	UPROPERTY(EditAnywhere, Category="Room|InvisibleWall")
	bool bInvisibleWalls = false;

	// オンなら、透明の壁がカメラ（Spring Arm の当たり判定）も止める。オフならカメラはすり抜ける
	UPROPERTY(EditAnywhere, Category="Room|InvisibleWall", meta=(EditCondition="bInvisibleWalls"))
	bool bInvisibleWallBlocksCamera = false;

	// オンなら、エディタのビューポートで透明の壁を箱で表示する（確認用。ゲーム中はいつも見えない）
	UPROPERTY(EditAnywhere, Category="Room|InvisibleWall", meta=(EditCondition="bInvisibleWalls"))
	bool bShowInvisibleWallsInEditor = false;

	// ===== 隣の部屋とつなげる（エディタ上だけ。位置と向きを自動で決める） =====
	// Link To に部屋を入れると、この部屋はその部屋の Link Side の辺にぴったりくっつく。
	// 基準の部屋の大きさや位置を変えると、この部屋も自動で動く（この部屋につながる部屋も連鎖して動く）。
	// つないでいる間は、この部屋を手で動かしても元の位置に戻る。外すときは Link To を空にする

	// くっつく相手の部屋（スポイトでレベル上の BallRoom / BallSlopeRoom を選ぶ）。空ならつながない
	UPROPERTY(EditInstanceOnly, Category="Room|Link")
	TObjectPtr<ABallRoom> LinkTo;

	// 相手の部屋のどの辺にくっつくか（相手の部屋の矢印の向きで見る）
	UPROPERTY(EditInstanceOnly, Category="Room|Link", meta=(EditCondition="LinkTo != nullptr"))
	ERoomSide LinkSide = ERoomSide::PlusY;

	// 辺に沿って、部屋の中心どうしをどれだけずらすか (cm)。0 なら辺の真ん中にそろう。
	// （+X/-X の辺なら相手の Y 方向、+Y/-Y の辺なら相手の X 方向）
	UPROPERTY(EditInstanceOnly, Category="Room|Link", meta=(EditCondition="LinkTo != nullptr"))
	float LinkOffset = 0.f;

	// 相手の部屋の辺から、この部屋をどれだけ離すか (cm)。辺に直角な方向（相手の部屋から遠ざかる向き）に測る。
	// 0 ならぴったりくっつく。0 より大きいと、2つの部屋の壁の間にすき間ができる（すき間には床がないので、鉄球は落ちる）。
	// すき間があると壁は重ならないので、Link Hide My Wall がオンでもこの部屋の壁は消さない（自動で消していた壁は元に戻る）
	UPROPERTY(EditInstanceOnly, Category="Room|Link", meta=(EditCondition="LinkTo != nullptr", ClampMin="0.0", Units="cm"))
	float LinkGap = 0.f;

	// この部屋の向きを、相手の部屋からどれだけ回すか。坂の向きを変えたいときなどに使う
	UPROPERTY(EditInstanceOnly, Category="Room|Link", meta=(EditCondition="LinkTo != nullptr"))
	ERoomLinkYaw LinkYaw = ERoomLinkYaw::Yaw0;

	// オンなら、相手と重なる側のこの部屋の壁を自動で消す（Room|Parts のチェックが外れる）。Link Gap が 0 のときだけ消す。
	// Link Side や Link Yaw を変えて重なる側が変わったとき、Link To を空にしたとき、このオプションをオフにしたときは、
	// 自動で消した壁は自動で元に戻る。自分で Room|Parts のチェックを外した壁には手を付けない。
	// 境目の壁は相手の部屋のものになるので、境目の扉の穴（Openings）と扉は相手の部屋に登録する。
	// この部屋の壁を残したいときはオフにして、相手の部屋の Room|Parts で壁を消す
	UPROPERTY(EditInstanceOnly, Category="Room|Link", meta=(EditCondition="LinkTo != nullptr"))
	bool bLinkHideMyWall = true;

	// 連結がこの部屋の壁を自動で消している（消す前はオンだった）か、と消した面。元に戻すために保存する（表示しない）
	UPROPERTY()
	bool bLinkHidWall = false;

	// 部屋の寸法の仕様の版。0 = 壁が境界線の上に立つ古い仕様（読み込んだときに Room Size を +100 して 1 にする）、1 = 壁が Room Size の内側。
	// 新しく置いた部屋は PostActorCreated で 1 になる。古い保存データにはこの値がないので、既定値 0 で読み込まれる
	UPROPERTY()
	int32 RoomLayoutVersion = 0;

	// 読み込みで Room Size を直した（OnConstruction で保存が必要な印を付ける）
	bool bRoomLayoutMigrated = false;
	UPROPERTY()
	ERoomSide LinkHiddenSide = ERoomSide::PlusX;

	// ===== 見た目 =====

	UPROPERTY(EditAnywhere, Category="Room|Color")
	FLinearColor FloorColor = FLinearColor(0.35f, 0.35f, 0.35f);

	UPROPERTY(EditAnywhere, Category="Room|Color")
	FLinearColor WallColor = FLinearColor(0.6f, 0.6f, 0.6f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）。空なら色は付かない
	UPROPERTY(EditAnywhere, Category="Room|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	// [12/2 Claude] 部屋の床・壁に使うマテリアル。空でなく読み込めればこちらを使い、なければ BaseMaterial（BasicShapeMaterial）を使う。
	// 初期値は空（[12/3 Claude] 以前の初期値 /Game/Materials/M_BasicShape_Occlusion は存在せず、パッケージ時に警告が出ていたため外した。
	// カメラ透過を再開するときは、"Color" ベクトルパラメータを持つ透過用マテリアルをここに設定する）
	UPROPERTY(EditAnywhere, Category="Room|Color")
	TSoftObjectPtr<UMaterialInterface> RoomMaterial;

	// [12/2 Claude] 床・壁の色付けに使う元マテリアル（RoomMaterial を読めればそれ、なければ BaseMaterial）
	UMaterialInterface* GetRoomParentMaterial() const;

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

	// [12/6 Claude] 透明の壁（当たり判定だけ。見た目は Show Invisible Walls In Editor のときだけエディタに出る）
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> InvisibleWallBoxes;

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

	// [12/6 Claude] いま透明の壁を組み立て中か。AddWallPiece の追加先を、普通の壁ではなく透明の壁にする
	bool bBuildingInvisibleWall = false;

	// [12/6 Claude] 透明の壁のコンポーネントの当たり判定と表示を、今の設定に合わせる（坂の部屋の斜めの透明の壁にも使う）
	void SetupInvisibleWallComponent(UPrimitiveComponent* Comp) const;

	// 床の上面から、壁の下端までの深さ (cm)。床の縁を壁で覆うため
	virtual float GetWallBottomDepth() const { return FloorThickness; }

	// アクターの位置から見た、部屋の中心の位置 (cm)。坂の部屋は始点をアクターの位置にするためにずらす
	virtual FVector GetCenterOffset() const { return FVector::ZeroVector; }

	// 床の端を、その面の境界線からどれだけ内側で止めるか (cm)。壁があれば壁の厚さ（壁の内側の面）、なければ 0（境界線まで伸ばす）
	float GetFloorInset(ERoomSide Side) const;

	// 床の穴を真上から見た形（角丸の四角か円）の点の並び（反時計回り、穴の中心が原点、Yaw で回したあと）。
	// OutHalfSize は回す前の穴の半分の大きさ、OutRadius は角の丸の半径（崩れる床の部屋がタイルとの重なりを調べるのにも使う）
	TArray<FVector2D> MakeHolePolygon(const FRoomFloorHole& Hole, FVector2D& OutHalfSize, float& OutRadius) const;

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

	// Link To の部屋の辺にくっつくように、この部屋の位置と向きを決める（エディタ上だけ）
	void ApplyLink();

	// この部屋を Link To にしている部屋を、作り直して付いてこさせる（エディタ上だけ）
	void UpdateLinkedRooms();

	// 面に対応する壁のオン・オフ（bWallPlusX など）
	bool& WallFlag(ERoomSide Side);

	// 穴に登録された扉を、穴の位置・向き・大きさに合わせる（エディタ上だけ）
	void FitDoors();

	// 1面ぶんの壁を、穴を避けて箱に分けて追加する
	void BuildWall(ERoomSide Side);

	// [12/6 Claude] 1面ぶんの透明の壁を、壁の上端より上に、上まで抜けた穴を避けて追加する
	void BuildInvisibleWall(ERoomSide Side);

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
