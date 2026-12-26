#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialParameterCollection.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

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

	/** Rain around the camera, and what every material is told about the weather (MPC_Weather: night, wet, rain). */
	struct FWeather
	{
		float Rain = 0, Wet = 0;                                                  // how hard it rains and how wet the ground is, 0..1
		void Open(AActor* Owner, const FString& Mesh);
		/** Drift: how the streaks move against the camera; Near: nothing is drawn nearer than that, so that it does not rain inside a car. */
		void Step(bool bRain, float Night, const FVector& Drift, float Near, float Dt);
	private:
		TWeakObjectPtr<AActor> On;
		TWeakObjectPtr<UStaticMeshComponent> Streaks;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
		TStrongObjectPtr<UMaterialParameterCollection> Numbers;
	};
}
