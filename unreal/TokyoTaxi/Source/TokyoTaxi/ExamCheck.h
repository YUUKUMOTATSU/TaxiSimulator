#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Course.h"
#include "ExamCheck.generated.h"

class AExamPawn;

/**
 * -ExamCheck: drives a list of small situations in the running game, compares what the car reports with what it must be, takes a picture of each and closes the game.
 * -ExamCheck -ExamDrives: every way through the course from end to end instead. Needs no picture; build.ps1 runs it beside the other with -nullrhi and a fixed time step.
 */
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
		const char* Route = nullptr;                                          // the car follows this way through the course instead of Drive
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;         // a picture from here to there (metres) when Angle is not 0
		float Angle = 0;
	};
	static constexpr double Stay = 1e9;
	void Add();                                                               // scenes in the small yard
	void AddCourse();                                                         // and on the whole course
	void AddDrives();
	void Follow(AExamPawn& Me, sim::CarInput& In);
	TArray<FScene> Scenes;
	int32 Now = -1, Failed = 0, Frames = 0, Course = 0;                       // Course: the first scene that needs it
	sim::Pilot Pilot;
	double Nearest = 9;                                                       // metres from a tyre to a kerb while following a way
	FString Trouble;
	double Clock = 0, Began = 0;                                              // game seconds in this scene; real time when it started
	bool bShot = false, bDrives = false;
};
