#include "GinzaUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY(LogGinza);

namespace Ginza
{
UStaticMesh* LoadMesh(const FString& Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Ginza/Meshes/%s.%s"), *Name, *Name);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh) UE_LOG(LogGinza, Warning, TEXT("missing mesh %s - run unreal/build.ps1"), *Path);
	return Mesh;
}

UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, const FString& Name, const FVector& At, const FRotator& Rot)
{
	UStaticMesh* Mesh = LoadMesh(Name);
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
}
