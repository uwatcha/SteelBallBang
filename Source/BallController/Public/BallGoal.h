// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゴールの穴とクリア演出。鉄球が Goal Area の箱に入るとクリアになり、次の順に進む。
//  0. 大砲はゲーム開始時から、穴の中で真上を向いて待っている
//  1. 鉄球が砲口に吸い込まれて隠れ、演出用のカメラに切り替える（位置は固定、向きは鉄球を追う）
//  2. 穴から砲身が真上を向いたまませり上がり、ガチャンと震えて待ち、Launch Angle まで傾いてまた震え、鉄球を発射する
//  3. Explode Height まで上がったら鉄球が爆発して花火。そのあたりで花火が上がり続ける
//  4. タイトルロゴをバン！と出し、そのままスタッフロールとして上へスクロールする（UBallCreditsWidget）
//  5. 流れ終わったら暗転して Title Level を開く
// 鉄球の飛び方は物理ではなく、毎フレーム放物線の式で位置を決める（操作・能力・減衰に邪魔されず、毎回同じ軌道になる）。
// 演出の間は GameMode の「部屋の外に出たら死ぬ」判定を止める。
// カメラ切り替えは SetViewTargetWithBlend、暗転は StartCameraFade、花火は Niagara（どれも UE 標準）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallCreditsWidget.h"
#include "BallGoal.generated.h"

class ACameraActor;
class ADirectionalLight;
class ASkyLight;
class ASteelBallPawn;
class UBoxComponent;
class UMaterialInterface;
class UNiagaraSystem;
class UProceduralMeshComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(PrioritizeCategories=("Goal"))
class BALLCONTROLLER_API ABallGoal : public AActor
{
	GENERATED_BODY()

public:
	ABallGoal();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// クリア演出を始める（鉄球が Goal Area に入ったときに呼ばれる。BP から呼んでもよい）
	UFUNCTION(BlueprintCallable, Category="Goal")
	void StartClear();

	UFUNCTION(BlueprintPure, Category="Goal")
	bool IsCleared() const { return bCleared; }

protected:
	virtual void BeginPlay() override;

	// 鉄球の中心がこの箱に入ったらクリア。穴の入口を覆うように置く（Box Extent は半分の大きさ）。
	// 当たり判定は持たない（毎フレーム、鉄球の位置が箱の中かを計算で見る）。ゲーム中は見えない
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UBoxComponent> GoalArea;

	// 砲身の回転軸（球の胴体の中心）。位置と向きは下の Cannon の数値で決まる（ビューポートで動かしても数値で上書きされる）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<USceneComponent> CannonPivot;

	// 砲身の筒（標準の円柱）。大砲の部品は全部標準メッシュで、色は Goal|Cannon|Look で決める
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonMesh;

	// 砲身と一緒に傾く部品: 球の胴体・太い砲口・砲口の縁・砲口の穴
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonBodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonMuzzleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonRimMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonBoreMesh;

	// 傾かない部品: 根元の円形の土台・楕円の足板・U 字ブラケットの腕2本と軸の留め具2個
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonBaseRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonFootPlateMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonArmLeftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonArmRightMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonHubLeftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonHubRightMesh;

	// ===== Flag（ゴルフのホールの旗。クリアになったら消える） =====

	// 旗竿（標準の円柱）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal|Flag")
	TObjectPtr<UStaticMeshComponent> FlagPoleMesh;

	// 旗の布（三角形のペナント。Procedural Mesh で両面を作る。はためかない）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal|Flag")
	TObjectPtr<UProceduralMeshComponent> FlagPennantMesh;

	// 旗の文字。Text Render（標準のディスタンスフィールドフォント）なので、拡大してもガビガビにならない。表と裏に1枚ずつ
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal|Flag")
	TObjectPtr<UTextRenderComponent> FlagTextFront;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal|Flag")
	TObjectPtr<UTextRenderComponent> FlagTextBack;

	// 旗を出すか。オフなら最初から旗なし
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag")
	bool bShowFlag = true;

