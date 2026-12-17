// Quest-Home-style pointer visual: a short ray that fades from soft white to nothing within
// ~25 cm of the hand, plus Meta's own round cursor dot lying flat on the surface pointed at.
// Visual only - the caller does the hit testing and passes the result in.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class AActor;
class UStaticMeshComponent;
class UWorld;

struct FMemoryRoomPointerVisual
{
	// Builds the ray as a chain of short engine cylinders, each fainter and thinner than the last,
	// so the fade needs no new material asset. Registered on Owner, hidden until updated.
	static void CreateRaySegments(AActor* Owner, const TCHAR* NamePrefix, TArray<TObjectPtr<UStaticMeshComponent>>& OutSegments);

	// Turns an existing mesh component into the cursor: the engine Plane with the Meta Interaction
	// SDK's CursorMaterial (/OculusInteraction/Materials/CursorMaterial, loaded at runtime).
	static void SetupCursor(UStaticMeshComponent* Cursor);

	// Start = ray origin, End = hit point (or trace end). The ray shows at most its fade length.
	static void UpdateRay(const TArray<TObjectPtr<UStaticMeshComponent>>& Segments, const FVector& Start, const FVector& End, bool bVisible, float SelectStrength);

	// Lies the dot flat on the surface at End (normal re-read with a 4 cm visual-only trace along
	// the ray) and scales it with distance from ViewLocation so its apparent size stays constant.
	// SelectStrength 0..1 (trigger / pinch) shrinks it slightly and brightens it.
	static void UpdateCursor(UStaticMeshComponent* Cursor, const UWorld* World, const AActor* IgnoreActor, const FVector& Start, const FVector& End, const FVector& ViewLocation, bool bVisible, float SelectStrength);
};
