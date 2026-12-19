// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// MF で吸い付く金属レール（12/6）。道筋は Spline で描き、見た目の管は ProceduralMesh で作る。
// MF を押している間に、球がレールの中心から CaptureRadius 以内に入ると吸い付く。
// 吸い付いている間は、球の速度をレールの向きだけに揃え、吸い付く位置（Twist カーブで決める、上・下・横）へ寄せる。
// 球の重力のうちレールに沿う分は残すので、ループの上りでは遅くなる。SB を押すとレールに沿って加速する（SB の DataAsset の値を使う）。
// MF を離すか、レールの端を過ぎると離れ、その勢いのまま飛ぶ（[12/6] 吸い付く側の近くで離したら、MF なしで乗っている状態に移る）。レールの周りには MF と同じ雷を描く。
// MF・SB・Pawn のコードは変えず、このアクターが毎フレーム球の速度を書き換える。
// [12/6] 見た目は2本の鉄パイプ（bTwinPipes。球が2本の間に乗って見える）。物理の当たり判定は使わず、乗っている球は見えない床を計算で支える。
// [12/6] MF がなくても、近づくとレールの上に寄せて乗せ（bAutoRide）、あとは見えない床（レールに沿った面）の上を転がる。
//        乗っている間の補正は横向きだけ（横の勢いを 0 にし、管の真上へ戻す）。上下には吸い付かないので、レールの下側では落ちる（宙返りは速ければ回れる）。
//        bAllowMagnetCling のレールでは、MF を押している間は下になっても離れない。
// [12/6] レールの周り（SafeZoneRadius 以内）と吸い付いている間は生存範囲（GameMode が IsInsideSafeZone で使う）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Curves/CurveFloat.h"
#include "BallMagnetRail.generated.h"

class USplineComponent;
class UBallSparkComponent; // [12/19]
class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMyPrimaryDataAsset;
class ASteelBallPawn;

// [12/6] つないだ相手のレールの、どちらの端につなぐか
UENUM()
enum class ERailEnd : uint8
{
	Start UMETA(DisplayName="始点"),
	End UMETA(DisplayName="終点"),
};

// [12/6] レールの形を部品の並びで作るときの、部品の種類
UENUM()
enum class ERailPathSegmentType : uint8
{
	Straight UMETA(DisplayName="直線"),
	Turn UMETA(DisplayName="カーブ"),
};

// [12/6] カーブの曲がる向き（進む向きから見て）
UENUM()
enum class ERailTurnDirection : uint8
{
	Left UMETA(DisplayName="左"),
	Right UMETA(DisplayName="右"),
	Up UMETA(DisplayName="上（宙返り）"),
	Down UMETA(DisplayName="下"),
};

// [12/6] レールの形の部品1つ。前の部品の終わりの位置・向きから続けて作る。
// 使わない項目は灰色になるだけで隠さない（配列の中の構造体で EditConditionHides を使うと、Type を変えたあと詳細パネルが落ちることがあったため）
USTRUCT(BlueprintType)
struct FRailPathSegment
{
	GENERATED_BODY()

	// 直線かカーブか
	UPROPERTY(EditAnywhere, Category="Path")
	ERailPathSegmentType Type = ERailPathSegmentType::Straight;

	// 直線の長さ (cm)
	UPROPERTY(EditAnywhere, Category="Path", meta=(ClampMin="1.0", EditCondition="Type==ERailPathSegmentType::Straight"))
	float Length = 1000.f;

	// 曲がる向き。左・右は水平のカーブ、上は宙返りの向き（上へ反る）、下は下へ曲がる
	UPROPERTY(EditAnywhere, Category="Path", meta=(EditCondition="Type==ERailPathSegmentType::Turn"))
	ERailTurnDirection Direction = ERailTurnDirection::Right;

	// 曲がる角度（度）。90 = 直角、180 = U ターン、360 = 1回転、720 = 2回転
	UPROPERTY(EditAnywhere, Category="Path", meta=(ClampMin="1.0", ClampMax="1440.0", EditCondition="Type==ERailPathSegmentType::Turn"))
	float Angle = 90.f;

