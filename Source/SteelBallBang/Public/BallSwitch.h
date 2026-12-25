// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// 鉄球や鉄箱（物理シミュレーション中のアクター）が乗ると押されるスイッチ。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallSaveable.h" // [Claude 12/12]
#include "BallSwitch.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USoundBase;

// 押し方の種類
UENUM(BlueprintType)
enum class EBallSwitchMode : uint8
{
	Once UMETA(DisplayName="Once（一度押せばON のまま）"),
	Keep UMETA(DisplayName="Keep（押している間だけON）"),
	// [Claude 12/4] スイッチの順序の謎解き用
	Toggle UMETA(DisplayName="Toggle（押すたびに ON/OFF が入れ替わる）"),
	Reset UMETA(DisplayName="Reset（押すと、同じ Puzzle Name の Toggle を全部 OFF に戻す）"),
};

// 何で押されるか
UENUM(BlueprintType)
enum class EBallSwitchTrigger : uint8
{
	Press UMETA(DisplayName="Press（上に乗ると押される）"),
	Hit   UMETA(DisplayName="Hit（物が当たると押される。壁のスイッチ用）"),
};

class ABallSwitch;

// スイッチの効果（扉を開けるかどうか）が切り替わったときの通知。
// グループに入っているスイッチは、グループ全体の状態（全部押されたか）を通知する。
// 扉はどれか1つのスイッチにバインドすればよい。
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBallSwitchActiveChanged, ABallSwitch*, Switch, bool, bActive);

UCLASS(PrioritizeCategories=("Switch"))
class STEELBALLBANG_API ABallSwitch : public AActor, public IBallSaveable
{
	GENERATED_BODY()

public:
	ABallSwitch();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	// 効果が出ているか（単体なら押されているか、グループなら全員が押されているか）
	UFUNCTION(BlueprintPure, Category="Switch")
	bool IsActive() const { return bActive; }

	// このスイッチ自体が「押された扱い」か（Once は一度押したら true のまま）
	UFUNCTION(BlueprintPure, Category="Switch")
	bool IsPressed() const { return bPressed; }

	// グループ名（扉が名前でスイッチを探すときに使う）
	FName GetGroupName() const { return GroupName; }

	// [Claude 12/12] セーブ: Once と Toggle の押された状態を保存・復元する（Keep と Reset は保存しない）
	virtual bool BallSave(FBallSavedActor& Out) const override;
	virtual void BallLoad(const FBallSavedActor& In) override;

	// 効果が切り替わったときに呼ばれる（扉側でバインドする）
	UPROPERTY(BlueprintAssignable, Category="Switch")
	FOnBallSwitchActiveChanged OnActiveChanged;

	// [Claude 12/4] このスイッチ自体の「押された扱い」が切り替わったときに呼ばれる（グループの状態とは関係なし）。
	// 扉の Switch Check を「Each Switch Pressed」にしたときに使う
	UPROPERTY(BlueprintAssignable, Category="Switch")
	FOnBallSwitchActiveChanged OnPressedChanged;

protected:
	virtual void BeginPlay() override;

	// ===== エディタで設定する値 =====

	// Once: 一度押せば ON のまま / Keep: 押している間だけ ON
	UPROPERTY(EditAnywhere, Category="Switch")
	EBallSwitchMode Mode = EBallSwitchMode::Once;

	// Press: 箱（PressArea）の中に物理の物が入ると押される / Hit: 板（PlateMesh）に物理の物が当たると押される。
	// Hit のときは板に当たり判定が付く。壁に付けるときはアクターを回して、板を壁の面に合わせる
	UPROPERTY(EditAnywhere, Category="Switch")
	EBallSwitchTrigger Trigger = EBallSwitchTrigger::Press;

	// Hit のとき、この速さ (cm/s) 以上で当たったときだけ押される。0 ならそっと触れても押される
	UPROPERTY(EditAnywhere, Category="Switch", meta=(ClampMin="0.0", Units="cm/s", EditCondition="Trigger == EBallSwitchTrigger::Hit"))
	float MinHitSpeed = 0.f;

	// Hit で Keep のとき、当たってから押されたままにしておく秒数
	UPROPERTY(EditAnywhere, Category="Switch", meta=(ClampMin="0.0", Units="s", EditCondition="Trigger == EBallSwitchTrigger::Hit && Mode == EBallSwitchMode::Keep"))
	float HitKeepSeconds = 1.f;

