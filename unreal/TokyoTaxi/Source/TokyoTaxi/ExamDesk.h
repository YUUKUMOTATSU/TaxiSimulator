#pragma once
#include "CoreMinimal.h"
#include "Sim/Coach.h"
#include "Sim/Practice.h"

class AExamYard;

/** The examiner's desk: judges the drive that is going on (Sim/Examiner.h), leads it along a route (Sim/Tour.h), says what to do next in one item (Sim/Practice.h), and keeps the records in Saved/Exam with the book of mistakes made of them. Practice shows every mistake at once; a mock test shows them when it is over. */
class FExamDesk
{
public:
	struct FCard { int32 Line; double At; };                                  // a line of the sheet, and when it was written
	struct FLine { FString Key, Ja, Zh; double At = -99, For = 0; };          // the examiner's words, when and for how long

	/** Reads judge.json, points.csv and the examiner's part of the course. False when this course has none. */
	bool Open(const AExamYard& Yard, const sim::Body& Hull, double Axle);      // Axle: from the middle of the weight back to the rear axle, m
	enum class EMode : uint8 { Free, Item, Tips, Test };                      // drive about; one item with its steps; the whole route with cards, never stopped; as the real one
	/** Puts the old sheet away and takes a new one. bLead: the examiner leads along the route. */
	void Begin(EMode To, const FString& From, bool bLead = false, const sim::Item* What = nullptr);
	void Begin(bool bTest, const FString& From, bool bLead = false) { Begin(bTest ? EMode::Test : EMode::Free, From, bLead); }
	EMode GetMode() const { return Mode; }
	/** Advice from outside the drive: getting in and out. */
	void Hint(const char* Key, double Value, double Now);
	void Step(const sim::Moment& Seen, sim::Guide::Driver Driver, const sim::Signals& Signals, const sim::Boarding& Board, double Dt, double Now);
	/** The whole route: it is known, and the examiner leads along it. */
	bool IsLed() const { return bLed; }
	bool IsTips() const { return Mode == EMode::Tips; }
	bool HasRoute() const { return bRoute; }
	/** The ways a test can take; Way is the one of the next test. */
	struct FWay { FString Id; sim::Tour Tour; };
	TArray<FWay> Ways;
	int32 GetWay() const { return WayAt; }
	void Take(int32 I);
	/** Another one than the last, by chance; unless the settings name one. */
	void Draw();
	/** The test was stopped by a mistake. */
	bool IsStopped() const { return IsTest() && Judge.Paper.Ended() != nullptr; }
	/** Takes a stopped test up again from the last good place before the mistake. False when there is none. */
	bool Again(sim::Car& Car, sim::Gauges& Gauges, sim::Dash& Dash);
	/** The car stands or drives for itself from here on: the test was stopped, or the driver has got out and closed the door. */
	bool IsOver() const { return bOver; }
	bool IsTest() const { return Mode == EMode::Test; }
	bool IsOpen() const { return bOpen; }
	/** Gives up a mock test. */
	void Leave() { bOver = true; bLeft = true; After = sim::Record::Around; Save(); }
	bool WasLeft() const { return bLeft; }
	/** Which part of the route a line of the sheet belongs to, in words; empty before the test proper. */
	FString PartOf(const sim::Fault& F) const;
	/** The words that are being spoken now, or nullptr. */
	const FLine* Speaking(double Now) const;
	void Save();
	/** The record as it is up to now. */
	std::string Tell() const;
	/** The drive up to now, to be looked at again. False when nothing was driven. */
	bool Film(sim::Replay& To) const { return bOpen && To.Read(Tell(), Judge.Book); }
	/** Seconds that were still recorded after the end. */
	double GetAfter() const { return After; }

	struct FOld { FString Path, When, Kind, Result; int32 Score = 0, Faults = 0; };      // a record of an earlier drive
	/** Looks through Saved/Exam: the last drives, and what they cost by item (Costs). Whole routes count; as long as there is none, practice does. */
	void LookBack();
	TArray<FOld> Olds;                                                        // the newest first
	sim::Tally Costs;
	bool Read(const FOld& Old, sim::Replay& To) const;

	sim::Items Items;
	sim::Advice Advice;
	sim::Quiz Quiz;
	sim::Demos Shows;                                                         // what the coach shows of the items
	bool bShown = false;                                                      // he drives, not the player: nothing is kept of it
	sim::Drill Drill;                                                         // the item that is being practised
	FString CardId;                                                           // which card belongs to the part of the route that comes next, and since when
	double CardAt = -99;

	/** How long the voice needs for these words; without a voice, for reading them. */
	TFunction<double(const FString& Key)> Voice;

	static FString Say(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }

	sim::Examiner Judge;
	sim::Record Tape;
	TArray<FCard> Cards;                                                      // oldest first
	TArray<FLine> Said;                                                       // the examiner's words of this step
	TArray<FLine> Lines;                                                      // and the last ones, oldest first
	FLine Half;                                                               // the first half of one that goes on
	sim::Roads Net;
	sim::Tour Way;
	sim::Words Speech;
	sim::Guide Lead;
	sim::Bookmarks Marks;
	FString File;                                                             // of the record; empty until something was driven
	bool bKeep = true;                                                        // write records
	bool bNight = false, bRain = false;                                       // for the first line of the record
	FString Folder;                                                           // where they are

private:
	void Speak(const std::string& Key, double Now);
	void Card(int32 I, double Now);
	FString KindName() const;
	EMode Mode = EMode::Free;
	int32 WayAt = 0;
	bool bChance = false;                                                     // the way is drawn
	bool bOpen = false, bOver = false, bLeft = false, bRoute = false, bLed = false;
	double After = 0, WasNext = 0;                                            // recorded after the end; the record as it was then
	size_t WasLong = 0;
	double Talk = 0;                                                          // seconds the examiner is still speaking
	FString Name, Where;                                                      // where it began; the course
};
