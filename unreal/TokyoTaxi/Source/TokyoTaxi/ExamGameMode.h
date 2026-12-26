#pragma once
#include "CoreMinimal.h"
#include "TaxiGameMode.h"
#include "ExamGameMode.generated.h"

class AExamPawn;

/** Driving school exam: open any map with ?game=/Script/TokyoTaxi.ExamGameMode. -ExamYard=name picks the course, -ExamCheck lets it test itself. */
UCLASS()
class AExamGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AExamGameMode();
	virtual void StartPlay() override;
};

/** Everything the car reports, live: speed, selector, pedals, slope, rolling back, and each wheel against the kerbs; what the examiner writes down; and the score sheet. */
UCLASS()
class AExamHud : public ATaxiHud
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;

private:
	void Box(double X, double Y, double W, double H, const FLinearColor& Color);
	void Tyres(const AExamPawn& Me);
	void Seat(const AExamPawn& Me, double W, double H);
	void Help(double X, double Y);
	/** What the examiner has just written down; from Bottom upwards. Returns where it ends. */
	double Cards(const AExamPawn& Me, double X, double Bottom);
	void Score(const AExamPawn& Me, double Right, double Bottom);
	void Notes(const AExamPawn& Me, double X, double Bottom);
	void Sheet(const AExamPawn& Me, double W, double H);
	/** Seat, wheel, mirrors, lock and belt, set from the driver's seat. */
	void Cabin(const AExamPawn& Me, double W, double H);
	/** Pause, or what to do after the test. */
	void Ask(const AExamPawn& Me, double W, double H);
	/** What the examiner is saying. Returns where it ends, upwards. */
	double Words(const AExamPawn& Me, double W, double Bottom);
	/** What the button for doors does now. */
	void Prompt(const AExamPawn& Me, double W, double Bottom);
	void Middle(const FString& Text, double X, double Y, double Size, const FLinearColor& Color, double Wide);
	double Fps = 60;
};
