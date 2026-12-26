#pragma once
#include "CoreMinimal.h"
#include "Sim/Examiner.h"
#include "Sim/Record.h"

class AExamYard;

/** The examiner's desk: judges the drive that is going on (Sim/Examiner.h) and keeps its record in Saved/Exam. Practice shows every mistake at once; a mock test shows them when it is over. */
class FExamDesk
{
public:
	struct FCard { int32 Line; double At; };                                  // a line of the sheet, and when it was written

	/** Reads judge.json, points.csv and the examiner's part of the course. False when this course has none. */
	bool Open(const AExamYard& Yard, const sim::Body& Hull);
	/** Puts the old sheet away and takes a new one. */
	void Begin(bool bTest, const FString& From);
	void Step(const sim::Moment& Seen, const sim::Signals& Signals, double Dt, double Now);
	/** The car stands or drives for itself from here on: the test was stopped, or the driver has got out and closed the door. */
	bool IsOver() const { return bOver; }
	bool IsTest() const { return bTest; }
	bool IsOpen() const { return bOpen; }
	/** Gives up a mock test. */
	void Leave() { bOver = true; bLeft = true; Save(); }
	bool WasLeft() const { return bLeft; }
	void Save();

	static FString Say(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }

	sim::Examiner Judge;
	sim::Record Tape;
	TArray<FCard> Cards;                                                      // oldest first
	TArray<FString> Said;                                                     // the examiner's words of this step
	FString File;                                                             // of the record; empty until something was driven
	bool bKeep = true;                                                        // write records

private:
	bool bOpen = false, bTest = false, bOver = false, bLeft = false;
	FString Name, Where;                                                      // where it began; the course
};
