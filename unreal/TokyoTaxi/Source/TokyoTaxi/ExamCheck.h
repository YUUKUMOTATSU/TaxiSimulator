#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Fleet.h"
#include "Sim/Course.h"
#include "Sim/Lessons.h"
#include "Sim/Trips.h"
#include "ExamCheck.generated.h"

class AExamPawn;

/**
 * -ExamCheck: drives a list of small situations in the running game, compares what the car reports with what it must be, takes a picture of each and closes the game.
 * -ExamCheck -ExamOnly=board+rail: only the scenes whose names begin like this.
 * -ExamCheck -ExamDrives: every way through the course from end to end instead. Needs no picture; build.ps1 runs it beside the other with -nullrhi and a fixed time step.
 * -ExamCheck -ExamTests=1/5: the first fifth of the whole tests of Sim/Trips.h, as unreal/tests/tour_test.cpp drives them, and one that is begun, sat in, got out of and ended with nothing but the buttons of a pad.
 * -ExamCheck -ExamPlaces=<file>: what the driver sees at the places of that file, one in a line: name x y direction, where the head turns (degrees, right and up), and the words night and rain.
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
		int32 Trip = -1;                                                      // a whole test of the list
		int32 Way = 0;                                                        // along this one of the routes
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;         // a picture from here to there (metres) when Angle is not 0
		float Angle = 0;
		const char* Item = nullptr;                                           // the lesson is driven as practice of this item
		bool bKeepHands = false;                                              // the learner of the scene before drives on
		bool bTips = false;                                                   // the whole test is driven as the route with cards
		bool bNight = false, bRain = false;                                   // with the headlamps on
		int32 Among = 0;                                                      // so many other cars and people about, by this seed
	};
	static constexpr double Stay = 1e9;
	void Add();                                                               // scenes in the small yard
	void AddPlaces(const FString& File);
	TArray<FString> Labels;                                                   // of those
	void AddCourse();                                                         // and on the whole course
	void AddDrives();
	void AddDesk();                                                           // the examiner in the game: looks, window, door, mock test, sheet, record
	void AddShows(bool bAll);                                                 // the coach: some pictures, or everything he shows to the end
	void AddPractice();                                                       // menus, items, the route with cards
	void AddFilm();                                                           // looking at a drive again, the book of mistakes, the questions
	void AddOthers();
	void AddWeather();
	void AddCar();
	void AddLessons();
	void AddTests(AExamPawn& Me);
	bool MakeTrips(AExamPawn& Me, int32 Way);                                 // the list of whole tests along this route
	void AddBoarding();                                                       // pictures of getting in, and of the menus
	bool Tried(const AExamPawn& Me, FString& Found);                          // is the sheet of the whole test what it should be?
	/** The hands of someone with a pad: one thing after another, each until it is done. */
	struct FHands
	{
		struct FDo { const TCHAR* Name; TFunction<bool(AExamPawn& Me, double T)> Do; };
		TArray<FDo> List;
		int32 At = 0;
		double T = 0;
		bool Done() const { return At >= List.Num(); }
		const TCHAR* Name() const { return Done() ? TEXT("done") : List[At].Name; }
		bool Past(const TCHAR* Name) const { for (int32 I = 0; I < FMath::Min(At, List.Num()); ++I) if (!FCString::Strcmp(List[I].Name, Name)) return true; return false; }
		void Step(AExamPawn& Me, double Dt);
	};
	FHands Hands;
	void Board(bool bAll);                                                    // fills Hands: the way in, and all the rest of a test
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
	TUniquePtr<sim::Chauffeur> Driver;
	TUniquePtr<sim::Trips> Trips;
	int32 TripWay = -1;                                                       // the route they were made for
	sim::Lesson Drive, Rest;                                                  // of the whole test that is going on; how it goes on after a stop
	std::vector<double> Along;                                                // how far it had come at each bookmark
	FString StoppedBy;                                                             // what stopped it before it was taken up again
	sim::Fleet::Escort Eyes;                                                  // how the learner minds the others
	bool bMinds = false;
	bool bTests = false, bShows = false, bRing = false;                                       // bRing: the level crossing is still to begin
	double Over = -1;                                                         // when the learner was through
	int32 Part = 0, Parts = 0;
	double Off = 0;                                                           // metres between the car of the film and the place of the mistake, the worst
	int32 Looked = 0;                                                         // mistakes that were looked at
	double Nearest = 9;                                                       // metres from a tyre to a kerb while following a way
	FString Trouble;
	double Clock = 0, Began = 0, Step = 0.02;                                 // game seconds in this scene; real time when it started; seconds of this frame
	bool bShot = false, bDrives = false;
};