	// [Claude 12/4] Toggle / Reset で使う謎解きの名前。Reset を押すと、同じ名前の Toggle が全部 OFF（最初の状態）に戻る
	UPROPERTY(EditAnywhere, Category="Switch", meta=(EditCondition="Mode == EBallSwitchMode::Toggle || Mode == EBallSwitchMode::Reset"))
	FName PuzzleName = NAME_None;

	// [Claude 12/4] Hit の Toggle で、一度切り替わってから次に切り替わるまでの最短の間隔（秒）。
	// 当たり続けている間は切り替わらず、離れてからこの秒数たって、また当たったときに切り替わる
	UPROPERTY(EditAnywhere, Category="Switch", meta=(ClampMin="0.0", Units="s", EditCondition="Trigger == EBallSwitchTrigger::Hit && Mode == EBallSwitchMode::Toggle"))
	float ToggleCooldown = 0.5f;

	// 同じ名前を入れたスイッチ同士が1つのグループになり、全部押されると効果が出る。
	// None（空）なら単体のスイッチ。
	UPROPERTY(EditAnywhere, Category="Switch")
	FName GroupName = NAME_None;

	// この質量(kg)以上の物理アクターが乗ったときだけ押される。0 なら何でも押せる
	UPROPERTY(EditAnywhere, Category="Switch")
	float MinMassKg = 0.f;

	// 押されていない
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorReleased = FLinearColor::Red;

	// 押されているが、グループにまだ押されていないスイッチがある
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorWaitingGroup = FLinearColor::Yellow;

	// 効果が出ている（単体で押されている / グループ全員が押されている）
	UPROPERTY(EditAnywhere, Category="Switch|Color")
	FLinearColor ColorActive = FLinearColor::Green;

	// [Claude 12/6] このスイッチが押された瞬間に、スイッチの位置で鳴らす音（空なら鳴らさない）。
	// グループの全員が押されたかではなく、このスイッチ自身が押された変化で鳴る
	UPROPERTY(EditAnywhere, Category="Switch|Sound")
	TObjectPtr<USoundBase> OnSound;

	UPROPERTY(EditAnywhere, Category="Switch|Sound", meta=(ClampMin="0.0"))
	float OnSoundVolume = 1.f;

	// [Claude 12/6] このスイッチが戻った（押されていない状態になった）瞬間に鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Switch|Sound")
	TObjectPtr<USoundBase> OffSound;

	UPROPERTY(EditAnywhere, Category="Switch|Sound", meta=(ClampMin="0.0"))
	float OffSoundVolume = 1.f;

	// ===== 見た目（当たり判定は変わらない。Hit のときだけ、板の当たり判定も板と一緒に上がる） =====

