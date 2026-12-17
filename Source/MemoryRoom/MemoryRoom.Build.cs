// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class MemoryRoom : ModuleRules
{
	public MemoryRoom(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// UnrealBuildTool skips a module's Tests folder unless told otherwise; the overnight
		// automation tests live in Source/MemoryRoom/Tests and are #if WITH_DEV_AUTOMATION_TESTS.
		bForceIncludeTestsFolder = true;

		// Code is grouped by layer in subfolders (Core/, Space/, WristDial/). Includes name the
		// folder from the module root, e.g. #include "Core/MemoryRoomSpiralLayout.h".
		PublicIncludePaths.Add(ModuleDirectory);
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageWrapper", "Json", "JsonUtilities", "HeadMountedDisplay", "XRBase", "EnhancedInput" });

		// Meta Interaction SDK: controller-driven hand rigs (UMemoryRoomMetaRigComponent).
		PrivateDependencyModuleNames.AddRange(new string[] { "OculusInteraction", "OculusInteractionPrebuilts" });

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "Launch", "AndroidPermission" });
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "MemoryRoom_APL.xml"));
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
