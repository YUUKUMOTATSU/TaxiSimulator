// The practice half of AExamPawn: the menus, one item, the route with cards, the questions, and the film of a drive.
#include "ExamPawn.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "ExamVoice.h"
#include "ExamOthers.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TaxiSynth.h"

void AExamPawn::OpenPage(EPage To)
{
	const EPage Old = Page;
	Page = To;
	Rows.Reset(); Row = 0; bLeaving = false;
	if (To == EPage::None) return;
	Ask = EAsk::None; bSheet = false;
	const auto Add = [this](const FString& Text, const FString& Side, const FString& Id) { Rows.Add({Text, Side, Id, Id.IsEmpty()}); };
	const auto Price = [this](const sim::Item& I)                            // what it cost lately
	{
		for (const sim::Tally::One& O : Desk.Costs.All) if (O.Id == I.Id && O.Cost > 0) return FString::Printf(TEXT("最近扣 %d 分，%d 次"), O.Cost, O.Times);
		return FString();
	};
	if (To == EPage::Main)
	{
		static const TCHAR* Words[] = {TEXT("关"), TEXT("日语"), TEXT("中文"), TEXT("日语和中文")};
		Desk.Save();
		Desk.LookBack();
		const sim::Item* Now = Desk.Drill.What;
		const bool bGoing = Desk.Judge.Odo > 1 || Now || Desk.IsLed(), bCoach = Coach.Is();
		if (bCoach)
		{
			if (!bShowOver) Add(TEXT("继续看示范"), FString(), TEXT("go"));
			Add(TEXT("轮到我来开"), Now ? FExamDesk::Say(Now->Name) : FString(TEXT("带提示走这条路线")), TEXT("mine"));
			Add(TEXT("再看一遍示范"), FString(), TEXT("again"));
		}
		else if (bGoing && !Desk.IsOver()) Add(Now ? TEXT("继续：") + FExamDesk::Say(Now->Name) : Desk.IsTips() ? FString(TEXT("继续走路线")) : FString(TEXT("继续")), FString(), TEXT("go"));
		if (Now && !bCoach)
		{
			Add(TEXT("看教练示范：") + FExamDesk::Say(Now->Name), TEXT("教练开给你看，边开边说"), TEXT("show:") + FExamDesk::Say(Now->Id));
			const std::vector<const sim::Item*> List = Desk.Costs.Order(Desk.Items);
			const size_t At = (size_t)(std::find(List.begin(), List.end(), Now) - List.begin());
			const sim::Item* Next = List[(At + 1) % List.size()];
			Add(TEXT("再来一次：") + FExamDesk::Say(Now->Name), TEXT("回到入口"), TEXT("again"));
			Add(TEXT("下一项：") + FExamDesk::Say(Next->Name), Price(*Next), TEXT("item:") + FExamDesk::Say(Next->Id));
			if (Desk.Drill.Over()) Row = 2;
		}
		FString First;
		for (const sim::Tally::One& O : Desk.Costs.All) if (const sim::Item* I = Desk.Items.Find(O.Id); I && O.Cost > 0 && First.Len() < 24) First += (First.IsEmpty() ? TEXT("先练：") : TEXT("、")) + FExamDesk::Say(I->Name);
		Add(TEXT("教练示范"), FString::Printf(TEXT("教练先开一遍，边开边说：%d 项练习和 %d 条路线"), (int32)Desk.Items.All.size(), Desk.Ways.Num()), TEXT("page:shows"));
		Add(TEXT("单项练习"), First.IsEmpty() ? FString::Printf(TEXT("%d 项，下一步做什么一直显示"), (int32)Desk.Items.All.size()) : First, TEXT("page:items"));
		if (Desk.HasRoute()) Add(TEXT("带提示走路线"), TEXT("每个项目前显示要点，扣分不中断"), TEXT("page:tips"));
		if (Desk.HasRoute()) Add(TEXT("模拟考试"), FString::Printf(TEXT("和正式考试一样，%d 条路线随机抽"), Desk.Ways.Num()), TEXT("page:test"));
		Add(TEXT("错题本和回放"), Desk.Olds.Num() ? FString::Printf(TEXT("%d 份记录"), Desk.Olds.Num()) : FString(TEXT("还没有记录")), TEXT("page:book"));
		Add(TEXT("规则小测"), TEXT("3 道选择题"), TEXT("page:quiz"));
		Add(TEXT("自由练习"), TEXT("选一个地方随便开"), TEXT("page:places"));
		if (!bCoach && (Desk.Judge.Odo > 3 || Desk.Judge.Paper.List.size())) Add(TEXT("这一次的成绩表"), FString::Printf(TEXT("%d 分"), Desk.Judge.Paper.Score()), TEXT("sheet"));
		Add(FString(TEXT("字幕：")) + Words[Subtitles], FString(), TEXT("words"));
		Add(bShowHelp ? TEXT("收起按键说明") : TEXT("显示按键说明"), FString(), TEXT("help"));
		Add(TEXT("退出游戏"), FString(), TEXT("quit"));
	}
	if (To == EPage::Items) for (const sim::Item* I : Desk.Costs.Order(Desk.Items)) Add(FExamDesk::Say(I->Name), Price(*I), TEXT("item:") + FExamDesk::Say(I->Id));
	if (To == EPage::Shows)
	{
		for (const sim::Item& I : Desk.Items.All) Add(FExamDesk::Say(I.Name), FString(), TEXT("show:") + FExamDesk::Say(I.Id));
		for (int32 I = 0; I < Desk.Ways.Num(); ++I) Add(TEXT("示范路线：") + FExamDesk::Say(Desk.Ways[I].Tour.Title), FString::Printf(TEXT("整场考试，%.1f 公里"), Desk.Ways[I].Tour.Length() / 1000), FString::Printf(TEXT("drive:%d"), I));
	}
	if (To == EPage::Shown)
	{
		const sim::Item* I = Desk.Drill.What;
		Add(TEXT("轮到你来开"), I ? FExamDesk::Say(I->Name) : FString(TEXT("带提示走这条路线")), TEXT("mine"));
		Add(TEXT("再看一遍"), FString(), TEXT("again"));
		if (I) { const size_t At = (size_t)(I - Desk.Items.All.data()); if (At + 1 < Desk.Items.All.size()) Add(TEXT("下一个示范：") + FExamDesk::Say(Desk.Items.All[At + 1].Name), FString(), TEXT("show:") + FExamDesk::Say(Desk.Items.All[At + 1].Id)); else if (Desk.Ways.Num()) Add(TEXT("下一个示范：整场考试"), FString(), TEXT("drive:0")); }
		else if (Desk.GetWay() + 1 < Desk.Ways.Num()) Add(TEXT("下一条示范路线"), FString(), FString::Printf(TEXT("drive:%d"), Desk.GetWay() + 1));
		Add(TEXT("示范列表"), FString(), TEXT("page:shows"));
		Add(TEXT("主菜单"), FString(), TEXT("page:main"));
	}
	const auto Around = [&]
	{
		Add(FString(TEXT("其他车和行人：")) + (bOthers ? TEXT("有") : TEXT("没有")), FString(), TEXT("others"));
		Add(FString(TEXT("时间：")) + (bNight ? TEXT("夜里") : TEXT("白天")), bNight ? Named(TEXT("自己开前照灯：{cabin}，最下面一行")) : FString(), TEXT("night"));
		Add(FString(TEXT("天气：")) + (bRain ? TEXT("下雨") : TEXT("晴天")), bRain ? FString(TEXT("路面滑，早一点刹车")) : FString(), TEXT("rain"));
	};
	if (To == EPage::Places && Yard) Around();
	if (To == EPage::Places && Yard) for (int32 I = 0; I < Yard->Spots.Num(); ++I) Add(Yard->Spots[I].Id, FString(), FString::Printf(TEXT("spot:%d"), I));
	if (To == EPage::Route)
	{
		Add(bForTips ? TEXT("开始走路线") : TEXT("开始考试"), FString(), bForTips ? TEXT("tips") : TEXT("test"));
		if (Desk.Ways.Num() > 1) Add(TEXT("换一条路线"), FString::Printf(TEXT("%d / %d"), Desk.GetWay() + 1, Desk.Ways.Num()), TEXT("way"));
		Around();
		Add(TEXT("返回"), FString(), TEXT("page:main"));
	}
	if (To == EPage::Book)
	{
		Add(Desk.Costs.Drives ? FString::Printf(TEXT("最近 %d 次扣得最多的项目，选一个去练"), Desk.Costs.Drives) : FString(TEXT("还没有开完的记录：走一次路线或考一次以后，这里会列出扣分最多的项目")), FString(), FString());
		int32 N = 0;
		for (const sim::Tally::One& O : Desk.Costs.All)
			if (const sim::Item* I = Desk.Items.Find(O.Id); I && O.Cost > 0 && ++N <= 6)
			{
				const sim::Rule* R = O.Keys.empty() ? nullptr : Desk.Judge.Book.Find(O.Keys[0].first);
				Add(FExamDesk::Say(I->Name), FString::Printf(TEXT("−%d 分   %d 次   最多：%s"), O.Cost, O.Times, R ? *FExamDesk::Say(R->Zh) : TEXT("")), TEXT("item:") + FExamDesk::Say(I->Id));
			}
		if (Desk.Olds.Num()) Add(TEXT("以前的记录，选一个看回放"), FString(), FString());
		for (int32 I = 0; I < Desk.Olds.Num(); ++I)
		{
			const FExamDesk::FOld& O = Desk.Olds[I];
			Add(O.When.RightChop(5) + TEXT("   ") + O.Kind, FString::Printf(TEXT("%d 分   %s   扣分 %d 处"), O.Score, *O.Result, O.Faults), FString::Printf(TEXT("old:%d"), I));
		}
		if (!Rows.ContainsByPredicate([](const FRow& R) { return !R.bHead; })) Add(TEXT("返回"), FString(), TEXT("page:main"));
	}
	if (To == EPage::Quiz)
	{
		if (Old != EPage::Quiz || Asked.empty())
		{
			std::vector<std::string> Keys;                                    // about what has just gone wrong, the most expensive first
			sim::Replay R;
			if (Desk.Film(R)) { std::stable_sort(R.Misses.begin(), R.Misses.end(), [](const sim::Miss& A, const sim::Miss& B) { return A.Cost > B.Cost; }); for (const sim::Miss& M : R.Misses) Keys.push_back(M.Key); }
			if (Keys.empty()) for (const sim::Tally::One& O : Desk.Costs.All) if (O.Keys.size()) Keys.push_back(O.Keys[0].first);
			Asked = Desk.Quiz.Draw(Keys, (unsigned)FPlatformTime::Cycles());
			AskedAt = 0;
		}
		if (AskedAt >= (int32)Asked.size()) { Add(TEXT("再来 3 题"), FString(), TEXT("page:quiz")); Add(TEXT("返回"), FString(), TEXT("back")); }
		else if (Asked[(size_t)AskedAt].Given >= 0) Add(AskedAt + 1 < (int32)Asked.size() ? TEXT("下一题") : TEXT("看结果"), FString(), TEXT("next"));
		else for (int32 I = 0; I < 3; ++I) Add(FExamDesk::Say(Asked[(size_t)AskedAt].Q->Options[Asked[(size_t)AskedAt].Order[I]]), FString(), FString::Printf(TEXT("answer:%d"), I));
	}
	while (Rows.IsValidIndex(Row) && Rows[Row].bHead && Row + 1 < Rows.Num()) ++Row;
}

