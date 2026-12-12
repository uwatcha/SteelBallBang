// Author: Claude（Claude が実装。README.md「実装者の記録」参照）
// スイッチ（ABallSwitch）と連動し、条件を満たすと下に沈んで通れるようになる扉。
// 部屋の穴（Openings）に置ける物の親クラス ABallOpeningActor を継承する（12/2）。

#pragma once

#include "CoreMinimal.h"
#include "BallOpeningActor.h"
#include "BallSaveable.h" // [Claude 12/12]
#include "BallDoor.generated.h"

class ABallSwitch;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class ULineBatchComponent;
class USoundBase;

// [Claude 12/4] 扉がスイッチの何を見て開閉するか
UENUM(BlueprintType)
enum class EBallDoorSwitchCheck : uint8
{
	GroupActive UMETA(DisplayName="Group Active（グループのスイッチが全部押されたら）"),
	EachSwitchPressed UMETA(DisplayName="Each Switch Pressed（グループに入っていても、そのスイッチ単体が押されたら）"),
};

UCLASS(PrioritizeCategories=("Door"))
class BALLCONTROLLER_API ABallDoor : public ABallOpeningActor, public IBallSaveable
{
	GENERATED_BODY()

public:
	ABallDoor();

	virtual void Tick(float DeltaSeconds) override;

	// 今、開く条件を満たしているか
	UFUNCTION(BlueprintPure, Category="Door")
	bool IsOpenRequested() const { return bOpenRequested; }

	// 扉の大きさ (cm) を指定する。足元（アクターの位置）から上に立つ。BallRoom が穴に合わせるときに呼ぶ
	// Width = 壁に沿った幅（ローカル Y）、Height = 高さ、Thickness = 厚さ（ローカル X）
	virtual void FitSize(float Width, float Height, float Thickness) override;

	// [Claude 12/12] Trigger Box などから扉を直接開け閉めする（レベルブループリントから呼ぶ）。
	// true = 開く（沈む）/ false = 閉じる。スイッチ連動の判定とは別に、状態を直接上書きする
	UFUNCTION(BlueprintCallable, Category="Door")
	void SetOpenRequested(bool bOpen);

	// [Claude 12/12] セーブ: Set Open Requested で開け閉めした扉だけ保存する（スイッチ連動の扉はスイッチ側の保存で戻る）
	virtual bool BallSave(FBallSavedActor& Out) const override;
	virtual void BallLoad(const FBallSavedActor& In) override;

	// [Claude 12/2] 沈んだ扉が入るので、穴の下の壁は作らない
	virtual bool NeedsSpaceBelow() const override { return true; }

protected:
	virtual void BeginPlay() override;

	// エディタ上でも色を反映するため
	virtual void OnConstruction(const FTransform& Transform) override;

	// ===== エディタで設定する値 =====

	// 連動するスイッチ。グループのスイッチは、どれか1つを入れればよい（グループ全体の状態が届く）
	UPROPERTY(EditInstanceOnly, Category="Door")
	TArray<TObjectPtr<ABallSwitch>> Switches;

	// スイッチの「Group Name」と同じ名前を入れると、その名前のスイッチ全部と連動する（ゲーム開始時に探す）。
	// アクタ参照（Switches）と違って、BP を編集・コンパイルしても外れない。
	// 単体のスイッチにも、扉ごとに別の名前（例: A、B）を付けて使う
	UPROPERTY(EditAnywhere, Category="Door")
	FName SwitchGroupName = NAME_None;

	// true: 入れたスイッチが全部 ON で開く / false: どれか1つが ON で開く
	UPROPERTY(EditAnywhere, Category="Door")
	bool bRequireAllSwitches = true;

	// [Claude 12/4] スイッチの何を見るか。
	// Group Active: グループに入ったスイッチは、同じグループが全部押されたときだけ ON（今までどおり）
	// Each Switch Pressed: グループに関係なく、連動するスイッチそれぞれが押されたかで判定する
	// （グループで別の扉を開けるスイッチを、この扉では単体で使いたいとき）
	UPROPERTY(EditAnywhere, Category="Door")
	EBallDoorSwitchCheck SwitchCheck = EBallDoorSwitchCheck::GroupActive;

	// [Claude 12/4] 上の Switch Group Name に加えて、ほかの名前のスイッチとも連動する。
	// Toggle のスイッチを複数の扉で共有するときは、スイッチごとに別の Group Name を付け、扉側でここに並べる
	UPROPERTY(EditAnywhere, Category="Door")
	TArray<FName> MoreSwitchGroupNames;

	// [Claude 12/4] オン: 連動するスイッチのうち ON の数が奇数なら開く・偶数なら閉じる（Require All Switches は見ない）。
	// Toggle のスイッチと組み合わせると、どのスイッチを押しても、この扉の開閉が入れ替わる
	UPROPERTY(EditAnywhere, Category="Door")
	bool bOpenWhenOddCount = false;

	// [Claude 12/4] オン: 開く・閉じるの条件を逆にする（最初から開いている扉を作る）
	UPROPERTY(EditAnywhere, Category="Door")
	bool bStartOpen = false;

