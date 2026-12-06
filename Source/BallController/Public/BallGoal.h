// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// ゴールの穴とクリア演出。鉄球が Goal Area の箱に入るとクリアになり、次の順に進む。
//  1. 鉄球を止めて隠し（砲身の中に入った扱い）、演出用のカメラに切り替える（位置は固定、向きは鉄球を追う）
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
class UNiagaraSystem;
class USoundBase;
class UStaticMeshComponent;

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

	// 砲身の根元。位置と向きは下の Cannon の数値で決まる（ビューポートで動かしても数値で上書きされる）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<USceneComponent> CannonPivot;

	// 砲身の見た目（標準の円柱）。メッシュやマテリアルは詳細パネルで差し替えてよい
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Goal")
	TObjectPtr<UStaticMeshComponent> CannonMesh;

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

	// 砲身の根元の位置（せり上がりきったとき。このアクターから見た位置、cm）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(MakeEditWidget=true))
	FVector CannonOffset = FVector::ZeroVector;

	// 発射の角度（水平から上へ何度）。向きはこのアクターの X（赤い矢印）の方向。90 で真上
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float LaunchAngle = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="10.0", Units="cm"))
	float BarrelLength = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="10.0", Units="cm"))
	float BarrelDiameter = 120.f;

	// 砲身が最初に隠れている深さ（せり上がりきった位置から何 cm 下か）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Goal|Cannon", meta=(ClampMin="0.0", Units="cm"))
	float RiseDepth = 400.f;

	// クリアになってから、砲身がせり上がり始めるまでの秒数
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
	bool IsBallInGoalArea(const AActor* InBall) const;
	void UpdateCamera(float DeltaSeconds, bool bSnap);

	void Launch();
	void Explode(const FVector& Location);
	void SpawnFirework(const FVector& Location, float Scale, UNiagaraSystem* Override = nullptr);
	void ShowCredits();
	void HandleCreditsFinished();
	void OpenTitleLevel();
};
