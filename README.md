# SteelBallBang

## 実装者の記録（User / Claude）

2026-11-22 に学習モードを終了しました。これ以降は次の分担で開発します。

- **User（自分）が手で書く:** Pawn（鉄球）の基本動作だけ
- **Claude が主体で書く:** ステージギミックなど、それ以外の機能（時間短縮のため）

### ルール

- コードファイルの **1行目** に、誰が書いたかをコメントで書く
  - `// Author: User` … 自分が書いた
  - `// Author: Claude` … Claude が書いた
  - `// Author: User + Claude` … 自分が主体で、一部を Claude が書いた（どこを書いたかは下の表に書く）
  - `// Author: UE Template` … UE が自動で作ったファイル
- 新しいファイルを作ったら、1行目のコメントを付けて、下の表にも1行足す
- 既存のファイルを Claude が書き換えたときは、表の「Claude が書いた部分」に追記する
- 誤字の修正や、名前の一括置換のような機械的な変更は、作者を変えない

### ファイルごとの記録（2026-11-25 時点）

判断の材料は、git の履歴と、Claude のプロジェクトのスレッドでのやり取りです。

- **関数単位の作者は、各ファイル内の `[User]` / `[Claude]` コメントを参照してください。** `User + Claude` のファイル（`SteelBallPawn`・`CursorController`・`ABallGameMode`・`MyPrimaryDataAsset.h`）では、`.cpp` の各関数の直前に `// [User]` / `// [Claude]` / `// [User + Claude] <Claude が変えた所>` を、`.h` ではメンバーのまとまりごとに `// --- [User] ---` / `// --- [Claude] ---` の区切りを付けています（2026-12-06）。`// [Claude] ここから` 〜 `// [Claude] ここまで` の範囲は、中の関数もすべて Claude です。
- `[User]` の関数でも、画面のデバッグ表示を `SB_SCREEN` マクロに置き換えた変更（11/29）のような機械的な置き換えは Claude が行っています（作者は変えていません）。
- **ユーザーが自分で書いたコードの最終時点は、git タグ `user-own-code`（83786ca、2026-11-23）を参照してください。** このコミットの Source は、学習モード中の最後のコード変更 ca68c6c（11/20）に Author コメントを足しただけです。ただし、この時点にも下の表に書いた Claude の部分（11/07 の `Move` の画面表示、11/18 の Damping の切り替えと A案など）が少し含まれています。

