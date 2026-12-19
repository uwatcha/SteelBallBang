// Author: User + Claude（User 主体。一部 Claude が実装。README.md「実装者の記録」参照。メンバーごとの作者は「// --- [User] ---」「// --- [Claude] ---」の区切りを参照）
// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h" // FRuntimeFloatCurve (DataAsset内で編集できるカーブ)
#include "BallSparkComponent.h" // [Claude 12/19] FBallSparkSettings（小さい⚡のエフェクトの調整値）
#include "MyPrimaryDataAsset.generated.h"

class USoundBase; // [Claude 12/6]

// --- [Claude] ESteelBallDampType（92ac226） ---
/** カーソルがReticleの中心点にある時に、どちらのDampingで鉄球を減速させるか */
UENUM(BlueprintType)
enum class ESteelBallDampType : uint8
{
	// 移動速度そのものを減衰させる
	Linear,
	// 回転速度を減衰させる（転がりにブレーキをかける）
	Angular,
};

// --- [User] クラスは User ---
/**
 * 鉄球の操作に関する調整値をまとめたDataAsset
 * CursorController, SteelBallPawn がこのアセットを参照して値を読む
 */
UCLASS(BlueprintType)
class STEELBALLBANG_API UMyPrimaryDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
public:
	// --- [Claude] ---
	UMyPrimaryDataAsset()
	{
		// [Claude] ForceCurve の初期値は直線 (0,0)→(1,1)。外周で MaxForce になり、外周より外と連続する
		FRichCurve* Curve = ForceCurve.GetRichCurve();
		Curve->AddKey(0.f, 0.f);
		Curve->AddKey(1.f, 1.f);
		// [Claude] SpeedCurve の初期値も同じ直線
		FRichCurve* Speed = SpeedCurve.GetRichCurve();
		Speed->AddKey(0.f, 0.f);
		Speed->AddKey(1.f, 1.f);
		// [Claude] MF の射程内カーブ: 直線 (0,0)→(1,1)。離れるほど強く引っ張る
		FRichCurve* MFIn = MFInRangeCurve.GetRichCurve();
		MFIn->AddKey(0.f, 0.f);
		MFIn->AddKey(1.f, 1.f);
		// [Claude] MF の射程外カーブ: 1 のまま横ばい (射程の端と同じ強さ)
		FRichCurve* MFOut = MFOutOfRangeCurve.GetRichCurve();
		MFOut->AddKey(0.f, 1.f);
		MFOut->AddKey(1.f, 1.f);
		// [Claude] SB の加速カーブ: 1 のまま横ばい (最高速度まで同じ加速度)
		FRichCurve* SBAccel = SBAccelerationCurve.GetRichCurve();
		SBAccel->AddKey(0.f, 1.f);
		SBAccel->AddKey(1.f, 1.f);
	}
	
	// --- [User] ---
	// ===== Cursor|Force : カーソル入力から作る力 =====
	
	// カーソルがReticle外に行った時のForce
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cursor|Force", meta=(UIMin=0, UIMax=3000, ClampMin=0, ClampMax=3000))
	float MaxForce = 100.f;
	
	// カーソルがReticleの中心点にある時にブレーキのためにかける力
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cursor|Force", meta=(UIMin=0, UIMax=2000, ClampMin=0, ClampMax=2000))
	float FrictionForce = 100.f;
	
	// --- [Claude] ---
	// [Claude] 外周円の内側で、Forceの上限を MaxForce の何倍にするかのカーブ
	// 横軸: カーソルの距離 (0 = 中心点, 1 = 外周円)
	// 縦軸: MaxForce にかける倍率 (0 〜 1)。1 で MaxForce と同じ
	// 外周円より外では、このカーブは使わず MaxForce をそのまま使う
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cursor|Force", meta=(XAxisName="Distance (0=Center, 1=Circle)", YAxisName="MaxForce Rate"))
	FRuntimeFloatCurve ForceCurve;
	
	// [Claude] true: 速度の上限にも Force Curve を使う (Speed Curve は使わない)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cursor|Force")
	bool bUseForceCurveForSpeed = false;
	
	// [Claude] 外周円の内側で、速度の上限を MaxSpeed の何倍にするかのカーブ
	// 横軸: カーソルの距離 (0 = 中心点, 1 = 外周円)
	// 縦軸: MaxSpeed にかける倍率 (0 〜 1)。1 で MaxSpeed と同じ
	// 外周円より外では、MaxSpeed をそのまま使う
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cursor|Force", meta=(EditCondition="!bUseForceCurveForSpeed", XAxisName="Distance (0=Center, 1=Circle)", YAxisName="MaxSpeed Rate"))
	FRuntimeFloatCurve SpeedCurve;
	
	// --- [User] ---
	// ===== SteelBall|Movement : 鉄球に力を加える時の設定 =====
	
	// 鉄球に加える力の倍数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement")
	float ForceVectorScale = 100.f;
	
	// 加える力を、true: 加速度, false: 力 として扱う。
	// 直接加速度を与えると、SteelBallの重さを無視することができる。
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement")
	bool UseAcceleration = false;
	
	// --- [Claude] ---
	// [Claude] 接地判定で、鉄球の表面と床のすき間がこの距離以内なら「接地中」とみなす (cm)
	// すき間は床の面に垂直な方向で測るので、平らな床でも坂でも同じ感覚になる (12/4 から)
	// 大きくすると、崖から少し踏み外した時や小さく跳ねた時も「接地中」のままになり、操作が効く
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement", meta=(UIMin=0, ClampMin=0, UIMax=500, ClampMax=500, Units="cm"))
	float GroundCheckMargin = 5.f;

	// [Claude 12/12] 高いところから落ちて着地した時の「弾み」を消す。Physical Material で Restitution を 0 にしても、
	// 高速で床にめり込んだ時の押し戻しで跳ねるため、着地の瞬間に上向きの速度だけを LandingBounceSpeed にする（横の速度はそのまま）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement")
	bool bSuppressLandingBounce = true;

	// [Claude 12/12] 高いところから着地した時の、弾む上向きの速さ (cm/s)。0 なら弾まない
	// 弾む高さは、およそ 速さ×速さ ÷ (2×重力の大きさ)。重力 980 なら 300 で約 46cm、500 で約 128cm
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement", meta=(EditCondition="bSuppressLandingBounce", ClampMin=0, Units="cm/s"))
	float LandingBounceSpeed = 300.f;

	// [Claude 12/12] 前のフレームの落下の速さがこれ以上の時だけ、着地の弾みを消す (cm/s)。小さくするとバンパーなどの弾みも消えるので注意
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement", meta=(EditCondition="bSuppressLandingBounce", ClampMin=0, Units="cm/s"))
	float LandingBounceMinFallSpeed = 3000.f;
	
	// [Claude] 接地とみなす床の最大の傾き (度)。これより急な面 (壁など) に触れていても接地にはならない
	// CharacterMovement の Walkable Floor Angle と同じ考え方
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Movement", meta=(UIMin=0, ClampMin=0, UIMax=85, ClampMax=85, Units="Degrees"))
	float MaxGroundAngle = 60.f;
	
	// ===== SteelBall|Size : 鉄球の大きさ [Claude] =====
	
	// 鉄球の直径(cm)。Meshと当たり判定が一緒に拡大縮小される
	// 大きさを変えた時は、鉄球の底の高さが変わらないように位置を上下にずらす (床を突き抜けないようにするため)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Size", meta=(UIMin=10, ClampMin=10, UIMax=1000, ClampMax=1000, Units="cm"))
	float BallDiameter = 100.f;
	
	// ===== Camera : カメラ [Claude] =====
	
	// カメラと鉄球の距離 (SpringArm の Target Arm Length)
	// 0 の時は BP_SteelBallPawn の SpringArm に設定した値をそのまま使う
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(UIMin=0, ClampMin=0, UIMax=10000, ClampMax=10000, Units="cm"))
	float CameraArmLength = 0.f;
	
	// [Claude] 死んだときにその場に残したカメラが、落ちていく鉄球の方へ向きを変える速さ。0 なら補間せず毎フレームぴったり向ける
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(UIMin=0, ClampMin=0, UIMax=30))
	float DeathCameraTurnSpeed = 8.f;
	
	// [Claude] オン: カメラが物にめり込んでもカメラの距離を変えず（SpringArm の Do Collision Test をオフ）、
	// カメラと鉄球の間にある物を、鉄球の周りだけ透かす。鉄球の BP に CameraOcclusionFadeComponent が付いていて、
	// 透かしたい物のマテリアルが MPC_CameraOcclusion を読むようになっているときだけ効く
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Occlusion")
	bool bCameraOcclusionFade = true;
	
	// [Claude] 透かした部分の不透明度（0 = 見えない、1 = 透かさない）。網点の細かさで表す。プレイ中に変えてもすぐ反映される
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Occlusion", meta=(EditCondition="bCameraOcclusionFade", UIMin=0, ClampMin=0, UIMax=1, ClampMax=1))
	float CameraOcclusionOpacity = 0.3f;
	
	// [Claude] 透かす範囲の半径 (cm)。カメラ→鉄球の線からこの距離までの所を透かす
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Occlusion", meta=(EditCondition="bCameraOcclusionFade", UIMin=0, ClampMin=0, UIMax=1000, Units="cm"))
	float CameraOcclusionHoleRadius = 150.f;
	
	// [Claude] 透かす範囲の縁をぼかす幅 (cm)。半径の内側のこの幅で、だんだん透けていく
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Occlusion", meta=(EditCondition="bCameraOcclusionFade", UIMin=0, ClampMin=0, UIMax=500, Units="cm"))
	float CameraOcclusionHoleSoftness = 50.f;
	
	// [Claude] 鉄球の中心からこの高さより下は透かさない (cm, マイナスで下)。鉄球の手前の床まで透けないようにするため。
	// 鉄球の半径より小さい値（床の面より下）にすると床も透ける。目安は 半径の半分くらい下（直径 100cm なら -25）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Occlusion", meta=(EditCondition="bCameraOcclusionFade", UIMin=-500, UIMax=500, Units="cm"))
	float CameraOcclusionMinHeight = -25.f;
	
	// [Claude] 死亡と判定されてから、チェックポイントで復活するまでの秒数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Respawn", meta=(UIMin=0, ClampMin=0, UIMax=10, Units="s"))
	float RespawnDelay = 1.f;
	
	// [Claude] レベルの一番低い BallRoom の床の下面から、果てのない落下死の判定までの深さ (cm)。
	// この高さより下に落ちたら、チェックポイントに関係なく最初の部屋（ゲーム開始の PlayerStart）で復活する
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Respawn", meta=(UIMin=0, ClampMin=0, Units="cm"))
	float WorldKillDepth = 5000.f;
	
	// ===== Gimmick|Bumper : バンパー [Claude] =====
	
	// バンパーに当たった鉄球を、バンパーの中心から外向きに弾き飛ばす速さ (cm/s)。鉄球の重さに関係なくこの速さになる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Gimmick|Bumper", meta=(UIMin=0, ClampMin=0, UIMax=5000, ClampMax=5000, ForceUnits="cm/s"))
	float BumperBounceSpeed = 1500.f;
	
	// 一度弾いてから、次に弾けるようになるまでの時間 (秒)。連続で何度も弾かれるのを防ぐ
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Gimmick|Bumper", meta=(UIMin=0, ClampMin=0, UIMax=2, ClampMax=2, Units="s"))
	float BumperCooldown = 0.1f;
	
	// ===== Ability|MagneticForce : マグネティックフォース [Claude] =====
	// MagneticForceComponent（鉄球の BP に付ける）が毎フレーム読む。プレイ中に書き換えてもすぐ反映される
	
	// 射程距離 (cm)。キーを押している間、球の中心からこの距離の中に一部でも入っている対象を全てつかむ。雷の円もこの大きさ
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(UIMin=0, ClampMin=0, UIMax=10000, Units="cm"))
	float MFRange = 1000.f;
	
	// 解除距離 (cm)。つかんだ対象が、球の中心からこれより遠くなったら離す。射程距離より小さい値は射程距離として扱う
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(UIMin=0, ClampMin=0, UIMax=20000, Units="cm"))
	float MFReleaseDistance = 2000.f;
	
	// 保持距離 (cm)。球の中心からこの距離までは引っ張らない (カーブの X=0 がこの距離)。目安は 球の半径 + 箱の半分
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(UIMin=0, ClampMin=0, UIMax=2000, Units="cm"))
	float MFHoldDistance = 150.f;
	
	// 引っ張る加速度の最大値 (cm/s²)。カーブの Y=1 のときの強さ。加速度なので、対象の重さに関係なく同じ引っ張られ方になる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(UIMin=0, ClampMin=0, UIMax=20000))
	float MFMaxPullAcceleration = 3000.f;
	
	// ブレーキの強さ (1/s)。対象と球の速さの差に掛けて、逆向きの加速度にする。大きいほど揺れずに球についてくる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(UIMin=0, ClampMin=0, UIMax=20))
	float MFPullDamping = 3.f;
	
	// 射程内のカーブ。X: 0 = 保持距離、1 = 射程距離の端。Y: 引っ張る加速度の最大値に掛ける倍率
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(XAxisName="Distance (0=Hold, 1=Range)", YAxisName="Pull Rate"))
	FRuntimeFloatCurve MFInRangeCurve;
	
	// 射程外のカーブ (一度つかんだ対象が射程の外に出たとき)。X: 0 = 射程距離の端、1 = 解除距離。Y: 倍率
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce", meta=(XAxisName="Distance (0=Range, 1=Release)", YAxisName="Pull Rate"))
	FRuntimeFloatCurve MFOutOfRangeCurve;
	
	// オン: 水平方向にだけ引っ張る (対象は床の上を引きずられる)。オフ: 上下にも引っ張る
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce")
	bool bMFHorizontalOnly = true;
	
	// 引き寄せる対象のアクタータグ。このタグが付いていて、物理シミュレーションがオンの物だけを引き寄せる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce")
	FName MFTargetTag = TEXT("Magnetic");
	
	// ----- 雷のエフェクト（2026-12-03 スレッド『MFのグラフィックの向上』で半透明の球から置き換え） -----
	// 発動中は射程の大きさの円を雷の線で描く (中は塗らない)。対象を引っ張っている間は、球と対象の間にも同じ雷を出す

	// 雷の色 (マテリアルの "Color" パラメータに渡す)。初期値は少し青みがかった鉄色
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning")
	FLinearColor MFLightningColor = FLinearColor(0.55f, 0.62f, 0.72f);

	// 雷の芯の不透明度 (マテリアルの "Opacity" パラメータに渡す。0 = 透明、1 = 不透明)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0, ClampMin=0, UIMax=1, ClampMax=1))
	float MFLightningOpacity = 0.6f;

	// 雷の芯の太さ (cm)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0, ClampMin=0, UIMax=50, Units="cm"))
	float MFLightningWidth = 4.f;

	// 芯の外側にぼんやり重ねる光の太さ (cm)。0 にすると出さない
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0, ClampMin=0, UIMax=100, Units="cm"))
	float MFLightningGlowWidth = 16.f;

	// 外側の光の不透明度
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0, ClampMin=0, UIMax=1, ClampMax=1))
	float MFLightningGlowOpacity = 0.15f;

	// ギザギザの細かさ (cm)。線をこの長さごとに折る。小さいほど細かいギザギザになる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=5, ClampMin=5, UIMax=200, Units="cm"))
	float MFLightningSegmentLength = 40.f;

	// ギザギザの振れ幅 (cm)。折れ目を線からこの距離までずらす
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0, ClampMin=0, UIMax=200, Units="cm"))
	float MFLightningJitter = 18.f;

	// ギザギザの形を作り直す間隔 (秒)。小さいほど激しくバチバチする
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=0.01, ClampMin=0.01, UIMax=0.5, Units="s"))
	float MFLightningRefreshInterval = 0.05f;

	// 円と直線のそれぞれに、雷を何本重ねるか
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Lightning", meta=(UIMin=1, ClampMin=1, UIMax=5, ClampMax=5))
	int32 MFLightningStrands = 2;

	// --- [Claude] 小さい⚡（12/19） ---
	// MF 発動中に、鉄球の中心から外（カメラから見て 360°）へ出す小さい⚡。プレイ中に変えてもすぐ反映される
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ability|MagneticForce|Spark", meta=(ShowOnlyInnerProperties))
	FBallSparkSettings MFSpark = FBallSparkSettings(0.06f, 60.f, 25.f);

	// 磁石レール（BallMagnetRail）から出す小さい⚡。カメラから見てレールと重ならない横の位置から、レールと直角の外向きに出す
	// （間隔はレール1本ごと。Start Distance はカメラから見た管の縁からの距離）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rail|Spark", meta=(ShowOnlyInnerProperties))
	FBallSparkSettings RailSpark = FBallSparkSettings(0.1f, 5.f, 15.f, 45.f);

	// ----- 効果音 [Claude 12/6]（空なら鳴らさない） -----

	// キーを押して MF が発動した瞬間に1回鳴らす音
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound")
	TObjectPtr<USoundBase> MFStartSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound", meta=(ClampMin=0))
	float MFStartSoundVolume = 1.f;

	// 発動している間、鉄球に付けて鳴らし続ける音（ループする音を入れる）。キーを離すとフェードアウトして止まる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound")
	TObjectPtr<USoundBase> MFLoopSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound", meta=(ClampMin=0))
	float MFLoopSoundVolume = 1.f;

	// キーを離してから、発動中の音が消えるまでの秒数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound", meta=(ClampMin=0, Units="s"))
	float MFLoopFadeOutTime = 0.2f;

	// キーを離して MF が終わった瞬間に1回鳴らす音
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound")
	TObjectPtr<USoundBase> MFEndSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|MagneticForce|Sound", meta=(ClampMin=0))
	float MFEndSoundVolume = 1.f;

	// ===== Ability|SpeedBooster : スピードブースター [Claude] =====
	// SpeedBoosterComponent（鉄球の BP に付ける）が毎フレーム読む。プレイ中に書き換えてもすぐ反映される

	// キーを押している間、進行方向にかける加速度 (cm/s²)。加速度なので、鉄球の重さに関係なく同じ加速になる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(UIMin=0, ClampMin=0, UIMax=10000))
	float SBAcceleration = 1000.f;

	// SB の最高速度を、上の MaxSpeed の何倍にするか。押している間は速度の上限（カーソルの力・坂の下る速さの上限）もこの倍率になる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(UIMin=1, ClampMin=0, UIMax=20))
	float SBMaxSpeedRate = 3.f;

	// 速さに応じた加速の伸び方。X: 0 = 停止、1 = SB の最高速度。Y: 加速度にかける倍率
	// 例: (0, 1)→(1, 0.3) にすると、出だしは強く、最高速度の近くでゆるく加速する
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(XAxisName="Speed (0=Stop, 1=SB Max)", YAxisName="Accel Rate"))
	FRuntimeFloatCurve SBAccelerationCurve;

	// この速さ (cm/s) より遅いときは、進行方向ではなくカメラの前方向に加速する（止まっている状態から使うため）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(UIMin=0, ClampMin=0, UIMax=500, ForceUnits="cm/s"))
	float SBMinDirectionSpeed = 50.f;
	
	// ----- 突進（レンガの壁を壊せる状態）。SB を押していて、0 でない条件を全部満たしたら突進中 -----
	// 効果音やエフェクトは、SpeedBoosterComponent の On Ramming Changed イベントにつなぐ
	
	// 突進とみなすのに必要な、SB を押し続けた秒数。0 なら見ない
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(UIMin=0, ClampMin=0, UIMax=10, Units="s"))
	float SBRamActiveTime = 1.f;
	
	// 突進とみなすのに必要な、鉄球の速さ (cm/s)。0 なら見ない。方向転換で遅くなったときに壊さないための最低速度としても使う
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster", meta=(UIMin=0, ClampMin=0, UIMax=5000, ForceUnits="cm/s"))
	float SBRamSpeed = 300.f;

	// ----- 効果音 [Claude 12/6]（空なら鳴らさない） -----

	// キーを押してチャージが始まった瞬間から鳴らす音（鉄球に付けて鳴らす。ループする音でもよい）。
	// 突進が始まるか、キーを離すと止まる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|Sound")
	TObjectPtr<USoundBase> SBChargeSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|Sound", meta=(ClampMin=0))
	float SBChargeSoundVolume = 1.f;

	// チャージ中の音を止めるときにフェードアウトする秒数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|Sound", meta=(ClampMin=0, Units="s"))
	float SBChargeFadeOutTime = 0.1f;

	// 突進（ソニックブーム）が始まった瞬間に1回鳴らす音
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|Sound")
	TObjectPtr<USoundBase> SBBoomSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|Sound", meta=(ClampMin=0))
	float SBBoomSoundVolume = 1.f;

	// ===== Ability|SpeedBooster|FX : SB のエフェクト（チャージ・ソニックブーム・風） [Claude] =====
	// SpeedBoosterFXComponent（鉄球の BP に付ける）が毎フレーム読む。プレイ中に書き換えてもすぐ反映される

	// ----- チャージ（閾値の前） -----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge")
	bool bSBFXEnableCharge = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(HideAlphaChannel))
	FLinearColor SBFXChargeColor = FLinearColor(1.5f, 1.5f, 1.5f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ClampMax=1))
	float SBFXChargeOpacity = 0.85f;

	// 1秒に出す集まる線の数。チャージの進み具合（0〜1）に合わせて Min から Max に増える
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0))
	float SBFXChargeLineRateMin = 15.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0))
	float SBFXChargeLineRateMax = 70.f;

	// 線が出てくる場所の、球の中心からの距離
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXChargeOuterRadius = 280.f;

	// 線が球に届くまでの秒数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0.05, Units="s"))
	float SBFXChargeLineLife = 0.25f;

	// 線の長さ（X〜Y の範囲でランダム）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0))
	FVector2D SBFXChargeLineLength = FVector2D(50.f, 120.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXChargeLineWidth = 5.f;

	// 線の向きの上下の広がり。0 = 水平だけ、1 = 全方向
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ClampMax=1))
	float SBFXChargeVerticalSpread = 0.6f;

	// 縮む輪を出す間隔。進み具合 0 のときと 1 のとき（だんだん速くなる）。0 なら輪を出さない
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0))
	FVector2D SBFXChargeRingInterval = FVector2D(0.45f, 0.12f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXChargeRingStartRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0.05, Units="s"))
	float SBFXChargeRingLife = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Charge", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXChargeRingWidth = 6.f;

	// ----- ソニックブーム（閾値を超えた瞬間） -----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom")
	bool bSBFXEnableSonicBoom = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(HideAlphaChannel))
	FLinearColor SBFXBoomColor = FLinearColor(2.f, 2.f, 2.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ClampMax=1))
	float SBFXBoomOpacity = 0.95f;

	// ソニックブームを出す位置を、球の中心から進む向きへ何 cm ずらすか（大きいほど手前＝球の前に出る）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(UIMin=-300, UIMax=500, ForceUnits="cm"))
	float SBFXBoomForwardOffset = 150.f;

	// 出たあと、球の動きにどれだけついて行くか。0 = その場に残る（球が進むと後ろに置いていかれる）、1 = 球と一緒に動く
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ClampMax=1))
	float SBFXBoomFollowRate = 0.7f;

	// 衝撃の輪の数（少しずつ遅れて出る）と、その遅れ
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ClampMax=5))
	int32 SBFXBoomRingCount = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, Units="s"))
	float SBFXBoomRingDelay = 0.07f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXBoomRingMaxRadius = 380.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0.05, Units="s"))
	float SBFXBoomRingLife = 0.4f;

	// 輪の太さ（出た瞬間。広がるにつれて細くなって消える）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXBoomRingWidth = 28.f;

	// 輪が進行方向と逆に流れる速さ（その場に残る輪を、少し後ろへ押し出す）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ForceUnits="cm/s"))
	float SBFXBoomRingBackSpeed = 0.f;

	// 飛び散るトゲの数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ClampMax=64))
	int32 SBFXBoomSpikeCount = 18;

	// トゲの長さ（ランダムで、この範囲）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0))
	FVector2D SBFXBoomSpikeLength = FVector2D(150.f, 320.f);

	// トゲの根元の太さ（先はとがる）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXBoomSpikeWidth = 16.f;

	// トゲを後ろへ倒す角度。0 = 進行方向と直角に広がる、90 = 真後ろ
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0, ClampMax=90, Units="deg"))
	float SBFXBoomSpikeBackAngle = 40.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|SonicBoom", meta=(ClampMin=0.05, Units="s"))
	float SBFXBoomSpikeLife = 0.3f;

	// ----- 風（突進中） -----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind")
	bool bSBFXEnableWind = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(HideAlphaChannel))
	FLinearColor SBFXWindColor = FLinearColor(1.5f, 1.5f, 1.5f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0, ClampMax=1))
	float SBFXWindOpacity = 0.7f;

	// 1秒に出す風の線の数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0))
	float SBFXWindLineRate = 60.f;

	// 線が球の横を前から後ろへ流れる速さ（球から見た速さ）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=1, ForceUnits="cm/s"))
	float SBFXWindStreamSpeed = 2200.f;

	// 線が出る位置。進む向き（球の先端）から測った角度。0 = 球の真正面の先端、90 = 球の真横
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0, ClampMax=89, Units="deg"))
	float SBFXWindStartAngle = 20.f;

	// 球の真横を過ぎてから、まっすぐ後ろへ流れて消えるまでの距離
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXWindEndBehind = 400.f;

	// 球を回り込むときの、球の中心からの距離（球の半径の何倍か）。X〜Y の範囲でランダム。大きいほど大回りする
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=1))
	FVector2D SBFXWindRadiusRate = FVector2D(1.5f, 2.0f);

	// 後ろへ流れるとき、回り込んだときの距離の何倍まで内側へ絞るか。1 = 絞らない（まっすぐ後ろ）、0.5 = 半分の幅まで細くなる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0, ClampMax=2))
	float SBFXWindTailRadiusRate = 0.5f;

	// 球の真横を過ぎてから、上の幅まで絞り終わるまでの距離（そのあとは同じ幅でまっすぐ流れる）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=1, ForceUnits="cm"))
	float SBFXWindNarrowDistance = 250.f;

	// 絞ったあと、後ろへ流れる線につける角度。プラス = 後ろへ行くほど外へ広がる（V字）、マイナス = 内側へ閉じていく、0 = まっすぐ
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(UIMin=-30, UIMax=30, ClampMin=-80, ClampMax=80, Units="deg"))
	float SBFXWindTailAngle = 8.f;

	// 線の長さ（X〜Y の範囲でランダム）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0))
	FVector2D SBFXWindLineLength = FVector2D(80.f, 200.f);

	// 線のいちばん太いところの太さ（両端はとがる）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ability|SpeedBooster|FX|Wind", meta=(ClampMin=0, ForceUnits="cm"))
	float SBFXWindLineWidth = 6.f;

	// --- [User] ---
	// ===== SteelBall|Physics : 鉄球の物理パラメータ =====
	
	// SteelBallの質量(kg)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics", meta=(UIMin=1, ClampMin=1, UIMax = 5000, ClampMax = 5000, Units="kg"))
	float Mass = 500.f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics", meta=(UIMin=0, ClampMin=0, UIMax = 5000, ClampMax = 5000, ForceUnits="cm/s"))
	float MaxSpeed = 200.f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics", meta=(UIMin=0, ClampMin=0, UIMax = 100, ClampMax = 100))
	float LinearDamping = 10;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics", meta=(UIMin=0, ClampMin=0, UIMax = 100, ClampMax = 100))
	float AngularDamping = 10;
	
	// --- [Claude] ここからクラスの終わりまで ---
	// カーソルがReticleの中心点にある時に使うDampingの種類
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics")
	ESteelBallDampType DampType = ESteelBallDampType::Angular;

	// [Claude] Damp中だけ球に差し替えるフィジカルマテリアル（Frictionを高く、Friction Combine Mode を Max 推奨）。空なら差し替えない
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics")
	TObjectPtr<class UPhysicalMaterial> DampPhysMaterial = nullptr;
	
	// [Claude] 鉄球にかかる重力加速度 (cm/s²)。マイナスが下向き。UE の標準は -980
	// 鉄球だけに効く (鉄箱などほかの物は、ワールドの重力のまま)
	// 下の「Tool|GravityCalculator」のボタンで、坂で止まる値を計算して入れられる
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SteelBall|Physics", meta=(UIMin=-10000, UIMax=0))
	float GravityZ = -980.f;
	
	// ===== Tool|GravityCalculator : 坂で止まる重力を計算するツール [Claude] =====
	// DataAsset を開いた時 (読み込んだ時) に、上の本来の値が入る。ここを書き換えても本来の値は変わらない。
	// 「Apply Gravity From Calculator」ボタンを押した時だけ、MaxSpeed / MaxForce / Mass と GravityZ に書き込む
	
	// 計算用の最高速度 (cm/s)。止まる重力の計算には使わない (ボタンで MaxSpeed に書き込むだけ)
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=0, ClampMin=0, UIMax=5000, ClampMax=5000, ForceUnits="cm/s"))
	float CalcMaxSpeed = 200.f;
	
	// 計算用の MaxForce
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=0, ClampMin=0, UIMax=3000, ClampMax=3000))
	float CalcMaxForce = 100.f;
	
	// 計算用の鉄球の質量 (kg)。UseAcceleration がオンの時は計算に使わない (重さに関係なく同じ加速になるため)
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=1, ClampMin=1, UIMax=5000, ClampMax=5000, Units="kg"))
	float CalcMass = 500.f;
	
	// 対象の坂の角度 (度)。この坂で、MaxForce で押しても登れずに止まる重力を計算する
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=1, ClampMin=1, UIMax=80, ClampMax=80))
	float CalcSlopeAngle = 30.f;
	
	// 計算した重力にかける倍率。1 でちょうど止まる (釣り合う)。1 より大きいと押しても少しずつ下がる
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=0.5, ClampMin=0.1, UIMax=2))
	float CalcGravityRate = 1.f;
	
	// 上の入力から計算した重力 (表示だけ。ボタンを押すと GravityZ に入る)
	UPROPERTY(VisibleDefaultsOnly, Transient, Category="Tool|GravityCalculator")
	float CalcResultGravityZ = -980.f;
	
	// 重力を直接入力する欄 (cm/s²)。開いた時点の GravityZ が入る。「Apply Gravity Z Input」ボタンで GravityZ に書き込む
	UPROPERTY(EditDefaultsOnly, Transient, Category="Tool|GravityCalculator", meta=(UIMin=-10000, UIMax=0))
	float CalcGravityZInput = -980.f;
	
	// 上の「Calc Gravity Z Input」の値を GravityZ に書き込む
	UFUNCTION(CallInEditor, Category="Tool|GravityCalculator")
	void ApplyGravityZInput();
	
	// GravityZ を初期値 (プロジェクト設定の Default Gravity Z。変えていなければ -980) に戻す
	UFUNCTION(CallInEditor, Category="Tool|GravityCalculator")
	void ResetGravityZ();
	
	// 上の本来の値 (MaxSpeed / MaxForce / Mass) を、計算ツールの入力欄に読み込み直す
	UFUNCTION(CallInEditor, Category="Tool|GravityCalculator")
	void LoadCurrentValuesToCalculator();
	
	// 計算ツールの入力で、MaxSpeed / MaxForce / Mass と GravityZ を書き換える
	UFUNCTION(CallInEditor, Category="Tool|GravityCalculator")
	void ApplyGravityFromCalculator();
	
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	
private:
	// 計算ツールの入力から、坂で止まる重力を計算する
	float CalcGravityZ() const;
	
	// GravityZ を書き換えて、保存が必要な状態にし、詳細パネルの表示を更新する
	void SetGravityZFromTool(float NewGravityZ);
};