void AExamPawn::PressPage(uint32 E)
{
	const int32 N = Rows.Num();
	if (N && (E & (ExUp | ExDown))) for (int32 K = 0; K < N; ++K) { Row = (Row + ((E & ExDown) ? 1 : N - 1)) % N; bLeaving = false; if (!Rows[Row].bHead) break; }
	if (N && (E & (ExYes | ExHand))) { const FString Id = Rows[Row].Id; Pick(Id); return; }
	if (!(E & (ExAct | ExMain | ExBack))) return;
	if (Page == EPage::Main) { if (Desk.IsOver() && Desk.IsLed() && !Coach.Is()) return; OpenPage(EPage::None); }      // after a whole drive there is nothing to go back to
	else if (Page == EPage::Quiz) Pick(TEXT("back"));
	else OpenPage(EPage::Main);
}

bool AExamPawn::Pick(const FString& Id)
{
	if (!Rows.ContainsByPredicate([&Id](const FRow& R) { return R.Id == Id; }) && Id != TEXT("back")) return false;
	FString Kind = Id, What;
	Id.Split(TEXT(":"), &Kind, &What);
	const int32 Number = FCString::Atoi(*What);
	if (Id == TEXT("page:test") || Id == TEXT("page:tips")) { bForTips = Id == TEXT("page:tips"); if (!bForTips) Desk.Draw(); OpenPage(EPage::Route); return true; }
	if (Kind == TEXT("way")) { Desk.Take(Desk.GetWay() + 1); OpenPage(EPage::Route); Row = 1; return true; }
	if (Kind == TEXT("page")) { if (What == TEXT("quiz")) Asked.clear(); OpenPage(What == TEXT("items") ? EPage::Items : What == TEXT("shows") ? EPage::Shows : What == TEXT("book") ? EPage::Book : What == TEXT("places") ? EPage::Places : What == TEXT("quiz") ? EPage::Quiz : EPage::Main); return true; }
	if (Kind == TEXT("words")) { Subtitles = (Subtitles + 1) % 4; const int32 At = Row; OpenPage(EPage::Main); Row = At; return true; }
	if (Kind == TEXT("others") || Kind == TEXT("night") || Kind == TEXT("rain"))
	{
		bool& Which = Kind == TEXT("others") ? bOthers : Kind == TEXT("night") ? bNight : bRain;
		Which = !Which;
		SetWeather(bNight, bRain);
		if (Desk.bKeep) GConfig->SetBool(TEXT("ExamMode"), TEXT("Others"), bOthers, GGameUserSettingsIni); if (Desk.bKeep) GConfig->SetBool(TEXT("ExamMode"), TEXT("Night"), bNight, GGameUserSettingsIni); if (Desk.bKeep) GConfig->SetBool(TEXT("ExamMode"), TEXT("Rain"), bRain, GGameUserSettingsIni);
		const int32 At = Row; const EPage Here = Page;
		OpenPage(Here);
		Row = At;
		return true;
	}
	if (Kind == TEXT("answer")) { Asked[(size_t)AskedAt].Given = Number; OpenPage(EPage::Quiz); return true; }
	if (Kind == TEXT("next")) { ++AskedAt; OpenPage(EPage::Quiz); return true; }
	if (Kind == TEXT("back")) { Asked.clear(); if (Desk.IsLed() && Desk.IsOver()) { OpenPage(EPage::None); bSheet = true; Open(EAsk::Over); } else OpenPage(EPage::Main); return true; }
	if (Kind == TEXT("old"))
	{
		sim::Replay R;
		if (!Desk.Olds.IsValidIndex(Number) || !Desk.Read(Desk.Olds[Number], R)) return false;
		OpenFilm(MoveTemp(R), 0, false, FFilm::EBack::Book);
		return true;
	}
	const bool bSure = bLeaving;
	OpenPage(EPage::None);
	bLeaving = bSure;
	if (Kind == TEXT("again")) OnceMore();
	else if (Kind == TEXT("item")) { if (const sim::Item* I = Desk.Items.Find(TCHAR_TO_UTF8(*What))) Practise(*I); }
	else if (Kind == TEXT("show")) Show(What);
	else if (Kind == TEXT("drive")) ShowRoute(Number);
	else if (Kind == TEXT("mine")) TakeOver();
	else if (Kind == TEXT("tips")) WalkThrough();
	else if (Kind == TEXT("test")) SetTest(true);
	else if (Kind == TEXT("spot")) GoTo(Number);
	else if (Kind == TEXT("sheet")) { bSheet = true; SheetAt = 0; }
	else if (Kind == TEXT("help")) bShowHelp = !bShowHelp;
	else if (Kind == TEXT("quit") && !bLeaving) { OpenPage(EPage::Main); bLeaving = true; Row = Rows.Num() - 1; Rows[Row].Text = TEXT("再按一次，退出游戏"); }
	else if (Kind == TEXT("quit")) UKismetSystemLibrary::QuitGame(this, GetController<APlayerController>(), EQuitPreference::Quit, false);
	return true;
}

