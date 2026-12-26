#include "ExamDesk.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
std::string Words(const TCHAR* Name)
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
	bOpen = false;
	if (Yard.Text.find("\"judge\"") == std::string::npos) return false;      // the small yard of the first step
	std::string Error;
	Judge.Hull = Hull;
	Where = Yard.Title;
	bOpen = Judge.Open(Words(TEXT("judge.json")), Words(TEXT("points.csv")), Yard.Text, &Yard.Sim, Error);
	if (!bOpen) { UE_LOG(LogGinza, Error, TEXT("exam: the examiner cannot work:%s"), *Say(Error)); }
	else UE_LOG(LogGinza, Display, TEXT("exam: the examiner knows %d rules"), (int32)Judge.Book.All.size());
	return bOpen;
}

void FExamDesk::Begin(bool bTestNow, const FString& From)
{
	Save();
	bTest = bTestNow; bOver = bLeft = false; Name = From;
	File.Reset(); Cards.Reset(); Said.Reset();
	if (!bOpen) return;
	Judge.Exam = bTest && !GetDefault<UExamSettings>()->KeepGoing;
	Judge.Begin();
	Tape.Clear();
}

void FExamDesk::Step(const sim::Moment& Seen, const sim::Signals& Signals, double Dt, double Now)
{
	Said.Reset();
	if (!bOpen || bOver) return;
	Judge.Step(Seen, Dt);
	Tape.Step(Seen, Judge, Signals);
	for (const std::string& S : Judge.Said) Said.Add(Say(S));
	for (const int32 I : Judge.News)
	{
		Cards.RemoveAll([I](const FCard& C) { return C.Line == I; });         // it got worse: the same line, shown again
		Cards.Add({I, Now});
		const sim::Fault& F = Judge.Paper.List[I];
		UE_LOG(LogGinza, Display, TEXT("exam: %.1f s %s, %s: %s %s"), F.At.T, *Say(F.At.Place), *Say(sim::Record::Points(Judge.Paper, I)), *Say(F.R->Zh), *Say(Judge.Paper.Says(I)));
	}
	if (!Judge.Paper.Missing().empty()) UE_LOG(LogGinza, Error, TEXT("exam: no such rule:%s"), *Say(Judge.Paper.Missing()));
	bOver = Judge.Done || (bTest && Judge.Paper.Ended());
	if (bOver || Judge.News.size()) Save();
}

void FExamDesk::Save()
{
	if (!bOpen || !bKeep || Tape.Lines.empty() || (Judge.Odo < 3 && Judge.Paper.List.empty())) return;
	const FString Kind = bTest ? TEXT("模拟考试") : TEXT("练习");
	const FDateTime Time = FDateTime::Now();
	if (File.IsEmpty()) File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Exam") / (Time.ToString(TEXT("%Y%m%d-%H%M%S")) + TEXT(" ") + Kind + TEXT(".txt")));
	const FString Title = FString::Printf(TEXT("%s%s\t%s\t%s\t%s"), *Kind, bLeft ? TEXT("（中途放弃）") : TEXT(""), *Where, *Name, *Time.ToString(TEXT("%Y-%m-%d %H:%M:%S")));
	const std::string Page = Tape.Text(Judge, TCHAR_TO_UTF8(*Title));
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Page.data(), (int32)Page.size()), *File)) UE_LOG(LogGinza, Warning, TEXT("exam: cannot write %s"), *File);
}
