#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Vehicle.h"
#include "ExamCheck.generated.h"

class AExamPawn;

/** -ExamCheck: drives a list of small situations in the running game, compares what the car reports with what it must be, takes a picture of each and closes the game. */
UCLASS()
class AExamCheck : public AActor
{
	GENERATED_BODY()
public:
	AExamCheck();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

private:
	struct FScene
	{
		const TCHAR* Name;
		int32 Spot;                                                           // caption: which part of the yard this is
		double X, Y, Yaw;                                                     // metres, degrees; X = Stay: look again at what the scene before left
		int32 View;                                                           // 0 driver, 1 behind, 2 bonnet, 3 from above
		TFunction<void(double T, AExamPawn& Me, sim::CarInput& In)> Drive;
		TFunction<bool(double T, const AExamPawn& Me)> Done;                  // the moment to look
		TFunction<bool(const AExamPawn& Me, FString& Found)> Judge;
		bool bByHand = false;                                                 // Drive presses keys; the car reads them as it does for a player
	};
	static constexpr double Stay = 1e9;
	void Add();
	TArray<FScene> Scenes;
	int32 Now = -1, Failed = 0, Frames = 0;
	double Clock = 0, Began = 0;                                              // game seconds in this scene; real time when it started
	bool bShot = false;
};