| ファイル | 作者 | Claude が書いた部分 |
|---|---|---|
| `Public/SteelBallPawn.h` / `Private/SteelBallPawn.cpp` | User + Claude | `Move` のデバッグ出力を画面表示に書き換え（スレッド『鉄球Moveのデバッグ出力を画面表示に』11/07、939ad81）。Linear / Angular Damping の切り替え（`DampType` と `ApplyTuningData`・`SwitchDamp` の該当部分、11/18、54b1a0b）。`Die()` 冒頭のデバッグ表示（11/20）。Kill Z より下に落ちたときに `Die()` してリスポーンを頼む `FellOutOfWorld()` の上書き（スレッド『部屋へのワープとリスポーンを作る』11/27）。`Die()` の書き直し（鉄球を消さずに落とし続け、カメラを切り離してその場に残す。`bIsDead` / `IsDead()`）、落ちていく鉄球の方へカメラを向ける `UpdateDeathCamera()` と `DeathCameraTurnSpeed`、`RespawnDelay` を GameMode に渡す処理、`WorldKillDepth` と `GetWorldKillDepth()`、死んでいる間は `Move()` で力をかけない分岐（スレッド『部屋へのワープとリスポーンを作る』11/27）。`UCLASS` の `PrioritizeCategories`（BP で設定する項目を詳細パネルの上に出す。スレッド『い、うの部屋作成』11/25）。`ApplyBallSize()`（DataAsset の直径に合わせて拡大縮小し、底の高さを保つ）と `ApplyCameraArmLength()`（SpringArm の長さを反映）、`ApplyTuningData` からの呼び出し（スレッド『鉄球の大きさとForce上限をDataAssetで調整』11/25）。`MaxSpeedRate` / `SetMaxSpeedRate()` / `GetCurrentMaxSpeed()` と、`RemoveAccelerationAtMaxSpeed()` の比較を `GetCurrentMaxSpeed()` に変更（カーソルの距離で速度の上限を変える。同スレッド 11/25）。`IsGrounded()` と `GroundCheckMargin`（11/25 に定数から DataAsset の値に変更。スレッド『部屋Dの坂の部屋を作る』）、`GravityZ` と `ApplyGravity()`（ワールドの重力を切って DataAsset の重力を毎フレーム加える。同スレッド 11/25）、`Move()` と `Tick()` の Force / Velocity のベクトルと大きさの画面表示（同スレッド 11/25）、`Move()` で空中なら Force を 0 にする分岐と `IsGrounded` の画面表示（スレッド『空中ではForceを渡さないようにする』11/25。自分で書き直す予定、下の「自分で実装し直したいこと」参照）。能力のキーを登録する `SetupPlayerInputComponent()`、速度の上限にかける倍率 `SetSpeedCapMultiplier()` / `ClearSpeedCapMultiplier()` / `GetSpeedCapMultiplier()`（`GetCurrentMaxSpeed()` に掛ける）、坂の部屋から呼ぶ `ApplySlopeSpeedLimit()`、画面のデバッグ表示を `SB_SCREEN` マクロに置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。`IsGrounded()` を private から public に移動（スピードブースターから接地を確かめるため。スレッド『スピードブースターの加速を設計する』12/2）。`IsGrounded()` を真下の線から Sphere Trace（`SweepSingleByChannel`）に書き換え、当たった面の傾きと面に垂直なすき間で判定する形に変更、`MaxGroundAngle` を追加（急な坂でも接地になるように。スレッド『急な坂での接地判定を改良』12/4）。自力で登れない坂のための `BlockUphillForce()` / `RemoveBlockedUphillForce()`・`BlockedUphillDir`・`BlockedUphillTime` と、`Move()` で操作の力に `RemoveBlockedUphillForce` をかける1行（スレッド『板状の片面バンパーを作る』12/5）。レールに乗っている間は接地扱いにし、坂の部屋の登れない坂の制限も外す `SetRailRiding()` / `IsRailRiding()`・`RailRidingTime` と、`IsGrounded()`・`RemoveBlockedUphillForce()` の冒頭の1行（スレッド『金属レールを作る』12/6）。Damp中だけ摩擦を強くする DampPhysMaterial と SwitchDamp の差し替え（スレッド『Stop ball faster when damping』12/7）。`PossessedBy` の引数名の変更（Windows のビルドで出る C4458 の修正、12/12）。高速で着地した時の弾みを消す `SuppressLandingBounce()`・`PrevVelocityZ`（DataAsset の `bSuppressLandingBounce` / `LandingBounceMinFallSpeed`。スレッド『落下時の弾みを抑える』12/12）。`SuppressLandingBounce()` を、速い落下の後 0.2 秒の間に上向きになったら接地の判定なしで消す形に変更し、`BounceWatchRemaining` を追加。弾みを 0 にせず `LandingBounceSpeed`（DataAsset）の速さにする（同スレッド 12/12） |
| `Public/CursorController.h` / `Private/CursorController.cpp` | User + Claude | `BindSteelBallDelegates()` / `UnbindSteelBallDelegates()`（スレッド『マウス中心点時に減衰させる機能』A案、11/18）。`UpdateCursorVector()` の `ClampScalarToMax` 表示（11/15）。`IA_DebugKill` のハンドル保存と解除、`IA_DebugRespawn` を一度だけバインドするフラグ、`OnDebugRespawn()` 冒頭のデバッグ表示（スレッド『Controllerで複数IMCを切り替えてIAをバインド』11/20、ca68c6c）。`UCLASS` の `PrioritizeCategories`（BP で設定する項目を詳細パネルの上に出す。スレッド『い、うの部屋作成』11/25）。`ScaleByForceCurve()` / `GetCursorDistanceRatio()` / `ReticleCircleWidgetName` と、`UpdateCursorVector()` のサークル内の分岐（中心点に近いほど Force の上限を小さくする。スレッド『鉄球の大きさとForce上限をDataAssetで調整』11/25）。`SpeedRate` と `SetMaxSpeedRate` の呼び出し（速度の上限もカーブで変える。同スレッド 11/25）。`IMC_Debug` を Shipping ビルドでは登録しない分岐、画面のデバッグ表示を `SB_SCREEN` マクロに置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。`Tick()` で一時停止中は `Move()` を呼ばない分岐（一時停止中に AddForce がたまり、再開時に急加速していたため。スレッド『能力説明パネルの作成』12/5）。`UpdateCursorVector()` / `GetCursorDistanceRatio()` で OS のマウス位置の代わりに `UBallCursorComponent` の仮想カーソルの位置を読む変更（Windows 版でカーソルが外周円で止まる対策。スレッド『Windowsでカーソルが止まる原因を探す』12/18） |
| `Private/ABallGameMode.cpp` | User + Claude | `RespawnPlayer()` の書き直し（Pawn がいなくても `RestartPlayer` する形、`AController` の null チェック。11/20、ca68c6c）。`RespawnPlayer()` で今のチェックポイントに復活させる分岐、`RequestRespawn()`（鉄球の DataAsset の RespawnDelay 秒後にリスポーン）、`WarpToRoom()`（Player Start Tag で探したチェックポイントへワープ）、`Get/SetCurrentCheckpoint()`、`Tick()` / `CheckBallOutOfBounds()`（どの部屋の生存範囲にもいなければ死なせ、一番低い部屋の WorldKillDepth 下より落ちたら最初の部屋で復活）、`RespawnPlayer()` で古い鉄球を `Die()` ではなく Destroy する変更、出す場所が物に埋まっていて鉄球を出せなかったときのエラー表示、`ChoosePlayerStart_Implementation()`（最初はチェックポイントではない PlayerStart から出る）（スレッド『部屋へのワープとリスポーンを作る』11/27）。`IsInsideAnySafeZone()`、`OnPawnDied` / `OnPlayerRespawned` の通知、`RespawnPlayer()` の引数名を `Controller` に変更、画面表示を `SB_SCREEN_MSG` に置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。落ちて死んだときの音 `FallSound`・チェックポイント更新の音 `PlayCheckpointSound`（スレッド『効果音スロットの追加』12/6）。`SetCurrentCheckpoint()` でチェックポイントが変わったときに `OnCheckpointChanged` を通知（スレッド『鉄球のフキダシ』12/6）。12/6 SetOutOfBoundsCheckEnabled（クリア演出の間は生存範囲の判定を止める）。12/7 開始時のフェードイン `BeginPlay()` / `StartFadeIn()`。`IsInsideAnySafeZone()` が BallMagnetRail（レールの周り）と BallSafeZone（生存範囲の箱）も調べる変更（スレッド『金属レールを作る』12/6） |
| `Public/ABallGameMode.h` | User + Claude | 上の関数の宣言と `CurrentCheckpoint`・`RespawnTimer`・`LowestRoomZ`（スレッド『部屋へのワープとリスポーンを作る』11/27）。`IsInsideAnySafeZone()`・`OnPlayerRespawned` の宣言、使っていない `PlayerController` を削除（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。効果音の設定 `FallSound`・`FallSoundVolume`・`CheckpointSound`・`CheckpointSoundVolume`（`Sound`）と `PlayCheckpointSound`（スレッド『効果音スロットの追加』12/6）。`FOnCheckpointChanged` / `OnCheckpointChanged` の宣言（スレッド『鉄球のフキダシ』12/6）。12/6 SetOutOfBoundsCheckEnabled と bOutOfBoundsCheckEnabled（クリア演出の間は生存範囲の判定を止める）。12/7 開始時のフェードインの設定 `FadeInTime`・`FadeInDelay`・`FadeInColor` |
| `Public/MyPrimaryDataAsset.h` | User + Claude | `ESteelBallDampType` と `DampType`（11/18、54b1a0b）。`BallDiameter`・`CameraArmLength`・`ForceCurve` とコンストラクタ（スレッド『鉄球の大きさとForce上限をDataAssetで調整』11/25）。`SpeedCurve`・`bUseForceCurveForSpeed`（同スレッド 11/25）。`DeathCameraTurnSpeed`・`RespawnDelay`・`WorldKillDepth`（スレッド『部屋へのワープとリスポーンを作る』11/27）。`BumperBounceSpeed`・`BumperCooldown`（スレッド『い、うの部屋作成』11/25）。マグネティックフォースの項目 `Ability|MagneticForce`（`MFRange`・`MFReleaseDistance`・`MFHoldDistance`・`MFMaxPullAcceleration`・`MFPullDamping`・`MFInRangeCurve`・`MFOutOfRangeCurve`・`bMFHorizontalOnly`・`MFTargetTag`・`MFFieldColor`・`MFFieldOpacity`）と、2つのカーブの初期値をコンストラクタに追加（スレッド『部屋Eを作る』11/27）。`MFFieldColor`・`MFFieldOpacity` を消し、雷のエフェクトの項目 `Ability|MagneticForce|Lightning`（`MFLightningColor`・`MFLightningOpacity`・`MFLightningWidth`・`MFLightningGlowWidth`・`MFLightningGlowOpacity`・`MFLightningSegmentLength`・`MFLightningJitter`・`MFLightningRefreshInterval`・`MFLightningStrands`）を追加（スレッド『MFのグラフィックの向上』12/3）。`GroundCheckMargin`（接地判定の余裕）、`GravityZ`（鉄球だけの重力）と、坂で止まる重力の計算ツール `Tool|GravityCalculator` の項目・ボタン（`Calc*`、`LoadCurrentValuesToCalculator`、`ApplyGravityFromCalculator`、GravityZ の直接入力 `CalcGravityZInput` / `ApplyGravityZInput` と初期値に戻す `ResetGravityZ`、`PostLoad`、`PostEditChangeProperty`。中身は `Private/MyPrimaryDataAsset.cpp`）（スレッド『部屋Dの坂の部屋を作る』11/25）。スピードブースターの項目 `Ability|SpeedBooster`（`SBAcceleration`・`SBMaxSpeedRate`・`SBAccelerationCurve`・`SBMinDirectionSpeed`）と、カーブの初期値をコンストラクタに追加（スレッド『スピードブースターの加速を設計する』12/2）。カメラの遮蔽物を半透明にする項目 `Camera|Occlusion`（`bCameraOcclusionFade`・`CameraOcclusionOpacity`・`CameraOcclusionHoleRadius`・`CameraOcclusionHoleSoftness`・`CameraOcclusionMinHeight`）（スレッド『カメラ透過, 重なったアクタの見た目調整』12/2）。突進の閾値 `SBRamActiveTime`・`SBRamSpeed`（スレッド『スピードブースターと部屋の接続を作る』12/2）。接地とみなす床の最大の傾き `MaxGroundAngle` と、`GroundCheckMargin` の説明を「面に垂直なすき間」に変更（スレッド『急な坂での接地判定を改良』12/4）。SB のエフェクトの項目 `Ability|SpeedBooster|FX`（`SBFX*`。チャージ・ソニックブーム・風）（スレッド『SBのエフェクト作成』12/5）。MF の効果音 `MFStartSound`・`MFLoopSound`・`MFLoopFadeOutTime`・`MFEndSound`（`Ability|MagneticForce|Sound`）と SB の効果音 `SBChargeSound`・`SBChargeFadeOutTime`・`SBBoomSound`（`Ability|SpeedBooster|Sound`）、各音量（スレッド『効果音スロットの追加』12/6）。Damp中だけ摩擦を強くする DampPhysMaterial と SwitchDamp の差し替え（スレッド『Stop ball faster when damping』12/7）。小さい⚡の調整値 `MFSpark`（`Ability|MagneticForce|Spark`）・`RailSpark`（`Rail|Spark`）（スレッド『レールと鉄球から小さい⚡を出す』12/19） |
| `Private/MyPrimaryDataAsset.cpp` | Claude | ファイル全体（MyPrimaryDataAsset の重力計算ツールの処理。スレッド『部屋Dの坂の部屋を作る』11/25） |
| `Public/ReticleWidget.h` / `Private/ReticleWidget.cpp` | User | なし |
| `Public/BallAbilityComponent.h` / `Private/BallAbilityComponent.cpp` | Claude | ファイル全体（能力の共通の親クラス。取得の確認、キーを押した・離したの受け取り、IMC の追加、ほかの能力を探す `FindAbility`（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。Input Action を返す `GetInputAction()` を追加（スレッド『能力キーのHUDを左下に表示』12/4） |
| `Public/BallAbilityHUDComponent.h` / `Private/BallAbilityHUDComponent.cpp` | Claude | ファイル全体（画面左下の能力キー表示。BP_CursorController に付けるコンポーネントと、描くだけの全画面ウィジェット `UBallAbilityHUDWidget`。取得済みの能力ごとに、灰色に塗ったアイコンと、Enhanced Input に割り当てられたキーを台形のキーの形（スペースキーは角の丸い横長の長方形に「Space」）で描く。押している間は色が変わる。スレッド『能力キーのHUDを左下に表示』12/4。12/9: 先頭に常時表示の「一時停止」項目（縦棒2本の記号＋Pause Action のキー、なければ Esc）を追加） |
| `Public/BallSpeechBubbleComponent.h` / `Private/BallSpeechBubbleComponent.cpp` | Claude | ファイル全体（鉄球の頭の上に出すフキダシ。BP_CursorController に付けるコンポーネントと、全画面の Canvas Panel に角の丸い Border・Text Block・しっぽ（▼）を組み立てるウィジェット `UBallSpeechBubbleWidget`。`ABallGameMode` の `OnCheckpointChanged`（初めて来たチェックポイントだけ・出てきた直後は出さない）と `OnPawnDied` を受け取り、セリフをランダムに出す（同じセリフは続けない）。毎フレーム今の Pawn の上の位置を画面に写して置き、ポップイン・フェードアウト、一時停止中は隠す。スレッド『鉄球のフキダシ』12/6）。文字のセリフをやめて絵文字の画像（`CheckpointEmojis` / `FallEmojis`、`EmojiSize`）を Image で出す形に変更、`ShowEmoji` / `ShowRandomEmoji` / `ShowCheckpointEmoji` / `ShowFallEmoji`（`ShowText` は残す）、最初の部屋 A のチェックポイントは初めて更新されたときに出さない `SkipFirstCheckpointTags`（同スレッド 12/6）。しっぽの位置と角度 `TailOffset`・`TailAngle`（Render Transform で動かす。同スレッド 12/6） |
| `Scripts/ImportSpeechBubbleEmojis.py` | Claude | ファイル全体（フキダシの絵文字 `Content/UI/Emoji/Source/*.png`（Noto Emoji）を `/Game/UI/Emoji/T_Emoji_*` に UI 用のテクスチャとして読み込む。スレッド『鉄球のフキダシ』12/6） |
| `Public/SpeedBoosterComponent.h` / `Private/SpeedBoosterComponent.cpp` | Claude | ファイル全体（スピードブースター。キーを押している間、接地中なら進行方向（止まりかけはカメラの前方向）に加速し、速度の上限を `SBMaxSpeedRate` 倍に上げる。スレッド『スピードブースターの加速を設計する』12/2）。突進の判定 `CanBreakWall()`・`IsRamming()`・`OnRammingChanged`、押し続けた秒数 `ActiveTime`（スレッド『スピードブースターと部屋の接続を作る』12/2）。`GetActiveTime()`・`GetVelocityBeforePhysics()`（12/3）。銅鑼から呼ぶ `ResetActiveTime()`（スレッド『SBを止める銅鑼を作る』12/3。12/12 に当たった直後の速さ上限 PostHitClampTime/PostHitSpeedScale とログ bLogHit を追加）。突進中だけ鉄球の `Breakable` への反応を Overlap にする `ApplyRamCollision()`（スレッド『レンガの衝突判定を洗練する』12/3）。突進までの進み具合 `GetRamProgress()`（スレッド『SBのエフェクト作成』12/4）、`GetTuningData()`（同 12/5）。自力で登れない坂ではSBの加速からも登る向きを除く（スレッド『板状の片面バンパーを作る』12/5）。チャージの音を押した瞬間から鉄球に付けて鳴らし、突進開始か離すと止める `ChargeAudio`・`StopChargeSound`、突進開始の音（スレッド『効果音スロットの追加』12/6） |
| `Public/BallSparkComponent.h` / `Private/BallSparkComponent.cpp` | Claude | ファイル全体（小さい⚡を出しては消すエフェクト。⚡の形の板をいつもカメラに向けて ProceduralMeshComponent で毎フレーム作る。Unlit の M_MagneticField を白・不透明で使うので影の影響を受けない。⚡の長い向きを外向き（鉄球の中心から・レールと直角）にそろえる。調整値 `FBallSparkSettings` は DataAsset から毎フレーム読む。⚡の形をユーザーの画像に合わせ、半透明の中で一番手前に描く `SetTranslucentSortPriority`、DataAsset でマテリアルを選べる `Material`（地面にめり込まないよう Disable Depth Test のマテリアルを使う）。出る向きをランダムに傾ける `AngleRandom`。スレッド『レールと鉄球から小さい⚡を出す』12/19） |
| `Public/SpeedBoosterFXComponent.h` / `Private/SpeedBoosterFXComponent.cpp` | Claude | ファイル全体（SB のエフェクト。鉄球の BP に付けるコンポーネント。閾値の前は球に集まる線と縮む輪（チャージ）、突進中になった瞬間はその場に残る衝撃の輪と後ろ向きのトゲ（ソニックブーム）、突進中は球の前から後ろへ流れる線（風）を、ProceduralMeshComponent のカメラ向きの帯で描く。マテリアルは M_MagneticField を流用。スレッド『SBのエフェクト作成』12/4）。ソニックブームの出る位置を前へずらす `BoomForwardOffset` と、球について行く割合 `BoomFollowRate`（同スレッド 12/5）。風の線を、球の先端近くから球の表面に沿って回り込み後ろへ流れる道すじに変更（`WindStartAngle`。`WindSpawnAhead`・`WindBowStrength` は削除。同スレッド 12/5）。後ろで内側へ絞る `WindTailRadiusRate`・`WindNarrowDistance`、後ろの線の角度 `WindTailAngle`（同 12/5）。調整値を全て DataAsset（`Ability|SpeedBooster|FX`）へ移し、`TuningData`（空なら SpeedBoosterComponent のもの）から毎フレーム読むように変更（同 12/5） |
| `Public/CameraOcclusionFadeComponent.h` / `Private/CameraOcclusionFadeComponent.cpp` | Claude | ファイル全体（鉄球の BP に付けるコンポーネント。SpringArm の Do Collision Test をオフにしてカメラの距離を変えず、毎フレーム Material Parameter Collection `MPC_CameraOcclusion` に鉄球の位置・透かす半径・ぼかし幅・不透明度・下限の高さを書き込む（4つの値をまとめたベクトル `HoleParams` も書き込む）。透かすのはマテリアル側（カメラ→鉄球の線の近くで鉄球より手前のピクセルを DitherTemporalAA で抜く）。調整値は DataAsset。スレッド『カメラ透過, 重なったアクタの見た目調整』12/2） |
| `Public/BallDebug.h` / `Private/BallDebug.cpp` | Claude | ファイル全体（画面のデバッグ表示をコンソール変数 `sbb.Debug` で出し分けるマクロ `SB_SCREEN` / `SB_SCREEN_MSG`。Shipping では何も出さない（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29） |
| `Public/BallLog.h` | Claude | ファイル全体（`SB_LOG` マクロ。スレッド『UE_LOGに行数を出すマクロを作る』11/14、5977366） |
| `Public/BallSwitch.h` / `Private/BallSwitch.cpp` | Claude | ファイル全体（鉄球・鉄箱で押すスイッチ。Once/Keep × 単体/グループ、3色表示、`OnActiveChanged` で扉へ通知。スレッド『あの部屋のスイッチを作る』11/23。`GetGroupName()` はスレッド『い、うの部屋作成』11/25）。物が当たると押される `Trigger`（Press / Hit）・`MinHitSpeed`・`HitKeepSeconds`、`HandlePlateHit`・`SetPressed`・`OnConstruction`（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。台座 `BaseMesh`（台形の外側・縁・凹み・溝。`RecessDepth`・`GrooveWidth`・`RecessBevel`）・押されていないと飛び出し押すと沈む `ReleasedTopAboveRim`・`PressedTopAboveRim`・板の厚み `PlateThickness`（12/4）・4辺の金具 `ClampMeshes`・`Switch|Look` のパラメータ・`BuildLook`・`UpdateClampVisibility`（スレッド『スイッチのグラフィック作成』12/3）。押すたびに入れ替わる `Toggle` と、同じ `PuzzleName` の Toggle を戻す `Reset` のモード、`ToggleCooldown`・`bTouching`・`HandleTouchBegin`（スレッド『ダンジョン作成』12/4）。このスイッチが押された・戻った瞬間の音 `OnSound`・`OffSound`（`Switch|Sound`）、`PlayPressedSound`（スレッド『効果音スロットの追加』12/6）。溝・高さ・金具の寸法を保ったまま大きさを変える `PlateSize`（スレッド『スイッチのサイズをパラメータで変えられるようにする』12/12）。Toggle のときに板と台座を隠してレバーの見た目にする `bLeverLookForToggle`・`Switch|Lever` のパラメータ・`LeverBaseMesh` などのレバーの部品・`BuildLever`・Tick でレバーを倒す処理（スレッド『Toggle スイッチをレバーの見た目にする』12/25） |
| `Public/BallSwitchWire.h` / `Private/BallSwitchWire.cpp` | Claude | ファイル全体（スイッチから扉までスプラインに沿って線を引くアクター。両端をスイッチ・扉にくっつける `SnapEnds`、スイッチが押されると色が変わる、色・太さ・端の高さ・角を折るかなめらかか・手前に描くかを調整可能。同じ扉の線の終点を扉の幅の方向に並べる `DoorEndSpacing`・`GetDoorEndOffset`、扉に入る最後の線を直角にする `bStraightIntoDoor`、重なった線のチラつき防止と赤の優先 `OverlapStep`・`RedLift`・`GetOverlapLift`。スレッド『スイッチからドアまで線を引く』12/6） |
| `Public/BallMagnetRail.h` / `Private/BallMagnetRail.cpp` | Claude | ファイル全体（MF で吸い付く金属レール。スプラインに沿った管を ProceduralMesh で作り、MF を押している間に `CaptureRadius` 以内に入った球をレールに吸い付ける。速度をレールの向きにそろえ、`TwistCurve` で決めた側（上・下・横）へ寄せる。ねじれないように向きをレールに沿って回して求める `BuildSamples`。吸い付き中に SB を押すとレールに沿って加速。端を過ぎるか MF を離すと離れる。レールの周りに MF と同じ雷を描く。スレッド『金属レールを作る』12/6）。見た目を2本の鉄パイプにする `bTwinPipes`・`PipeSpacing`・`PipeRadius`（球が吸い付く高さで2本に触れる位置に置き、ねじれと一緒に回る。管を作る `BuildTube`。雷も左右のパイプに交互に巻き付く。当たり判定は `RailRadius` の管1本のまま、見えないセクションに残す）、レールの周りの生存範囲 `bSafeZone`・`SafeZoneRadius`・`IsInsideSafeZone`（吸い付いている間も生存範囲。選んでいるレールの生存範囲をエディタに描く `DrawSafeZoneInEditor`）（同スレッド 12/6）。MF なしでも乗れるようにした変更: 2本のパイプそのものに当たり判定（`bRailCollision` の初期値をオン、WorldStatic・全部 Block）、状態 `ERailState`（Magnet / Assist / Riding）で動かす `UpdateCling` の書き直し。MF なしで近づくと寄せて乗せ（`Rail|Ride` の `bAutoRide`・`RideCaptureRadius`・`RideBoardAngle`・`bBoardOnlyInAir`・`RideArriveDistance`）、乗ったあとはパイプの上を物理で転がり、レールに対して横向きの勢いだけ 0 にする（`RideBreakDistance` より離れたら降りる）。レールごとに MF で吸い付けるかを選ぶ `bAllowMagnetCling`、`IsBallRiding`、SB の加速をまとめた `ApplyBoost`（同スレッド 12/6）。吸い付く・乗る位置の高さを本当の球の半径とパイプの形から求める `GetClingHeight`・`GetPipeCenterHeight`（パイプの高さを決めた半径と球の大きさが違うと、乗る位置がパイプの中になって詰まっていた不具合の修正）と、TuningData が空のときの警告（同スレッド 12/6）。当たり判定を見えない管1本（セクション 2）に戻し、2本のパイプは見た目だけにした変更、乗っている間の補正を横向きだけにして管の真上へ戻す `RideCenteringRate`・`RideCenteringMaxSpeed`（上下には吸い付かない）、管に触れていれば接地していても乗り直せる変更、吸い付く側から外れたら降りる変更（同スレッド 12/6）。引っかかりを調べるデバッグ表示 `DrawRideDebug`（進む向きをふさぐ物・球の下の物・傾きと曲がり、引っかかり中のログ）と `DrawRailMarkers`（100cm ごとの距離の目盛り・スプラインの点・見えない当たり判定の管）（同スレッド 12/6）。乗っている間の作り直し: 物理の当たり判定は使わず（レールは接地の判定の Visibility にだけ反応）、見えない床を計算で支える（床にめり込んだら押し戻し、床に向かう速さだけ消す。引き付けはしない）。床の上ではレールの向きの変化だけ速度を回してカーブ・宙返りでも速さを保つ、前のフレームの位置の近くだけを探す `FindTrackedDistance`（宙返りの入口と出口が近くても飛ばない）、床から離れる・中心より下に回る・横に大きくずれたら降りる（同スレッド 12/6）。レール上での方向転換（引き返せるレールでは乗っている間に鉄球の `SetRailRiding` を呼んで接地扱いにする）、引き返せず下り坂の勢いで進むしかなくする `bNoReverse`（操作の力を無視し、乗った向きと逆の速さを消す。`TravelSign`・`LastAlongSpeed`）、端同士でレールをつなぐ `Rail|Link`（`NextRail`・`NextRailEnd`・`PrevRail`・`PrevRailEnd`・`bSnapToLinked`、端の点を相手に合わせる `SnapEndsToLinked`・`GetEndFrame`、端で次のレールへ乗り移る `TakeOverRide`）（同スレッド 12/6）。生存範囲を終点・始点からまっすぐ伸ばす `SafeZoneEndExtension`・`SafeZoneStartExtension` と `GetSafeZoneExtension`（つないでいる端では伸ばさない。エディタの表示にも描く）（同スレッド 12/6）。伸ばさないときの理由の文字表示。レールの形を部品（直線・左右上下のカーブ、角度・半径・Pitch）の並びから作る `Rail|Path`（`bUsePathSegments`・`Segments`・`PathMaxStepAngle`、`FRailPathSegment`・`ERailPathSegmentType`・`ERailTurnDirection`、`BuildSplineFromSegments`）（同スレッド 12/6）。部品ごとの傾斜 `Slope`（度。直線は坂、左右のカーブは一定の傾きのらせん、上下のカーブは全体を起こす）と、Segments に部品を足したとき一つ前の Slope を引き継ぐ `PostEditChangeProperty`（スレッド『金属レールの機能追加』12/6）。MF なしで乗せる（寄せる）のを、乗る面が上を向いている所だけにする `RideBoardMaxFloorAngle`（宙返りの横・てっぺんでは寄せない。同スレッド 12/6）。軽量化: 管のメッシュの輪の間隔 `MeshSpacing`（60cm。吸い付きの計算の `SampleSpacing` 20cm とは別）、見えない当たり判定の管の角の数 `CollisionSides`（6）。この2つは定数、`RailSides` の初期値を 12 から 8 に、`BeginPlay` でメッシュを作り直す（スレッド『Mac での負荷を調べる』12/15） 。管のメッシュ `RailMesh` を保存・コピーしないように変更（`bTransient`・`RF_TextExportTransient`、読み込み後は `PostRegisterAllComponents` で作る。保存サイズ・読み込みのメモリ・エディタの複製で固まる問題の対策。スレッド『ボールを止める的をダンパーの見た目に変える』12/19）。カメラから見てレールの横から、レールと直角に小さい⚡を出す `bShowSparks`・`UpdateSparks`・`SparkComponent`。`bAllowMagnetCling` がオンのレールだけ（小さい⚡のエフェクト（スレッド『レールと鉄球から小さい⚡を出す』12/19）） |
| `Public/BallSafeZone.h` / `Private/BallSafeZone.cpp` | Claude | ファイル全体（生存範囲だけを置く箱のアクター。当たり判定なし・ゲーム中は見えない。`IsInsideSafeZone` で、回転・スケールした箱の中にいるかを返す。スレッド『金属レールを作る』12/6） |
| `Public/BallDoor.h` / `Private/BallDoor.cpp` | Claude | ファイル全体（スイッチと連動して下に沈む扉。色・開く/閉じる速さ・沈む距離・待ち時間を調整可能。スレッド『あの部屋のスイッチを作る』11/24。開ききっても当たり判定を残す修正と、BallRoom から大きさを合わせる `FitSize`、グループ名でスイッチと連動する `SwitchGroupName` はスレッド『い、うの部屋作成』11/25）。親クラスを `ABallOpeningActor` に変更、`FitSize` を override、`NeedsSpaceBelow()`（スレッド『スピードブースターと部屋の接続を作る』12/2）。複数の名前のスイッチと連動する `MoreSwitchGroupNames`、ON の数が奇数で開く `bOpenWhenOddCount`、開閉を逆にする `bStartOpen`（スレッド『ダンジョン作成』12/4）。ゲーム中にスイッチから扉まで線を引く `bShowSwitchLines`（色・押されたときの色・太さ・高さ・手前に描くかを調整可能、`DrawSwitchLines`。12/6）。開き始め・閉じ始めの音 `OpenSound`・`CloseSound`（`Door|Sound`）、`MoveDirection`（スレッド『効果音スロットの追加』12/6）。Trigger Box などから直接開閉する `SetOpenRequested(bool)`（BlueprintCallable。スレッド『Triggerboxで扉を開けられるか調べる』12/12） |
| `Public/BallOpeningActor.h` | Claude | ファイル全体（部屋の穴に置ける物（扉・レンガの壁）の共通の親クラス。`FitSize`・`NeedsSpaceBelow`（スレッド『スピードブースターと部屋の接続を作る』12/2）） |
| `Public/BallBrickWall.h` / `Private/BallBrickWall.cpp` | Claude | ファイル全体（SB で突進したときだけ壊れるレンガの壁。一回り大きい判定 `BreakTrigger` に触れた瞬間に鉄球の `CanBreakWall()` を聞き、ぶつかる前に当たり判定を消す。壊れると小さい箱に分かれて飛び散り消える。音・`OnBroken`（スレッド『スピードブースターと部屋の接続を作る』12/2））。判定の中で突進中になったら壊す（`OnRammingChanged` を待つ）、判定を飛び越えて直接ぶつかったときも壊して速度を戻す `HandleWallHit`（12/3）。手前の判定 `BreakTrigger`・`BreakTriggerMargin` を廃止し、壁の Object Type を `Breakable` にして、突進中の鉄球が重なった瞬間に壊す `HandleWallOverlap` に変更（スレッド『レンガの衝突判定を洗練する』12/3） |
| `Public/BallCollision.h` | Claude | ファイル全体（独自の衝突チャンネル名 `ECC_Breakable`（= ECC_GameTraceChannel1）。チャンネル自体は `Config/DefaultEngine.ini` の `[/Script/Engine.CollisionProfile]` に追加。スレッド『レンガの衝突判定を洗練する』12/3） |
| `Public/BallCursorComponent.h` / `Private/BallCursorComponent.cpp` | Claude | ファイル全体（ゲーム専用のマウスカーソル。BP_CursorController に付けるコンポーネントと、画像を描く全画面ウィジェット `UBallCursorWidget`。OS のカーソルを隠し、矢印の画像をレティクルの中心→カーソルの向きに回して描く。矢印の凹んだ点（基準点）を外周円の内側に収め、OS のカーソル位置も円の上に戻す。Damping の中心点にある間は同じ色の円に差し替える。User の CursorController / ReticleWidget は変更せず読むだけ。スレッド『マウスカーソルの実装』12/4）。矢印と円を画像ではなく C++ で直接描く方式 `bDrawShape`（`MakeCustomVerts` で塗り、`MakeLines` で枠線）と、`Cursor|Shape` の `OutlineColor`・`OutlineWidth`・`ArrowTip`・`ArrowLeftWing`・`ArrowRightWing`・`CircleSegments`（同スレッド 12/5）。矢印の先端（円は中心）を OS のカーソル位置に合わせる `bAlignTipToMouse`（凹んだ点は先端からの長さ分を引いて円に収める）、ゲーム画面の外やフォーカスがないときは OS のカーソルに戻す `bShowSystemCursorOutsideViewport`（同スレッド 12/5）。カーソル位置を PlayerController のビューポート座標で読み、レティクルの中心を画面の中央にする変更（CursorController と揃えてずれを直す）と、確認用の `bShowCursorDebug`（同スレッド 12/5）。リスポーンしたらマウスカーソルを画面の中央（レティクルの中心点）に戻す `Cursor|Respawn` の `bResetMouseOnRespawn`・`ResetMouseDelay`（`ABallGameMode::OnPlayerRespawned` を受け取る。12/6）。ゴール到達時にカーソルを消す `SetCursorHidden`（BallGoal から呼ぶ [Claude 12/7]）。仮想カーソル方式に変更: OS のカーソルを `SetMouseLocation` で戻すのをやめ、Slate の入力プリプロセッサでマウスの移動量を受け取って自前の位置 `VirtualCursorPx` に足し、円に収める。感度 `CursorSensitivity`、位置を読む `GetCursorViewportPosition` / `GetGameCursorAbsolutePosition`（WBP_Reticle の IsMouseIn 用）。`bWarpMouseToCircle` は削除（Windows 版で円の外に出るとカーソルが止まったため。スレッド『Windowsでカーソルが止まる原因を探す』12/18）。プレイ中は `bShowMouseCursor` を false にしてマウスをキャプチャし Raw Input にする `SetGameplayMouseMode`（一時停止中・フォーカスなしでは OS のカーソルに戻す。隠れた OS のカーソルが画面の端で止まり、仮想カーソルが途中で動かなくなったため。同スレッド 12/18） |
| `Scripts/SwitchPuzzleSearch.py` / `Scripts/SwitchPuzzles/*.json` | Claude | ファイル全体（Toggle スイッチと扉の謎解きを全パターン調べ、良い問題と UE での設定を出すスクリプトと、案1・案2の設定例。スレッド『ダンジョン作成』12/4） |
| `Scripts/SwitchPuzzleLayoutSearch.py` / `Scripts/SwitchPuzzles/layout_*.json` | Claude | ファイル全体（マス目の候補から、部屋の位置・数、扉・スイッチの位置・数、担当の扉、最初に開いている扉まで全パターン調べて良い問題を選ぶスクリプトと、上下に小部屋の形・2段の形の設定例。スレッド『ダンジョン作成』12/4） |
| `Scripts/MakeCursorImages.py` | Claude | ファイル全体（カーソルの画像 `Content/UI/Cursor/T_Cursor_Arrow.png`・`T_Cursor_Circle.png` を作るスクリプト。画像も Claude が作成。スレッド『マウスカーソルの実装』12/4） |
| `Scripts/MakeRingDecal.py` / `Content/Textures/Decal/T_Ring.png` | Claude | ファイル全体（床に貼るデカール用のリング画像。白いリング＋透明な背景、512x512。外側・内側の半径を引数で変えられる。スレッド『床にリングのデカールを貼る』12/5。輪をマテリアルで描く方式に変えたので、今は使っていない） |
| `Scripts/SetupRingDecal.py` / `Content/Textures/Decal/M_RingDecal`・`MI_RingDecal` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。画像を使わずデカールの中心からの距離で輪を描くデカール用マテリアル（Deferred Decal / Translucent、パラメータ Color・Opacity・Emissive・Radius・Thickness・Softness）とインスタンスの作成、ビューポートのカメラが見ている床にデカール アクタ RingDecal を床の向きに合わせて置く。スレッド『床にリングのデカールを貼る』12/5） |
| `Scripts/SetupStartLineDecal.py` / `Content/Textures/Decal/M_CheckerDecal`・`MI_StartLine` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。画像を使わず UV をマス数で区切って白黒の市松模様を描くデカール用マテリアル（Deferred Decal / Translucent、パラメータ Columns・Rows・ColorA・ColorB・Opacity・Roughness）とインスタンスの作成、ビューポートのカメラが見ている床にデカール アクタ StartLine（1マス 25cm、16×2マス）を置く。スレッド『白黒のスタートラインのデカールを作る』12/6） |
| `Scripts/SetupTrackDecal.py` / `Content/Textures/Decal/M_TrackDecal`・`MI_Track` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。画像を使わずレース場のトラック（ワールド座標のノイズで描くコンクリート＋中央の白い点線）を描くデカール用マテリアル（Deferred Decal / Translucent、パラメータ TrackLength・TrackWidth・DashLength・GapLength・DashOffset・LineWidth・LineColor・LineOpacity・ConcreteDark・ConcreteLight・BlotchScale・GrainScale・GrainStrength・ConcreteRoughness・LineRoughness・Opacity）とインスタンスの作成、ビューポートのカメラが見ている床にデカール アクタ Track（20m×4m）を置く。スレッド『レース場のトラックのデカールを作る』12/25） |
| `Scripts/ReplaceGrayMaterial.py` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。開いているレベルで MI_PrototypeGrid_Gray・MI_ThirdPersonColWay（と前に置き換えた Fab の MI_tkkrcayfa の High / Medium）を使っているアクターのマテリアルのプロパティ（BaseMaterial など）とメッシュのスロットを、ワールド座標で貼る石の床 `MI_StoneFloor_World` に置き換える。置き換える前に、置き換え先の親・テクスチャ・参照先が保存されているかを調べ、問題があれば止まる。スレッド『グレーの床を石の床に置き換える』12/25） |
| `Scripts/MakeWorldAlignedMaterial.py` / `Content/Materials/WorldAligned/M_WorldAligned`・`MI_StoneFloor_World` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。UE 標準の WorldAlignedTexture / WorldAlignedNormal でメッシュの UV ではなくワールド座標で貼り、アクタの大きさに関係なく模様の大きさをそろえるマテリアル（パラメータ BaseColorTexture・NormalTexture・MetallicRoughnessTexture（ORM）・TileSize・ProjectionContrast・BaseColorTint）と、中品質版の石の床のテクスチャを入れたインスタンスを作る。前後関係を見やすくするため、横向きの面を暗くする `SideBrightness` と、アクタが色を付ける `Color`（BallRoom の FloorColor / WallColor など）・`ColorScale`・`ColorAmount` を足した。スレッド『グレーの床を石の床に置き換える』12/25） |
| `Scripts/SetupDepthLighting.py` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。箱の前後関係を見やすくするため、空の太陽の DirectionalLight を斜め（Pitch -40 / Yaw 35）に倒し、Cast Shadows と Contact Shadow Length を設定する。変える前の値をログに出す。スレッド『グレーの床を石の床に置き換える』12/25） |
| `Scripts/FindZFighting.py` | Claude | ファイル全体（エディタで実行する UE の Python スクリプト。箱のメッシュ（部屋の床・壁のインスタンスも含む）どうしで、同じ向きの面がぴったり重なってチカチカする（Zファイティング）ところを総当たりで探してログに出し、該当アクタを選択する。ダイアログで「はい」なら、レベルに直接置いた StaticMeshActor を重なった面から 0.2cm 引っ込める（両側が重なる向きは縮める）。部屋など C++ が組み立てる箱は一覧に出すだけ。スレッド『グレーの床を石の床に置き換える』12/25） |
| `Source/SteelBallBang/Public/BallStartLine.h` / `Private/BallStartLine.cpp` | Claude | ファイル全体（白黒のスタートラインのデカール アクタ。長さ・幅・1マスの大きさ (cm) とアクターのスケールからマス数を計算し、マスがいつも正方形になるようにデカールの大きさと M_CheckerDecal のパラメータを設定する。スレッド『白黒のスタートラインのデカールを作る』12/6） |
| `Scripts/MakeBumperMaterial.py` / `Content/Materials/Bumper/M_BumperLook` | Claude | ファイル全体（バンパーの見た目用マテリアルをテクスチャなしのノイズで作るスクリプトと、それで作ったマテリアル。Color・Metallic・Roughness・ムラ・横筋のパラメータ。スレッド『バンパーの見た目を作る』12/4） |
| `Scripts/MakeIronBoxShine.py` / `Content/Materials/IronBox/M_IronBoxShine`・`MI_IronBoxShine` | Claude | ファイル全体（鉄箱を目立たせる重ね塗り用マテリアル（加算・Unlit、テクスチャなし）を作り、BP の BallIronBox の Mesh の Overlay Material に MI_IronBoxShine を設定するスクリプトと、それで作ったマテリアル。ノイズでうねらせた模様（ドメインワープ）で作った液体のような不規則なエリアが表面に複数這い回り、その中にうっすらした光・エリアの輪郭の光・白いきらめき。UV の端の縁取りと Fresnel のふちの光はいつも出す。色は時間で虹の色が順に切り替わる。パラメータ Brightness・HueSpeed・Saturation・Tint・LiquidScale・AreaThreshold・AreaSoftness・FlowSpeed・WarpStrength・AreaFill・AreaRimWidth・AreaRimIntensity・EdgeWidth・EdgeIntensity・FresnelExponent・FresnelIntensity・SparkleScale・SparkleThreshold・SparkleSpeed・SparkleIntensity。スレッド『鉄箱の虹エフェクト』12/25） |
| `Scripts/MakePedestalMaterial.py` / `Content/Materials/Pedestal/M_PedestalLook`・`MI_PedestalBody`・`MI_PedestalRing_Magnet`・`MI_PedestalRing_Dash` | Claude | ファイル全体（能力を乗せる台座 BP_OriginalPedestal を、黒いつやのある金属＋上面の円盤の縁に細く光るリングにするスクリプトと、それで作ったマテリアル。テクスチャなし。リングの色・明るさ・幅・外周からの距離・ゆらぎは MI で調整。BP の既定値と、レベルの台座（近くの BallAbilityPickup の能力で MF は青・SB はオレンジ）に設定する。スレッド『台座のマテリアルを変える』12/25） |
| `Scripts/MakeAbilityHUDIcons.py` | Claude | ファイル全体（能力キー表示のアイコン `Content/UI/HUD/T_HUD_MagneticForce.png`・`T_HUD_SpeedBooster.png` を、取得アイテムの画像の形から白塗り＋黒縁で作るスクリプト。画像も Claude が作成。スレッド『能力キーのHUDを左下に表示』12/4） |
| `Public/BallRoom.h` / `Private/BallRoom.cpp` | Claude | ファイル全体（床と4枚の壁・天井を数値から組み立てる部屋。部屋の大きさ・壁の高さ/厚さ・床の厚さ・色を調整可能、壁の穴（扉・通路）を面・位置・幅・高さで指定。穴に登録した扉 BallDoor を位置・向き・大きさごと自動で合わせ、扉の下の壁をくり抜く。床の作り方は子クラスで差し替え可能（`BuildFloor`）。スレッド『い、うの部屋作成』11/24〜25。子クラス用のフック `BuildCeiling` / `GetFloorZ` / `AddWallPiece` / `GetWallBottomDepth` / `GetCenterOffset` と、壁・扉の高さを床の高さに合わせる処理、`AddBox` の向き指定、床の角丸の穴 `FloorHoles`（`FRoomFloorHole`、`AddFloorBox`、`CutFloorHoles`。Geometry Script のブーリアンで床をくり抜く）はスレッド『部屋Dの坂の部屋を作る』11/25。部屋のチェックポイント（子アクターの BallCheckpoint、`RoomTag`・`CheckpointPosition`・`CheckpointHeight`・`CheckpointYaw`、穴のすぐ内側に合わせるボタン `SetCheckpointToOpening`、`ApplyCheckpoint`）と、部屋を覆う生存範囲（ここから出たら死ぬ。`SafeZoneMargin`・`SafeZoneDepth`・`SafeZoneTopMargin`、`SafeArea` の表示、`IsInsideSafeZone`、`GetLowestFloorBottomWorldZ`。坂の部屋では鉄球の真下の床から測って斜めにする `GetSafeZoneZRange`・`IsFloorSloped` と、選んだときに線で描く `Tick`）はスレッド『部屋へのワープとリスポーンを作る』11/27。床の穴の完全な円（`FRoomFloorHole::bCircle`、ボタン `AddCircleHole`）と、部屋ごとの穴のデフォルト値（`DefaultHoleSize`・`DefaultHoleCornerRadius`・`bDefaultHoleCircle`、`PostEditChangeProperty` で＋の穴に入れる、`MakeDefaultHole`）はスレッド『Room_FloorHolesの仕様変更』11/28。穴の形の点を作る処理を `MakeHolePolygon` に切り出し（崩れる床の部屋でも使う。スレッド『ジャンプ台と崩れる床の部屋を作る』11/30）。床の穴を真上から見て回す `FRoomFloorHole::Yaw`（道を進むほど細くするため。同スレッド 12/2）。隣の部屋の辺にくっつける連結（`LinkTo`・`LinkSide`・`LinkOffset`・`LinkYaw`・`bLinkHideMyWall`、`ERoomLinkYaw`、`ApplyLink`、つながる部屋を連鎖して動かす `UpdateLinkedRooms`、自動で消した壁を面の変更や連結の解除で元に戻す `bLinkHidWall`・`LinkHiddenSide`・`WallFlag`）と、壁を Room Size の内側に入れる仕様変更（Room Size = 壁の外側の面までの大きさ。床の端 `GetFloorInset`・壁・天井・扉の位置、古い部屋を読み込み時に +100 する `RoomLayoutVersion`・`PostLoad`・`PostActorCreated`）は11/29。連結で相手の辺から直角の方向に離す `LinkGap`（すき間があるときは壁を自動で消さない）はスレッド『部屋の連結に壁からの距離を追加』11/29）。部屋の床・壁のマテリアルを差し替える `RoomMaterial`（初期値 M_BasicShape_Occlusion、`GetRoomParentMaterial`。スレッド『カメラ透過, 重なったアクタの見た目調整』12/2）。Openings の `Door` 欄の型を `ABallOpeningActor` に変更（レンガの壁も置ける）、穴の下の壁を作らないのは `NeedsSpaceBelow()` の物だけに（スレッド『スピードブースターと部屋の接続を作る』12/2）。壁の上に生存範囲の上面まで届く透明の壁（`bInvisibleWalls`・`bInvisibleWallBlocksCamera`・`bShowInvisibleWallsInEditor`、`InvisibleWallBoxes`、`BuildInvisibleWall`、`SetupInvisibleWallComponent`。上まで抜けた Openings の穴の上と、壁のない面には作らない。スレッド『BallRoomに透明の壁を付ける』12/6） |
| `Public/BallSlopeRoom.h` / `Private/BallSlopeRoom.cpp` | Claude | ファイル全体（BallRoom を継承した下り坂／上り坂の部屋（11/29: 床の範囲を `GetFloorInset` に、天井を部屋の外周までに変更）。アクターの位置が始点で、長さ（RoomSize.X）・傾斜の角度・向きを変えても始点は動かない。床・天井を坂に、壁・穴・扉を坂の高さに合わせる。横の壁は上端が坂と平行な斜めの形（ProceduralMesh、凸形状の当たり判定）。終点の位置を表示。坂の上の鉄球の、下る速さの上限（`bLimitDownhillSpeed` / `MaxDownhillSpeed`）と逆走禁止（`bNoReverse`）。床の穴に対応（坂の床を `AddFloorBox` で作る）。スレッド『部屋Dの坂の部屋を作る』11/25）。坂の速さの計算を鉄球の `ApplySlopeSpeedLimit()` に任せる変更（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。操作とSBの力のうち坂を登る向きの分を消す `bNoSelfClimb`（バンパーでなら登れる）と下る向きの分も消す `bNoSelfDescend`（スレッド『板状の片面バンパーを作る』12/5）。斜めの横の壁の上の透明の壁（`InvisibleSideWalls`、凸形状の当たり判定と、Show Invisible Walls In Editor で表示するメッシュ `InvisibleVerts` など。スレッド『BallRoomに透明の壁を付ける』12/6） |
| `Public/BallCollapseRoom.h` / `Private/BallCollapseRoom.cpp` | Claude | ファイル全体（BallRoom を継承した崩れる床の長方形の部屋。床を格子のタイルに分け、鉄球が初めて乗ると `CollapseFrom` の辺から反対側へ、床が消える線が伝播スピード `CollapseSpeed` で進み、タイルはその少し前から揺れて予告する。伝播スピードを基準に、時間と距離の組（`ShakeTime` ⇔ `WarningDistance`、`TileSize` ⇔ `RowInterval`、`StartDelay` ⇔ `StartGraceDistance`）を `PostEditChangeProperty` で連動させる。鉄球が復活すると元に戻る。U 字は Room|Link で3部屋つなげて作る。床の穴（`FloorHoles`）は普通の部屋と同じ項目で、穴にかかったタイルだけ Geometry Script でくり抜いたメッシュ（`CutTileMeshes`）にする（11/30）。Start Delay のあいだ揺らさない設定 `bShakeDuringStartDelay`（12/1）。スレッド『ジャンプ台と崩れる床の部屋を作る』11/29）。揺れは見た目だけにし、当たり判定のタイル（`Tiles`、ゲーム中は非表示）は揺れの間も動かさない。見た目は当たり判定なしの `FallingTiles` / `CutTileVisuals` が揺れ・落下を表示する（当たり判定ごと揺らすと隣のタイルとの段差で鉄球が跳ね上がったため。スレッド『崩れる床で球が跳ねるバグを直す』11/30）。別の崩れる床の部屋の崩れが終わってから崩れ始める連鎖（`StartAfter`・`StartAfterTag`・`StartAfterDelay`、崩れが終わった通知 `OnCollapseFinished`。連鎖のときは Start Delay を使わず、鉄球が乗っていなくても崩れる。12/1）。落ち始めたタイルを半透明のマテリアルにする `FallingTileMaterial`・`FallingTileOpacity`（`FadingTiles` へ移す `SwitchToFallingLook`。スレッド『カメラ透過, 重なったアクタの見た目調整』12/2）。タイルが落ち始めたときの音 `CollapseSound`（`Room|Collapse|Sound`。1フレームに1回、落ち始めたタイルの真ん中で鳴らす）（スレッド『効果音スロットの追加』12/6） |
| `Public/BallBumper.h` / `Private/BallBumper.cpp` | Claude | ファイル全体（当たった鉄球を中心から外向きに弾く円柱のバンパー。直径・高さ・色を調整可能、弾く速さはデータアセットで調整。スレッド『い、うの部屋作成』11/25）。子クラスで形と弾く向きを差し替えるフック `UpdateMeshShape()`・`ComputeBounceVelocity()`（弾かない当たり方ではクールダウンを使わない）、バンパーごとの弾く速さ `bOverrideBounceSpeed`・`BounceSpeed`・`GetBounceSpeed()`（スレッド『板状の片面バンパーを作る』12/4）。見た目（ProceduralMesh の `LookMesh`、`FBumperLookMesh`、`BuildLook()`・`BuildLookMeshes()`、`Bumper|Look` の色・大きさ・質感（`FBumperSurface`、`LookMaterial` = M_BumperLook）の項目。土台・ピンクの本体・側面の鉄色の金属の帯（縁の面取り、両端を斜めに切る）・上面の星形と中央の金属のふた。当たり判定は Mesh のまま隠す）（スレッド『バンパーの見た目を作る』12/4）。板のバンパーの三角の模様のセクション `LookPattern` と色 `PatternColor`（スレッド『板状の片面バンパーを作る』12/5）。弾いたときの音 `HitSound`（`Bumper|Sound`）（スレッド『効果音スロットの追加』12/6） |
| `Public/BallPlateBumper.h` / `Private/BallPlateBumper.cpp` | Claude | ファイル全体（BallBumper を継承した板のバンパー。表の面（矢印の向き = アクターの +X）に当たったときだけ弾き、裏・側面はただの壁。横幅・厚さ、水平に弾くか傾きどおりに弾くか `bHorizontalOnly`、面に沿った速さを残す `bKeepSpeedAlongFace`、ゲーム中の矢印表示 `bShowArrowInGame`。スレッド『板状の片面バンパーを作る』12/4）。見た目 `BuildLookMeshes()`（土台・ピンクの本体・表の面の縁を面取りした金属の板・上面の線）と `MetalPlateThickness`・`MetalPlateInset`（スレッド『バンパーの見た目を作る』12/4）。表の金属の板を上下左右とも斜めに落として台形にする `MetalPlateSlant`（スレッド『板状の片面バンパーを作る』12/4）。本体の各面（裏・上・左右）の三角の模様 `bFacePattern`・`PatternPeriod`（面の端で途切れないよう面ごとに周期を自動調整）・`PatternMatch`（`EPlateBumperPatternMatch`、隣の面と周期を合わせる / 面ごと）（同スレッド 12/5） |
| `Public/BallDamper.h` / `Private/BallDamper.cpp` | Claude | ファイル全体（12/19 に BallGong から改名。古い名前は DefaultEngine.ini の CoreRedirects で引き継ぐ。SB の勢いを止める銅鑼。鉄球が当たると音を鳴らし、速度をローカル空間の `ReboundVelocity` に書き換える。裏から当たると X を反転、回転を止める・SB の秒数リセットを選べる。スレッド『SBを止める銅鑼を作る』12/3。12/19 に見た目をダンパー（前の板＋シリンダー＋バネ＋台板、ProceduralMesh）に変え、当たると板が沈んでバネのように戻る動きを追加。当たり判定は見えない箱。エディタ表示名は「Ball Damper」）。同日、バネをシリンダーの外側に巻く形に変更（針金の太さ `SpringWireRadius`・すき間 `SpringClearance`、巻きが詰まらないよう巻き数を自動で抑える `EffectiveSpringCoils`）、実際に沈む深さを表示する `EffectiveSinkDepth`、戻りすぎてもロッドが外筒から抜けない制限、台板・外筒を鉄球と同じ `MI_teeaccoc`（`FrameMaterialOverride`）、板をプラスチックの質感（`PlateSurface`）に。板の大きさを横幅（`Diameter`、表示名 Plate Width）と縦幅 `PlateHeight` に分け、古いデータは `DamperLayoutVersion` で縦幅 = 横幅に引き継ぐ。複製（コピー＆ペースト）で UE が固まる不具合を修正: 見た目の ProceduralMesh 3つを保存しない・コピーの文字データに書き出さない（`bTransient`・`RF_TextExportTransient`）ようにし、読み込み後は `PostRegisterAllComponents` で作り直す |
| `Public/BallCircleTrack.h` / `Private/BallCircleTrack.cpp` | Claude | ファイル全体（円軌道レール。登録したActor（バンパー等）をワールドに置いた円の上で等間隔に回す。半径・速度・開始角度を一括設定、MoverTag で予備の登録、エディタで円を表示。並べ方2モード（円全体に等間隔 / 間隔を指定(度)）。11/30）。トリガーで始動する `StartTrigger`・`StartTriggerTag`・`StartDelay` と、復活で開始時の状態に戻す `bResetOnRespawn`・`ResetToStart`（12/1） |
| `Public/BallCameraArmTrigger.h` / `Private/BallCameraArmTrigger.cpp` | Claude | ファイル全体（鉄球が入るとカメラの距離（SpringArm の Target Arm Length）を `BlendTime` 秒かけて `TargetArmLength` へ変え、出ると入る前の距離へ戻す Trigger Box（`bReturnOnExit`・`EaseExponent`）。スレッド『トリガーでカメラ距離をなめらかに変える』12/1） |
| `Public/BallIntroCameraComponent.h` / `Private/BallIntroCameraComponent.cpp` | Claude | ファイル全体（鉄球の BP に付けるコンポーネント。ゲーム開始の落下演出で、カメラ（SpringArm）を真下（`StartPitch`）に向け、`HoldTime` 秒待ってから `ReturnTime` 秒かけて元の角度へ戻す（`EaseExponent`）。レベル開始から `OnlyWithinSecondsFromLevelStart` 秒を過ぎたスポーン（リスポーン）では動かない。スレッド『落下の弾みを抑えてカメラを下向きに』12/7。12/12: タイトルの Continue で始めたときは演出しない（`bPlayOnContinue` で切り替え）） |
| `Public/BallInterpToMovementComponent.h` / `Private/BallInterpToMovementComponent.cpp` | Claude | ファイル全体（Interp To Movement の子。`StartPosition`（0〜1）と `bStartReversed` で、軌道上の開始位置と向きを指定。軌道の基準は置いた位置のまま。鉄球がトリガーに入ったら動き出す `StartTrigger`・`StartTriggerTag`・`StartDelay` と、復活で開始時の状態に戻す `bResetOnRespawn`・`ResetToStart`。12/1） |
| `Public/BallStartTrigger.h` / `Private/BallStartTrigger.cpp` | Claude | ファイル全体（動く物の「ここを通ったら始動」の共通処理。トリガーのアクターを参照かタグで決める `Resolve`、鉄球がトリガーの当たり判定の中にいるかを形で直接調べる `IsPlayerInside`。BallInterpToMovementComponent と BallCircleTrack が使う。12/1） |
| `Public/MagneticForceComponent.h` / `Private/MagneticForceComponent.cpp` | Claude | ファイル全体（マグネティックフォース。鉄球の BP に付けるコンポーネントで、キーを押している間だけ、射程内のタグ付きの物理で動く物を全てつかみ、距離に応じたカーブの強さで球の方へ引っ張る。力は対象にだけかけるので球は重さの影響を受けない。射程の大きさの半透明の球を表示。調整値は DataAsset。Pawn のコードは変更なし。取得アイテムを取るまで使えない `bUsableWithoutPickup` / `IsAbilityUsable()`。スレッド『部屋Eを作る』11/27）。親クラスを `UBallAbilityComponent` に変更し、取得の確認と入力の登録を親クラスに移した（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。半透明の球をやめ、射程の円と対象への直線を雷の線で描く表示（ProceduralMeshComponent で作るカメラ向きの帯）に変更、射程の判定を中心どうしの距離から「一部でも入れば」（重なり）に変更（スレッド『MFのグラフィックの向上』12/3）。雷の帯を作る `AppendRibbon` を金属レールからも使えるよう public に移した（スレッド『金属レールを作る』12/6）。発動・発動中（ループ）・終了の音（DataAsset の `MF*Sound`）、`OnAbilityStarted`・`LoopAudio`（スレッド『効果音スロットの追加』12/6）。発動中に球の中心から外へ小さい⚡を出す `SparkComponent`（小さい⚡のエフェクト（スレッド『レールと鉄球から小さい⚡を出す』12/19）） |
| `Public/BallIronBox.h` / `Private/BallIronBox.cpp` | Claude | ファイル全体（MF で引き寄せられる鉄箱。物理で動く箱に引き寄せ対象のタグを付けたもの。大きさ・重さ・色を調整可能。一度 MF にかけられるまで物理で動かない固定 `bLockUntilMagnet` / `UnlockByMagnet()`。スレッド『部屋Eを作る』11/27）。部屋の外に出たら最初の場所に戻す `bResetWhenOutOfRooms`・`ResetToStart()`・`FellOutOfWorld()`（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29） |
| `Public/BallAbilityPickup.h` / `Private/BallAbilityPickup.cpp` | Claude | ファイル全体（能力の取得アイテム。透明な球の中でイラストの板が回り、鉄球が触れると能力が使えるようになる。取得時の効果音・操作説明パネル・Blueprint イベント `OnPickedUp` を設定可能。スレッド『部屋Eを作る』11/27。カメラに向けて画面の縦軸で回す bFaceCamera / IconSpinSpeed / IconImageAngle（11/27）。能力説明パネルの中身 `Panel`（`Pickup|Panel`）と `ShowPanel()`、取得の音を UI の音として鳴らす変更（一時停止中も止まらない）（スレッド『能力説明パネルの作成』12/4）。ポーズ画面から読む `GetAbility()` / `GetPanelData()`（12/6）） |
| `Public/BallAbilityPanelWidget.h` / `Private/BallAbilityPanelWidget.cpp` | Claude | ファイル全体（能力を取ったときに出す説明パネル。上に能力名、左に説明文、右にデモ動画を Media Framework でループ再生。配置は C++ で組み、中身 `FBallAbilityPanelData` は BallAbilityPickup で設定。出ている間はゲームを一時停止し、クリックかキーで閉じる。スレッド『能力説明パネルの作成』12/4）。パネルの大きさ `PanelSize`・余白・外側を暗くする色と、先に出す「〜を入手した」のページ（`Panel|Acquired`：文・半角スペースの有無・案内を出すまでの秒数・大きさ・フォント。WidgetSwitcher で切り替え）（12/5）。ポーズ画面の中にページとして埋め込むための `SetEmbedded()`（説明のページだけ出し、下の案内（Click to continue）・一時停止・入力・閉じる処理はしない。12/6） |
| `Public/BallPauseMenuComponent.h` / `Private/BallPauseMenuComponent.cpp` / `Public/BallPauseMenuWidget.h` / `Private/BallPauseMenuWidget.cpp` | Claude | ファイル全体（Esc で開くポーズ画面。BP_CursorController に付けるコンポーネントと、C++ で組むウィジェット。ページは取得した能力の説明（MF → SB。能力がなければ Empty Text を表示。取得したときの能力説明パネル＝BallAbilityPickup の Panel を中に埋め込む）。画面の左右の三角（← → / A D）でめくり、ループせず端では進めない方の三角を出さない。ゲームが止まっているときは開かず、Esc・Pause Action のキーで閉じる（クリックでは閉じない）。12/6。12/9: 基本操作の画像のページを削除し、端の三角を灰色から非表示に変更。12/12: 右上に Game Quit ボタン（`Quit Text` 空なら非表示）を追加。押すと Title Level（既定 Lvl_Title）を開いてタイトルに戻る）。ポーズ画面の右下に画質の切り替え `UBallGraphicsQualityWidget`（12/15）。12/19 Quit ボタンの既定の文字を「セーブして終了」に変更 |
| `Public/BallAbilitySubsystem.h` | Claude | ファイル全体（取得した能力を覚える World Subsystem と能力の種類 `EBallAbility`。リスポーンしても消えない。スレッド『部屋Eを作る』11/27。能力を全部取得する `UnlockAllAbilities()` はスレッド『部屋へのワープとリスポーンを作る』11/27） |
| `Public/BallCheckpoint.h` / `Private/BallCheckpoint.cpp` | Claude | ファイル全体（部屋ごとに置くチェックポイント。PlayerStart に部屋の範囲の箱 `RoomArea` を足したもの。鉄球が箱に入ると GameMode の今のチェックポイントになり、死んだらここで復活する。Player Start Tag が部屋の名前でワープ先になる。BallRoom から箱を合わせる `SetRoomArea`（ゲーム中は渡された値 `RoomAreaTransform` / `RoomAreaExtent` で判定）。スレッド『部屋へのワープとリスポーンを作る』11/27）。画面表示を `SB_SCREEN` マクロに置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29）。初めて今のチェックポイントになったときだけ GameMode に更新の音を鳴らさせる `bReachedOnce`（スレッド『効果音スロットの追加』12/6） |
| `Public/DebugWarpComponent.h` / `Private/DebugWarpComponent.cpp` | Claude | ファイル全体（PlayerController に付けるワープと能力の全取得。`IA_DebugWarpHold`（Left Shift）を押しながら部屋のキーで、その部屋のチェックポイントへワープ。部屋の IA と部屋の名前の組 `WarpBindings`、`IA_DebugUnlockAll`。スレッド『部屋へのワープとリスポーンを作る』11/27）。画面表示を `SB_SCREEN` マクロに置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29） |
| `Public/DebugCameraZoomComponent.h` / `Private/DebugCameraZoomComponent.cpp` | Claude | ファイル全体（デバッグ用カメラズーム。PlayerController に付けるコンポーネントで、キー長押しで SpringArm を縮める/伸ばし、単押しで元の長さに戻す。速さ・最短/最長・長押し判定の秒数を調整可能。Pawn と CursorController のコードは変更なし。スレッド『デバッグ用カメラズームを追加』11/24）。画面表示を `SB_SCREEN` マクロに置き換え（スレッド『プロジェクトのリファクタ箇所を洗い出す』11/29） |
| `Public/DebugDrawSubsystem.h` / `Private/DebugDrawSubsystem.cpp` | Claude | ファイル全体（座標軸ギズモ。スレッド『デバッグ軸を画面左下に表示』11/07、1e9b6cf） |
| `Scripts/ReorganizeContent.py` | Claude | ファイル全体（Content フォルダの不要アセット削除と、種類ごとのフォルダへの移動を UE エディタで行う Python スクリプト。スレッド『Contentフォルダを整理する』11/23） |
| `Scripts/MakeControlsPanel.py` / `Content/UI/T_ControlsPanel.png` | Claude | ファイル全体（起動時に出す操作説明パネルの画像。黒背景・白線のピクトグラム風で「Use Mouse」・マウスを握る手・or・トラックパッドを触る手。ユーザーの手描きラフをもとに SVG を書いて PNG にした。文字は丸ゴシック Nunito ExtraBold、線は同じ太さで丸い端、手は指の間に隙間のない一筆書きの輪郭。スレッド『操作説明パネルの作成』12/4） |
| `Scripts/MakeTitleLogo.py` / `Content/UI/T_TitleLogo.png` | Claude | ファイル全体（タイトル画面のロゴ。画像生成AIは使わず、無料フォント Bungee（SIL OFL）の白文字・黒縁と、円・多角形・線の図形を Pillow で描いた。「!!」の点が鉄球、右上へ飛ぶ鉄球とギザギザの爆発は User の手描きラフをもとに描き、影・大きさ・位置・線の見せ方は User が複数案から選んで調整。スレッド『タイトルロゴを作る』12/4〜12/5）。文字が画像の中心に来るよう左に透明な余白 294px を足した（文字が中央より約30px 左）（スレッド『タイトル画面を作る』12/6） |
| `Public/BallLoadingWidget.h` / `Private/BallLoadingWidget.cpp` | Claude | ファイル全体（New Game / Continue のあと、明るくなり始めるまで右下に出す Loading 表示。12/12） |
| `Public/BallSaveGame.h` / `Public/BallSaveable.h` / `Public/BallSaveSubsystem.h` / `Private/BallSaveSubsystem.cpp` | Claude | ファイル全体（セーブ機能。`UBallSaveGame`＝チェックポイント名・取得した能力・ギミックの状態。`IBallSaveable`＝セーブしたいアクターに付けるインターフェース。`UBallSaveSubsystem`＝GameInstance Subsystem。保存・復元・New Game・Continue。スレッド『セーブ機能を作る』12/12） |
| `Public/BallPerfLogSubsystem.h` / `Private/BallPerfLogSubsystem.cpp` | Claude | ファイル全体（テスター用の負荷の記録。Shipping 以外で、起動時に PC の情報、10 秒ごとに FPS・Frame / Game / RHI / GPU の時間（Draw は Mac では GPU 待ちを含むので記録しない）・30fps 未満のフレーム数・メモリ・画質をログに `[PERF]` で書き出す。`SteelBallBang.Build.cs` に RHI・RenderCore を追加。スレッド『Mac での負荷を調べる』12/15） |
| `Public/BallGraphicsQualityWidget.h` / `Private/BallGraphicsQualityWidget.cpp` | Claude | ファイル全体（画質の切り替え。Graphics / Balance / Performance の3つのボタンで、UE 標準のスケーラビリティ（`UGameUserSettings`）を Epic / High＋影 Medium / Low＋解像度50% にして `GameUserSettings.ini` に保存。タイトル画面の右下とポーズ画面の右下に置く。適用は `ApplyNonResolutionSettings`（画面の大きさは触らない）。スレッド『Mac での負荷を調べる』12/15。12/19 表示を日本語の「画質設定」「グラフィック」「バランス」「パフォーマンス」に変え、`Config/DefaultGameUserSettings.ini` の `[ScalabilityGroups]` を Balance と同じ値にして初回起動の画質をバランスにした） |
| `Public/BallTitleWidget.h` / `Private/BallTitleWidget.cpp` / `Public/BallTitleGameMode.h` / `Private/BallTitleGameMode.cpp` | Claude | ファイル全体（タイトル画面。`UBallTitleWidget` は上にゲームロゴ（未設定なら仮の文字）、その下に GAME START ボタン、下にトラックパッドで遊べる案内（画像と文字）を C++ で組むウィジェット。中身 `FBallTitleScreenData`。`ABallTitleGameMode` はタイトルのレベル用の GameMode で、鉄球を出さずにタイトル画面を出し、GAME START で `GameLevel` を開く。スレッド『タイトル画面を作る』12/4。12/7 GAME START で背景を残してロゴ・ボタンを `FadeTime` 秒で消してからレベルを開く `FadeOutContent`。12/12 GAME START の下に Close ボタン（押すとゲーム終了）を追加。`Title|Close` で文字・大きさ・色を調整。12/12 案内の上の余白 `HintTopMargin` `HintTextTopMargin` を `Title|Hint` に追加。12/12 GAME START を New Game に変え、セーブがあるときだけ右に Continue を出して2つを中央に揃えた）。動作確認用の起動オプション `-SBBAutoNewGame`（タイトルで自動で New Game を押す。スレッド『Mac での負荷を調べる』12/15）。右下に画質の切り替え `UBallGraphicsQualityWidget` を重ねる（12/15）。`BallTitleGameMode` の BeginPlay で、フレームレートの上限が 60 でなければ 60 に戻す（上限を入れる前のビルドの保存値「0＝上限なし」が残るため、12/15）。12/19 ボタンの既定の文字を日本語に変更（New Game →「はじめから」、Continue →「つづきから」、Close →「おわる」）。ボタンの文字の大きさ（Start Font の既定値）を 36 から 85% の 30.6 に縮小 |
| `Public/BallGoal.h` / `Private/BallGoal.cpp` / `Public/BallCreditsWidget.h` / `Private/BallCreditsWidget.cpp` | Claude | ファイル全体（ゴールの穴とクリア演出。鉄球が Goal Area に入ると、カメラを切り替え、砲身がせり上がって鉄球を打ち上げ、花火、タイトルロゴ＋スタッフロール、暗転して Title Level へ。スレッド『クリア演出を作る』12/6。クリア時に空を夜にする処理 Night を追加 12/7。砲身は真上でせり上がり→ガチャンと震え→傾く→震える→発射の流れに変更 [Claude 12/7]。ロゴの位置ずれ Logo Position Offset を追加 [Claude 12/6]。クリア開始時にレティクルとカーソルを消す [Claude 12/7]。最初の一発だけの花火 First Firework System を追加 [Claude 12/7]。穴に立てる「Goal」の旗 `Goal|Flag`（Text Render の文字、色・大きさ・位置は詳細パネルで調整、クリア時に消える）[Claude 12/7]。旗の布を三角形（Procedural Mesh のペナント）に変更 [Claude 12/8]。大砲の見た目を標準メッシュの組み合わせに変更（球の胴体・太い砲口と縁・U 字ブラケット・足板・傾かない土台、形と色は `Goal|Cannon|Look`）し、発動前は真上を向けて格納 [Claude 12/8]。大砲を穴の中に最初から見せて待たせ（`StoredMuzzleDepth`）、鉄球が砲口に吸い込まれる動きを追加（`SwallowTime`）、大砲の各部の大きさを Barrel Diameter に比例させた [Claude 12/8]。スタッフロールに、使ったすべての素材（Megascans・ambientCG・いらすとや・シルエットAC・ICOOON MONO・フォント）を載せた [Claude 12/25]） |
| `Config/DefaultGameUserSettings.ini` | Claude | ファイル全体（パッケージ版を起動時にボーダーレス全画面（WindowedFullscreen、デスクトップ解像度）で開く既定値。`Version` はエンジンの `UE_GAMEUSERSETTINGS_VERSION`（5.7 では 5）に合わせる。スレッド『強制で全画面表示にする』12/6）。影の品質の既定値 `sg.ShadowQuality=1`（Medium）とフレームレートの上限 `FrameRateLimit=60`（スレッド『Mac での負荷を調べる』12/15） |
| `Build/Mac/Resources/Info.Template.plist`（.gitignore で Build/ ごと対象外） | UE Template | `NSHighResolutionCapable` を `false` → `true` に変更（パッケージ版がRetinaの半分の解像度で描かれ、カーソルなどがぼやける問題。plist は1行目に XML 宣言が必要なので、印のコメントは2行目。スレッド『ビルド版でカーソルの解像度が下がる原因を調べる』12/6） |
| `SteelBallBang.h` / `*.Target.cs` | UE Template | なし |
| `SteelBallBang.cpp` | UE Template + Claude | ゲームモジュールのクラス `FSteelBallBangModule`（終了処理の最初に呼ばれる `FCoreDelegates::OnPreExit` で、OS のカーソルの形を元に戻して表示する。閉じるボタン・Cmd+Q でも呼ばれる。スレッド『ゲーム終了時の後始末を点検して直す』12/6） |
| `SteelBallBang.Build.cs` | UE Template | 依存モジュールの `ProceduralMeshComponent`（坂の部屋の斜めの壁用）と `GeometryCore`・`GeometryFramework`・`GeometryScriptingCore`（床の穴用）を追加（スレッド『部屋Dの坂の部屋を作る』11/25。`.uproject` の `GeometryScripting` プラグインの有効化も Claude）。`EnhancedInput`・`UMG` は自分で追加。`Slate`・`SlateCore` を追加（カーソルを描くため。スレッド『マウスカーソルの実装』12/4）。`MediaAssets` を追加（能力説明パネルの動画。スレッド『能力説明パネルの作成』12/4）。Niagara（12/6 クリア演出、スレッド『クリア演出を作る』）。`PhysicsCore` を追加（DampPhysMaterial のため。スレッド『Stop ball faster when damping』12/7） |