void AExamPawn::Practise(const sim::Item& What)
{
	const sim::Item I = What;                                                 // Park may read the tables again
	Park(I.X, I.Y, I.Yaw);
	if (I.Foot || I.Cold) { Dash.Key = sim::Dash::Power::Off; Dash.Belt = false; Dash.Rpm = 0; }
	if (I.Foot) { Board.Begin((unsigned)FPlatformTime::Cycles()); Board.Free = true; }
	Desk.Begin(FExamDesk::EMode::Item, FExamDesk::Say(I.Name), false, Desk.Items.Find(I.Id));
	Company();
	SetTopView(false);
	SetView(0);
	FreeYaw = FreePitch = 0; Neck = {Neck.Mirror, Neck.Side, Neck.Back, Neck.Quick};
	bShowHelp = false;
	UE_LOG(LogGinza, Display, TEXT("exam: practising %s at %.2f %.2f"), *FExamDesk::Say(I.Id), Car.X, Car.Y);
}

void AExamPawn::WalkThrough()
{
	if (!Desk.HasRoute()) { Note(TEXT("没有考试路线，见日志"), 1); return; }
	Park(Desk.Way.X, Desk.Way.Y, Desk.Way.Yaw);
	Dash.Key = sim::Dash::Power::Off; Dash.Belt = false; Dash.Rpm = 0;
	Desk.Begin(FExamDesk::EMode::Tips, FExamDesk::Say(Desk.Way.Title), true);
	Board.Begin((unsigned)FPlatformTime::Cycles());
	Company();
	SetTopView(false);
	SetView(0);
	FreeYaw = FreePitch = 0; Neck = {Neck.Mirror, Neck.Side, Neck.Back, Neck.Quick};
	bShowHelp = false;
	UE_LOG(LogGinza, Display, TEXT("exam: the route with cards begins"));
}

