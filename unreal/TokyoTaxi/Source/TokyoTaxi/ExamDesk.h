#pragma once
#include "CoreMinimal.h"
#include "Sim/Examiner.h"
#include "Sim/Record.h"
#include "Sim/Tour.h"

class AExamYard;

/** The examiner's desk: judges the drive that is going on (Sim/Examiner.h), in a mock test leads it along a route (Sim/Tour.h), and keeps its record in Saved/Exam. Practice shows every mistake at once; a mock test shows them when it is over. */
class FExamDesk
{
public:
	struct FCard { int32 Line; double At; };                                  // a line of the sheet, and when it was written
	struct FLine { FString Key, Ja, Zh; double At = -99, For = 0; };          // the examiner's words, when and for how long

	/** Reads judge.json, points.csv and the examiner's part of the course. False when this course has none. */
	bool Open(const AExamYard& Yard, const sim::Body& Hull);
	/** Puts the old sheet away and takes a new one. */
	void Begin(bool bTest, const FString& From, bool bLead = false);
	/** Advice from outside the drive: getting in and out. */
	void Hint(const char* Key, double Value, double Now);
	void Step(const sim::Moment& Seen, sim::Guide::Driver Driver, const sim::Signals& Signals, double Dt, double Now);
	/** A whole test: the route is known, and the examiner leads along it. */
	bool IsLed() const { return bTest && bLed; }
	bool HasRoute() const { return bRoute; }
	/** The test was stopped by a mistake. */
	bool IsStopped() const { return bTest && Judge.Paper.Ended() != nullptr; }
	/** Takes a stopped test up again from the last good place before the mistake. False when there is none. */
	bool Again(sim::Car& Car, sim::Gauges& Gauges, sim::Dash& Dash);
	/** The car stands or drives for itself from here on: the test was stopped, or the driver has got out and closed the door. */
	bool IsOver() const { return bOver; }
	bool IsTest() const { return bTest; }
	bool IsOpen() const { return bOpen; }
	/** Gives up a mock test. */
	void Leave() { bOver = true; bLeft = true; Save(); }
	bool WasLeft() const { return bLeft; }
	/** Which part of the route a line of the sheet belongs to, in words; empty before the test proper. */
	FString PartOf(const sim::Fault& F) const;
	/** The words that are being spoken now, or nullptr. */
	const FLine* Speaking(double Now) const;
	void Save();

	/** How long the voice needs for these words; without a voice, for reading them. */
	TFunction<double(const FString& Key)> Voice;

	static FString Say(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }

	sim::Examiner Judge;
	sim::Record Tape;
	TArray<FCard> Cards;                                                      // oldest first
	TArray<FLine> Said;                                                       // the examiner's words of this step
	TArray<FLine> Lines;                                                      // and the last ones, oldest first
	sim::Roads Net;
	sim::Tour Way;
	sim::Words Speech;
	sim::Guide Lead;
	sim::Bookmarks Marks;
	FString File;                                                             // of the record; empty until something was driven
	bool bKeep = true;                                                        // write records

private:
	void Speak(const std::string& Key, double Now);
	void Card(int32 I, double Now);
	bool bOpen = false, bTest = false, bOver = false, bLeft = false, bRoute = false, bLed = false;
	double Talk = 0;                                                          // seconds the examiner is still speaking
	FString Name, Where;                                                      // where it began; the course
};
