// Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
// 崩れる床の部屋。BallRoom の1枚の床を、格子のタイルに差し替えた長方形の部屋。
// 鉄球がタイルに初めて乗ると、Collapse From の辺から反対側へ、床が消える線が伝播スピードで進む。タイルは線が来る少し前から揺れて予告する。
// U 字などの形は、この部屋を Room|Link で何部屋かつなげて作る（部屋ごとに、鉄球が乗ったときに崩れ始める）。
// 鉄球が復活すると、全部のタイルが元に戻る。床の穴（Floor Holes）は普通の部屋と同じ項目で設定でき、穴にかかったタイルはくり抜かれる（1つの穴が何枚ものタイルにまたがってよい）。

#pragma once

#include "CoreMinimal.h"
#include "BallRoom.h"
#include "BallCollapseRoom.generated.h"

class AController;
class UDynamicMesh;
class UDynamicMeshComponent;
class ABallCollapseRoom;
class USoundBase;

// 崩れが完全に終わった（全部のタイルが落ちきった）ときの通知。復活で元に戻るまで1回だけ
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCollapseFinished, ABallCollapseRoom*, Room);

UCLASS(PrioritizeCategories=("Room"))
class BALLCONTROLLER_API ABallCollapseRoom : public ABallRoom
{
	GENERATED_BODY()

public:
	ABallCollapseRoom();

	virtual void Tick(float DeltaSeconds) override;

#if WITH_EDITOR
	// 連動する値（時間 ⇔ 距離）を、変えた項目に合わせて計算し直す
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	// 崩れを止めて、全部のタイルを元に戻す（鉄球が復活したときに自動で呼ばれる）
	UFUNCTION(BlueprintCallable, Category="Room|Collapse")
	void ResetCollapse();

	// 崩れが完全に終わった（全部のタイルが落ちきった）ときに呼ばれる。Start After でつないだ次の部屋がこれを待つ
	UPROPERTY(BlueprintAssignable, Category="Room|Collapse")
	FOnCollapseFinished OnCollapseFinished;

