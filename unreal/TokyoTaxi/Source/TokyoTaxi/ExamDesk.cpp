#include "ExamDesk.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
std::string Page(const TCHAR* Name)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Exam") / Name;
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path)) UE_LOG(LogGinza, Error, TEXT("exam: cannot read %s"), *Path);
	return std::string((const char*)Bytes.GetData(), Bytes.Num());
}
}

bool FExamDesk::Open(const AExamYard& Yard, const sim::Body& Hull)
{
	Save();
	bOpen = bRoute = false;
	if (Yard.Text.find("\"judge\"") == std::string::npos) return false;      // the small yard of the first step
	std::string Error;
	Judge.Hull = Hull;
	Where = Yard.Title;
	bOpen = Judge.Open(Page(TEXT("judge.json")), Page(TEXT("points.csv")), Yard.Text, &Yard.Sim, Error);
	if (!bOpen) { UE_LOG(LogGinza, Error, TEXT("exam: the examiner cannot work:%s"), *Say(Error)); }
	else UE_LOG(LogGinza, Display, TEXT("exam: the examiner knows %d rules"), (int32)Judge.Book.All.size());
	if (!bOpen) return false;
	if (!Speech.Read(Page(TEXT("words.csv")), Error)) UE_LOG(LogGinza, Error, TEXT("exam: words.csv:%s"), *Say(Error));
	sim::Json J;
	FString Route = GetDefault<UExamSettings>()->Route;
	FParse::Value(FCommandLine::Get(), TEXT("ExamRoute="), Route);
	Net.Hills = Yard.Sim.Ramps;
	bRoute = sim::Json::Parse(Yard.Text, J, Error) && Net.Read(J["judge"]["links"], Judge.Map, Error) && Way.Read(Page(*(TEXT("routes/") + Route + TEXT(".json"))), Judge.Map, Net, Speech, Error);
	if (!bRoute) { UE_LOG(LogGinza, Error, TEXT("exam: the route %s:%s"), *Route, *Say(Error)); }
	else UE_LOG(LogGinza, Display, TEXT("exam: route %s, %d parts, %.0f m"), *Say(Way.Title), (int32)Way.Legs.size(), Way.Length());
	return bOpen;
}

void FExamDesk::Begin(bool bTestNow, const FString& From, bool bLead)
{
	Save();
	bTest = bTestNow; bLed = bLead && bRoute; bOver = bLeft = false; Name = From;
	File.Reset(); Cards.Reset(); Said.Reset(); Lines.Reset(); Marks.Clear(); Talk = 0;
	if (!bOpen) return;
	Judge.Exam = bTest && !GetDefault<UExamSettings>()->KeepGoing;
	Judge.Begin();
	Tape.Clear();
	if (IsLed()) Lead.Begin(Way, Net, Judge.Map);
}

void FExamDesk::Speak(const std::string& Key, double Now)
{
	const sim::Words::Phrase* P = Speech.Find(Key);
	if (!P) { UE_LOG(LogGinza, Error, TEXT("exam: no words for %s"), *Say(Key)); return; }
	FLine L{Say(P->Key), Say(P->Ja), Say(P->Zh)};
	L.For = Voice ? Voice(L.Key) : 0;
	if (L.For <= 0) L.For = 0.6 + 0.14 * L.Ja.Len();
	L.At = Now + FMath::Max(Talk, 0.0);
	Talk = FMath::Max(Talk, 0.0) + L.For + 0.25;
	Said.Add(L);
	Lines.Add(L);
	if (Lines.Num() > 8) Lines.RemoveAt(0);
	UE_LOG(LogGinza, Display, TEXT("exam: the examiner: %s  %s"), *L.Ja, *L.Zh);
}

bool FExamDesk::Again(sim::Car& Car, sim::Gauges& Gauges, sim::Dash& Dash)
{
	if (!IsLed() || !IsStopped()) return false;
	const sim::Bookmark* B = Marks.Back(Judge, Car, Gauges, Dash, Lead);
	if (!B) return false;
	bOver = bLeft = false; Talk = 0;
	Said.Reset(); Cards.Reset(); Lines.Reset();
	UE_LOG(LogGinza, Display, TEXT("exam: taken up again in part %d"), Judge.Leg);
	return true;
}

