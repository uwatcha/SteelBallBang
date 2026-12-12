// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照。メンバーごとの作者は「// --- [User] ---」「// --- [Claude] ---」の区切りを参照）
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ABallGameMode.generated.h"

class APlayerStart;
class USoundBase; // [Claude 12/6]

// --- [User] ---
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPawnDied, AController*);
// --- [Claude] ---
// [Claude] 鉄球が復活した（チェックポイントで出し直した）ときの通知。死んだら元に戻したいギミックが受け取る
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPlayerRespawned, AController*);
// [Claude] 今のチェックポイントが別のチェックポイントに変わったときの通知（鉄球のフキダシが受け取る。ワープでは呼ばない）
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCheckpointChanged, APlayerStart*);

UCLASS()
class BALLCONTROLLER_API ABallGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
	public:
		// --- [User] ---
		ABallGameMode();

		// --- [Claude] ---
		// [Claude] 毎フレーム、鉄球がどの BallRoom の生存範囲にもいなければ死なせ、果てのない落下死の判定より下なら最初の部屋で復活させる
		virtual void Tick(float DeltaSeconds) override;
		// --- [User] RespawnPlayer・OnPawnDied（説明コメントは Claude） ---
		bool RespawnPlayer(AController* Controller);
		// [Claude] 鉄球が死んだとき（RequestRespawn の時点）に通知する
		FOnPawnDied OnPawnDied;
		// --- [Claude] ここからクラスの終わりまで ---
		// [Claude] 鉄球が復活したときに通知する（崩れる床などを元に戻すときに使う）
		FOnPlayerRespawned OnPlayerRespawned;
		// [Claude] 鉄球がチェックポイントの箱に入って、今のチェックポイントが変わったときに通知する
		FOnCheckpointChanged OnCheckpointChanged;

		// [Claude] ここから
		// Delay 秒たったら RespawnPlayer する。鉄球が落ちて死んだときに呼ぶ（秒数は鉄球の DataAsset の RespawnDelay）
		void RequestRespawn(AController* Controller, float Delay);

		// Player Start Tag が RoomTag の PlayerStart（チェックポイント）を今のチェックポイントにして、そこにリスポーンする
		bool WarpToRoom(AController* Controller, FName RoomTag);

		// 今のチェックポイント。リスポーンするときの場所。nullptr なら最初の PlayerStart
		APlayerStart* GetCurrentCheckpoint() const;
		void SetCurrentCheckpoint(APlayerStart* Checkpoint);

		// WorldLocation が、どれかの BallRoom の生存範囲の中にあるか（鉄球のほか、鉄箱が穴に落ちたかの判定にも使う）。
		// BallRoom が1つもないレベルでは常に true
		bool IsInsideAnySafeZone(const FVector& WorldLocation) const;

		// [Claude 12/6] チェックポイントを更新した音を鳴らす（BallCheckpoint が初めて今のチェックポイントになったときに呼ぶ）
		void PlayCheckpointSound();
		// [Claude 12/6] 「部屋の外に出たら死ぬ」判定のオン・オフ。クリア演出（BallGoal）で鉄球を打ち上げる間は切る
		void SetOutOfBoundsCheckEnabled(bool bEnabled) { bOutOfBoundsCheckEnabled = bEnabled; }
		// [Claude] ここまで

protected:
	// [Claude 12/6] 鉄球が落ちて死んだ瞬間（RequestRespawn の時点）に鳴らす音（UI の音として 2D で鳴らす。空なら鳴らさない）。
	// BP_SteelBallGameMode のクラスのデフォルトで設定する
	UPROPERTY(EditAnywhere, Category="Sound")
	TObjectPtr<USoundBase> FallSound;

	UPROPERTY(EditAnywhere, Category="Sound", meta=(ClampMin="0.0"))
	float FallSoundVolume = 1.f;

	// [Claude 12/6] チェックポイントを更新したときに鳴らす音（2D。空なら鳴らさない）。
	// 一度更新したチェックポイントに戻ってきたときは鳴らない。チェックポイントは部屋の子アクターなので、ここで一括で設定する
	UPROPERTY(EditAnywhere, Category="Sound")
	TObjectPtr<USoundBase> CheckpointSound;

	UPROPERTY(EditAnywhere, Category="Sound", meta=(ClampMin="0.0"))
	float CheckpointSoundVolume = 1.f;

protected:
	// [Claude 12/7] ゲーム開始時のフェードイン（鉄球が落ちている間に、黒い画面がだんだん晴れる）
	virtual void BeginPlay() override;

	// [Claude 12/7] フェードインにかける時間（秒）。0 ならフェードしない
	UPROPERTY(EditAnywhere, Category="FadeIn", meta=(ClampMin="0.0", Units="s"))
	float FadeInTime = 2.f;

	// [Claude 12/7] 晴れ始めるまで、真っ暗のまま待つ時間（秒）
	UPROPERTY(EditAnywhere, Category="FadeIn", meta=(ClampMin="0.0", Units="s"))
	float FadeInDelay = 0.2f;

	// [Claude 12/7] フェードの色（タイトル画面の背景色に合わせる）
	UPROPERTY(EditAnywhere, Category="FadeIn")
	FLinearColor FadeInColor = FLinearColor::Black;

	// [Claude 12/12] タイトルから始めたとき、明るくなり始めるまで右下に出す表示
	UPROPERTY(EditAnywhere, Category="FadeIn")
	TSubclassOf<class UUserWidget> LoadingWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<class UUserWidget> LoadingWidget;

	// [Claude] 最初に出てくる場所を選ぶ。標準ではすべての PlayerStart（チェックポイントも含む）からランダムに選ぶので、
	// 今のチェックポイントがあればそこを、なければチェックポイントではない普通の PlayerStart を返す
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private: 
	// [Claude] 今のチェックポイント（BallCheckpoint が鉄球が入ったときに設定する）
	TWeakObjectPtr<APlayerStart> CurrentCheckpoint;

	// [Claude] レベルの一番低い BallRoom の床の下面の高さ。最初の Tick で一度だけ求める（部屋はゲーム中に動かない）
	bool bHasLowestRoomZ = false;
	float LowestRoomZ = 0.f;
	// [Claude 12/6] false の間は CheckBallOutOfBounds が何もしない（SetOutOfBoundsCheckEnabled）
	bool bOutOfBoundsCheckEnabled = true;

	// [Claude] 鉄球の生存範囲と、果てのない落下死の判定を調べる
	void CheckBallOutOfBounds();

	// [Claude 12/7] FadeInDelay のあとに、フェードを解き始める
	void StartFadeIn();
	FTimerHandle FadeInTimer;

	// [Claude] RequestRespawn のタイマー
	FTimerHandle RespawnTimer;
	// [Claude 12/12] 鉄球を出せなかったときの再試行
	FTimerHandle RespawnRetryTimer;
	int32 RespawnRetryCount = 0;
};
