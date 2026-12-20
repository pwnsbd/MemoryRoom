// Enables XR_EXT_hand_interaction so bare hands report the hand interaction profile.

using UnrealBuildTool;

public class MemoryRoomXR : ModuleRules
{
	public MemoryRoomXR(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"OpenXRHMD",
			"InputCore",
		});

		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenXR");
	}
}