void FExamDesk::Card(int32 I, double Now)
{
	Cards.RemoveAll([I](const FCard& C) { return C.Line == I; });             // it got worse: the same line, shown again
	Cards.Add({I, Now});
	const sim::Fault& F = Judge.Paper.List[I];
	UE_LOG(LogGinza, Display, TEXT("exam: %.1f s %s, %s: %s %s"), F.At.T, *Say(F.At.Place), *Say(sim::Record::Points(Judge.Paper, I)), *Say(F.R->Zh), *Say(Judge.Paper.Says(I)));
}

void FExamDesk::Hint(const char* Key, double Value, double Now)
{
	if (!bOpen || bOver) return;
	if (const int32 I = Judge.Note(Key, Value); I >= 0) Card(I, Now);
}

FString FExamDesk::PartOf(const sim::Fault& F) const
{
	if (!IsLed()) return FString();
	const int32 I = F.At.Leg - 1;
	if (I < 0) return TEXT("上车");
	if (I >= (int32)Way.Legs.size()) return TEXT("停车下车");
	const sim::Words::Phrase* P = nullptr;
	for (int32 K = I; K >= 0 && !P; --K) if (!Way.Legs[K].Say.empty()) P = Speech.Find(Way.Legs[K].Say);
	return FString::Printf(TEXT("第 %d 段"), F.At.Leg) + (P && P->Zh.size() < 60 ? TEXT("「") + Say(P->Zh).Replace(TEXT("。"), TEXT("")) + TEXT("」") : FString());
}

const FExamDesk::FLine* FExamDesk::Speaking(double Now) const
{
	const FLine* L = nullptr;
	for (const FLine& S : Lines) if (Now >= S.At && Now < S.At + FMath::Max(S.For, 2.0) + 1.2) L = &S;
	return L;
}

void FExamDesk::Step(const sim::Moment& Seen, sim::Guide::Driver Driver, const sim::Signals& Signals, double Dt, double Now)
{
	Said.Reset();
	if (!bOpen || bOver) return;
	Judge.Step(Seen, Dt);
	Tape.Step(Seen, Judge, Signals);
	Talk -= Dt;
	if (IsLed())
	{
		Lead.Step(Judge, Driver, Talk > 0, Dt);
		for (const std::string& S : Lead.Say) Speak(S, Now);
		Marks.Step(Judge, *Seen.C, *Seen.G, *Seen.D, Lead);
	}
	else for (const std::string& S : Judge.Said) Speak(S, Now);
	for (const int32 I : Judge.News) Card(I, Now);
	if (!Judge.Paper.Missing().empty()) UE_LOG(LogGinza, Error, TEXT("exam: no such rule:%s"), *Say(Judge.Paper.Missing()));
	bOver = IsLed() ? Lead.Is == sim::Guide::Stage::Over : Judge.Done || (bTest && Judge.Paper.Ended());
	if (bOver || Judge.News.size()) Save();
}

void FExamDesk::Save()
{
	if (!bOpen || !bKeep || Tape.Lines.empty() || (Judge.Odo < 3 && Judge.Paper.List.empty())) return;
	const FString Kind = bTest ? TEXT("模拟考试") : TEXT("练习");
	const FDateTime Time = FDateTime::Now();
	if (File.IsEmpty()) File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Exam") / (Time.ToString(TEXT("%Y%m%d-%H%M%S")) + TEXT(" ") + Kind + TEXT(".txt")));
	const FString Title = FString::Printf(TEXT("%s%s\t%s\t%s\t%s"), *Kind, bLeft ? TEXT("（中途放弃）") : Judge.Paper.Again ? *FString::Printf(TEXT("（中止后重来 %d 次）"), Judge.Paper.Again) : TEXT(""), *Where, *Name, *Time.ToString(TEXT("%Y-%m-%d %H:%M:%S")));
	const std::string Page = Tape.Text(Judge, TCHAR_TO_UTF8(*Title));
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Page.data(), (int32)Page.size()), *File)) UE_LOG(LogGinza, Warning, TEXT("exam: cannot write %s"), *File);
}