void AExamPawn::OnceMore()
{
	if (Coach.Is()) { if (Desk.Drill.What) Show(FExamDesk::Say(Desk.Drill.What->Id)); else ShowRoute(Desk.GetWay()); }
	else if (Desk.IsTest()) SetTest(true);
	else if (Desk.IsTips()) WalkThrough();
	else if (Desk.Drill.What) Practise(*Desk.Drill.What);
	else GoTo(Spot);
}

int32 AExamPawn::CountLines(bool bHints) const
{
	int32 N = 0;
	for (const sim::Fault& F : Desk.Judge.Paper.List) N += (F.R->Is == sim::Rule::Kind::Hint) == bHints;
	return N;
}

void AExamPawn::PressSheet(uint32 E)
{
	const int32 Costly = CountLines(false), N = Costly + CountLines(true);
	if (N && (E & ExUp)) SheetAt = FMath::Max(0, SheetAt - 1);
	if (N && (E & ExDown)) SheetAt = FMath::Min(N - 1, SheetAt + 1);
	if (E & (ExWindow | ExBelt)) SheetAt = (E & ExBelt) ? (Costly < N ? FMath::Max(SheetAt, Costly) : SheetAt) : (Costly ? FMath::Min(SheetAt, Costly - 1) : SheetAt);
	if (E & ExYes)
	{
		sim::Replay R;
		if (N && Desk.Film(R)) { OpenFilm(MoveTemp(R), SheetAt, true, FFilm::EBack::Sheet); return; }
		E |= ExAct;
	}
	if (!(E & (ExPause | ExAct | ExMain | ExBack))) return;
	if (Desk.IsLed() && Desk.IsOver()) Open(EAsk::Over);
	else if (Desk.IsTest()) Open(EAsk::Over);
	else bSheet = false;
}