	// 開くとき（下に沈むとき）の速さ (cm/秒)
	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="1.0"))
	float OpenSpeed = 300.f;

	// 閉じるとき（上に戻るとき）の速さ (cm/秒)。Keep スイッチから離れたときに使う
	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="1.0"))
	float CloseSpeed = 300.f;

	// 沈む距離 (cm)。0 なら扉の高さぶん自動で沈む
	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="0.0"))
	float OpenDistance = 0.f;

	// 開き始めるまでの待ち時間 (秒)
	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="0.0"))
	float OpenDelay = 0.f;

	// 扉の色
	UPROPERTY(EditAnywhere, Category="Door|Color")
	FLinearColor DoorColor = FLinearColor(0.1f, 0.3f, 1.f);

	// 色を付ける元のマテリアル（"Color" ベクトルパラメータを持つもの）。
	// 扉のマテリアルは毎回ここから作り直すので、メッシュのマテリアル欄は触らなくてよい
	UPROPERTY(EditAnywhere, Category="Door|Color")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	// [Claude 12/6] 開き始めた（沈み始めた）瞬間に、扉の位置で鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Door|Sound")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, Category="Door|Sound", meta=(ClampMin="0.0"))
	float OpenSoundVolume = 1.f;

	// [Claude 12/6] 閉じ始めた（上がり始めた）瞬間に、扉の位置で鳴らす音（空なら鳴らさない）
	UPROPERTY(EditAnywhere, Category="Door|Sound")
	TObjectPtr<USoundBase> CloseSound;

	UPROPERTY(EditAnywhere, Category="Door|Sound", meta=(ClampMin="0.0"))
	float CloseSoundVolume = 1.f;

	// [Claude 12/6] ゲーム中、連動するスイッチからこの扉まで線を引く（どのスイッチがどの扉に効くかを見せる）
	UPROPERTY(EditAnywhere, Category="Door|Switch Line")
	bool bShowSwitchLines = false;

	// スイッチが押されていないときの線の色
	UPROPERTY(EditAnywhere, Category="Door|Switch Line", meta=(EditCondition="bShowSwitchLines"))
	FLinearColor SwitchLineColor = FLinearColor(0.1f, 0.3f, 1.f);

	// スイッチが押されているときの線の色（扉の Switch Check の設定に合わせて、ON かどうかを見る）
	UPROPERTY(EditAnywhere, Category="Door|Switch Line", meta=(EditCondition="bShowSwitchLines"))
	FLinearColor SwitchLineActiveColor = FLinearColor(1.f, 0.8f, 0.1f);

	// 線の太さ (cm)
	UPROPERTY(EditAnywhere, Category="Door|Switch Line", meta=(EditCondition="bShowSwitchLines", ClampMin="0.0"))
	float SwitchLineThickness = 2.f;

	// 線の両端を床から浮かせる高さ (cm)。スイッチ側はスイッチの位置、扉側は扉の足元（アクターの位置）から測る
	UPROPERTY(EditAnywhere, Category="Door|Switch Line", meta=(EditCondition="bShowSwitchLines"))
	float SwitchLineHeight = 10.f;

	// オン: 壁などに隠れても、線を手前に描く
	UPROPERTY(EditAnywhere, Category="Door|Switch Line", meta=(EditCondition="bShowSwitchLines"))
	bool bSwitchLineOnTop = false;

	// ===== コンポーネント =====

	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<USceneComponent> Root;

	// 扉の本体（当たり判定あり）。大きさは「スケール」で変える
	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

private:
	// スイッチの OnActiveChanged から呼ばれる
	UFUNCTION()
	void HandleSwitchChanged(ABallSwitch* Switch, bool bActive);

	// スイッチの状態から、開くかどうかを決め直す
	void EvaluateSwitches();

	void ApplyColor();

	// [Claude 12/6] スイッチからの線を描き直す（スイッチの ON/OFF で色が変わる）
	void DrawSwitchLines();

	// 線を描くコンポーネント（bShowSwitchLines のときだけ BeginPlay で作る）
	UPROPERTY(Transient)
	TObjectPtr<ULineBatchComponent> SwitchLines;

	bool bOpenRequested = false;
	bool bSetByCall = false; // [Claude 12/12] Set Open Requested で変えたか

	// 実際に連動するスイッチ（Switches と、SwitchGroupName で見つけたもの）
	UPROPERTY(Transient)
	TArray<TObjectPtr<ABallSwitch>> LinkedSwitches;

	// 開く条件を満たしてからの経過時間（OpenDelay 用）
	float OpenRequestedTime = 0.f;

	// 閉じているときの扉のワールド位置
	FVector ClosedLocation = FVector::ZeroVector;

	// 実際に沈む距離（OpenDistance が 0 なら扉の高さ）
	float ActualOpenDistance = 0.f;

	// 今どれだけ沈んでいるか (cm)
	float CurrentOffset = 0.f;

	// [Claude 12/6] 今動いている向き（+1 = 開く、-1 = 閉じる、0 = 止まっている）。動き出し・向きが変わった瞬間に音を鳴らすため
	int32 MoveDirection = 0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DoorMaterial;
};