	// [Claude 12/12] スイッチ（板）の大きさ (cm)。X・Y を別々に決められる。大きさを変えるときは、
	// Transform の Scale ではなくこの値を使う。溝の幅・高さ・金具の大きさ・台座の張り出し幅は cm のまま変わらない。
	// 押される範囲（PressArea）の広さも一緒に変わる
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="10.0", Units="cm"))
	FVector2D PlateSize = FVector2D(100.0, 100.0);

	// 台座の高さ (cm)（床から縁の上面まで）。0 なら台座なし（今までどおり床に置く）
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.0", Units="cm"))
	float BaseHeight = 8.f;

	// 板（スイッチ本体）の厚み (cm)。0 なら台座の高さ（BaseHeight）と同じ。上面の高さは変わらず、下に伸びる
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.0", Units="cm"))
	float PlateThickness = 0.f;

	// 土台の下の面の大きさ（一辺 100cm の板を 1 とした倍率。板を大きくしても、張り出す幅 (cm) は変わらない）
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.1"))
	float BaseBottomScale = 1.35f;

	// 台座の上の面（縁の外側）の大きさ（一辺 100cm の板を 1 とした倍率。板を大きくしても、縁の幅 (cm) は変わらない）
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.1"))
	float BaseTopScale = 1.25f;

	// 台座の上面の凹みの深さ (cm)。板の底は凹みの底に乗る。板の厚み(4cm)より浅いと板が縁より上に出る
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.0", Units="cm"))
	float RecessDepth = 6.f;

	// 板と凹みの壁との間の溝の幅 (cm)（凹みの底での幅）
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.0", Units="cm"))
	float GrooveWidth = 3.f;

	// 凹みの壁の傾き (cm)。底から縁に向かってこの分だけ外に広がる。0 なら垂直
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(ClampMin="0.0", Units="cm"))
	float RecessBevel = 2.f;

	// 押されていないとき、板の上面が縁より何 cm 上に出るか
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(Units="cm"))
	float ReleasedTopAboveRim = 3.f;

	// 押されているとき、板の上面が縁より何 cm 上か（マイナスなら縁より下に沈む）
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(Units="cm"))
	float PressedTopAboveRim = -1.f;

	// エディタ上（プレイしていないとき）で押された状態の高さを確かめる
	UPROPERTY(EditAnywhere, Category="Switch|Look")
	bool bPreviewPressedInEditor = false;

	UPROPERTY(EditAnywhere, Category="Switch|Look")
	FLinearColor BaseColor = FLinearColor(0.2f, 0.2f, 0.22f);

	// Once のスイッチが押された後、板の4辺の中央を金具で留めた見た目にする
	UPROPERTY(EditAnywhere, Category="Switch|Look")
	bool bShowClampsWhenLocked = true;

	// 金具の大きさ (cm)。X: 辺と直角の向きの長さ（半分が板の上、半分が外にはみ出す）/ Y: 辺に沿った幅 / Z: 板の上に出る厚み
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(EditCondition="bShowClampsWhenLocked"))
	FVector ClampSize = FVector(24.f, 14.f, 3.f);

	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(EditCondition="bShowClampsWhenLocked"))
	FLinearColor ClampColor = FLinearColor(0.55f, 0.55f, 0.6f);

	// エディタ上（プレイしていないとき）でも金具を表示して、見た目を確かめる
	UPROPERTY(EditAnywhere, Category="Switch|Look", meta=(EditCondition="bShowClampsWhenLocked"))
	bool bPreviewClampsInEditor = false;

	// ===== [Claude 12/25] Toggle のレバーの見た目（当たり判定は変わらない。板と台座を隠して、レバーを出す） =====

	// Mode が Toggle のとき、板と台座の代わりにレバーの見た目にする。
	// 板は見えなくなるだけで、Hit のときの板の当たり判定・押される範囲（PressArea）はそのまま
	UPROPERTY(EditAnywhere, Category="Switch|Lever")
	bool bLeverLookForToggle = true;

	// レバーの土台（黒い板）の大きさ (cm)。X が倒れる向き
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	FVector LeverBaseSize = FVector(180.f, 135.f, 24.f);

	// 土台の上の、レバーの付け根の箱の大きさ (cm)
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	FVector LeverHousingSize = FVector(78.f, 90.f, 60.f);

	// 棒の長さと太さ（直径）(cm)
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(ClampMin="1.0", Units="cm", EditCondition="bLeverLookForToggle"))
	float LeverHandleLength = 180.f;

	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(ClampMin="0.5", Units="cm", EditCondition="bLeverLookForToggle"))
	float LeverHandleDiameter = 18.f;

	// 先の玉の直径 (cm)
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(ClampMin="1.0", Units="cm", EditCondition="bLeverLookForToggle"))
	float LeverKnobDiameter = 48.f;

	// [Claude 12/25] プレイ中、レバーが画面の左右に倒れるように、カメラの向きに合わせてレバーを回す。
	// OFF は画面の左、ON は画面の右に倒れる。false なら LeverYaw の向きのまま
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	bool bLeverFaceCamera = true;

	// レバーの向き（度）。0 なら アクターの X の向きに倒れる。エディタ上（プレイしていないとき）と、bLeverFaceCamera が false のときに使う
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(Units="deg", EditCondition="bLeverLookForToggle"))
	float LeverYaw = 0.f;

	// 倒れる角度（真上からの角度）。OFF は -X 側（画面の左）、ON は +X 側（画面の右）に倒れる
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(ClampMin="0.0", ClampMax="80.0", Units="deg", EditCondition="bLeverLookForToggle"))
	float LeverTiltAngle = 30.f;

	// 倒れる速さ（度/秒）。0 なら一瞬で切り替わる
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(ClampMin="0.0", EditCondition="bLeverLookForToggle"))
	float LeverSwingSpeed = 360.f;

	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	FLinearColor LeverBaseColor = FLinearColor(0.03f, 0.03f, 0.035f);

	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	FLinearColor LeverHousingColor = FLinearColor(1.f, 0.6f, 0.02f);

	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	FLinearColor LeverHandleColor = FLinearColor(0.5f, 0.5f, 0.55f);

	// 先の玉を、板と同じ状態の色（Switch|Color の赤・黄・緑）にする。false なら LeverKnobColor のまま
	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle"))
	bool bLeverKnobShowsState = true;

	UPROPERTY(EditAnywhere, Category="Switch|Lever", meta=(EditCondition="bLeverLookForToggle && !bLeverKnobShowsState"))
	FLinearColor LeverKnobColor = FLinearColor(1.f, 0.6f, 0.02f);

	// ===== コンポーネント =====

	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<USceneComponent> Root;

	// 見た目の板（当たり判定なし。色が変わる）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<UStaticMeshComponent> PlateMesh;

	// この箱の中に物理アクターが入ると押される（大きさはエディタで変えてよい）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<UBoxComponent> PressArea;

	// 台形の土台（見た目だけ。当たり判定なし。形は BaseHeight などから作る）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TObjectPtr<UProceduralMeshComponent> BaseMesh;

	// 4辺の金具（見た目だけ。Once で押された後に表示）
	UPROPERTY(VisibleAnywhere, Category="Switch")
	TArray<TObjectPtr<UStaticMeshComponent>> ClampMeshes;

	// [Claude 12/25] Toggle のレバー（見た目だけ。当たり判定なし）。Pivot を回すと棒と玉が一緒に倒れる
	UPROPERTY(VisibleAnywhere, Category="Switch|Lever")
	TObjectPtr<UStaticMeshComponent> LeverBaseMesh;

	UPROPERTY(VisibleAnywhere, Category="Switch|Lever")
	TObjectPtr<UStaticMeshComponent> LeverHousingMesh;

	UPROPERTY(VisibleAnywhere, Category="Switch|Lever")
	TObjectPtr<USceneComponent> LeverPivot;

	UPROPERTY(VisibleAnywhere, Category="Switch|Lever")
	TObjectPtr<UStaticMeshComponent> LeverHandleMesh;

	UPROPERTY(VisibleAnywhere, Category="Switch|Lever")
	TObjectPtr<UStaticMeshComponent> LeverKnobMesh;

