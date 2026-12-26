#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Course.h"
#include "Sim/Lessons.h"
#include "ExamCheck.generated.h"

class AExamPawn;

/**
 * -ExamCheck: drives a list of small situations in the running game, compares what the car reports with what it must be, takes a picture of each and closes the game.
 * -ExamCheck -ExamDrives: every way through the course from end to end instead. Needs no picture; build.ps1 runs it beside the other with -nullrhi and a fixed time step.
 * -ExamCheck -ExamLessons=1/3: the first third of the lessons of Sim/Lessons.h, each with one mistake or none, as unreal/tests/score_test.cpp drives them, but in the game. The other thirds run beside it.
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
		const char* Lesson = nullptr;                                         // a learner drives this lesson instead
		bool bTest = false;                                                   // as a mock test
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;         // a picture from here to there (metres) when Angle is not 0
		float Angle = 0;
	};
	static constexpr double Stay = 1e9;
	void Add();                                                               // scenes in the small yard
	void AddCourse();                                                         // and on the whole course
	void AddDrives();
	void AddDesk();                                                           // the examiner in the game: looks, window, door, mock test, sheet, record
	void AddLessons();
	void Learn(AExamPawn& Me, sim::CarInput& In);
	bool Graded(const AExamPawn& Me, FString& Found) const;                   // did the examiner write down what the lesson says?
	void Follow(AExamPawn& Me, sim::CarInput& In);
	TArray<FScene> Scenes;
	int32 Now = -1, Failed = 0, Frames = 0, Course = 0;                       // Course: the first scene that needs it
	sim::Pilot Pilot;
	sim::Rules Book;
	sim::Course Plan;                                                         // the course the lessons were made for
	TUniquePtr<sim::Lessons> Lessons;
	TUniquePtr<sim::Pupil> Pupil;
	double Over = -1;                                                         // when the learner was through
	int32 Part = 0, Parts = 0;
	double Nearest = 9;                                                       // metres from a tyre to a kerb while following a way
	FString Trouble;
	double Clock = 0, Began = 0, Step = 0.02;                                 // game seconds in this scene; real time when it started; seconds of this frame
	bool bShot = false, bDrives = false;
};