	// 崩れが完全に終わったか
	UFUNCTION(BlueprintPure, Category="Room|Collapse")
	bool IsCollapseFinished() const { return bCollapseFinished; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BuildFloor() override;

	// ===== タイル =====

	// 崩れ始める辺。ここから反対側の辺へ向かって崩れる
	UPROPERTY(EditAnywhere, Category="Room|Collapse")
	ERoomSide CollapseFrom = ERoomSide::MinusX;

	UPROPERTY(EditAnywhere, Category="Room|Collapse")
	FLinearColor TileColor = FLinearColor(0.45f, 0.3f, 0.2f);

	// タイルどうしのすき間 (cm)。0 で見た目の区切りがなくなる
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float TileGap = 2.f;

	// ===== 崩れ方（伝播スピードが基準。下の「時間 ⇔ 距離」の組は、片方を変えるともう片方が自動で変わる） =====

	// 伝播スピード (cm/s)。床の当たり判定が消える線が、この速さで Collapse From の辺から反対側へ進む。
	// これを変えたときは、距離の側（Warning Distance・Tile Size・Start Grace Distance）はそのままで、時間の側を計算し直す
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="1.0"))
	float CollapseSpeed = 300.f;

	// 予告の時間（秒）。タイルが揺れ始めてから、床が消える線が来るまでの時間 ⇔ Warning Distance
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float ShakeTime = 0.5f;

	// 予告の距離 (cm)。床が消える線のこの距離だけ先から揺れ始める ⇔ Shake Time（= 伝播スピード × Shake Time）
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float WarningDistance = 150.f;

	// タイル1枚の大きさ (cm)。部屋の床をこの大きさの格子に分ける ⇔ Row Interval
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="20.0"))
	float TileSize = 200.f;

	// 1列が落ちる間隔（秒） ⇔ Tile Size（= Tile Size ÷ 伝播スピード）
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float RowInterval = 200.f / 300.f;

	// 鉄球が着地してから、1列目のタイルが落ちるまでの秒数（揺れは着地した時点で始まる） ⇔ Start Grace Distance
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float StartDelay = 0.5f;

	// 猶予の距離 (cm)。床が消える線は、着地した時点で辺のこの距離だけ手前から出発する ⇔ Start Delay（= 伝播スピード × Start Delay）
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float StartGraceDistance = 150.f;

	// 着地した時点で、辺からどこまでが一度に揺れ始めるか (cm)。0 なら1列目だけ
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float StartDistance = 0.f;

	// ===== 見た目だけ（崩れの速さには関係しない） =====

	// 揺れの大きさ (cm)。揺れるのは見た目だけで、当たり判定は動かない（揺れで鉄球を弾かないため）
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float ShakeAmount = 4.f;

	// オフにすると、着地してから Start Delay 秒のあいだは揺らさない（揺れは Start Delay が終わってから始まる）。
	// 揺れるのは見た目だけなので、崩れるタイミングは変わらない
	UPROPERTY(EditAnywhere, Category="Room|Collapse")
	bool bShakeDuringStartDelay = true;

	// 落ちる速さ (cm/s)。落ち始めたタイルには当たり判定がない
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="1.0"))
	float FallSpeed = 1000.f;

	// この距離 (cm) だけ落ちたら消える
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float FallDistance = 2000.f;

	// 落ち始めてから消えるまでの秒数（表示だけ。Fall Distance ÷ Fall Speed）
	UPROPERTY(VisibleAnywhere, Transient, Category="Room|Collapse")
	float FallTime = 2.f;

	// [12/2] 落ち始めたタイルに使うマテリアル（"Opacity" スカラーのパラメータを持つ半透明のもの）。空なら床と同じマテリアルのまま落ちる。
	// 初期値は MI_PrototypeGrid_Translucent_Gray
	UPROPERTY(EditAnywhere, Category="Room|Collapse")
	TObjectPtr<UMaterialInterface> FallingTileMaterial;

	// [12/2] 落ち始めたタイルの不透明度（マテリアルの "Opacity" パラメータに渡す。0 = 見えない、1 = 不透明）
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0", ClampMax="1.0", EditCondition="FallingTileMaterial != nullptr"))
	float FallingTileOpacity = 0.5f;

	// 鉄球の中心がタイルの上面からこの高さ (cm) 以内に来たら「乗った」とみなす
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float TriggerHeight = 150.f;

	// [Claude 12/6] タイルが落ち始めた瞬間に鳴らす音（空なら鳴らさない）。
	// 同じフレームに何枚落ち始めても1回だけ、落ち始めたタイルの真ん中の位置で鳴らす
	UPROPERTY(EditAnywhere, Category="Room|Collapse|Sound")
	TObjectPtr<USoundBase> CollapseSound;

	UPROPERTY(EditAnywhere, Category="Room|Collapse|Sound", meta=(ClampMin="0.0"))
	float CollapseSoundVolume = 1.f;

	// ===== 連鎖 =====

	// この部屋の崩れが終わってから崩れ始める。指定すると、鉄球が乗っても崩れ始めない（鉄球がいなくても崩れる）。
	// 連鎖のときは Start Delay を使わず、すぐに1列目が揺れ始める（待ち時間は Start After Delay で決める）
	UPROPERTY(EditInstanceOnly, Category="Room|Collapse|Chain")
	TObjectPtr<ABallCollapseRoom> StartAfter;

	// Start After が空のとき、このタグを持つ BallCollapseRoom を待つ（参照が消えたとき用の予備。None = 使わない）
	UPROPERTY(EditAnywhere, Category="Room|Collapse|Chain")
	FName StartAfterTag = NAME_None;

	// 待っている部屋の崩れが終わってから、崩れ始めるまでの秒数
	UPROPERTY(EditAnywhere, Category="Room|Collapse|Chain", meta=(ClampMin="0.0", Units="s"))
	float StartAfterDelay = 0.f;

	// ===== コンポーネント =====

	// 当たり判定のタイル。揺れの間も動かさない。ゲーム中は見えない（見た目は FallingTiles が受け持つ）
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Tiles;

	// 見た目のタイル（当たり判定なし）。ゲーム中だけ、タイルと同じ番号で1つずつ置き、揺れ・落下を表示する
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FallingTiles;

	// [12/2] 落ち始めたタイルの見た目（Falling Tile Material を付ける。当たり判定なし）。落ち始めたタイルを FallingTiles からここへ移す
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FadingTiles;