次の変更は機械的な一括置換で、作者は変えていません（Claude が実行）。

- `UE_LOG` を `SB_LOG` に置き換え（11/14）
- `AddOnScreenDebugMessage` の Key を `__LINE__` に置き換え（11/15）
- `SteelBallController` を `SteelBallPawn` に改名（11/18、7210255）

設計や不具合の原因について Claude に相談し、ヒントをもとに自分で書いた部分は「User」としています。相談の内容は、下の「AI への相談と自分の決定の記録」にまとめています。

## Credits / Licenses（外部の素材）

ゲーム内のスタッフロール（`BallCreditsWidget` の既定値）にも同じ内容を載せています。

| 素材 | 使っている場所 | ライセンス | 表記 |
| --- | --- | --- | --- |
| [Noto Emoji](https://github.com/googlefonts/noto-emoji)（© Google LLC） | フキダシの絵文字（`Content/UI/Emoji/Source/`） | リポジトリの README は「画像は Apache License 2.0、フォントは SIL OFL 1.1」としている。どちらも商用利用・改変が可能 | 必須ではないが、Apache 2.0 はライセンス文の同梱と著作権表示の保持を求めるため、載せる |
| [Bungee](https://github.com/djrrb/Bungee)（© The Bungee Project Authors） | タイトルロゴ画像 `T_TitleLogo` の文字（Pillow で画像にしたもの。フォント自体は同梱していない） | SIL OFL 1.1 | 画像にした文字には不要。礼儀として載せる |
| [Nunito](https://github.com/googlefonts/nunito)（© The Nunito Project Authors） | `T_ControlsPanel` の文字（「Use Mouse」「or」。画像にしたもの。フォント自体は同梱していない） | SIL OFL 1.1 | 画像にした文字には不要。礼儀として載せる |
| Roboto（© Google。UE に同梱） | スタッフロールなど、フォントを指定していない文字（UE の既定のフォント） | Apache License 2.0 | UE に含まれるので不要だが載せる |
| [M PLUS Rounded 1c](https://github.com/google/fonts/tree/main/ofl/mplusrounded1c)（© The M+ Project Authors） | 能力パネルなどの UI フォント（`Content/UI/Fonts/`。パッケージに含まれる） | SIL OFL 1.1 | フォントを同梱して配布するので、著作権表示とライセンス文を付ける（下の「ライセンス文」） |
| Fab / Quixel Megascans の素材（`Content/Fab/Megascans/`）: Scratched Painted Metal、Roman Stone Floor | 鉄球・鉄の箱の材質（Scratched Painted Metal）、床の石（Roman Stone Floor。`Scripts/ReplaceGrayMaterial.py` で置き換え） | Fab 標準ライセンス | 表記は不要だが載せる。ゲームに組み込んだ配布は可、素材そのものの単独での再配布は不可。**公開リポジトリには含めない**（`submission-plan` の手順で除く） |
| [ambientCG](https://ambientcg.com/) の Bricks104（`Content/Materials/Brick/`） | SB で壊せるレンガの壁 `M_BrickWall` | CC0 | 表記は不要だが載せる |
| [いらすとや](https://www.irasutoya.com/) の磁石のイラスト（`T_Magnet`） | MF の取得アイテムの絵、HUD のアイコン（`T_HUD_MagneticForce` はこれを塗りつぶしたもの） | いらすとやの利用規約（商用は1作品20点まで無料） | 表記は不要だが載せる |
| [シルエットAC](https://www.silhouette-ac.com/) の走る人のシルエット（https://www.silhouette-illust.com/illust/25255、`T_Dash`） | SB の取得アイテムの絵、HUD のアイコン（`T_HUD_SpeedBooster` はこれを塗りつぶしたもの） | シルエットAC の利用規約（商用可・表記不要） | 表記は不要だが載せる |
| [ICOOON MONO](https://icooon-mono.com/) のマウス・キーボードのアイコン | タイトル画面の案内画像 `T_ControlsPanel` | ICOOON MONO の利用規約（商用可・表記不要） | 表記は不要だが載せる |
| Unreal Engine（Epic Games） | エンジン、テンプレートのアセット（`LevelPrototyping`、テンプレートマップの床 `SM_Template_Map_Floor` など） | UE の EULA | 表記は不要。スタッフロールに「Unreal Engine 5 (Epic Games)」を載せる |
| Claude（Anthropic） | コード・画像の制作支援 | | 本 README の「実装者の記録」のとおり、AI が書いた部分を明記する |

自作の画像（`T_TitleLogo`、カーソル、リング、HUD のアイコンなど）は Claude が Pillow で描いたもので、画像生成 AI は使っていません。`T_ControlsPanel` は ICOOON MONO のアイコンと Nunito の文字を組み合わせたものです。ゲーム内の動画（`Content/Movies/`）は、このゲームのプレイを録画したものです。

### ライセンス文

- Noto Emoji / Bungee / M PLUS Rounded 1c の SIL Open Font License 1.1 の全文: `Content/UI/Emoji/Source/LICENSE`（Noto Emoji 付属。OFL は全フォント共通の文面で、著作権者の行だけが違う）
- 配布物（itch.io の zip など）には、このファイルと次の著作権表示を同梱する:
  - Noto Emoji: Copyright 2013 Google LLC
  - Bungee: Copyright 2023 The Bungee Project Authors (https://github.com/djrrb/Bungee)
  - M PLUS Rounded 1c: Copyright 2016 The M+ Project Authors
  - Nunito: Copyright 2014 The Nunito Project Authors (https://github.com/googlefonts/nunito)

## AI への相談と自分の決定の記録

Claude（AI）とのチャットログと git 履歴から、分かる範囲でまとめた記録です（2026-11-08 時点）。

- 記号の意味
  - 【相談】AI に質問したこと
  - 【AI 提案】AI が出した案・回答
  - 【自分で決定】自分で決めたこと（自分の発言・コミット・コードで確かめられるもの）
  - 【不明】誰が決めたか、どの案を採ったかが記録から読み取れないもの
- 参照元の書き方
  - 「チャット (日付)」= Claude のプロジェクトチャットでのやり取り
  - 「スレッド『タイトル』(日付)」= Claude のプロジェクト内のスレッド
  - 7桁の英数字 = git のコミットハッシュ
  - 「未コミット」= 2026-11-08 時点の作業中の変更（まだコミットしていないもの）

### AI の使い方の方針

- 【自分で決定】コードは自分で書き、AI には完成形のコードを出させず、手順・API のヒント・考え方の説明だけにしてもらう「学習モード」を決め、`CLAUDE.md` に書いた（参照: b01bba8 で `CLAUDE.md` を追加）
- 【自分で決定】例外として、次の3つは自分から AI に直接書かせた（下の各項目に参照元あり）
  - `ASteelBallController::Move` のデバッグ出力の書き換え
  - 座標軸ギズモ（`DebugDrawSubsystem`）の実装。コミットメッセージに「バイブコーディング」と明記した（参照: 1e9b6cf）
  - 939ad81 のコミットメッセージの文面
- 【自分で決定】AI に「質量を調整できるように実装して」と頼んだとき、AI から「ヒントで自分で書くか、直接実装するか」を聞かれ、自分で書くほうを選んだ（参照: スレッド『CursorControllerから鉄球の質量を調整』2026-11-07）

### カーソルの位置から移動ベクトルを作る（CursorController）

- 【相談】カーソルの座標を受け取り、画面中心から見たベクトルを鉄球の移動に使いたいので、やることリストを作ってほしいと頼んだ（参照: スレッド『カーソル座標から鉄球移動ベクトルを実装』2026-11-06）
- 【AI 提案】やることリストを出した（参照: 同スレッド）
  - `GetCursorVector()` の `static` をやめる
  - 中心座標を `GetViewportSize()` で毎フレーム求める
  - -1〜1 への正規化、デッドゾーン、Y 軸の反転
  - 移動処理を `FVector2D` を受け取る関数に切り出す
- 【自分で決定】相対ベクトルを取る処理を実装し、画面サイズの変化に対応するため中心座標を毎フレーム更新することにした（参照: b01bba8、`CursorController.h` のコメント）
- 【不明】正規化とデッドゾーンは今のコードに入っていない。使わないと決めたのか、まだ手を付けていないだけなのかは記録から分からない（参照: 65e9d08 時点の `CursorController.cpp`）
- 【相談】`GetViewportSize` の引数の意味、参照渡しとポインタの違い、`FVector2D<int>` のコンパイルエラーの原因を聞いた（参照: チャット 2026-11-07）
- 【自分で決定】Get 関数の中で計算して Tick で値を入れる作りは、他のクラスから呼ぶときに良くないと自分で気づき、「計算する関数を private にしてメンバーに代入し、Get は値を返すだけにする」形を自分から提案した（参照: チャット 2026-11-07）
- 【AI 提案】その形に賛成した。計算して保存する関数の名前は `Calc` より `Update` がよいこと、Get に `const` を付けることを勧めた（参照: チャット 2026-11-07）
- 【自分で決定】`Update` という名前と `const` のゲッターを採用した（参照: 1fa55d1）
- 【相談】マウスが画面の外にあることを検知する方法を聞いた（参照: チャット 2026-11-07）
- 【AI 提案】`GetMousePosition` の戻り値（bool）で判定できると答えた。画面外のときの扱いの例として「移動ベクトルを 0 にする」を挙げた（参照: チャット 2026-11-07）
- 【自分で決定】画面外のときは入力を 0 にする処理を入れた（参照: 65e9d08）
- 【AI 提案】鉄球が Tick で値を読むときに1フレーム古い値を読まないよう、`AddTickPrerequisiteActor` で Tick の順番を決める方法を紹介した（参照: チャット 2026-11-07）
- 【不明】`AddTickPrerequisiteActor` は今のコードに入っていない。採らなかった理由は記録にない

### 入力の方式: Enhanced Input をやめてカーソルのベクトルを直接使う

- 【自分で決定】`SteelBallController::Move` が InputAction から入力を受け取る作りをやめ、CursorController から直接ベクトルを受け取る案を自分から出した（参照: チャット 2026-11-07）
- 【AI 提案】その案に賛成し、移動の本体（`Move(FVector2D)`）と InputAction 用の受け口（`OnMoveAction`）を分ける作りを勧めた（参照: チャット 2026-11-07）
- 【相談】せっかく作った入力処理を残したい気持ちもあるが、バグを減らすには消すべきかを聞いた（参照: チャット 2026-11-07）
- 【AI 提案】git にコミットしてから消すことを勧めた（参照: チャット 2026-11-07）
- 【自分で決定】InputAction を通す処理を消し、`Move` が `FVector2D` を受け取る形にした。`OnMoveAction` は作らなかった（参照: 4b2c17f、939ad81）
- 【相談】あとでデバッグ入力に使うため、Enhanced Input を使っていた頃のコードを git 履歴から取り出してまとめてもらった（参照: スレッド『git履歴からIMCとIAの旧実装をまとめる』2026-11-07）
- 【AI 提案】939ad81 のコミットメッセージは、AI が差分を見て書いた案をそのまま使った（参照: スレッド『変更差分のコミットメッセージ作成』2026-11-07、939ad81）
  - 同じスレッドで AI は「`Tick` で `CursorController` を null チェックせずに使っているので、取得に失敗するとクラッシュする」と指摘した。null チェックは未コミットの変更で入れている

### デバッグ表示

- 【自分で決定】`ASteelBallController::Move` の中の `UE_LOG` を、CursorController と同じ書き方の画面表示に変えるよう AI に頼んだ。条件として「ほかの処理には一切触らない」と指定した（参照: スレッド『鉄球Moveのデバッグ出力を画面表示に』2026-11-07）
  - AI が `UE_LOG` 6か所を `AddOnScreenDebugMessage` に書き換えた。どのキー番号を使うか、色は AI が決めた（参照: 同スレッド、939ad81）
- 【相談】画面上で XYZ 軸の向きを表示する方法と、そうしたデバッグ機能をまとめるクラスは何を継承すべきかを聞いた（参照: チャット 2026-11-07）
- 【AI 提案】まず `UBlueprintFunctionLibrary` を勧めた（参照: チャット 2026-11-07）
- 【自分で決定】呼び出しまでクラスの中だけで完結させたいという条件を出した（参照: チャット 2026-11-07）
- 【AI 提案】その条件なら `UTickableWorldSubsystem` が合うと勧めた（参照: チャット 2026-11-07）
- 【自分で決定】ギズモの見せ方を自分で指定し、ファイルをプロジェクトに置いて AI に直接編集させた（参照: スレッド『デバッグ軸を画面左下に表示』2026-11-07）
  - 鉄球にくっついて回転するのをやめ、UI のように画面左下に出す
  - カメラは固定する予定なので、垂直の軸（Z）は出さない
  - 表示を見たあと、左下からの距離と大きさを半分にするよう追加で指示した
- 【AI 提案】基底クラスを `UWorldSubsystem` に変え、`UDebugDrawService` で Canvas に描く方式を AI が選び、コードも AI が書いた（参照: 同スレッド、1e9b6cf）

### パラメータをエディタから調整できるようにする

- 【相談】AddForce の係数（`100.f`）を PIE 中に変えたいと相談した（参照: チャット 2026-11-07）
- 【AI 提案】係数を private のメンバー変数にして `UPROPERTY(EditAnywhere)` を付ける方法を示した（参照: チャット 2026-11-07）
- 【AI 提案】質量に関係なく同じ動きにしたいなら、`AddForce` の第3引数 `bAccelChange` を使えると紹介した（参照: チャット 2026-11-07）
- 【自分で決定】力の係数 `ForceVectorScale` と、力と加速度を切り替えるフラグ `UseAcceleration` を、エディタから編集できるようにした（参照: fefc153）
- 【自分で決定】最初は「CursorController から質量を調整したい」と頼んだ。実際には、ほかの調整値と一緒に編集できるよう `SteelBallController` 側に `Mass` を置いた（参照: スレッド『CursorControllerから鉄球の質量を調整』2026-11-07、5243de9 の `SteelBallController.h` のコメント）
- 【AI 提案】質量は `SetMassOverrideInKg` で設定し、`OnPossess` か「値が変わったときだけ」反映する方法を勧めた（参照: 同スレッド）
  - 実装では、コンストラクタと毎フレームの Tick で反映している（参照: 5243de9）
- 【相談】実装の途中で出たエラーを質問した（参照: 同スレッド）
  - メンバー関数で `this` が使えないエラー
  - `UPrimitiveComponent` を値で宣言したときの「コンストラクタがない」エラー

### Pawn をレベルに置く方式と、操作が反転する問題

- 【相談】プレイしていないときに調整値を編集する方法と、自動で生成されていた Pawn をレベルに置く方法を聞いた（参照: チャット 2026-11-07）
- 【自分で決定】Pawn をレベルに置き、GameMode の Default Pawn Class を使わない形にした（参照: スレッド『配置したPawnの操作反転を直す』2026-11-07 の自分の質問）
- 【相談】その結果、操作の向きが反転したので原因を聞いた（参照: 同スレッド）
- 【AI 提案】原因は、移動の基準が Controller の Control Rotation で、配置した Pawn の向きがそれにコピーされることだと説明した。直し方の案は次の3つ（参照: 同スレッド）
  - 1. 基準をカメラの向き（`PlayerCameraManager->GetCameraRotation()`）にする
  - 2. Pawn の向きを合わせる
  - 3. Control Rotation を自分で固定する
- 【自分で決定】1 の「カメラの向きを基準にする」を選んで直した（参照: abd259f）

### キルとリスポーンのデバッグ機能、GameMode の導入（作業中）

- 【相談】Pawn をすぐキルするショートカットと、リスポーンさせるショートカットの設計を頼んだ（参照: スレッド『Pawnのキルとリポップのショートカットを設計』2026-11-07）
- 【AI 提案】次の設計を出した（参照: 同スレッド）
  - 入力は Pawn が消えても残る PlayerController（CursorController）に置く
  - Pawn に `Die()` を用意する
  - `BeginPlay` で Controller を取得していると、スポーンした Pawn ではクラッシュするという落とし穴
- 【自分で決定】あとでゲームの開始・終了・クリア判定を作る予定なので、その役割は CursorController ではなく別のクラスに分けたほうがよいのではと自分から問いかけた（参照: 同スレッド）
- 【AI 提案】その役割は GameMode が担うものだと答え、リスポーン処理も GameMode に移す案を出した（参照: 同スレッド）
- 【自分で決定】「この方針で」と承認し、作る機能と置き場所の一覧を作ってもらった（参照: 同スレッド）
- 【自分で決定】GameMode クラスを作り、CursorController にデバッグ用の IMC と IA を宣言した（参照: aa075b1）
- 【AI 提案】`SteelBallController.h` だけ Private フォルダにあったので、Public に移して揃えることを勧めた（参照: チャット 2026-11-07）
- 【自分で決定】`SteelBallController.h` を Public に移した（参照: aa075b1）
- 【自分で決定】作業中の変更（未コミット）
  - Controller を取得するタイミングを `BeginPlay` から `PossessedBy` に移し、Tick で null チェックを入れた。AI が指摘した落とし穴への対応
  - GameMode に `RespawnPlayer` を作り、`RestartPlayer` を使う形にした
  - 死亡の通知 `OnPawnDied` を、関数ではなくマルチキャストデリゲートで宣言した。AI の一覧では関数として書かれていたので、ここは自分の判断だと思われる。ただし、AI は別の回答で「下から上への通知は Delegate で」とも説明している（参照: チャット 2026-11-07「UEでスクリプト中で別のスクリプトを参照するのは一般的？」）
- 【AI 提案】GameMode を使うなら、レベルに置いた Pawn をやめて PlayerStart からスポーンする形に戻すことを勧めた（参照: スレッド『Pawnのキルとリポップのショートカットを設計』）
- 【自分で決定】それだと加速の強さなどのパラメータ調整がしにくいという懸念を自分から出した（参照: チャット 2026-11-07）
- 【AI 提案】調整用のレベルは作らず、調整値は鉄球の BP の Class Defaults に置けばよいと答えた（参照: チャット 2026-11-07）
- 【不明】最終的に PlayerStart 方式に戻したのか、レベルに Pawn を置いたままにするのかは、まだ記録から分からない

### C++ と UE の基本についての質問（AI の回答を参考にしたもの）

- 【相談】次のことを AI に聞いた（参照: チャット 2026-11-07）
  - 関数の後ろの `const` の意味、`static` と `const` を一緒に使えない理由
  - C# のようにゲッターを短く書く方法
  - Doxygen 形式（`@param` / `@return`）のコメントの書き方
  - Unity の `GetComponent` / `Find` に当たる UE の方法、クラス同士が参照し合うことは一般的か
  - `GetComponentByClass<ACursorController>` のコンパイルエラーの原因（Actor はコンポーネントではない）
  - PlayerController を GameMode に設定するときの考え方、ヘッダーを変えたあとのビルドのし直し方
  - Rider の設定（オートセーブを切る、行番号をクリックしたときブレイクポイントではなく行を選ぶ）

### ポートフォリオとしての評価を聞いたこと

- 【相談】「設計は AI に任せ、コードは自分で書いた」今の状態で、C++ の基礎力をアピールできる水準かを辛口で評価してもらった（参照: チャット 2026-11-08）
- 【AI 提案】次のように答えた（参照: 同）
  - 今のままでは弱い。面接では「なぜこの構成にしたか」を聞かれる
  - これからは自分で設計案を書いてから AI にレビューしてもらう
  - 判断の記録を README に残す
  - AI の使い方を隠さずに書く
- 【自分で決定】その提案を受けて、この記録（README.md）を AI にまとめさせた（参照: チャット 2026-11-08）

## Windowsクックの軽量化（Claude, 2026-12-12）
- Config/DefaultEngine.ini: 既定RHIをDX11、SM6を外す、SkinCacheシェーダーをオフ。12/15 アンチエイリアスを TSR から TAA に（`r.AntiAliasingMethod=2`）。Lumen/VSM/レイトレは元からオフ、クック対象マップは元から2枚のみ。
- UE テンプレートの使っていない素材（Mannequins、JumpPad、Door など）は、2026-12-13 に履歴を含めて削除した（Claude）。自分と Claude が作った素材は、使っていなくても残している。

## Windows超低画質設定（Claude, 2026-12-12）
- Scripts/WindowsLowSpec/（Engine.ini, GameUserSettings.ini, Install-LowSpec.ps1）。Windows低スペックPCで操作感を見るため、パッケージ後に %LOCALAPPDATA%\SteelBallBang\Saved\Config\Windows\ へ置く。Default*.ini は変えない（クックのキャッシュを無駄にしない）。60fps固定は t.MaxFPS=60。

## プロジェクト名の変更 BallController → SteelBallBang（Claude, 2026-12-13）
- プロジェクト・モジュール・フォルダ・`.uproject`・API マクロの名前を一括で置き換えた（作者は変えていない）。
- アセットの参照は `Config/DefaultEngine.ini` の `[CoreRedirects]`（`/Script/BallController` → `/Script/SteelBallBang`）で引き継ぐ。この行は消さない。
- 過去の経緯の記述（`SteelBallController` などのクラス名）は、当時の名前のまま残している。
- ビルド版のセーブデータと設定の保存先が変わる。セーブは引き継がない（古い保存先は残している）。

## 自分で実装し直したいこと（やることリスト）

時間の都合で Claude に書かせたが、Pawn の基本動作なので、時間があれば自分で書き直したいもの。

### 空中では Force を渡さない（接地判定）

Claude の実装（2026-11-25、スレッド『空中ではForceを渡さないようにする』）を消して、次の手順で書き直す。

- [ ] `SteelBallPawn.h` に接地判定の関数 `bool IsGrounded() const;` を宣言する
- [ ] 鉄球より少し小さい球を真下に動かして床を探す（Sphere Trace）
  - 12/4 に Claude が真下の線（`LineTraceSingleByChannel`）からこの形に変えた。線だと急な坂（直径 100cm で約 25 度以上）で床に届かないため
  - `GetWorld()->SweepSingleByChannel(Hit, 始点, 終点, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(半径), Params)`
  - 当たった面の向き `Hit.ImpactNormal.Z` が cos(`MaxGroundAngle`) より小さければ壁なので接地にしない
  - すき間は `(中心 - Hit.ImpactPoint) · Hit.ImpactNormal - 半径` で、面に垂直な方向に測る。これが `GroundCheckMargin` 以内なら接地
  - 動かす距離は、一番急な坂でもすき間 `GroundCheckMargin` まで届くよう `(余裕) / cos(MaxGroundAngle)` にする
  - 始点と半径は `SphereMesh->Bounds.Origin` / `Bounds.SphereRadius`（DataAsset で直径を変えても追従する）
  - 自分自身に当たらないように `FCollisionQueryParams` で `this` を無視する
- [ ] `Move()` で、接地していない時は `ForceVector` を 0 にする
  - `bIsForceEnabled`（カーソルが中心点にあるか）とは別に判定する。このフラグは CursorController が上書きするため
- [ ] 確認用に `DrawDebugLine`（`DrawDebugHelpers.h`）で線を出し、当たったら緑・外れたら赤にしてみる
- [ ] 書き直したら、README の表から Claude の担当分を消す

- 12/12 本編レベルの非同期の先読み（ロード中も円が回るように）: Claude が `BallTitleGameMode` / `ABallGameMode` / `BallSaveSubsystem` を書き換えた
- 12/12 ロード中の表示: Claude が `BallLoadingWidget`（右下の Loading...）を作り、`BallTitleGameMode` / `ABallGameMode` / `BallSaveSubsystem` を書き換えた
- 12/12 レベルブループリントの扉とトリガーのセーブ対応: Claude が `BallDoor`（`IBallSaveable`）、`BallSaveSubsystem` / `BallSaveGame`（`Set Ball Save Flag` / `Has Ball Save Flag`）を書き換えた
- 12/12 セーブ機能（スレッド『セーブ機能を作る』）: Claude が `BallSwitch` / `BallBrickWall` / `BallIronBox` / `BallAbilityPickup` に `IBallSaveable` を追加、`ABallGameMode`（保存と Continue 時の復元）、`BallPauseMenuWidget`（Save and Quit）、`BallPauseMenuComponent`（ボタンの文字の既定値）を書き換えた