	// カーブの半径 (cm)。レールの中心線の半径
	UPROPERTY(EditAnywhere, Category="Path", meta=(ClampMin="1.0", EditCondition="Type==ERailPathSegmentType::Turn"))
	float Radius = 1000.f;

	// 360 度回るごとに、回る軸の向きへずらす長さ (cm)。左・右なら上下（+ が上。らせん階段のように上る）、
	// 上・下なら左右（+ が右。宙返りの入口と出口が重ならないように横へずらす）。ずれはカーブの初めと終わりでなめらかに 0 になる
	UPROPERTY(EditAnywhere, Category="Path", meta=(EditCondition="Type==ERailPathSegmentType::Turn"))
	float Pitch = 0.f;

	// [12/6] 傾斜（度）。進む向きを上下に傾ける角度で、+ が上り、- が下り（宙返り・下のカーブをしていなければ、水平からの角度）。
	// 直線: この角度の坂になる（Length は坂に沿った長さ）。左・右のカーブ: この角度で一定に上る・下るらせんになる。
	// 上・下のカーブ: カーブ全体をこの角度だけ起こす（坂の途中の宙返り）。
	// 前後の部品と同じ値なら、つなぎ目で折れない。Segments に部品を足すと、一つ前の部品の値が入る
	UPROPERTY(EditAnywhere, Category="Path", meta=(ClampMin="-80.0", ClampMax="80.0", UIMin="-80.0", UIMax="80.0"))
	float Slope = 0.f;
};

UCLASS(PrioritizeCategories=("Rail"))
class STEELBALLBANG_API ABallMagnetRail : public AActor
{
	GENERATED_BODY()

public:
	ABallMagnetRail();

	virtual void OnConstruction(const FTransform& Transform) override;
#if WITH_EDITOR
	// [12/6] Segments に部品を足したとき、一つ前の部品の Slope を引き継ぐ
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void Tick(float DeltaTime) override;

	// 球が今このレールに MF で吸い付いているか
	UFUNCTION(BlueprintPure, Category="Rail")
	bool IsBallClinging() const { return State == ERailState::Magnet; }

	// [12/6] 球が今このレールに MF なしで乗っているか（寄せている途中も含む）
	UFUNCTION(BlueprintPure, Category="Rail")
	bool IsBallRiding() const { return State == ERailState::Assist || State == ERailState::Riding; }

	// [12/6] WorldLocation が、このレールの生存範囲（レールの中心から SafeZoneRadius 以内）にあるか。
	// GameMode が、部屋の生存範囲と同じように使う（どの部屋にもレールにも入っていなければ死ぬ）
	bool IsInsideSafeZone(const FVector& WorldLocation) const;

	// エディタのビューポートでも Tick する（選んでいるレールの生存範囲を線で描くため）
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

protected:
	virtual void BeginPlay() override;
	virtual void PostRegisterAllComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// レールの道筋。点を足して（Alt + ドラッグ）曲げる。ループも作れる
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rail")
	TObjectPtr<USplineComponent> Spline;

	// レールの管の見た目（OnConstruction で作り直す）。
	// [Claude 12/19] 頂点データが 100MB 規模になるので、保存もコピーもしない（Transient・RF_TextExportTransient）。読み込み後は PostRegisterAllComponents で作る
	UPROPERTY(VisibleAnywhere, Transient, BlueprintReadOnly, Category="Rail")
	TObjectPtr<UProceduralMeshComponent> RailMesh;

	// ===== 見た目 =====

	// 管の半径 (cm)。[12/6] 2本のパイプのときは、見えない当たり判定の管の半径（球は大きいので細くてよい）
	UPROPERTY(EditAnywhere, Category="Rail", meta=(ClampMin="1.0"))
	float RailRadius = 15.f;