// ---- the film

bool AExamPawn::OpenFilm(sim::Replay&& R, int32 Line, bool bPlay, FFilm::EBack Back)
{
	if (R.Way.empty()) { Note(TEXT("没有可以回放的记录"), 1); return false; }
	if (!Kept)
	{
		Kept = MakeUnique<FWas>();
		Kept->Car = Car; Kept->Dash = Dash; Kept->Gauges = Gauges; Kept->Board = Board;
		Kept->Blinker = Blinker; Kept->bHand = bHand; Kept->bHazard = bHazard; Kept->bSticky = bSticky; Kept->View = View; Kept->bTop = bTop;
		if (Yard) { Kept->Clock = Yard->Sim.Clock.T; Kept->Slope = Yard->Sim.Clock.Slope; Kept->Rail = Yard->Rail; Kept->bNight = Yard->IsNight(); Kept->bRain = Yard->IsRaining(); }
	}
	Page = EPage::None; Ask = EAsk::None; bSheet = false;
	Board.Ready();
	bHazard = false; bSticky = true;                                          // the lever is where the record says
	SetWeather(R.Night, R.Rain);
	Film.R = MoveTemp(R); Film.bOn = true; Film.bPlay = false; Film.Back = Back; Film.Slow = 1;
	Film.View = FFilm::EView::Map;
	Film.At = FMath::Clamp(Line, 0, FMath::Max(0, (int32)Film.R.Misses.size() - 1));
	Film.T = Film.Miss() ? Film.Miss()->T : Film.R.End();
	bSnap = true;
	if (bPlay && Film.Miss()) PlayFilm(Film.At);
	return true;
}

