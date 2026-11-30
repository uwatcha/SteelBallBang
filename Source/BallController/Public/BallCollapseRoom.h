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

	// 落ちる速さ (cm/s)。落ち始めたタイルには当たり判定がない
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="1.0"))
	float FallSpeed = 1000.f;

	// この距離 (cm) だけ落ちたら消える
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float FallDistance = 2000.f;

	// 落ち始めてから消えるまでの秒数（表示だけ。Fall Distance ÷ Fall Speed）
	UPROPERTY(VisibleAnywhere, Transient, Category="Room|Collapse")
	float FallTime = 2.f;

	// 鉄球の中心がタイルの上面からこの高さ (cm) 以内に来たら「乗った」とみなす
	UPROPERTY(EditAnywhere, Category="Room|Collapse", meta=(ClampMin="0.0"))
	float TriggerHeight = 150.f;

	// ===== コンポーネント =====

	// 当たり判定のタイル。揺れの間も動かさない。ゲーム中は見えない（見た目は FallingTiles が受け持つ）
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Tiles;

	// 見た目のタイル（当たり判定なし）。ゲーム中だけ、タイルと同じ番号で1つずつ置き、揺れ・落下を表示する
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FallingTiles;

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
	FDelegateHandle RespawnHandle;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TileMaterial;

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
	void HandlePlayerRespawned(AController* Controller);
};
