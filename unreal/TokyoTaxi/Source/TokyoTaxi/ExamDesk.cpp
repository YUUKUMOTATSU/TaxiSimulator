#include "ExamDesk.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "HAL/FileManager.h"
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

bool FExamDesk::Open(const AExamYard& Yard, const sim::Body& Hull, double Axle)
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
	if (!Items.Read(Page(TEXT("practice.json")), Error)) UE_LOG(LogGinza, Error, TEXT("exam: practice.json:%s"), *Say(Error));
	if (!Shows.Read(Page(TEXT("coach.json")), Items, Yard.Sim, Axle, Error)) UE_LOG(LogGinza, Error, TEXT("exam: coach.json:%s"), *Say(Error));
	if (!Advice.Read(Page(TEXT("right.csv")), Judge.Book, Items, Error)) UE_LOG(LogGinza, Error, TEXT("exam: right.csv:%s"), *Say(Error));
	if (!Quiz.Read(Page(TEXT("quiz.csv")), Judge.Book, Error)) UE_LOG(LogGinza, Error, TEXT("exam: quiz.csv:%s"), *Say(Error));
	Drill = sim::Drill();
	if (Folder.IsEmpty()) Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Exam"));
	sim::Json J;
	FString Route = GetDefault<UExamSettings>()->Route;
	FParse::Value(FCommandLine::Get(), TEXT("ExamRoute="), Route);
	Net.Hills = Yard.Sim.Ramps;
	Ways.Reset(); WayAt = 0;
	if (sim::Json::Parse(Yard.Text, J, Error) && Net.Read(J["judge"]["links"], Judge.Map, Error))
	{
		TArray<FString> Names;
		IFileManager::Get().FindFiles(Names, *(FPaths::ProjectContentDir() / TEXT("Exam/routes/*.json")), true, false);
		Names.Sort();
		for (const FString& N : Names)
		{
			FWay W{FPaths::GetBaseFilename(N)};
			if (W.Tour.Read(Page(*(TEXT("routes/") + N)), Judge.Map, Net, Speech, Error)) Ways.Add(MoveTemp(W));
			else { UE_LOG(LogGinza, Error, TEXT("exam: the route %s:%s"), *N, *Say(Error)); }
		}
	}
	else { UE_LOG(LogGinza, Error, TEXT("exam: the links of the course:%s"), *Say(Error)); }
	bRoute = Ways.Num() > 0;
	bChance = bKeep && Route == TEXT("random");                               // the checks take the first one unless they are told
	const int32 Named = Ways.IndexOfByPredicate([&Route](const FWay& W) { return W.Id == Route; });
	if (Named == INDEX_NONE && Route != TEXT("random")) UE_LOG(LogGinza, Error, TEXT("exam: no route %s"), *Route);
	Take(FMath::Max(0, Named));
	if (bChance) Draw();
	UE_LOG(LogGinza, Display, TEXT("exam: %d routes, %s: %s, %d parts, %.0f m"), Ways.Num(), bChance ? TEXT("drawn") : TEXT("always"), *Say(Way.Title), (int32)Way.Legs.size(), Way.Length());
	return bOpen;
}

void FExamDesk::Take(int32 I)
{
	if (!Ways.Num()) return;
	WayAt = (I % Ways.Num() + Ways.Num()) % Ways.Num();
	Way = Ways[WayAt].Tour;
}

void FExamDesk::Draw()
{
	if (bChance && Ways.Num() > 1) Take(WayAt + 1 + (int32)(FPlatformTime::Cycles64() / 64 % (uint64)(Ways.Num() - 1)));
}

void FExamDesk::Begin(EMode To, const FString& From, bool bLead, const sim::Item* What)
{
	Save();
	bShown = false;
	Mode = To; bLed = bLead && bRoute; bOver = bLeft = false; Name = From; After = 0; CardId.Reset(); CardAt = -99;
	File.Reset(); Cards.Reset(); Said.Reset(); Lines.Reset(); Marks.Clear(); Talk = 0; Half = FLine();
	if (!bOpen) return;
	Judge.Exam = IsTest() && !GetDefault<UExamSettings>()->KeepGoing;
	Judge.Begin();
	Tape.Clear();
	if (IsLed()) Lead.Begin(Way, Net, Judge.Map);
	Lead.Goes = IsTips();
	Drill.Begin(What);
}

void FExamDesk::Speak(const std::string& Key, double Now)
{
	const sim::Words::Phrase* P = Speech.Find(Key);
	if (!P) { UE_LOG(LogGinza, Error, TEXT("exam: no words for %s"), *Say(Key)); return; }
	FLine L{Say(P->Key), Say(P->Ja), Say(P->Zh)};
	L.For = Voice ? Voice(L.Key) : 0;
	const bool bHalf = L.Key.StartsWith(TEXT("after_"));                      // "having turned left," : one line with what follows
	if (L.For <= 0) L.For = (bHalf ? 0.1 : 0.6) + 0.14 * L.Ja.Len();
	L.At = Now + FMath::Max(Talk, 0.0);
	Talk = FMath::Max(Talk, 0.0) + L.For + (bHalf ? 0 : 0.25);
	Said.Add(L);
	if (bHalf) { Half = L; return; }
	if (!Half.Ja.IsEmpty()) { L.Ja = Half.Ja + L.Ja; L.Zh = Half.Zh + L.Zh; L.For += L.At - Half.At; L.At = Half.At; Half = FLine(); }
	Lines.Add(L);
	if (Lines.Num() > 8) Lines.RemoveAt(0);
	UE_LOG(LogGinza, Display, TEXT("exam: the examiner: %s  %s"), *L.Ja, *L.Zh);
}

