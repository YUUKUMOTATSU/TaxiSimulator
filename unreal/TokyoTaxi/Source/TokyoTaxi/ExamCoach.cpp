// The coach's half of AExamPawn: he shows an item or a whole route by driving it himself (Sim/Coach.h), and speaks with the voice of the files coach_*.wav.
#include "ExamPawn.h"
#include "ExamOthers.h"
#include "ExamVoice.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/SecureHash.h"
#include "SchoolCar.h"
#include "Sim/Chauffeur.h"

FString AExamPawn::CoachKey(const std::string& Say)
{
	return TEXT("coach_") + FMD5::HashBytes((const uint8*)Say.data(), (uint64)Say.size()).Left(10);      // as unreal/voice.ps1 names the file
}

bool AExamPawn::Show(const FString& Id)
{
	const sim::Item* I = Desk.Items.Find(TCHAR_TO_UTF8(*Id));
	const sim::Demo* D = Desk.Shows.Find(TCHAR_TO_UTF8(*Id));
	if (!I || !D) { Note(TEXT("这一项没有示范，见日志"), 1); return false; }
	Practise(*I);
	StartShow(*D);
	if (Yard) { Yard->Sim.Clock.T = D->L.Clock; Yard->Rail.Set(sim::Crossing::Mode::Off); }
	UE_LOG(LogGinza, Display, TEXT("exam: the coach shows %s"), *Id);
	return true;
}

bool AExamPawn::ShowRoute(int32 Way)
{
	if (!Desk.HasRoute() || !Yard) { Note(TEXT("没有考试路线，见日志"), 1); return false; }
	Desk.Take(Way);
	const sim::Chauffeur Driver{Yard->Sim, Desk.Judge.Map, Desk.Net, Desk.Way, School->Wide};
	const sim::Demo D = Desk.Shows.Route("route", Driver.Whole("route", {}));
	double X = 0, Y = 0, Yaw = 0;
	sim::Pupil(D.L, Reach()).Pose(Car.S, X, Y, Yaw);
	LeadCheck(D.L, X, Y, Yaw, true);
	StartShow(D);
	MindOthers();
	UE_LOG(LogGinza, Display, TEXT("exam: the coach shows route %d"), Desk.GetWay() + 1);
	return true;
}

void AExamPawn::MindOthers()
{
	bShowMinds = Yard && Yard->Others->Fleet.Is() && Coach.Is();
	if (!bShowMinds) return;
	Yard->Others->Fleet.Clear(Car.X, Car.Y);
	ShowEyes.Take(Yard->Others->Fleet, Coach.Hand().Now_.Way);
}

double AExamPawn::Reach() const { return School->Nose + Car.S.WheelBase; }

void AExamPawn::StartShow(const sim::Demo& What)
{
	Desk.bShown = true;                                                      // no record of it, and not in the book of mistakes
	Coach.Long = [this](const std::string& S) { return Voice->Seconds(CoachKey(S)); };
	Coach.Begin(Desk.Shows, What, Reach());
	ShowBase = UGameplayStatics::GetGlobalTimeDilation(this);
	ShowRate = 1; ShowYaw = ShowNod = 0;
	bShowStop = bShowSlow = bShowOver = bShowWaits = bShowMinds = false;
	SetLamps(bNight || bRain);
}

void AExamPawn::EndShow()
{
	if (!Coach.Is()) return;
	Coach.End();
	SetShowRate(1);
	bShowStop = bShowSlow = bShowOver = bShowWaits = bShowMinds = false;      // the desk forgets it when it begins anew
}

void AExamPawn::SetShowRate(double Rate)
{
	if (FMath::Abs(Rate - ShowRate) < 1e-3) return;
	ShowRate = Rate;
	UGameplayStatics::SetGlobalTimeDilation(this, (float)(ShowBase * Rate));
}