void AExamPawn::PlayFilm(int32 Line)
{
	const int32 N = (int32)Film.R.Misses.size();
	if (!N) return;
	Film.At = (Line % N + N) % N;
	const sim::Miss& M = *Film.Miss();
	Film.T = Film.R.From(M);
	Film.Yaw = Film.R.At(M.T).Yaw;                                            // up is the way the car goes then
	Film.View = Film.Last;
	Film.bPlay = bSnap = true;
}

void AExamPawn::CloseFilm()
{
	Film.bOn = Film.bPlay = false;
	if (Kept)
	{
		Teleport(Kept->Car.X, Kept->Car.Y, Kept->Car.Yaw);
		Car = Kept->Car; Dash = Kept->Dash; Gauges = Kept->Gauges; Board = Kept->Board;
		Blinker = Kept->Blinker; bHand = Kept->bHand; bHazard = Kept->bHazard; bSticky = Kept->bSticky;
		SetView(Kept->View); bTop = Kept->bTop;
		if (Yard) { Yard->Sim.Clock.T = Kept->Clock; Yard->Sim.Clock.Slope = Kept->Slope; Yard->Rail = Kept->Rail; Yard->Others->Live(); SetWeather(Kept->bNight, Kept->bRain); }
		Kept.Reset();
	}
	LookYaw = LookPitch = FreeYaw = FreePitch = 0; Neck.Yaw = Neck.Pitch = 0;
	const FFilm::EBack To = Film.Back;
	if (To == FFilm::EBack::Sheet) { bSheet = true; SheetAt = Film.At; }
	if (To == FFilm::EBack::Stopped) Open(EAsk::Stopped);
	if (To == FFilm::EBack::Book) OpenPage(EPage::Book);
	Film.R = sim::Replay();
}

