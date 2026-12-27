#pragma once
#include "CoreMinimal.h"
#include "TaxiGameMode.h"
#include "ExamGameMode.generated.h"

class AExamPawn;
namespace sim { struct Miss; }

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
	/** The buttons of what the player holds. */
	void Help(const AExamPawn& Me, double X, double Y);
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

	// ExamPracticeHud.cpp: menus, practice and the film
	void Page(const AExamPawn& Me, double W, double H);
	void Quiz(const AExamPawn& Me, double W, double H);
	void Route(const AExamPawn& Me, double W, double H);
	double Coach(const AExamPawn& Me, double X, double Y);
	/** ExamCoachHud.cpp: the coach drives. Low: where his words end. */
	void Show(const AExamPawn& Me, double W, double H, double Low);
	void Wheel(const AExamPawn& Me, double Right, double Bottom);
	void Film(const AExamPawn& Me, double W, double H);
	void FilmMap(const AExamPawn& Me, double W, double H);
	void FilmPlay(const AExamPawn& Me, double W, double H);
	double Story(const AExamPawn& Me, const sim::Miss& M, double X, double Y, double Wide, bool bDraw = true);
	void Line(double X0, double Y0, double X1, double Y1, const FLinearColor& Color, double Thick);
	void Quad(const FVector2D (&P)[4], const FLinearColor& Color);
	double Wrap(const FString& Text, double X, double Y, double Size, double Wide, const FLinearColor& Color, bool bBold = false, bool bDraw = true);
	FVector2D Spot(const AExamPawn& Me, double X, double Y, double Up = 0) const;
};
