#include "GinzaInstances.h"
#include "Components/InstancedStaticMeshComponent.h"

AGinzaInstances::AGinzaInstances()
{
	Copies = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Copies"));
	Copies->SetMobility(EComponentMobility::Static);
	Copies->SetCollisionProfileName(TEXT("NoCollision"));
	RootComponent = Copies;
}
