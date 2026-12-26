#pragma once
#include "CoreMinimal.h"

class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;

DECLARE_LOG_CATEGORY_EXTERN(LogGinza, Log, All);

// Slice frame (metres, x along Chuo-dori, y left, z up) to Unreal (centimetres, y right).
namespace Ginza
{
	inline FVector Pos(double X, double Y, double Z = 0) { return FVector(X * 100.0, -Y * 100.0, Z * 100.0); }
	inline FRotator Yaw(double Radians) { return FRotator(0.0, -FMath::RadiansToDegrees(Radians), 0.0); }

	/** Name of the area that is open: "Ginza", "Mihama", ... (the name of the map). */
	FString Area(const UObject* Context);
	/** /Game/<Area>/Meshes/<Name>, or null with one log line when the asset has not been built. "School/steer" names the folder itself. */
	UStaticMesh* LoadMesh(const UObject* Context, const FString& Name);
	/** New movable mesh component without collision, attached to Parent. Null when the mesh is missing. */
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, const FString& Name, const FVector& At = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator);
	/** Own copy of the material in a named slot, so that its Glow can change. Null when there is no such slot. */
	UMaterialInstanceDynamic* Lamp(UStaticMeshComponent* Mesh, const TCHAR* Slot);
	void Glow(UMaterialInstanceDynamic* Lamp, float Value);
}