void AExamPawn::PressFilm(uint32 E)
{
	using EView = FFilm::EView;
	const int32 N = (int32)Film.R.Misses.size();
	if (Film.View == EView::Map)
	{
		if (N && (E & ExUp)) Film.At = (Film.At + N - 1) % N;
		if (N && (E & ExDown)) Film.At = (Film.At + 1) % N;
		if (N && (E & (ExYes | ExHand))) PlayFilm(Film.At);
		else if (E & (ExAct | ExMain | ExPause | ExBack | ExSheet)) CloseFilm();
		return;
	}
	if (E & (ExAct | ExMain | ExPause | ExBack)) { Film.bPlay = false; Film.View = EView::Map; bSnap = true; return; }
	const sim::Miss& M = *Film.Miss();
	const double From = Film.R.From(M), To = Film.R.To(M);
	if (E & (ExYes | ExHand)) { if (!Film.bPlay && Film.T > To - 0.05) { Film.T = From; bSnap = true; } Film.bPlay = !Film.bPlay; }
	if (E & ExHazard) Film.Slow = Film.Slow < 1 ? 1 : 0.4;
	if (E & (ExBelt | ExWindow)) { Film.bPlay = false; Film.T = FMath::Clamp(Film.T + ((E & ExBelt) ? 0.5 : -0.5), From, To); }
	if (E & (ActRight | ExDown)) PlayFilm(Film.At + 1);
	else if (E & (ActLeft | ExUp)) PlayFilm(Film.At - 1);
	if (E & ActView) { Film.View = Film.Last = Film.View == EView::Above ? EView::Seat : Film.View == EView::Seat ? EView::Behind : EView::Above; bSnap = true; }
}

void AExamPawn::Roll(float Dt)
{
	double Goes = 0;
	if (Film.bPlay && Film.Miss())
	{
		const double To = Film.R.To(*Film.Miss());
		Film.T += Dt * Film.Slow;
		if (Film.T >= To) { Film.T = To; Film.bPlay = false; } else Goes = Film.Slow;
	}
	const sim::Sample S = Film.R.At(Film.T);
	if (std::hypot(S.X - Car.X, S.Y - Car.Y) > 3) bSnap = true;              // it was put somewhere else
	Car.X = S.X; Car.Y = S.Y; Car.Yaw = S.Yaw;
	Car.U = S.Kmh / 3.6 * Goes; Car.V = Car.R = Car.Ax = Car.Ay = Car.Pitch = Car.Roll = Car.PitchV = Car.RollV = 0;
	Car.Spin += Car.U * Dt / FMath::Max(Car.S.Tyre, 0.1);
	Car.Steer = FMath::DegreesToRadians(S.Wheel) / Car.S.SteerRatio;
	Car.G = S.G; Car.Pull = 0; Car.Slipping = false; Car.Braking = S.Brake > 0.02;
	SetActorLocationAndRotation(Ginza::Pos(Car.X + Shape.HullAhead * std::cos(Car.Yaw), Car.Y + Shape.HullAhead * std::sin(Car.Yaw), Shape.HullZ), Ginza::Yaw(Car.Yaw), false, nullptr, ETeleportType::TeleportPhysics);
	Gauges.Step(Car);
	bHand = S.Hand;
	if (Blinker != S.Blinker) { Blinker = S.Blinker; BlinkClock = 0; }
	Dash.Key = S.Key == 2 ? sim::Dash::Power::Run : S.Key == 1 ? sim::Dash::Power::On : sim::Dash::Power::Off;
	Dash.Belt = S.Belt; Dash.Window = S.Window; Dash.Door = S.Door; Dash.Kmh = FMath::Abs(S.Kmh);
	Dash.Rpm = S.Key < 2 ? 0 : FMath::FInterpTo(Dash.Rpm, FMath::Max(Dash.Idle, FMath::Abs(S.Kmh) * 42 + S.Throttle * 1400), (double)Dt, 6.0);
	Board.Door = FMath::FInterpTo(Board.Door, S.Door ? 0.5 : 0.0, (double)Dt, 5.0);
	Pedals.Throttle = S.Throttle; Pedals.Brake = S.Brake; Pedals.HandBrake = S.Hand;
	LookYaw = S.Look; LookPitch = S.Nod;
	if (!Yard) return;
	Yard->Sim.Clock.T = S.Clock; Yard->Sim.Clock.Slope.Show(S.Slope);
	Yard->Others->Show(Film.R.Others(Film.T));
	const sim::Crossing::Mode Want = S.Alarm ? sim::Crossing::Mode::On : sim::Crossing::Mode::Off;
	if (Yard->Rail.Is != Want) Yard->Rail.Set(Want);
}

