// Author: UE Template（UE が自動生成。User が依存モジュールを追加。ProceduralMeshComponent と Geometry 系、Slate / SlateCore / MediaAssets / Niagara / PhysicsCore は Claude が追加）
// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class SteelBallBang : ModuleRules
{
	public SteelBallBang(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "ProceduralMeshComponent", "GeometryCore", "GeometryFramework", "GeometryScriptingCore" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "MediaAssets", "Niagara", "PhysicsCore", "RHI", "RenderCore" }); // [Claude] BallCursorComponent でカーソルを描くため。MediaAssets は能力説明パネルの動画（BallAbilityPanelWidget）。Niagara はクリア演出の花火（BallGoal、12/6）。PhysicsCore は DampPhysMaterial の UPhysicalMaterial（12/7）。RHI・RenderCore は負荷の記録 BallPerfLogSubsystem（12/15）

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
