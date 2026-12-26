#include "GinzaUnits.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY(LogGinza);

namespace Ginza
{
FString Area(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const FString Map = World ? UWorld::RemovePIEPrefix(FPackageName::GetShortName(World->GetOutermost()->GetName())) : FString();
	return FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/%s/%s"), *Map, *Map)) ? Map : FString(TEXT("Ginza"));
}

UStaticMesh* LoadMesh(const UObject* Context, const FString& Name)
{
	FString Folder, Short;
	if (!Name.Split(TEXT("/"), &Folder, &Short)) { Folder = Area(Context); Short = Name; }
	const FString Path = FString::Printf(TEXT("/Game/%s/Meshes/%s.%s"), *Folder, *Short, *Short);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh) UE_LOG(LogGinza, Warning, TEXT("missing mesh %s - run unreal/build.ps1"), *Path);
	return Mesh;
}

UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, const FString& Name, const FVector& At, const FRotator& Rot)
{
	UStaticMesh* Mesh = LoadMesh(Owner, Name);
	if (!Mesh) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(Parent);
	C->SetRelativeLocationAndRotation(At, Rot);
	if (Name.EndsWith(TEXT("_glass"))) C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

UMaterialInstanceDynamic* Lamp(UStaticMeshComponent* Mesh, const TCHAR* Slot)
{
	if (!Mesh) return nullptr;
	const int32 I = Mesh->GetMaterialIndex(FName(Slot));
	return I == INDEX_NONE ? nullptr : Mesh->CreateDynamicMaterialInstance(I);
}

void Glow(UMaterialInstanceDynamic* Lamp, float Value)
{
	static const FName Param(TEXT("Glow"));
	if (Lamp) Lamp->SetScalarParameterValue(Param, Value);
}

void FWeather::Open(AActor* Owner, const FString& Mesh)
{
	On = Owner;
	Numbers.Reset(LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ginza/Materials/MPC_Weather.MPC_Weather"), nullptr, LOAD_NoWarn | LOAD_Quiet));
	UStaticMeshComponent* C = AddMesh(Owner, Owner->GetRootComponent(), Mesh);
	Streaks = C;
	if (!C) return;
	C->SetCastShadow(false);
	C->SetBoundsScale(6.f);
	Look = Lamp(C, TEXT("rain"));
}

void FWeather::Step(bool bRain, float Night, const FVector& Drift, float Near, float Dt)
{
	Rain = FMath::FInterpConstantTo(Rain, bRain ? 1.f : 0.f, Dt, 0.35f);
	Wet = FMath::FInterpConstantTo(Wet, bRain ? 1.f : 0.f, Dt, bRain ? 0.2f : 0.05f);
	if (!On.IsValid()) return;
	if (Numbers)
		if (UMaterialParameterCollectionInstance* I = On->GetWorld()->GetParameterCollectionInstance(Numbers.Get()))
		{
			I->SetScalarParameterValue(TEXT("Night"), Night);
			I->SetScalarParameterValue(TEXT("Wet"), Wet);
			I->SetScalarParameterValue(TEXT("Rain"), Rain);
		}
	if (!Streaks.IsValid()) return;
	Streaks->SetVisibility(Rain > 0.01f);
	const APlayerController* PC = On->GetWorld()->GetFirstPlayerController();
	if (Rain <= 0.01f || !PC || !PC->PlayerCameraManager) return;
	// the material wraps every streak around the camera in a 22 x 22 x 9 m box, so whole-box steps of the mesh do not show
	const FVector C = PC->PlayerCameraManager->GetCameraLocation();
	Streaks->SetWorldLocation(FVector(FMath::RoundToDouble(C.X / 2200) * 2200, FMath::RoundToDouble(C.Y / 2200) * 2200, FMath::FloorToDouble(C.Z / 900) * 900));
	if (!Look.IsValid()) return;
	Look->SetVectorParameterValue(TEXT("Drift"), FLinearColor(Drift));
	Look->SetScalarParameterValue(TEXT("Near"), Near);
}
}