private:
	enum class ETileState : uint8 { Standing, Shaking, Falling, Gone };

	struct FTileRuntime
	{
		ETileState State = ETileState::Standing;
		float Timer = 0.f; // 揺れ始めてから / 落ち始めてからの秒数
	};

	// タイルの中心（ローカル座標、床の上面の高さ）、大きさ（部屋の端の半端なマスは小さい）、崩れ始める辺からの距離
	TArray<FVector> TileCenters;
	TArray<FVector2D> TileSizes;
	TArray<float> TileDistances;

	TArray<FTileRuntime> TileStates;
	bool bTriggered = false;
	float CollapseFront = 0.f; // 床が消える線が今どこまで来たか（辺からの距離）
	float ShakeHoldTimer = 0.f; // 残り何秒、揺れを止めておくか（bShakeDuringStartDelay がオフのとき）
	FDelegateHandle RespawnHandle;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TileMaterial;

	// [12/2] Falling Tile Material から作ったもの（不透明度を入れる）
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FallingTileMID;

	// [12/2] タイルの番号 → FadingTiles のインスタンス番号（まだ移していないタイルは INDEX_NONE）
	TArray<int32> TileFadeIndex;

	// 床の穴にかかったタイル（箱から穴をくり抜いたメッシュ）。タイルごとに1つ。ゲーム開始時と作り直しのたびに作り直す
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDynamicMeshComponent>> CutTileMeshes;

	// くり抜いたタイルの見た目（当たり判定なし。ゲーム中だけ作る）。CutTileMeshes と同じ番号
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDynamicMeshComponent>> CutTileVisuals;

	// タイルの番号 → CutTileMeshes の番号（穴にかかっていないタイルは INDEX_NONE）
	TArray<int32> TileCutIndex;

	// 穴の柱の形を作る作業用のメッシュ
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMesh> HoleTool;

	void BuildTiles();
	void DestroyCutTileMeshes();
	UDynamicMeshComponent* GetCutTileMesh(int32 Index) const;
	UDynamicMeshComponent* GetCutTileVisual(int32 Index) const;
	bool IsBallOnTiles() const;
	FTransform MakeTileTransform(int32 Index, float ZOffset) const;
	// [12/2] 落ち始めたタイルの見た目を、半透明のマテリアルのものに切り替える
	void SwitchToFallingLook(int32 Index);
	void HandlePlayerRespawned(AController* Controller);

	// 崩れ始める（着地のときと同じ。InStartDelay 秒後に1列目が落ちる）
	void StartCollapse(float InStartDelay);
	// Start After / Start After Tag から待つ部屋を決める（なければ nullptr）
	ABallCollapseRoom* ResolveStartAfter() const;
	// 待つ部屋をたどって自分に戻ってくるか（自分自身を指す・輪になっている）
	bool IsStartAfterLoop() const;
	// 待っている部屋の崩れが終わった
	UFUNCTION()
	void HandleStartAfterFinished(ABallCollapseRoom* Room);
	void StartChainedCollapse();

	bool bCollapseFinished = false;
	// 連鎖で待っている部屋（BeginPlay で決める）
	TWeakObjectPtr<ABallCollapseRoom> ChainSource;
	FTimerHandle ChainTimer;
};