bool AExamPawn::FilmCamera(float Dt)
{
	using EView = FFilm::EView;
	if (Film.View == EView::Seat || Film.View == EView::Behind) { View = Film.View == EView::Seat ? 0 : 1; bTop = false; return false; }
	if (Film.View == EView::Map && Yard)
	{
		double G[4] = {1e9, 1e9, -1e9, -1e9};
		for (const sim::Street& R : Desk.Judge.Map.Streets) for (const bool bEnd : {false, true}) { const double Sx = bEnd ? R.X1 : R.X0, Sy = bEnd ? R.Y1 : R.Y0; G[0] = FMath::Min(G[0], Sx - 8); G[1] = FMath::Min(G[1], Sy - 8); G[2] = FMath::Max(G[2], Sx + 8); G[3] = FMath::Max(G[3], Sy + 8); }
		const double X = (G[0] + G[2]) / 2, Y = (G[1] + G[3]) / 2, Tall = FMath::Max(G[3] - G[1], (G[2] - G[0]) * 1.2), Wide = Tall * 16 / 9;
		Eye->SetWorldLocationAndRotation(Ginza::Pos(X - Wide * 0.031, Y, Wide / 2 / std::tan(FMath::DegreesToRadians(20.0))), FRotator(-90, -90, 0));      // north is up; between the two panels
		Eye->SetFieldOfView(40.f);
	}
	else
	{
		const double C = std::cos(Film.Yaw), S = std::sin(Film.Yaw), Down = 3.5;      // the car above the middle: the time line lies below
		Eye->SetWorldLocationAndRotation(Ginza::Pos(Car.X - C * Down, Car.Y - S * Down, Body + 24), FRotator(-90, Ginza::Yaw(Film.Yaw).Yaw, 0));
		Eye->SetFieldOfView(62.f);
	}
	if (bSnap) if (const APlayerController* PC = GetController<APlayerController>(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	bSnap = false;
	return true;
}

/** Touching a kerb scrapes, going up on it thumps, hard braking shudders: each feels different. Controllers the engine knows; the DualSense has its own way (ATaxiPawn::Tick). */
void AExamPawn::Shake(float Dt)
{
	Buzz = FMath::FInterpTo(Buzz, 0.0, (double)Dt, 5.0);
	Hard = !IsFrozen() && Car.Ax < -3.5 && Pedals.Brake > 0.3 ? Hard + Dt : 0;
	const bool bShudder = Hard > 0.1 && std::fmod(Hard, 0.12) < 0.06;
	const float Heavy = FMath::Clamp(FMath::Max(Bump, bShudder ? 0.35f : 0.f), 0.f, 1.f), Light = FMath::Clamp((float)FMath::Max(Buzz, bShudder ? 0.6 : 0.0), 0.f, 1.f);
	APlayerController* PC = GetController<APlayerController>();
	if (!PC || bNoPad) return;
	const auto Motor = [PC](uint64& Handle, float Power, bool bHeavy)
	{
		if (Power < 0.03f) { if (Handle) PC->PlayDynamicForceFeedback(0, 0, bHeavy, !bHeavy, bHeavy, !bHeavy, EDynamicForceFeedbackAction::Stop, Handle); Handle = 0; return; }
		Handle = PC->PlayDynamicForceFeedback(Power, -1, bHeavy, !bHeavy, bHeavy, !bHeavy, Handle ? EDynamicForceFeedbackAction::Update : EDynamicForceFeedbackAction::Start, Handle);
	};
	Motor(Rumble[0], IsFrozen() ? 0 : Heavy, true);
	Motor(Rumble[1], IsFrozen() ? 0 : Light, false);
}