private:
	// 箱の中に、押せる物理アクターがいるか調べる
	bool CheckPressedNow() const;

	// Hit のとき、板に物が当たった
	UFUNCTION()
	void HandlePlateHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 押されたかどうかを変えて、グループに知らせる
	void SetPressed(bool bNewPressed);

	// Hit で最後に押された時刻
	float LastHitTime = -1000.f;

	// 自分の押下状態が変わったとき、グループ全員の状態を計算し直す
	void RefreshGroup();

	// グループ全体の結果を受け取って、色と通知を更新する
	void ApplyGroupState(bool bGroupAllPressed);

	void UpdateColor();

	// [Claude 12/6] 押された・戻った音を鳴らす
	void PlayPressedSound(bool bNowPressed);

	// 板の高さ・土台の形・金具の位置と色を、パラメータから作り直す
	void BuildLook();

	// 金具を出すかどうかを更新する
	void UpdateClampVisibility();

	// [Claude 12/25] レバーの見た目を使うか（Toggle で bLeverLookForToggle）
	bool UsesLeverLook() const { return bLeverLookForToggle && Mode == EBallSwitchMode::Toggle; }

	// [Claude 12/25] レバーの形・色・倒れる向きを作り直す（BuildLook から呼ぶ）
	void BuildLever(bool bLookPressed);

	// [Claude 12/25] レバーの今の角度と、倒れたい角度（プレイ中は Tick で近づける）
	float LeverPitchNow = 0.f;
	float LeverPitchTarget = 0.f;
	float LeverYawNow = 0.f;

	// [Claude 12/25] 今のレバーの向きと角度を部品に当てる
	void ApplyLeverRotation();

	// [Claude 12/25] プレイ中、カメラの右の向きからレバーの向きを決める。決められなければ false
	bool ComputeCameraLeverYaw(float& OutYaw) const;
	bool bLeverPitchReady = false;

	bool bPressed = false;
	bool bRestoring = false; // [Claude 12/12] セーブの復元中は音を鳴らさず、自動保存もしない
	bool bActive = false;

	// [Claude 12/4] Toggle / Reset 用: 前のフレームに物が乗っていたか（乗った瞬間だけ切り替えるため）
	bool bTouching = false;

	// [Claude 12/4] 物が乗った・当たった瞬間の処理（Toggle は切り替え、Reset は同じ謎解きの Toggle を戻す）
	void HandleTouchBegin();

	// 自分を含むグループのメンバー（単体なら自分だけ）
	TArray<TWeakObjectPtr<ABallSwitch>> GroupMembers;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlateMaterial;

	// 土台と金具の色付け用。マテリアル欄ではなく、毎回これから作る（BallDoor と同じ理由）
	UPROPERTY()
	TObjectPtr<UMaterialInterface> LookMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BaseMaterialInst;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ClampMaterialInst;

	// [Claude 12/25] レバーの色付け用
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeverBaseMaterialInst;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeverHousingMaterialInst;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeverHandleMaterialInst;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeverKnobMaterialInst;
};