bool FExamDesk::Again(sim::Car& Car, sim::Gauges& Gauges, sim::Dash& Dash)
{
	if (!IsLed() || !IsStopped()) return false;
	const sim::Bookmark* B = Marks.Back(Judge, Car, Gauges, Dash, Lead);
	if (!B) return false;
	if (After > 0) { Tape.Lines.resize(FMath::Min(WasLong, Tape.Lines.size())); Tape.Next = WasNext; After = 0; }      // the clock goes on from where it was stopped
	bOver = bLeft = false; Talk = 0;
	Said.Reset(); Cards.Reset(); Lines.Reset(); Half = FLine();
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

void FExamDesk::Step(const sim::Moment& Seen, sim::Guide::Driver Driver, const sim::Signals& Signals, const sim::Boarding& Board, double Dt, double Now)
{
	Said.Reset();
	if (bOpen && bOver && After < sim::Record::Around)                        // what comes after the last mistake is looked at again too
	{
		if (After == 0) { WasLong = Tape.Lines.size(); WasNext = Tape.Next; }
		After += Dt;
		Tape.Step(Seen, Judge, Signals, After);
		if (After >= sim::Record::Around) Save();
	}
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
	if (IsTips()) if (const FString Next = Say(sim::CardFor(Lead, Judge)); Next != CardId) { CardId = Next; CardAt = Now; }
	if (Drill.What) Drill.Step(Seen, Judge, Signals, Board);
	for (const int32 I : Judge.News) Card(I, Now);
	if (!Judge.Paper.Missing().empty()) UE_LOG(LogGinza, Error, TEXT("exam: no such rule:%s"), *Say(Judge.Paper.Missing()));
	bOver = IsLed() ? Lead.Is == sim::Guide::Stage::Over : (Judge.Done && (!Drill.What || Drill.Over())) || (IsTest() && Judge.Paper.Ended());      // an item goes on to its last step: the car is locked
	if (bOver || Judge.News.size()) Save();
}

void FExamDesk::Save()
{
	if (!bOpen || !bKeep || bShown || Tape.Lines.empty() || (Judge.Odo < 3 && Judge.Paper.List.empty())) return;
	if (File.IsEmpty()) File = Folder / (FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")) + TEXT(" ") + KindName() + TEXT(".txt"));
	const std::string Page = Tell();
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Page.data(), (int32)Page.size()), *File)) UE_LOG(LogGinza, Warning, TEXT("exam: cannot write %s"), *File);
}

FString FExamDesk::KindName() const { return Mode == EMode::Test ? TEXT("模拟考试") : Mode == EMode::Tips ? TEXT("带提示走路线") : Mode == EMode::Item ? TEXT("单项练习") : TEXT("练习"); }

std::string FExamDesk::Tell() const
{
	const FString Title = FString::Printf(TEXT("%s%s\t%s\t%s\t%s\t%s%s"), *KindName(), bLeft ? TEXT("（中途放弃）") : Judge.Paper.Again ? *FString::Printf(TEXT("（中止后重来 %d 次）"), Judge.Paper.Again) : TEXT(""), *Where, *Name, *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S")), bNight ? TEXT("夜间") : TEXT("白天"), bRain ? TEXT(" 雨") : TEXT(" 晴"));
	return Tape.Text(Judge, TCHAR_TO_UTF8(*Title));
}

bool FExamDesk::Read(const FOld& Old, sim::Replay& To) const
{
	TArray<uint8> Bytes;
	return FFileHelper::LoadFileToArray(Bytes, *Old.Path) && To.Read(std::string((const char*)Bytes.GetData(), Bytes.Num()), Judge.Book);
}

void FExamDesk::LookBack()
{
	Olds.Reset();
	Costs = sim::Tally();
	if (!bOpen) return;
	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *(Folder / TEXT("*.txt")), true, false);
	Names.Sort([](const FString& A, const FString& B) { return A > B; });      // they begin with the date
	std::vector<sim::Replay> Whole, Bits;
	for (const FString& N : Names)
	{
		if (Whole.size() >= 10 || Olds.Num() >= 60) break;
		// the mistakes stand at the beginning; the drive itself is not needed here
		TUniquePtr<FArchive> In(IFileManager::Get().CreateFileReader(*(Folder / N)));
		if (!In) continue;
		std::string Head((size_t)FMath::Min<int64>(In->TotalSize(), 96 * 1024), ' ');
		In->Serialize(Head.data(), (int64)Head.size());
		sim::Replay R;
		if (!R.Read(Head, Judge.Book) || R.When.empty() || Say(R.Course) != Where) continue;
		int32 Faults = 0;
		for (const sim::Miss& M : R.Misses) Faults += !M.Hint;
		const FString Kind = Say(R.Kind);
		Olds.Add({Folder / N, Say(R.When).Left(16), Kind == TEXT("练习") || Kind == TEXT("单项练习") ? Kind + TEXT("：") + Say(R.Name) : Kind, Say(R.Result), R.Score, Faults});
		if (Kind.StartsWith(TEXT("模拟考试")) || Kind.StartsWith(TEXT("带提示"))) Whole.push_back(MoveTemp(R)); else if (Bits.size() < 10) Bits.push_back(MoveTemp(R));
	}
	for (const sim::Replay& R : Whole.empty() ? Bits : Whole) Costs.Add(R, Advice);
}