	// 旗の文字
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag"))
	FText FlagString = FText::FromString(TEXT("Goal"));

	// 旗竿の根元の位置（このアクターから見た位置、cm）。ビューポートのひし形でも動かせる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", MakeEditWidget=true))
	FVector FlagOffset = FVector(0.0, 0.0, 0.0);

	// 旗全体の倍率（竿の長さ・太さ・布・文字がまとめて大きくなる。「大幅に大きく」はここ）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="0.01"))
	float FlagScale = 1.f;

	// ポールの長さ（倍率をかける前、cm）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="10.0", Units="cm"))
	float PoleHeight = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="1.0", Units="cm"))
	float PoleDiameter = 6.f;

	// 三角の旗の横幅（竿から先端まで）と高さ（竿に付く辺）。倍率をかける前、cm。旗はポールの上の端に付く
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="1.0", Units="cm"))
	float FlagWidth = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="1.0", Units="cm"))
	float FlagHeight = 120.f;

	// 文字の大きさの倍率（1＝布に収まる大きさ）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag", ClampMin="0.01"))
	float FlagTextScale = 1.f;

	// 竿と布のもとになるマテリアル。色を反映するため "Color" という名前のベクトルパラメータが必要
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag"))
	TObjectPtr<UMaterialInterface> FlagBaseMaterial;

	// 竿の色・布の色・文字の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag"))
	FLinearColor PoleColor = FLinearColor(0.8f, 0.8f, 0.8f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag"))
	FLinearColor FlagColor = FLinearColor(0.9f, 0.05f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flag", meta=(EditCondition="bShowFlag"))
	FColor FlagTextColor = FColor::White;

	// ===== Camera =====

	// 演出用のカメラ（レベルに置いた Camera Actor / Cine Camera Actor）。位置はそのまま、向きだけ鉄球を追う。
	// 空なら Fallback Camera Offset の位置に自動でカメラを出す
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Goal|Camera")
	TObjectPtr<ACameraActor> ClearCamera;

	// Clear Camera が空のときに出すカメラの位置（このアクターから見た位置。X＝赤い矢印が発射の向き）。
	// ビューポートのひし形をドラッグしても動かせる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Camera", meta=(MakeEditWidget=true))
	FVector FallbackCameraOffset = FVector(-1500.0, -2500.0, 300.0);

	// 鉄球のカメラから演出用のカメラへ切り替える秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Camera", meta=(ClampMin="0.0", Units="s"))
	float CameraBlendTime = 1.f;

	// カメラが鉄球の方へ向き直る速さ。0 なら遅れなくぴったり向く
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Camera", meta=(ClampMin="0.0"))
	float CameraTrackSpeed = 6.f;

	// カメラが見る点を、鉄球からずらす量（ワールドの cm）。Z を足すと鉄球が画面の下寄りになる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Camera")
	FVector LookAtOffset = FVector::ZeroVector;

	// ===== Cannon =====

	// 大砲の土台の底の位置（せり上がりきったとき。このアクターから見た位置、cm）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(MakeEditWidget=true))
	FVector CannonOffset = FVector::ZeroVector;

	// 発射の角度（水平から上へ何度）。向きはこのアクターの X（赤い矢印）の方向。90 で真上
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float LaunchAngle = 75.f;

	// オンにすると、エディタ上でせり上がって Launch Angle に傾いた姿を表示する（角度の確認用）。ゲームには影響しない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon")
	bool bPreviewLaunchAngle = false;

	// 回転軸（胴体の中心）から砲口の先端までの長さ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="10.0", Units="cm"))
	float BarrelLength = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="10.0", Units="cm"))
	float BarrelDiameter = 120.f;

	// 待っている間、砲口の先端をこのアクターの原点（穴の入口）より何 cm 下に置くか。
	// せり上がる距離は、これと大砲の大きさから自動で決まる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="cm"))
	float StoredMuzzleDepth = 60.f;

	// 鉄球が砲口に吸い込まれるのにかける秒数。吸い込み終わってから演出用のカメラに切り替える
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.01", Units="s"))
	float SwallowTime = 0.6f;

	// クリアになってから、砲身がせり上がり始めるまでの秒数（Swallow Time より短いときは Swallow Time）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="s"))
	float RiseStartDelay = 0.5f;

	// せり上がりにかける秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.01", Units="s"))
	float RiseTime = 1.5f;

	// せり上がり切ってから（ガチャンと震えてから）、傾き始めるまでの待ち時間
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="s"))
	float AfterRiseWait = 0.5f;

	// 真上から Launch Angle まで傾けるのにかける秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="s"))
	float TiltTime = 0.8f;

	// Launch Angle まで傾き切ってから（ガチャンと震えてから）、発射するまでの待ち時間
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="s"))
	float LaunchDelay = 0.5f;

	// ガチャンと震える強さ（最大の振れ幅、度）。0 で震えない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="deg"))
	float ShakeAngle = 3.f;

	// 震えが収まるまでの秒数（だんだん弱くなる）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.01", Units="s"))
	float ShakeDuration = 0.3f;

	// 震えている間に何往復するか（多いほど細かく震える）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0"))
	float ShakeCycles = 4.f;

	// ===== Cannon|Look（大砲の形と色） =====
	// ここの長さ（cm）は Barrel Diameter が 120 のときの値。Barrel Diameter を変えると同じ割合で全部が大きくなる
	// （砲身の長さ Barrel Length だけは、そのままの値）

	// 球の胴体の直径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float BodyDiameter = 170.f;

	// 太い砲口の直径と長さ（縁のすぐ下）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float MuzzleDiameter = 145.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.0", Units="cm"))
	float MuzzleLength = 60.f;

	// 砲口の縁（リング）の外側の半径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float RimRadius = 85.f;

	// 縁の太さ（外側の半径から穴まで）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.0", Units="cm"))
	float RimThickness = 30.f;

	// 縁の、砲身の向きの長さ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.1", Units="cm"))
	float RimLength = 25.f;

	// 根元の円形の土台の直径と高さ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float BaseDiameter = 290.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.1", Units="cm"))
	float BaseHeight = 30.f;

	// 土台の上の足板（X＝前後、Y＝左右。違う値にすると楕円）と厚み
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0"))
	FVector2D FootPlateSize = FVector2D(260.0, 230.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.1", Units="cm"))
	float FootPlateHeight = 20.f;

	// 土台の底から回転軸（胴体の中心）までの高さ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="0.0", Units="cm"))
	float PivotHeight = 150.f;

	// U 字ブラケットの腕の幅（前後）と厚み（左右）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float BracketWidth = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look", meta=(ClampMin="1.0", Units="cm"))
	float BracketThickness = 20.f;

	// 色のもとになるマテリアル。"Color" という名前のベクトルパラメータが必要。空なら色を変えない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	TObjectPtr<UMaterialInterface> CannonBaseMaterial;

	// 胴体・筒・砲口の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	FLinearColor BarrelColor = FLinearColor(0.03f, 0.035f, 0.05f);

	// 砲口の縁と軸の留め具の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	FLinearColor RimColor = FLinearColor(0.55f, 0.6f, 0.65f);

	// 砲口の穴の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	FLinearColor BoreColor = FLinearColor(0.003f, 0.003f, 0.003f);

	// U 字ブラケットと足板の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	FLinearColor BracketColor = FLinearColor(0.12f, 0.13f, 0.16f);

	// 根元の土台の色
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon|Look")
	FLinearColor BaseColor = FLinearColor(0.25f, 0.27f, 0.3f);

	// ===== Flight =====

	// 発射の速さ（cm/秒）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flight", meta=(ClampMin="0.0"))
	float LaunchSpeed = 3000.f;

	// 飛んでいる鉄球にかける重力（cm/秒²。下向きは負）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flight")
	float FlightGravityZ = -980.f;

	// 発射した所からこの高さまで上がったら爆発する。届かないときは一番高い所で爆発する
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Flight", meta=(ClampMin="0.0", Units="cm"))
	float ExplodeHeight = 3000.f;

	// ===== Fireworks =====

	// 花火の Niagara System。複数入れると1発ごとにランダムで選ぶ。空なら花火は出ない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks")
	TArray<TObjectPtr<UNiagaraSystem>> FireworkSystems;

	// 鉄球が爆発する最初の一発だけに使う花火。空なら、上の Firework Systems からランダムで選ぶ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks")
	TObjectPtr<UNiagaraSystem> FirstFireworkSystem;

	// 鉄球が爆発したときの花火の大きさ（倍率）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks", meta=(ClampMin="0.0"))
	float ExplodeScale = 2.f;

	// そのあと上がり続ける花火の大きさ（倍率）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks", meta=(ClampMin="0.0"))
	float FireworkScale = 1.f;

	// 花火を1発上げる間隔。0 なら爆発の1発だけ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks", meta=(ClampMin="0.0", Units="s"))
	float FireworkInterval = 0.5f;

	// 上がり続ける花火を、爆発した場所からどこまで散らすか（半分の大きさ、cm）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Fireworks")
	FVector FireworkSpread = FVector(1500.0, 1500.0, 500.0);

	// ===== Credits =====

	// タイトルロゴとスタッフロールの中身
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Credits", meta=(ShowOnlyInnerProperties))
	FBallCreditsData Credits;

	// 爆発してからロゴを出すまでの秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Credits", meta=(ClampMin="0.0", Units="s"))
	float CreditsDelay = 0.3f;

	// オンなら、ロゴを出すときに他の画面表示（カーソル・能力キーの表示など）を全部消す
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Credits")
	bool bRemoveOtherWidgets = true;

	// 画面の重なり順（能力説明パネル 100、ポーズメニュー 200 より上）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Credits")
	int32 CreditsZOrder = 300;

	// 使うウィジェットのクラス。ふつうはこのままでよい
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Credits", AdvancedDisplay)
	TSubclassOf<UBallCreditsWidget> CreditsWidgetClass;

	// ===== Night（クリアになったら空を夜にする） =====

	// オンなら、クリア演出が始まったときから空を夜に変えていく
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night")
	bool bNightSky = true;

	// 夜になりきるまでの秒数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night", meta=(EditCondition="bNightSky", ClampMin="0.01", Units="s"))
	float NightTransitionTime = 8.f;

	// 太陽（Directional Light）の最終的なピッチ角。マイナスは空の上にある、プラスは地平線の下に沈んだ状態（夜）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night", meta=(EditCondition="bNightSky", Units="deg"))
	float NightSunPitch = 20.f;

	// 夜の太陽の強さ（元の強さに対する倍率）。0 で真っ暗
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night", meta=(EditCondition="bNightSky", ClampMin="0.0"))
	float NightSunIntensityScale = 0.f;

	// 夜の Sky Light の強さ（元の強さに対する倍率）。大きいほど夜が明るい
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night", meta=(EditCondition="bNightSky", ClampMin="0.0"))
	float NightSkyLightScale = 0.1f;

	// Sky Light を作り直す間隔（秒）。短いと重い。Sky Light が Real Time Capture なら関係ない
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Night", meta=(EditCondition="bNightSky", ClampMin="0.05", Units="s"))
	float SkyRecaptureInterval = 0.25f;

	// 動かす太陽。空なら、レベルの Directional Light を自動で探す（Atmosphere Sun Light を優先）。Mobility は Movable にする
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Goal|Night")
	TObjectPtr<ADirectionalLight> SunLight;

	// 暗くする Sky Light。空ならレベルの最初の Sky Light を自動で探す。Mobility は Movable にする
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Goal|Night")
	TObjectPtr<ASkyLight> SkyLightActor;

	// ===== End =====

	// スタッフロールが終わってから暗転しきるまでの秒数（暗転しきったら Title Level を開く）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|End", meta=(ClampMin="0.01", Units="s"))
	float FadeTime = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|End")
	FLinearColor FadeColor = FLinearColor::Black;

	// 最後に開くレベル（タイトル）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|End")
	TSoftObjectPtr<UWorld> TitleLevel;

	// ===== Sound（空なら鳴らさない） =====

	// クリアになった瞬間（2D）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> ClearSound;

	// 砲身がせり上がり始めたとき（砲身の位置）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> CannonRiseSound;

	// 発射したとき（砲口の位置）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> LaunchSound;

	// 鉄球が爆発したとき（2D）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> ExplodeSound;

	// 上がり続ける花火の1発ごと（2D）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> FireworkSound;

	// クリアの BGM（2D）。爆発から流し、暗転と一緒に小さくなる
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound")
	TObjectPtr<USoundBase> ClearBGM;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound", meta=(ClampMin="0.0"))
	float SoundVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound", meta=(ClampMin="0.0"))
	float FireworkSoundVolume = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Sound", meta=(ClampMin="0.0"))
	float BGMVolume = 1.f;

private:
	enum class EPhase : uint8 { Waiting, Rising, Flying, Fireworks, Fading };
	EPhase Phase = EPhase::Waiting;
	// 今の段階に入ってからの秒数
	float PhaseTime = 0.f;
	bool bCleared = false;
	bool bCannonShown = false;
	bool bSwallowed = false;
	FVector SwallowStart = FVector::ZeroVector;
	bool bRiseShakeDone = false;
	bool bTiltShakeDone = false;
	// 震えが始まってからの秒数（負なら震えていない）
	float ShakeTime = -1.f;
	bool bCreditsShown = false;
	float NextFireworkTime = 0.f;

	TWeakObjectPtr<ASteelBallPawn> Ball;

	// 実際に使っているカメラ（Clear Camera か、自動で出したもの）
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> ActiveCamera;

	UPROPERTY(Transient)
	TObjectPtr<UBallCreditsWidget> CreditsWidget;

	FVector LaunchStart = FVector::ZeroVector;
	FVector LaunchVelocity = FVector::ZeroVector;
	FVector ExplodeLocation = FVector::ZeroVector;
	// カメラが向く点
	FVector LookTarget = FVector::ZeroVector;

	FTimerHandle OpenLevelTimer;

	// 夜への変化（クリアになってからの経過秒数と、元の値）
	float NightTime = 0.f;
	float SkyRecaptureTimer = 0.f;
	bool bNightReady = false;
	FRotator InitialSunRotation = FRotator::ZeroRotator;
	float InitialSunIntensity = 0.f;
	float InitialSkyLightIntensity = 0.f;
	void PrepareNight();
	void UpdateNight(float DeltaSeconds);

	// 砲身の向き・大きさ・せり上がり具合（0＝隠れている、1＝せり上がりきった）を反映する
	// TiltAlpha: 0＝真上、1＝Launch Angle。ShakeOffset は震えの分の回転（度）
	void UpdateCannonLayout(float RiseAlpha, float TiltAlpha = 1.f, FRotator ShakeOffset = FRotator::ZeroRotator);
	FVector GetMuzzleLocation() const;
	TArray<UStaticMeshComponent*> GetCannonParts() const;
	// Look の長さにかける倍率（Barrel Diameter / 120）
	float GetCannonScale() const { return BarrelDiameter / 120.f; }
	// 鉄球を砲口へ吸い込む。吸い込み終わったら隠して、演出用のカメラに切り替える
	void UpdateSwallow();
	void UpdateCannonColors();
	void UpdateFlagLayout();
	void SetFlagVisible(bool bVisible);
	bool IsBallInGoalArea(const AActor* InBall) const;
	void UpdateCamera(float DeltaSeconds, bool bSnap);

	void Launch();
	void Explode(const FVector& Location);
	void SpawnFirework(const FVector& Location, float Scale, UNiagaraSystem* Override = nullptr);
	void ShowCredits();
	void HandleCreditsFinished();
	void OpenTitleLevel();
};