	// [12/6] オン（初期値）: 見た目を2本の鉄パイプにする（球は2本の間の溝に乗る）。オフ: 太い管1本。
	// 当たり判定（bRailCollision）は、どちらでも RailRadius の管1本（2本のパイプのときは見えない管）
	UPROPERTY(EditAnywhere, Category="Rail")
	bool bTwinPipes = true;

	// 2本のパイプの中心どうしの間隔 (cm)。パイプは吸い付く側（TwistCurve）と直角に並ぶので、ねじれと一緒に回る
	UPROPERTY(EditAnywhere, Category="Rail", meta=(ClampMin="0.0", EditCondition="bTwinPipes"))
	float PipeSpacing = 40.f;

	// パイプ1本の半径 (cm)
	UPROPERTY(EditAnywhere, Category="Rail", meta=(ClampMin="0.5", EditCondition="bTwinPipes"))
	float PipeRadius = 4.f;

	// 管の断面の角の数（多いほど丸い）
	UPROPERTY(EditAnywhere, Category="Rail", meta=(ClampMin="3", ClampMax="64"))
	int32 RailSides = 8; // [Claude 12/15] 軽量化のため 12 から 8 に

	// 管のマテリアル（空ならエンジンの BasicShapeMaterial）
	UPROPERTY(EditAnywhere, Category="Rail")
	TObjectPtr<UMaterialInterface> RailMaterial;

	// オン（初期値）: レールを接地の判定（Visibility）に反応させる（RailRadius の見えない管1本）。乗っている間も鉄球の操作の力が効くように。
	// [12/6] 物理の当たり判定としては使わない（球も物もすり抜ける。乗っている球は、コードが見えない床として支える）
	UPROPERTY(EditAnywhere, Category="Rail")
	bool bRailCollision = true;

	// レールの向き（吸い付く位置の基準）や管の形を計算する間隔 (cm)。小さいほどなめらか
	UPROPERTY(EditAnywhere, Category="Rail", AdvancedDisplay, meta=(ClampMin="2.0"))
	float SampleSpacing = 20.f;

	// [Claude 12/15] 軽量化: 管のメッシュ（見た目・当たり判定）の輪の間隔 (cm)。SampleSpacing より粗くてよい（吸い付きの計算は SampleSpacing のまま）。定数（エディタの値は使わない）
	static constexpr float MeshSpacing = 60.f;

	// [Claude 12/15] 軽量化: 見えない当たり判定の管の断面の角の数（接地の判定にだけ使うので少なくてよい）。定数
	static constexpr int32 CollisionSides = 6;

	// ===== 吸い付き =====

	// [12/6] オン（初期値）: MF を押している間、CaptureRadius 以内に入った球を吸い付ける。
	// 吸い付いている間は、宙返りでレールの下になっても MF を押していれば離れない。オフ: このレールでは MF は効かない
	UPROPERTY(EditAnywhere, Category="Rail|Cling")
	bool bAllowMagnetCling = true;

	// MF を押している間、球の中心がレールの中心からこの距離 (cm) 以内に入ると吸い付く
	UPROPERTY(EditAnywhere, Category="Rail|Cling", meta=(ClampMin="0.0", EditCondition="bAllowMagnetCling"))
	float CaptureRadius = 300.f;

	// 吸い付いたときの、管の表面と球の表面の隙間 (cm)
	UPROPERTY(EditAnywhere, Category="Rail|Cling")
	float ClingGap = 2.f;

	// 吸い付く位置へ寄せる強さ (1/秒)。ずれ (cm) × この値 が寄せる速さになる。大きいほどぴったり付く
	UPROPERTY(EditAnywhere, Category="Rail|Cling", meta=(ClampMin="0.0"))
	float SnapRate = 10.f;

	// 吸い付く位置へ寄せる速さの上限 (cm/秒)。吸い付いた瞬間に飛びつく速さもこれで決まる
	UPROPERTY(EditAnywhere, Category="Rail|Cling", meta=(ClampMin="0.0"))
	float MaxSnapSpeed = 1500.f;

