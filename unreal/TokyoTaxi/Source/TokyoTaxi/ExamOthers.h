#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Fleet.h"
#include "ExamOthers.generated.h"

namespace sim { struct Course; }
class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** The other cars of the school and the people on the course. Sim/Fleet.h knows where they are and drives them; this shows them, live or as the record of a drive has them. */
UCLASS()
class AExamOthers : public AActor
{
	GENERATED_BODY()
public:
	AExamOthers();
	virtual void Tick(float Dt) override;

	sim::Fleet Fleet;
	const sim::Course* Ground = nullptr;                                      // how high the road is
	bool bHeld = false, bNight = false;                                       // nothing moves; their lights are on
	/** From now on these, not those of the fleet, until Live(). */
	void Show(const std::vector<sim::Mover>& From) { Film = From; bFilm = true; }
	void Live() { bFilm = false; Film.clear(); }
	/** What the car ran into; empty when it is none of them. */
	FString NameOf(const UPrimitiveComponent* What) const;
	int32 Shown() const { return Seen; }                                      // how many are in sight, for the check
	int32 Parts() const { return All.Num(); }

private:
	struct FCar
	{
		USceneComponent* Base = nullptr; UStaticMeshComponent* Wheel[4] = {}; UBoxComponent* Box = nullptr;
		UMaterialInstanceDynamic *Stop = nullptr, *Tail = nullptr, *Head = nullptr, *Left = nullptr, *Right = nullptr;
		class USpotLightComponent* Beam = nullptr;
		double X = 1e9, Y = 0, Yaw = 0, V = 0, Spin = 0, Steer = 0, Dive = 0, Lean = 0; int32 Lit = -1;
	};
	struct FPerson
	{
		USceneComponent* Base = nullptr; UBoxComponent* Box = nullptr;
		UStaticMeshComponent *Body = nullptr, *Thigh[2] = {}, *Shin[2] = {}, *Arm[2] = {}, *Fore[2] = {};
		double X = 1e9, Y = 0, V = 0, Stride = 0, Go = 0;
	};
	USceneComponent* Stand();
	UBoxComponent* Block(USceneComponent* On, const FVector& Half);
	void Car(FCar& C, const sim::Mover& M, double Dt);
	void Person(FPerson& P, const sim::Mover& M, double Dt);
	static void Put(USceneComponent* Base, UBoxComponent* Box, bool bThere, bool bSolid);
	TArray<FCar> Cars;
	TArray<FPerson> People;
	std::vector<sim::Mover> Film;
	bool bFilm = false;
	int32 Seen = 0;
	double Clock = 0;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> All;                      // keeps them
};
