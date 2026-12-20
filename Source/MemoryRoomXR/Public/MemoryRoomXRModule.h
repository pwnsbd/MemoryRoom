#pragma once

#include "IOpenXRExtensionPlugin.h"
#include "Modules/ModuleInterface.h"
#include "OpenXRCore.h"

/** Enables XR_EXT_hand_interaction (optional) and registers its interaction profile. */
class FMemoryRoomXRModule : public IModuleInterface, public IOpenXRExtensionPlugin
{
public:
	// IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	// IOpenXRExtensionPlugin
	virtual FString GetDisplayName() override
	{
		return FString(TEXT("MemoryRoomXR"));
	}
	virtual bool GetOptionalExtensions(TArray<const ANSICHAR*>& OutExtensions) override;
	virtual bool GetInteractionProfiles(XrInstance InInstance, TArray<FString>& OutKeyPrefixes, TArray<XrPath>& OutPaths, TArray<bool>& OutHasHaptics) override;
	virtual bool GetInputKeyOverrides(TArray<FInputKeyOpenXRProperties>& OutOverrides) override;
};
