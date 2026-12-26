#include "GinzaUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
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
}