	// 吸い付く位置の角度。X = レールの始点 0 〜 終点 1、Y = 角度 (度)。0 = 上、180 = 下、90 / -90 = 横。
	// 例: (0, 180) (0.3, 180) (0.45, 0) で「下に吸い付く → ねじれて上に移る」。キーがなければずっと 0（上）
	// [12/6] MF で吸い付かないレール（bAllowMagnetCling オフ）では、ふつうは 0 のままにする（MF なしで乗る側も、この向きで決まる）
	UPROPERTY(EditAnywhere, Category="Rail|Cling")
	FRuntimeFloatCurve TwistCurve;

	// ===== MF なしで乗る [12/6] =====

	// オン（初期値）: MF がなくても、近づくとレールの上（吸い付く側）に寄せて乗せ、あとはパイプの当たり判定の上を転がる
	UPROPERTY(EditAnywhere, Category="Rail|Ride")
	bool bAutoRide = true;

	// 球の中心がレールの中心からこの距離 (cm) 以内に入ると、乗せる
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", EditCondition="bAutoRide"))
	float RideCaptureRadius = 300.f;

	// レールの中心から見て、球が「吸い付く側」からこの角度 (度) 以内にいるときだけ乗せる（横や下からは乗らない）
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", ClampMax="180.0", EditCondition="bAutoRide"))
	float RideBoardAngle = 75.f;

	// [12/6] MF なしで乗せる（寄せる）のは、乗る面（吸い付く側）の向きが真上からこの角度 (度) 以内の所だけ。
	// 宙返りの横やてっぺん（面が横や下を向く所）では寄せないので、遅くて離れた球は吸い戻されずに落ちる。
	// 乗っている途中の球は、この角度を超えても速さがあれば乗り続ける
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", ClampMax="180.0", EditCondition="bAutoRide"))
	float RideBoardMaxFloorAngle = 45.f;

