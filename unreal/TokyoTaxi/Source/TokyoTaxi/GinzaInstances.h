#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GinzaInstances.generated.h"

class UInstancedStaticMeshComponent;

/** Many copies of one prop (trees, hedges) in one component; placed by build_level.py. */
UCLASS()
class AGinzaInstances : public AActor
{
	GENERATED_BODY()

public:
	AGinzaInstances();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ginza")
	TObjectPtr<UInstancedStaticMeshComponent> Copies;
};