/** One frame: what he does goes to the pedals, the wheel, the switches and the eyes, as if a player did it. */
void AExamPawn::Lead(sim::CarInput& In, float DtIn)
{
	In = sim::CarInput();
	In.Brake = Pedals.Brake;
	ShowIn = sim::Boarding::Input();
	if (IsFrozen() || !Yard) return;
	const double Dt = FMath::Min(DtIn, Longest), Real = Dt / ShowRate;
	sim::Pupil& Hand = Coach.Hand();
	Hand.Rings = Yard->Rail.Closed();
	if (bShowMinds)
	{
		ShowEyes.Step(Yard->Others->Fleet, Yard->Sim.Clock, Hand.Eye.At + Hand.Front, Car.U);
		Hand.Far = ShowEyes.Far; Hand.Speed = ShowEyes.Speed; Hand.Free = ShowEyes.Free; Hand.Behind = ShowEyes.Behind;
	}
	const sim::Coach::Out O = Coach.Step(Car, Gauges, Yard->Sim.Clock, Board, Dash, bHand, Dt, Real);
	bShowWaits = O.Held;
	SetShowRate(O.Pace * (bShowSlow ? 0.5 : 1));
	if (O.Spoke)
	{
		if (!Desk.IsLed()) Voice->Hush();
		Voice->Speak(CoachKey(Coach.Now.Say));
		UE_LOG(LogGinza, Display, TEXT("exam: the coach: %s"), *FExamDesk::Say(Coach.Now.Say));
	}
	if (O.Held) return;
	In = O.O.In;
	Pedals = In;
	for (const sim::Act& A : O.O.Touched) Touch(A);
	if (O.Toggle) Board.Toggle(Car.Speed() < 0.1);
	if (O.Move) Board.Move(O.Move);
	if (O.Lock) SetLock(!Board.Locked);
	if (O.Belt) SetBelt(!Dash.Belt);
	if (O.Start) PushStart();
	ShowIn = O.B;
	BoardIn.Ahead = O.B.Ahead; BoardIn.Side = O.B.Side; BoardIn.TurnX = O.B.TurnX; BoardIn.TurnY = O.B.TurnY; BoardIn.MenuX = O.B.MenuX;
	const double Quick = 1 - std::exp(-16 * Dt);                              // a head turns quickly, but it turns
	ShowYaw += (O.O.Look - ShowYaw) * Quick; ShowNod += (O.O.Nod - ShowNod) * Quick;
	const bool bEyes = View == 0 && !bTop && !IsOnFoot();
	LookYaw = bEyes ? ShowYaw : 0; LookPitch = bEyes ? ShowNod : 0;
	FreeYaw = FreePitch = Neck.Yaw = Neck.Pitch = 0;
	if (!Coach.Over() || bShowOver) return;
	bShowOver = true;
	SetShowRate(1);
	UE_LOG(LogGinza, Display, TEXT("exam: the coach is through after %.0f s, %d sentences, %d steps missed, %d points"), Coach.T, (int32)Coach.Told, Desk.Drill.What ? (Desk.Drill.Over() ? Desk.Drill.Missed() : 99) : 0, Desk.Judge.Paper.Score());
	if (bMenus) OpenPage(EPage::Shown);
}

void AExamPawn::PressShow(uint32 E)
{
	if (E & ActView)
	{
		if (bTop) { SetTopView(false); SetView(0); }
		else if (View == 1) SetTopView(true);                                 // not over the bonnet: there is nothing to see there that the others do not show
		else SetView(1);
	}
	ATaxiPawn::Press(E & (ActHud | ActHelp));
	if (E & ExHand) { if (bShowOver) OpenPage(EPage::Shown); else bShowStop = !bShowStop; }
	if (E & ExHazard) bShowSlow = !bShowSlow;
	if (E & ExStart) TakeOver();
	else if (E & ExBack) OnceMore();
}

/** The learner's turn: the same item from its entrance, or the same route with cards. */
void AExamPawn::TakeOver()
{
	const sim::Item* I = Desk.Drill.What;
	if (I) Practise(*I); else WalkThrough();
	Note(TEXT("轮到你来开"));
}