	// オン（初期値）: 球が空中にいるときだけ乗せる（レールの横の床を転がっている球を吸い上げないように）。
	// ただし、管に触れている（管の上で接地している）球は、接地していても乗せる
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(EditCondition="bAutoRide"))
	bool bBoardOnlyInAir = true;

	// 乗せるときに寄せる動きは、乗る位置までの距離 (cm) がこれより小さくなったら終わり、あとは物理で転がる
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", EditCondition="bAutoRide"))
	float RideArriveDistance = 15.f;

	// 転がっている間に、乗る位置から球がこの距離 (cm) より離れたら降りたことにする（宙返りの上で遅くて落ちたときなど）
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", EditCondition="bAutoRide"))
	float RideBreakDistance = 60.f;

	// 乗っている間、球の横のずれ (cm) × この値 の速さで、管の真上へ戻す (1/秒)。太い球が細い管から左右に転げ落ちないように。
	// 乗っている間の補正はこの横向きだけ（上下には吸い付かず、進む速さも変えない。SB の加速は別）
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", EditCondition="bAutoRide"))
	float RideCenteringRate = 10.f;

	// 管の真上へ戻す速さの上限 (cm/秒)。これ以外の横向きの勢いは 0 にする
	UPROPERTY(EditAnywhere, Category="Rail|Ride", meta=(ClampMin="0.0", EditCondition="bAutoRide"))
	float RideCenteringMaxSpeed = 300.f;

	// [12/6] オン: 引き返せない。乗っている間は操作の力が効かず、坂の勢い（重力）のまま進むしかない。
	// 乗ったときの進む向きと逆向きの速さは消す（上りで止まったら、そこで止まる）。SB の加速は効く。
	// オフ（初期値）: 操作の力でレールに沿って加速・減速・引き返しができる（坂の上りも自力で登れる）
	UPROPERTY(EditAnywhere, Category="Rail|Ride")
	bool bNoReverse = false;

	// ===== レールをつなぐ [12/6] =====

	// このレールの終点につなぐレール。球は降りずに、そのまま次のレールに乗り移る
	UPROPERTY(EditInstanceOnly, Category="Rail|Link")
	TObjectPtr<ABallMagnetRail> NextRail;

	// NextRail の、どちらの端につなぐか
	UPROPERTY(EditInstanceOnly, Category="Rail|Link")
	ERailEnd NextRailEnd = ERailEnd::Start;

	// このレールの始点につなぐレール
	UPROPERTY(EditInstanceOnly, Category="Rail|Link")
	TObjectPtr<ABallMagnetRail> PrevRail;

	// PrevRail の、どちらの端につなぐか
	UPROPERTY(EditInstanceOnly, Category="Rail|Link")
	ERailEnd PrevRailEnd = ERailEnd::End;

	// オン（初期値）: このレールの端の点を、つないだ相手の端の位置に合わせ、向きもそろえる（このレールを動かしたときに合わせ直す）。
	// つなぎ目では、両方のレールの TwistCurve の角度もそろえること（そろっていないと、吸い付く側がつなぎ目で急に変わる）
	UPROPERTY(EditAnywhere, Category="Rail|Link")
	bool bSnapToLinked = true;

	// ===== SB の加速 =====

	// 吸い付いている間に SB を押したときの加速度の倍率（DataAsset の SBAcceleration × この値）
	UPROPERTY(EditAnywhere, Category="Rail|Boost", meta=(ClampMin="0.0"))
	float BoostAccelerationRate = 1.f;

	// 吸い付いている間に SB で出せる最高速度の倍率（DataAsset の MaxSpeed × SBMaxSpeedRate × この値）
	UPROPERTY(EditAnywhere, Category="Rail|Boost", meta=(ClampMin="0.0"))
	float BoostMaxSpeedRate = 1.f;

	// ===== 雷 =====

	// レールの周りに雷を描く
	UPROPERTY(EditAnywhere, Category="Rail|Lightning")
	bool bShowLightning = true;

	// 雷の色・太さなどを読むデータアセット（鉄球と同じ MyPrimaryDataAsset。Ability|MagneticForce|Lightning の値を使う）
	UPROPERTY(EditAnywhere, Category="Rail|Lightning")
	TObjectPtr<UMyPrimaryDataAsset> TuningData;

	// 雷のマテリアル（MF と同じ M_MagneticField が初期値）
	UPROPERTY(EditAnywhere, Category="Rail|Lightning")
	TObjectPtr<UMaterialInterface> LightningMaterial;

	// 雷の本数
	UPROPERTY(EditAnywhere, Category="Rail|Lightning", meta=(ClampMin="1", ClampMax="8"))
	int32 LightningStrands = 3;

	// 雷が通る、管の表面からの高さ (cm)
	UPROPERTY(EditAnywhere, Category="Rail|Lightning")
	float LightningOffset = 8.f;

	// 雷がレールの周りを回る速さ（1m 進むごとに回る角度、度）。0 でまっすぐ
	UPROPERTY(EditAnywhere, Category="Rail|Lightning")
	float LightningSpiral = 60.f;

	// 球が吸い付いている間、雷の太さと濃さをこの倍率にする
	UPROPERTY(EditAnywhere, Category="Rail|Lightning", meta=(ClampMin="0.0"))
	float ClingLightningBoost = 1.5f;

	// ===== 小さい⚡ [12/19] =====

	// レールから小さい⚡を出す（MF で吸い付けるヒント）。bAllowMagnetCling（Rail|Cling）がオフのレールでは出さない。形・間隔などは TuningData の Rail|Spark（RailSpark）で調整する
	UPROPERTY(EditAnywhere, Category="Rail|Spark")
	bool bShowSparks = true;

	// ===== 形を部品で作る =====

	// [12/6] オン: Segments の並びからスプラインの点を作り直す（スプラインの点を手で動かしても上書きされる）。
	// オフに戻すと、最後に作った形のまま手で編集できる
	UPROPERTY(EditAnywhere, Category="Rail|Path")
	bool bUsePathSegments = false;

	// レールの形の部品の並び。アクターの原点から +X の向きに始まり、前の部品の終わりから続く
	UPROPERTY(EditAnywhere, Category="Rail|Path", meta=(EditCondition="bUsePathSegments"))
	TArray<FRailPathSegment> Segments;

	// カーブに置く点の間の最大の角度（度）。小さいほど点が増える（45 でもほぼ正確な円になる）
	UPROPERTY(EditAnywhere, Category="Rail|Path", meta=(ClampMin="5.0", ClampMax="90.0", EditCondition="bUsePathSegments"))
	float PathMaxStepAngle = 45.f;

	// ===== 生存範囲 =====

	// [12/6] オン（初期値）: レールの周りも生存範囲にする（部屋の外のレールの上でも死なない）
	UPROPERTY(EditAnywhere, Category="Rail|SafeZone")
	bool bSafeZone = true;

	// 生存範囲の半径 (cm)。レールの中心からこの距離までは死なない（端は球の形に丸まる）
	UPROPERTY(EditAnywhere, Category="Rail|SafeZone", meta=(ClampMin="0.0", EditCondition="bSafeZone"))
	float SafeZoneRadius = 600.f;

	// [12/6] 終点からレールの向きのまま、生存範囲をこの長さ (cm) だけまっすぐ伸ばす（レールから飛び出した先で死なないように。Next Rail をつないでいる端では伸ばさない）
	UPROPERTY(EditAnywhere, Category="Rail|SafeZone", meta=(ClampMin="0.0", EditCondition="bSafeZone"))
	float SafeZoneEndExtension = 0.f;

	// [12/6] 始点から外へ、生存範囲をこの長さ (cm) だけまっすぐ伸ばす（逆向きに走って始点から飛び出すとき用。Prev Rail をつないでいる端では伸ばさない）
	UPROPERTY(EditAnywhere, Category="Rail|SafeZone", meta=(ClampMin="0.0", EditCondition="bSafeZone"))
	float SafeZoneStartExtension = 0.f;

	// エディタで遊んでいる間、吸い付きの状態を画面に出す
	UPROPERTY(EditAnywhere, Category="Rail|Debug")
	bool bShowDebug = true;

private:
	// SampleSpacing ごとの、レールの位置・向き・基準の上方向（ワールド座標。Twist をかける前）
	TArray<FVector> SamplePositions;
	TArray<FVector> SampleTangents;
	TArray<FVector> SampleNormals;
	// [12/6] 引き返せない（bNoReverse）ときの、乗ったときの進む向き（レールの向きに対して +1 / -1）
	float TravelSign = 1.f;
	// [12/6] 前のフレームの、レールに沿った速さ（bNoReverse のとき、操作の力を無視するため）
	float LastAlongSpeed = 0.f;
	float SampleStep = 20.f;

	// [12/6] 球とこのレールの関係。None = 乗っていない、Magnet = MF で吸い付いている、
	// Assist = MF なしで乗せるために寄せている途中、Riding = MF なしでパイプの上を物理で転がっている
	enum class ERailState : uint8 { None, Magnet, Assist, Riding };
	ERailState State = ERailState::None;

	// 同時に吸い付けるのは1本だけ
	static TWeakObjectPtr<ABallMagnetRail> ClingingRail;

	// 雷を描くメッシュ（BeginPlay で作る）。セクション 0 = 芯、1 = 外側の光
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> LightningComponent;
	// [12/19] 小さい⚡（BeginPlay で作る）
	UPROPERTY(Transient)
	TObjectPtr<UBallSparkComponent> SparkComponent;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlowMID;
	TArray<FVector2D> JitterTable;
	float JitterTimer = 0.f;
	FRandomStream Random;

	// レールに沿って向きを少しずつ回して（ねじれないように）基準の上方向を求める
	void BuildSamples();
	// 管のメッシュを作り直す
	void BuildRailMesh();
	// 管を1本作る（Offsets[R] = 各サンプル点からの管の中心のずれ。空ならずれなし）
	void BuildTube(int32 Section, float Radius, const TArray<FVector>& Offsets, bool bCollision, bool bVisible);
	// 吸い付いたときの、レールの中心から球の中心までの距離
	float GetClingDistance(float BallRadius) const;
	// 距離 Distance (cm) の、Twist をかけた「吸い付く側」の向き
	FVector GetClingNormal(float Distance, const FVector& Tangent) const;
	// Twist をかける前の基準の上方向
	FVector GetBaseNormal(float Distance, const FVector& Tangent) const;
	float GetTwistDegrees(float Distance) const;
	// [12/6] 吸い付いている・乗っているときの、球の中心の「レールの中心からの高さ」（当たり判定の管の上に乗る高さ + ClingGap）
	float GetClingHeight(float BallRadius) const;
	// [12/6] 見た目の2本のパイプの中心の、レールの中心からの高さ（メッシュと雷が使う）
	float GetPipeCenterHeight() const;
	// [12/6] SB を押していれば、レールに沿った速さ AlongSpeed を加速する。戻り値は最高速度（押していなければ 0）
	float ApplyBoost(const ASteelBallPawn* Ball, float DeltaTime, float& AlongSpeed) const;
	// [12/6] 2本のパイプの高さを決めるときの球の半径（TuningData の BallDiameter の半分。空なら 50）
	float GetPipeBallRadius() const;
	// [12/6] 選んでいるレールの生存範囲をエディタのビューポートに描く
	void DrawSafeZoneInEditor() const;
	// [12/6] 始点・終点から外へ伸ばした生存範囲の線分（伸ばさない端は長さ 0）
	void GetSafeZoneExtension(ERailEnd End, FVector& OutFrom, FVector& OutTo) const;
	// [12/6] 引っかかる原因を調べる表示: 進む向きをふさぐ物・球の下の物・レールの傾きと曲がり（bShowDebug のとき）
	void DrawRideDebug(const ASteelBallPawn* Ball, const UPrimitiveComponent* Body, float Distance, const FVector& Tangent,
		float AlongSpeed, float Gap, float LateralOffset, float DeltaTime);
	// [12/6] 距離の目盛り（100cm ごと）・スプラインの点・見えない当たり判定の管を描く（bShowDebug のとき）
	void DrawRailMarkers() const;
	// [12/6] 引っかかっている（遅いまま）時間。ログを1秒に1回出すため
	float StuckTime = 0.f;
	// [12/6] 乗っている間の、レールの上の位置（始点からの距離）と、そこでのレールの向き（前のフレームの値）
	float TrackedDistance = 0.f;
	FVector TrackedTangent = FVector::ForwardVector;
	bool bHasTrackedDistance = false;
	// [12/6] つないだレールに乗り移る。Distance = 相手のレールの上の位置、State = 乗り移る前の状態
	void TakeOverRide(ERailState FromState, float NewDistance, float NewTravelSign, float AlongSpeedInNewFrame, bool bMagnetActive);
	// [12/6] 端の点を、つないだ相手の端に合わせる（OnConstruction で呼ぶ）
	void SnapEndsToLinked();
	// [12/6] Segments からスプラインの点を作る（OnConstruction で呼ぶ）
	void BuildSplineFromSegments();
	// [12/6] 相手のレールの End 側の端の位置と、そこからこちらへ続く向き
	static void GetEndFrame(const ABallMagnetRail* Rail, ERailEnd End, FVector& OutLocation, FVector& OutOutwardDir);
	// [12/6] LastDistance の前後 Window (cm) の中だけで、球に一番近いレールの位置を探す
	float FindTrackedDistance(const FVector& WorldLocation, float LastDistance, float Window) const;

	void UpdateCling(float DeltaTime);
	void Release();
	void UpdateLightning(float DeltaTime);
	// [12/19] 小さい⚡を出す・動かす
	void UpdateSparks(float DeltaTime);
};
