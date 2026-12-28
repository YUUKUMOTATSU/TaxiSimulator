#include "ExamPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "ExamOthers.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SchoolCar.h"
#include "TaxiSynth.h"
#include "ExamVoice.h"

namespace
{
struct FBind { FKey Key; uint32 Act; };
struct FButton { bool bDown; uint32 Act; };
FString GearText(sim::Gear G) { return UTF8_TO_TCHAR(sim::GearName(G)); }
}

const TCHAR* AExamPawn::WheelName(int32 I)
{
	static const TCHAR* Names[4] = {TEXT("左前轮"), TEXT("右前轮"), TEXT("左后轮"), TEXT("右后轮")};
	return Names[FMath::Clamp(I, 0, 3)];
}

void AExamPawn::BeginPlay()
{
	Yard = AExamYard::Get(GetWorld());                                       // before the base looks for the ground
	const UExamSettings* Set = GetDefault<UExamSettings>();
	Car.Manual = true;
	School = NewObject<USchoolCar>(this);
	School->RegisterComponent();
	const bool bCar = School->Load(Shape, Car.S);
	Dash.Idle = Dash.Rpm = School->Idle;
	if (Yard) { Yard->Sim.Radius = Car.S.Tyre; Yard->Sim.Half = School->TyreWidth / 2; Car.Road = &Yard->Sim; }
	Gauges.Against = Set->KerbTouch; Gauges.Away = Set->KerbTouch * 3; Gauges.UpShare = Set->KerbUp; Gauges.Forget = Set->RollForget;
	Subtitles = FMath::Clamp(Set->Subtitles, 0, 3);
	Neck.Mirror = Set->LookMirror; Neck.Side = Set->LookWindow; Neck.Back = Set->LookBack; Neck.Quick = Set->LookQuick;
	Traction = Car.S.Traction;
	Desk.bKeep = bMenus = !FParse::Param(FCommandLine::Get(), TEXT("ExamCheck"));
	if (bMenus) { GConfig->GetBool(TEXT("ExamMode"), TEXT("Others"), bOthers, GGameUserSettingsIni); GConfig->GetBool(TEXT("ExamMode"), TEXT("Night"), bNight, GGameUserSettingsIni); GConfig->GetBool(TEXT("ExamMode"), TEXT("Rain"), bRain, GGameUserSettingsIni); }
	Hands.Fine = Set->SteerFine; Hands.Turn = Set->SteerTurn; Hands.Back = Set->SteerBack;
	Meter.Set(sim::Flag::Off);
	Super::BeginPlay();
	Voice = NewObject<UExamVoice>(this);
	Voice->SetupAttachment(RootComponent);
	Voice->Loud = (float)Set->VoiceLoud;
	Voice->RegisterComponent();
	Voice->Start();
	Desk.Voice = [this](const FString& Key) { return Coach.Is() && !Desk.IsLed() ? 0.0 : Voice->Speak(Key); };      // in one item the coach speaks, not the examiner
	GoTo(0);
	SetView(0);
	if (bMenus && Desk.IsOpen()) OpenPage(EPage::Main);
	if (!bCar) Note(TEXT("教习车还没有生成：先运行 build.ps1 -Area exam"), 2);
}

void AExamPawn::BuildCar()
{
	School->Build(Chassis);
	for (int32 I = 0; I < 4; ++I) Wheel[I] = Ginza::AddMesh(this, Axles, TEXT("School/wheel"));
	TailLamp = Ginza::Lamp(School->GetShell(), TEXT("tail_lamp"));
	HeadLamp = Ginza::Lamp(School->GetShell(), TEXT("head_lamp"));
	BackLamp = Ginza::Lamp(School->GetShell(), TEXT("back_lamp"));
	BackBeam = NewObject<USpotLightComponent>(this);                         // one for both
	BackBeam->SetMobility(EComponentMobility::Movable);
	BackBeam->SetupAttachment(Chassis);
	BackBeam->SetRelativeLocationAndRotation(Ginza::Pos(School->Nose - School->Long + Car.S.WheelBase / 2 - 0.06, 0, 0.86), FRotator(-9, 180, 0));
	BackBeam->SetIntensityUnits(ELightUnits::Lumens);
	BackBeam->SetIntensity(900);
	BackBeam->SetLightColor(FLinearColor(1.f, 0.9f, 0.76f));
	BackBeam->SetAttenuationRadius(1400);
	BackBeam->SetOuterConeAngle(68);
	BackBeam->SetInnerConeAngle(20);
	BackBeam->SetSourceRadius(12);
	BackBeam->SetCastShadows(false);
	BackBeam->SetVisibility(false);
	BackBeam->RegisterComponent();
	AmberLeft = Ginza::Lamp(School->GetGlass(), TEXT("amber_lens_l"));
	AmberRight = Ginza::Lamp(School->GetGlass(), TEXT("amber_lens_r"));
	if (UStaticMeshComponent* D = School->GetDoor()) if (const int32 I = D->GetMaterialIndex(TEXT("amber_lens_r")); I != INDEX_NONE && AmberRight) D->SetMaterial(I, AmberRight);
	Board.Hull = {School->Nose, School->Long, School->Wide};
	Board.Ready();
}

bool AExamPawn::AreBackLampsOn() const { return BackBeam && BackBeam->IsVisible(); }

void AExamPawn::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Yard) Yard->bHeld = IsFrozen() || bShowWaits;
	Voice->bHeld = IsFrozen();
	Shake(Dt);
	Sound->Rpm = (float)Dash.Rpm;
	Sound->bBlink = (bHazard || (Blinker && Dash.Live())) && (!IsFrozen() || Film.bPlay);
	Sound->Inside = IsOnFoot() ? 0.f : (float)FMath::Clamp(1 - Board.Door * 1.2 - (Dash.Window ? 0.35 : 0), 0.1, 1.0);
	Sound->Rain = Yard ? Yard->Air.Rain : 0.f; Sound->Wet = Yard ? Yard->Air.Wet : 0.f;
	double Bell = 0;
	if (Yard && Desk.Judge.Map.RailOn >= 0) { const sim::Box& Z = Desk.Judge.Map.Rail; Yard->bNear = std::hypot((Z.X0 + Z.X1) / 2 - Car.X, (Z.Y0 + Z.Y1) / 2 - Car.Y) < 10; }
	if (Yard && Yard->Rail.Rings() && !IsFrozen())
		for (const sim::Prop& P : Yard->Sim.Props) if (P.Mesh == "rail_alarm") Bell = FMath::Max(Bell, FMath::Pow(8 / FMath::Max(8.0, std::hypot(P.X - Car.X, P.Y - Car.Y)), 1.3));
	Sound->Bell = (float)(Bell * (1 - 0.6 * Sound->Inside));                // the window lets it in
}

void AExamPawn::EndPlay(const EEndPlayReason::Type Why)
{
	Desk.Save();
	Super::EndPlay(Why);
}

void AExamPawn::Note(const FString& Text, int32 Level)
{
	Notes.Insert({Named(Text), Level, GetWorld()->GetTimeSeconds()}, 0);
	if (Notes.Num() > 6) Notes.SetNum(6);
	UE_LOG(LogGinza, Display, TEXT("exam: %s"), *Text);
}

FString AExamPawn::Prompt() const
{
	if (Ask != EAsk::None || bSheet || IsFrozen() || Coach.Is()) return FString();
	const char* P = Board.Prompt(BoardIn);
	if (!P && !Board.Menu) P = Stuck.Says;
	return P ? Named(UTF8_TO_TCHAR(P)) : FString();
}

void AExamPawn::GoTo(int32 Index)
{
	if (!Yard || !Yard->Spots.Num()) return;
	Spot = (Index % Yard->Spots.Num() + Yard->Spots.Num()) % Yard->Spots.Num();
	const AExamYard::FSpot& S = Yard->Spots[Spot];
	Park(S.X, S.Y, S.Yaw);
}

void AExamPawn::Park(double X, double Y, double Yaw)
{
	EndShow();
	Teleport(X, Y, Yaw);
	Car.G = sim::Gear::P;
	bHand = true;
	Hands.At = 0;
	Blinker = 0;
	bHazard = false;
	Dash.Key = sim::Dash::Power::Run; Dash.Belt = true; Dash.Kmh = 0; Dash.Rpm = Dash.Idle;
	Dash.Door = Dash.Window = false;
	Gauges.Reset();
	Notes.Reset();
	Hits.Reset();
	Knocks.clear();
	bSheet = bSticky = bGone = false;
	Ask = EAsk::None; Page = EPage::None; SheetAt = 0; Film.bOn = false; Kept.Reset();
	Board.Ready();
	Stuck.Reset();
	Car.S.Traction = Traction;
	if (!Yard) return;
	Voice->Hush();
	if (Judged != Yard->Opened) { Judged = Yard->Opened; Yard->Others->Fleet = sim::Fleet(); Desk.Open(*Yard, {School->Nose, School->Long, School->Wide}, Car.S.WheelBase - Car.S.Front); }
	if (!bVoiced && Desk.Speech.All.size())
	{
		bVoiced = true;
		TArray<FString> Keys;
		for (const auto& P : Desk.Speech.All) Keys.Add(FExamDesk::Say(P.Key));
		const auto Add = [&Keys](const sim::Tip& T) { if (!T.Say.empty()) Keys.AddUnique(CoachKey(T.Say)); };
		for (const sim::Demo& D : Desk.Shows.All) { for (const sim::Tip& T : D.Tips) Add(T); for (const auto* L : {&D.Before, &D.After}) for (const sim::Deed& K : *L) Add(K.Said); }
		Voice->Load(Keys);
	}
	Desk.Begin(false, Yard->Spots.IsValidIndex(Spot) ? Yard->Spots[Spot].Id : FString());
	Company();
}

void AExamPawn::SetWeather(bool bDark, bool bWet)
{
	if (Yard) Yard->SetWeather(bDark, bWet);
	Desk.bNight = bDark; Desk.bRain = bWet;
	School->SetDaylight(bDark ? 0.0008 : bWet ? 0.12 : 1, bDark ? 3.2 : bWet ? 10.3 : 13);
	for (USpotLightComponent* B : Beam) { B->SetIntensity(bDark ? 9000 : 1500); B->SetAttenuationRadius(7000); }
}

void AExamPawn::Company()
{
	if (Yard && (Yard->IsNight() != bNight || Yard->IsRaining() != bRain)) SetWeather(bNight, bRain);
	if (!Yard || !Yard->Others) return;
	sim::Fleet& F = Yard->Others->Fleet;
	const UExamSettings* Set = GetDefault<UExamSettings>();
	Yard->Others->Live();
	const bool bWant = bMenus && bOthers && Desk.IsOpen() && Desk.HasRoute() && !Desk.Drill.What && Set->OtherCars + Set->Walkers > 0;      // one item is practised alone, and the checks ask for whom they want
	if (!bWant) { F = sim::Fleet(); return; }
	if (!F.Is()) F.Open(Desk.Judge.Map, Desk.Net, Yard->Sim, FMath::Clamp(Set->OtherCars, 0, 7), FMath::Clamp(Set->Walkers, 0, 4), (unsigned)FPlatformTime::Cycles());
	const double B = School->Nose + Car.S.Front - School->Long / 2;
	F.Clear(Car.X + B * std::cos(Car.Yaw), Car.Y + B * std::sin(Car.Yaw));
}

void AExamPawn::Meet(const std::vector<sim::Guest>& Guests) { if (Yard && Desk.IsOpen()) Yard->Others->Fleet.Invite(Desk.Judge.Map, Desk.Net, Yard->Sim, Guests); }

void AExamPawn::Meet(int32 Cars, int32 People, unsigned Seed)
{
	if (!Yard || !Desk.IsOpen()) return;
	Yard->Others->Fleet.Open(Desk.Judge.Map, Desk.Net, Yard->Sim, Cars, People, Seed);
	Yard->Others->Fleet.Clear(Car.X, Car.Y);
}

void AExamPawn::SetTest(bool bOn)
{
	if (!bOn)
	{
		const bool bAway = Desk.IsTest() && !Desk.IsOver();
		if (bAway) Desk.Leave();
		GoTo(Spot);
		Note(bAway ? TEXT("模拟考试放弃了，回到练习") : TEXT("回到练习：扣分当场显示"));
		if (bMenus) OpenPage(EPage::Main);
		return;
	}
	GoTo(0);
	if (!Desk.IsOpen() || !Desk.HasRoute()) { Note(Desk.IsOpen() ? TEXT("没有考试路线，见日志") : TEXT("这块场地没有考官"), 1); return; }
	Park(Desk.Way.X, Desk.Way.Y, Desk.Way.Yaw);
	Dash.Key = sim::Dash::Power::Off; Dash.Belt = false; Dash.Rpm = 0;       // as the car stands when it is handed over
	Desk.Begin(true, FExamDesk::Say(Desk.Way.Title), true);
	Board.Begin((unsigned)FPlatformTime::Cycles());
	SetLamps(false);
	Company();
	SetTopView(false);
	SetView(0);
	FreeYaw = FreePitch = 0; Neck = {Neck.Mirror, Neck.Side, Neck.Back, Neck.Quick};
	bShowHelp = false;
	UE_LOG(LogGinza, Display, TEXT("exam: a mock test begins on foot at %.2f %.2f"), Car.X, Car.Y);
}

void AExamPawn::LeadCheck(const sim::Lesson& L, double X, double Y, double Yaw, bool bTips)
{
	if (bTips) WalkThrough(); else SetTest(true);
	Teleport(X, Y, Yaw);
	Board.Ready(); Board.Free = false;
	Desk.Judge.Exam = L.Exam && !bTips;
	if (Yard) { Yard->Sim.Clock.T = L.Clock; Yard->Rail.Set(L.Alarm ? sim::Crossing::Mode::On : sim::Crossing::Mode::Off); }
}

FString AExamPawn::NameOf(EChoice C) const
{
	static const TCHAR* Words[] = {TEXT("关"), TEXT("日语"), TEXT("中文"), TEXT("日语和中文")};
	switch (C)
	{
	case EChoice::GoOn: return TEXT("继续考试");
	case EChoice::Words: return FString(TEXT("字幕：")) + Words[Subtitles];
	case EChoice::GiveUp: return TEXT("放弃考试");
	case EChoice::Again: return TEXT("从这个课题前重来");
	case EChoice::Sheet: return TEXT("看成绩表");
	case EChoice::Restart: return Desk.IsTest() ? TEXT("再考一次") : TEXT("再走一次");
	case EChoice::Film: return TEXT("看回放");
	case EChoice::Quiz: return TEXT("规则小测（3 题）");
	default: return TEXT("主菜单");
	}
}

void AExamPawn::Open(EAsk What)
{
	Ask = What; Chosen = 0;
	Choices.Reset();
	if (What == EAsk::Pause) Choices = {EChoice::GoOn, EChoice::Words, EChoice::GiveUp};
	if (What == EAsk::Stopped) { if (!Desk.Marks.All.empty()) Choices.Add(EChoice::Again); Choices.Append({EChoice::Film, EChoice::Sheet, EChoice::Restart, EChoice::Practice}); }
	if (What == EAsk::Over) { if (Desk.IsStopped() && !Desk.WasLeft() && !Desk.Marks.All.empty()) Choices.Add(EChoice::Again); Choices.Append({EChoice::Film, EChoice::Quiz, EChoice::Restart, EChoice::Practice, EChoice::Sheet}); }
}

void AExamPawn::Choose(EChoice C)
{
	if (C == EChoice::Words) { Subtitles = (Subtitles + 1) % 4; return; }
	const bool bStopped = Ask == EAsk::Stopped;
	Open(EAsk::None);
	switch (C)
	{
	case EChoice::GiveUp: Desk.Leave(); bSheet = true; SheetAt = 0; Note(TEXT("考试放弃了")); break;
	case EChoice::Sheet: bSheet = true; SheetAt = 0; break;
	case EChoice::Restart: bForTips = Desk.IsTips(); if (!bForTips) Desk.Draw(); OpenPage(EPage::Route); break;
	case EChoice::Quiz: OpenPage(EPage::Quiz); break;
	case EChoice::Film:
	{
		sim::Replay R;
		int32 Line = 0;
		if (!Desk.Film(R)) { Note(TEXT("没有可以回放的记录"), 1); bSheet = true; break; }
		if (bStopped) for (size_t I = 0; I < R.Misses.size(); ++I) if (R.Misses[I].R && R.Misses[I].R->Is == sim::Rule::Kind::Stop) Line = (int32)I;      // what stopped it
		OpenFilm(MoveTemp(R), Line, bStopped, bStopped ? FFilm::EBack::Stopped : FFilm::EBack::Sheet);
		break;
	}
	case EChoice::Practice: SetTest(false); break;
	case EChoice::Again:
		if (!Desk.Again(Car, Gauges, Dash)) { Note(TEXT("没有可以重来的地方"), 1); bSheet = true; break; }
		{ const sim::Car Was = Car; Teleport(Was.X, Was.Y, Was.Yaw); Car = Was; }      // the body and the camera follow at once
		bHand = true; Blinker = 0; bHazard = bSheet = bGone = false; Hands.At = 0;
		Board.Again();
		if (Yard->Others->Fleet.Is()) Yard->Others->Fleet.Clear(Car.X, Car.Y);
		Knocks.clear(); Hits.Reset(); Notes.Reset();
		Note(TEXT("从这个课题前重新开始，这次的成绩不算正式成绩"));
		break;
	default: break;
	}
}

void AExamPawn::SetLock(bool bOn)
{
	const bool bWas = Board.Locked;
	Board.SetLock(bOn);
	if (Board.Locked != bWas) Note(bOn ? TEXT("车门锁上") : TEXT("车门开锁"));
	else if (Board.Door > sim::Boarding::Ajar) Note(TEXT("车门没关，锁不上"));
}

void AExamPawn::Ready(const sim::Lesson& L, double X, double Y, double Yaw)
{
	Park(X, Y, Yaw);
	bHand = L.Cold;
	if (!L.Cold) Car.G = sim::Gear::D;
	else { Dash.Key = sim::Dash::Power::Off; Dash.Belt = false; Dash.Rpm = 0; }
	bSticky = L.Sticky;
	if (L.Traction > 0) Car.S.Traction = L.Traction;
	if (Yard) { Yard->Sim.Clock.T = L.Clock; Yard->Rail.Set(L.Alarm ? sim::Crossing::Mode::On : sim::Crossing::Mode::Off); }
	Desk.Judge.Exam = L.Exam;
}

void AExamPawn::Touch(const sim::Act& A)
{
	using Do = sim::Act::Do;
	switch (A.What)
	{
	case Do::Blink: SetBlinker((int32)A.A); BlinkTurned = 0; break;             // pushed once more, it springs back after the next bend only
	case Do::Hand: SetHandBrake(A.A > 0); break;
	case Do::Shift: SelectGear((sim::Gear)(int32)A.A); break;
	case Do::Door:
		Board.Door = A.A > 0 ? 0.3 : 0;
		if (A.A <= 0 && Desk.Judge.Out) { Board.Is = sim::Boarding::Phase::Away; Board.Locked = true; }      // out of the car, and away
		break;
	case Do::Window: SetWindow(A.A > 0); break;
	case Do::Horn: Honk = 0.3; break;
	case Do::Belt: SetBelt(A.A > 0); break;
	case Do::Key: Dash.Key = A.A > 0 ? sim::Dash::Power::Run : sim::Dash::Power::Off; if (A.A > 0) Dash.Rpm = 1300; break;
	default: break;
	}
}

void AExamPawn::SelectGear(sim::Gear G)
{
	if (G == Car.G) return;
	if (G != sim::Gear::N && (Car.Speed() > 0.3 && (!sim::Drives(G) || Car.U < 0))) { Note(FString::Printf(TEXT("车还在动，不能换到 %s"), *GearText(G))); return; }
	Car.G = G;
	++Sound->Knocks;
}

void AExamPawn::Shift(sim::Gear G)
{
	if (Car.G == sim::Gear::P && G != sim::Gear::P && (Pedals.Brake < 0.02 || !Dash.Live())) { Note(Dash.Live() ? TEXT("挡杆锁在 P：踩住刹车（{brake}）才能换挡") : TEXT("挡杆锁在 P：先踩住刹车（{brake}），按启动键（{start}）")); return; }
	SelectGear(G);
}

void AExamPawn::SetHandBrake(bool bOn)
{
	if (bOn != bHand) Sound->Knocks += bOn ? 5 : 1;                          // the ratchet; the button in the handle
	bHand = bOn;
}

void AExamPawn::SetBlinker(int32 Side)
{
	if (Side == Blinker) return;
	Blinker = Side;
	BlinkClock = BlinkTurned = 0;
	++Sound->Knocks;
}

void AExamPawn::SetBelt(bool bOn)
{
	if (bOn == Dash.Belt) return;
	Dash.Belt = bOn;
	Sound->Knocks += 2;
	Note(bOn ? TEXT("安全带系好") : TEXT("安全带解开"));
}

void AExamPawn::SetWindow(bool bDown)
{
	if (bDown == Dash.Window) return;
	if (!Dash.Live()) { Note(TEXT("没通电，车窗不动")); return; }
	Dash.Window = bDown;
	++Sound->Knocks;
	Note(bDown ? TEXT("驾驶座车窗打开") : TEXT("驾驶座车窗关上"));
}

void AExamPawn::PushStart()
{
	++Sound->Knocks;
	switch (Dash.Button(Car, Pedals.Brake))
	{
	case sim::Dash::Press::Started: Note(TEXT("发动机启动")); break;
	case sim::Dash::Press::Stopped: Note(TEXT("熄火，电源关闭")); break;
	case sim::Dash::Press::NeedP: Note(Dash.Runs() ? TEXT("停稳挂到 P 才能熄火") : TEXT("挂到 P 才能启动")); break;
	default: Note(TEXT("只通了电：踩住刹车（{brake}）再按才启动")); break;
	}
}

void AExamPawn::Lamps(float Dt)
{
	const int32 Lever = Blinker;
	if (bSticky) BlinkTurned = 0;
	if (!Dash.Live()) Blinker = 0;                                           // the lever stays where it is, but nothing flashes
	ATaxiPawn::Lamps(Dt);
	if (!Dash.Live()) Blinker = Lever;
	else if (Lever && !Blinker) ++Sound->Knocks;                             // it sprang back
	Ginza::Glow(TailLamp, Pedals.Brake > 0.02 ? 6.f : bLampsShown ? 1.f : 0.f);
	const bool bBack = Dash.Live() && Car.G == sim::Gear::R;
	Ginza::Glow(BackLamp, bBack ? 1.f : 0.f);
	if (BackBeam && BackBeam->IsVisible() != bBack) BackBeam->SetVisibility(bBack);
	FCabin In;
	In.Wheel = Car.WheelTurn();
	In.Throttle = Pedals.Throttle; In.Brake = Pedals.Brake; In.Helper = Desk.Judge.Helping ? 0.9 : 0;
	In.Stalk = Blinker; In.Gear = Car.G;
	In.bHazard = bHazard; In.bHand = bHand; In.bLamps = bLampsShown; In.bWipe = Yard && Yard->IsRaining();
	In.bFlashLeft = bBlinkOn && (bHazard || Blinker > 0); In.bFlashRight = bBlinkOn && (bHazard || Blinker < 0);
	In.Door = Board.Door; In.bWindow = Dash.Window; In.Tilt = (Board.Wheel.At - 0.5) * 2;
	for (int32 I = 0; I < 3; ++I) In.Askew[I] = Board.Off[I];
	School->Show(In, Dash, Car, Dt);
}

uint32 AExamPawn::Read(sim::CarInput& In, float Dt)
{
	uint32 A = 0;
	const APlayerController* PC = GetController<APlayerController>();
	const UExamSettings* Set = GetDefault<UExamSettings>();
	PollPad(PC);
	const sim::Pad& P = PadNow;
	double Stick = -P.Lx, LookX = 0, LookY = 0, MenuX = 0, Ahead = 0, Aside = 0;
	bool bHold = P.L3;
	sim::See Eyes = P.R3 ? sim::See::Room : sim::See::Ahead;
	In.Throttle = sim::Pedal(P.R2, Set->ThrottleFine);
	In.Brake = sim::Pedal(P.L2, Set->BrakeFine);
	if (PC)
	{
		const FBind Keys[] =
		{
			{EKeys::C, ActView}, {EKeys::Q, ActLeft}, {EKeys::E, ActRight}, {EKeys::H, ActHorn}, {EKeys::F1, ActHelp}, {EKeys::F2, ActHud},
			{EKeys::One, ExP}, {EKeys::Two, ExR}, {EKeys::Three, ExN}, {EKeys::Four, ExD}, {EKeys::SpaceBar, ExHand}, {EKeys::T, ExNext}, {EKeys::BackSpace, ExBack},
			{EKeys::I, ExStart}, {EKeys::B, ExBelt}, {EKeys::G, ExHazard}, {EKeys::F, ActLamps},
			{EKeys::R, ExWindow}, {EKeys::F3, ExSheet}, {EKeys::F4, ExTest}, {EKeys::Tab, ExMenu}, {EKeys::Y, ExAct}, {EKeys::Enter, ExYes}, {EKeys::P, ExPause}, {EKeys::Semicolon, ExLock}, {EKeys::Escape, ExMain},
		};
		for (const FBind& K : Keys) if (PC->IsInputKeyDown(K.Key)) A |= K.Act;
		const bool bRows = Ask != EAsk::None || bSheet || Page != EPage::None || Film.bOn, bArrows = !bRows && !Board.Menu;      // otherwise they move in the menu
		const auto Down = [PC, bArrows](FKey X, FKey Y) { return PC->IsInputKeyDown(X) || (bArrows && PC->IsInputKeyDown(Y)); };
		if (!bArrows)
		{
			if (PC->IsInputKeyDown(EKeys::Up)) A |= ExUp;
			if (PC->IsInputKeyDown(EKeys::Down)) A |= ExDown;
			if (bRows && PC->IsInputKeyDown(EKeys::Left)) A |= ExWindow;     // as on the pad
			if (bRows && PC->IsInputKeyDown(EKeys::Right)) A |= ExBelt;
			MenuX = (PC->IsInputKeyDown(EKeys::Right) ? 1 : 0) - (PC->IsInputKeyDown(EKeys::Left) ? 1 : 0);
		}
		Ahead = (Down(EKeys::W, EKeys::Up) ? 1 : 0) - (Down(EKeys::S, EKeys::Down) ? 1 : 0);
		Aside = (Down(EKeys::D, EKeys::Right) ? 1 : 0) - (Down(EKeys::A, EKeys::Left) ? 1 : 0);
		if (Down(EKeys::W, EKeys::Up)) In.Throttle = FMath::Max(In.Throttle, Set->KeyThrottle);
		if (Down(EKeys::S, EKeys::Down)) In.Brake = FMath::Max(In.Brake, Set->KeyBrake);
		else if (PC->IsInputKeyDown(EKeys::X)) In.Brake = FMath::Max(In.Brake, Set->KeyLightBrake);
		if (FMath::Abs(Stick) < 0.01) Stick = (Down(EKeys::A, EKeys::Left) ? 1 : 0) - (Down(EKeys::D, EKeys::Right) ? 1 : 0);
		bHold |= PC->IsInputKeyDown(EKeys::LeftShift);
		static const struct { FKey Key; sim::See At; } Looks[] = {{EKeys::Z, sim::See::Room}, {EKeys::U, sim::See::LeftMirror}, {EKeys::O, sim::See::RightMirror}, {EKeys::J, sim::See::Left}, {EKeys::L, sim::See::Right}, {EKeys::N, sim::See::BackLeft}, {EKeys::M, sim::See::BackRight}, {EKeys::V, sim::See::BackRight}, {EKeys::K, sim::See::Dials}};
		for (const auto& K : Looks) if (PC->IsInputKeyDown(K.Key)) Eyes = K.At;
		float Mx = 0, My = 0;
		PC->GetInputMouseDelta(Mx, My);
		LookX = Mx * 1.6; LookY = My * 1.6;
	}
	if (!bNoPad)                                                             // the texts name the buttons of what was used last
	{
		if (P.Any()) Holds = bPad ? sim::Buttons::Set::PlayStation : sim::Buttons::Set::Xbox;
		else if (A || Ahead || Aside || (!bPad && Holds == sim::Buttons::Set::PlayStation)) Holds = sim::Buttons::Set::Keys;
		else if (!bHeld && bPad) Holds = sim::Buttons::Set::PlayStation;
		bHeld |= P.Any() || A;
	}
	const FButton Buttons[] = {{P.Create, ActView}, {P.L1, ActLeft}, {P.R1, ActRight}, {P.Up, ExUp}, {P.Down, ExDown}, {P.Cross, ExHand}, {P.Triangle, ExStart}, {P.Right, ExBelt}, {P.Left, ExWindow}, {P.Circle, ExAct}, {P.Touch, ExSheet}};
	const bool bAsking = Ask != EAsk::None || bSheet || Page != EPage::None || Film.bOn, bChoosing = bAsking || Board.Menu;
	for (const FButton& B : Buttons) if (B.bDown) A |= B.Act;
	if (bChoosing)                                                           // the stick and the lower button belong to the menu
	{
		if (P.Cross) A = (A & ~(uint32)ExHand) | ExYes;
		if (P.Ly > 0.6f) A |= ExUp;
		if (P.Ly < -0.6f) A |= ExDown;
		if (FMath::Abs(P.Lx) > 0.12f && FMath::Abs(P.Ly) < 0.6f) MenuX = P.Lx;
		Stick = 0; bHold = true;
	}
	if (bChoosing != bChose) { bChose = bChoosing; Stale = A; }              // the button that chose a line is not the handbrake a moment later
	Stale &= A; A &= ~Stale;
	if (P.Options) { MenuHeld += Dt; if (MenuHeld > 0.6) A |= ExMain; }      // the menu button: short for once more from the entrance, long for the menu; in a test only its own menu
	else { if (MenuHeld > 0 && MenuHeld <= 0.6) A |= bAsking || Desk.IsLed() ? ExMain : ExBack; MenuHeld = 0; }
	// up and down go on by themselves while they are held: through a list, and the selector all the way to D or P
	const bool bLever = !bChoosing && (Car.Speed() > 0.3 || (Car.G == sim::Gear::P && In.Brake < 0.02));
	if (!(A & (ExUp | ExDown)) || bLever) RowHeld = 0;
	else if ((RowHeld += Dt) > 0.4) { RowHeld -= 0.13; A &= ~(uint32)(ExUp | ExDown); }
	// the left button: short for the hazard lamps, on foot for the lock; long for seat, mirrors and lock
	if (P.Square)
	{
		if (Board.Menu && SquareHeld == 0) { A |= ExMenu; bSquareUsed = true; }
		SquareHeld += Dt;
		if (SquareHeld > 0.45 && !bSquareUsed) { A |= ExMenu; bSquareUsed = true; }
	}
	else { if (SquareHeld > 0 && !bSquareUsed) A |= IsOnFoot() ? ExLock : ExHazard; SquareHeld = 0; bSquareUsed = false; }
	BoardIn.Ahead = BoardIn.Side = BoardIn.TurnX = BoardIn.TurnY = 0;
	BoardIn.MenuX = MenuX;
	if (IsOnFoot())
	{
		const auto Fine = [](float V) { return (double)(V * FMath::Abs(V)); };
		if (!bAsking)
		{
			BoardIn.Ahead = FMath::Abs(P.Lx) + FMath::Abs(P.Ly) > 0.05f ? P.Ly : Ahead; BoardIn.Side = FMath::Abs(P.Lx) + FMath::Abs(P.Ly) > 0.05f ? P.Lx : Aside;
			BoardIn.TurnX = LookX + Fine(P.Rx) * 190 * Dt; BoardIn.TurnY = LookY + Fine(P.Ry) * 130 * Dt;
		}
		LookX = LookY = 0; Stick = 0; bHold = true; Eyes = sim::See::Ahead;
		In.Throttle = In.Brake = 0;
	}
	if (bAsking) { LookX = LookY = 0; In.Throttle = 0; }
	if (Board.Menu && Board.Wants() != sim::See::Ahead) Eyes = Board.Wants();      // they go to the mirror that is being set

	Hands.Step(Stick, bHold, Dt);
	In.Steer = Hands.At;
	const bool bBoth = sim::OneFoot(In.Throttle, In.Brake);
	if (bBoth && !bBothFeet) Note(TEXT("油门和刹车一起踩：只算刹车"));
	bBothFeet = bBoth;

	if (IsOnFoot()) Turn(0, 0, sim::See::Ahead, 0, 0, Dt); else if (!IsFrozen()) Turn(P.Rx, P.Ry, Eyes, LookX, LookY, Dt);
	if (Script)
	{
		In = sim::CarInput();
		LookYaw = LookPitch = 0;
		Script(In);
		A = 0;
	}
	else if (Coach.Is())
	{
		Lead(In, Dt);
		if (bAsking || Page != EPage::None) In.Throttle = 0;
	}
	In.HandBrake = bHand;
	Pedals = In;
	bHorn = (A & ActHorn) != 0 && !IsOnFoot();
	return A;
}

/** Stick and keys: let go and the driver looks ahead again. The mouse stays where it was left, unless there is a pad on the table. */
void AExamPawn::Turn(double X, double Y, sim::See Key, double MouseX, double MouseY, float Dt)
{
	const double Side = GetDefault<UExamSettings>()->LookSide, Was = FreeYaw, Up = FreePitch;
	if (LookYaw == 0 && LookPitch == 0 && bSnap) { Neck.Yaw = Neck.Pitch = FreeYaw = FreePitch = 0; return; }      // another view
	FreeYaw = FMath::Clamp(FreeYaw + MouseX, -Side, Side); FreePitch = FMath::Clamp(FreePitch + MouseY, -45.0, 40.0);
	Neck.Yaw += FreeYaw - Was; Neck.Pitch += FreePitch - Up;
	if (bPad) { FreeYaw = FMath::FInterpTo(FreeYaw, 0.0, Dt, 3.0); FreePitch = FMath::FInterpTo(FreePitch, 0.0, Dt, 3.0); }
	Neck.Step(X, Y, Key, FreeYaw, FreePitch, Dt);
	LookYaw = Neck.Yaw; LookPitch = Neck.Pitch;
}

void AExamPawn::Press(uint32 E)
{
	if (Desk.IsTest() && (E & ExMain)) E |= ExPause;
	if (Film.bOn) { PressFilm(E); return; }
	if (Page != EPage::None) { PressPage(E); return; }
	if (Coach.Is() && !bSheet && Ask == EAsk::None) { if (E & ExMain) OpenPage(EPage::Main); else PressShow(E); return; }
	if (Ask != EAsk::None)
	{
		if (E & ExUp) Chosen = (Chosen + Choices.Num() - 1) % Choices.Num();
		if (E & ExDown) Chosen = (Chosen + 1) % Choices.Num();
		if (E & ExYes) Choose(Choices[Chosen]);
		else if (Ask != EAsk::Stopped && (E & (ExPause | ExAct))) Open(EAsk::None);
		return;
	}
	if (bSheet)
	{
		PressSheet(E);
		if (!bSheet || Ask != EAsk::None || Film.bOn) return;
		E &= ExSheet | ExTest | ExNext | ActHud;
	}
	if ((E & ExPause) && Desk.IsTest() && !Desk.IsOver()) { Open(EAsk::Pause); return; }
	if ((E & ExMain) && !Desk.IsTest()) { OpenPage(EPage::Main); return; }
	if (IsOnFoot())
	{
		if (E & ExLock) SetLock(!Board.Locked);
		E &= ExSheet | ExTest | ExNext | ExBack | ActHud | ActHelp;
	}
	else if (Board.Menu)
	{
		if (E & ExUp) Board.Move(-1);
		if (E & ExDown) Board.Move(1);
		if (E & ExYes)
		{
			if (Board.Chosen == sim::Boarding::Item::Lock) SetLock(!Board.Locked);
			if (Board.Chosen == sim::Boarding::Item::Belt) SetBelt(!Dash.Belt);
			if (Board.Chosen == sim::Boarding::Item::Door) Board.Slam();
			if (Board.Chosen == sim::Boarding::Item::Lights) { SetLamps(!bLampsOn); ++Sound->Knocks; }
		}
		if (E & (ExMenu | ExAct)) Board.Toggle(true);
		E &= ~(uint32)(ExUp | ExDown | ExHand | ExMenu);
	}
	else if (E & ExMenu)
	{
		Board.Toggle(Car.Speed() < 0.1);
		if (!Board.Menu) Note(TEXT("停车后才能调座椅和镜子"));
	}
	if (E & ExLock) SetLock(!Board.Locked);
	if (Desk.IsTest() && !Desk.IsOver())
	{
		if (E & ActView) Note(TEXT("模拟考试只有驾驶座视角"));
		if (E & ExSheet) Note(TEXT("成绩表考完才公布"));
		if (E & ExNext) Note(TEXT("模拟考试里不能换场地，{menu}可以暂停和放弃"));
		if (E & ExTest) { Open(EAsk::Pause); Chosen = Choices.Num() - 1; return; }
		E &= ~(uint32)(ActView | ExSheet | ExNext | ExBack);
	}
	if (E & ActView)
	{
		if (bTop) { SetTopView(false); SetView(0); }
		else if (View == 2) SetTopView(true);
		else SetView(View + 1);
	}
	ATaxiPawn::Press(E & (ActLamps | ActHud | ActHelp));
	if (E & ActLeft) SetBlinker(Blinker == 1 ? 0 : 1);
	if (E & ActRight) SetBlinker(Blinker == -1 ? 0 : -1);
	if (E & ExUp) Shift((sim::Gear)FMath::Max(0, (int32)Car.G - 1));
	if ((E & ExDown) && !(Car.G == sim::Gear::D && RowHeld > 0.2)) Shift((sim::Gear)FMath::Min(4, (int32)Car.G + 1));      // held down it stops at D; B takes another press
	if (E & ExP) Shift(sim::Gear::P);
	if (E & ExR) Shift(sim::Gear::R);
	if (E & ExN) Shift(sim::Gear::N);
	if (E & ExD) Shift(Car.G == sim::Gear::D ? sim::Gear::B : sim::Gear::D);
	if (E & ExHand) SetHandBrake(!bHand);
	if (E & ExStart) PushStart();
	if (E & ExBelt) SetBelt(!Dash.Belt);
	if (E & ExHazard) { bHazard = !bHazard; BlinkClock = 0; ++Sound->Knocks; }
	if (E & ExWindow) SetWindow(!Dash.Window);
	if (E & ExSheet) { bSheet = !bSheet; SheetAt = 0; if (bSheet && !Desk.IsOpen()) { bSheet = false; Note(TEXT("这块场地没有考官")); } }
	if (E & ExTest) { SetTest(!Desk.IsTest()); return; }
	if (E & ExNext) GoTo(Spot + 1);
	if (E & ExBack) OnceMore();
}

/** Doors, seat and mirrors; and the learner's own feet. */
void AExamPawn::OnBoard(float Dt)
{
	const bool bWasFoot = IsOnFoot(), bWasDoor = Dash.Door;
	const sim::See At = !Desk.IsOpen() ? sim::See::Ahead : Coach.Is() ? Desk.Judge.Sight.Find(ShowYaw, ShowNod) : Desk.Judge.Sight.Find(LookYaw, LookPitch);
	LookFor = At == LookAt ? LookFor + Dt : 0;
	LookAt = At;
	BoardIn.Look = LookFor > 0.25 ? At : sim::See::Ahead;
	BoardIn.Act = Coach.Is() ? ShowIn.Act : !Board.Menu && Ask == EAsk::None && !bSheet && (Held & ExAct);
	BoardIn.Lift = Board.Menu && (Coach.Is() ? ShowIn.Lift : (Held & ExYes) != 0);
	BoardIn.Odo = Desk.Judge.Odo; BoardIn.Kmh = FMath::Abs(Car.Kmh()); BoardIn.Brake = Pedals.Brake;
	BoardIn.Belt = Dash.Belt; BoardIn.Runs = Dash.Runs(); BoardIn.Hand = bHand; BoardIn.Park = Car.G == sim::Gear::P;
	Board.Step(BoardIn, Dt);
	if (Desk.IsLed() && Desk.Lead.Is == sim::Guide::Stage::Out && !Desk.Judge.Out) Board.AtGoal(BoardIn);
	if (!bGone && Board.IsGone()) { bGone = true; Board.Over(); }
	const double Now = GetWorld()->GetTimeSeconds();
	for (const sim::Boarding::Hint& H : Board.Hints) Desk.Hint(H.Key, H.Value, Now);
	for (const sim::Boarding::Noise N : Board.Noises)
	{
		using Noise = sim::Boarding::Noise;
		Sound->Knocks += N == Noise::Shut ? 4 : N == Noise::Latch || N == Noise::Sit ? 2 : 1;
		if (N == Noise::Lock && Board.Locked && (Held & ExAct)) Note(TEXT("车门锁着"));
	}
	Dash.Door = Board.Door > sim::Boarding::Ajar;
	if (Desk.IsTest() ? false : bWasDoor != Dash.Door) Note(Dash.Door ? TEXT("驾驶座车门打开") : TEXT("驾驶座车门关上"));
	if (bWasFoot == IsOnFoot()) return;
	bSnap = true;
	Neck.Yaw = Neck.Pitch = FreeYaw = FreePitch = LookYaw = LookPitch = 0;
	if (IsOnFoot()) { bTop = false; SetView(0); }
	if (const APlayerController* PC = GetController<APlayerController>(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, 0.45f, FLinearColor::Black);
}

FVector AExamPawn::SeatShift() const { return FVector(-(Board.Seat.At - 0.5) * 24 - (Board.Rest.At - 0.5) * 14, 0, -FMath::Abs(Board.Rest.At - 0.5) * 5); }

void AExamPawn::Drive(const sim::CarInput& Wanted, float Dt)
{
	if (Film.bOn) Roll(Dt);
	if (IsFrozen() || bShowWaits) return;
	OnBoard(Dt);
	sim::CarInput In = Wanted;
	if (Desk.Judge.Helping || ((Desk.IsTest() || Desk.IsLed()) && Desk.IsOver())) { In.Throttle = 0; In.Brake = 0.9; }      // the examiner's foot on the second brake
	Car.Engine = Dash.Runs();
	Car.Grip = Yard ? FMath::Lerp(1.0, 0.70, (double)Yard->Air.Wet) : 1.0;    // a wet road
	ATaxiPawn::Drive(In, Dt);
	Dash.Step(Car, In.Throttle, Dt);
	if (IsOnFoot() || Coach.Is()) Stuck.Reset();
	else Stuck.Step(Car, Dash, bHand, In.Throttle, In.Brake, Desk.IsTest() ? 3 : 0.5, Desk.Drill.What && !Desk.Drill.What->Cold && !Desk.Drill.What->Foot, Dt);
	const double Was = Driven;
	Driven += FMath::Abs(Car.U) * Dt;
	if (Was < 5 && Driven >= 5) bShowHelp = false;
	Gauges.Step(Car);
	Judge(In, Dt);
	for (const sim::KerbEvent& E : Gauges.News)
	{
		const FString Kerb = Yard ? Yard->KerbName(E.Kerb) : FString();
		if (E.Is == sim::Contact::Clear) { Note(FString::Printf(TEXT("%s 离开路缘"), WheelName(E.Wheel))); continue; }
		if (E.Was == sim::Contact::Up) { Note(FString::Printf(TEXT("%s 退回路面，还贴着路缘"), WheelName(E.Wheel))); continue; }
		const bool bUp = E.Is == sim::Contact::Up;
		Note(FString::Printf(TEXT("%s %s「%s」  %.1f km/h"), WheelName(E.Wheel), bUp ? TEXT("压上") : TEXT("碰到"), *Kerb, FMath::Abs(E.Kmh)), bUp ? 2 : 1);
		if (bUp) Bump = FMath::Max(Bump, 0.9f); else Buzz = 0.7;                // a thump; a scrape
		Sound->Thud = FMath::Max(Sound->Thud.load(), (float)FMath::Clamp((bUp ? 0.4 : 0.15) + FMath::Abs(E.Kmh) * 0.03, 0.0, 1.0));
	}
}

void AExamPawn::Judge(const sim::CarInput& In, float Dt)
{
	const bool bWas = Desk.IsOver();
	sim::Moment M;
	sim::Dash Seen = Dash;
	if (Desk.IsTest() && Desk.Judge.Out && !IsOnFoot()) Seen.Door = true;      // shut again from inside: nobody has got out yet
	M.C = &Car; M.G = &Gauges; M.D = &Seen; M.Fits = !bMisfit && Board.Fits();
	M.Throttle = In.Throttle; M.Brake = In.Brake; M.Hand = bHand; M.Alarm = Yard && Yard->Rail.Closed(); M.Blinker = Blinker;
	Honk -= Dt;
	M.Horn = Honk > 0 || bHorn;
	Sound->bHorn = M.Horn && Dash.Live() && !IsFrozen();
	M.Dark = Yard && Yard->IsNight(); M.Lights = bLampsOn;
	M.Look = Coach.Is() ? ShowYaw : LookYaw; M.Nod = Coach.Is() ? ShowNod : LookPitch;
	M.Hits = MoveTemp(Knocks);
	Knocks.clear();
	using EDriver = sim::Guide::Driver;
	const EDriver Driver = IsOnFoot() ? (bGone ? EDriver::Gone : EDriver::Outside) : Dash.Runs() ? EDriver::Ready : EDriver::Seated;
	if (Yard && Yard->Others->Fleet.Is())
	{
		const double B = School->Nose + Car.S.Front - School->Long / 2;          // the middle of the body
		sim::Learner Me;
		Me.X = Car.X + B * std::cos(Car.Yaw); Me.Y = Car.Y + B * std::sin(Car.Yaw); Me.Yaw = Car.Yaw; Me.V = Car.U; Me.Steer = Car.Steer; Me.Lamp = Dash.Live() ? Blinker : 0; Me.Next = Desk.Judge.NextSide;
		Yard->Others->Fleet.Step(Me, Yard->Sim.Clock, Dt);
		M.Them = Yard->Others->Fleet.Look(Yard->Sim.Clock);
	}
	if (Yard) Desk.Step(M, Driver, Yard->Sim.Clock, Board, Dt, GetWorld()->GetTimeSeconds());
	if (!Desk.IsLed() && !Coach.Is()) for (const FExamDesk::FLine& S : Desk.Said) Note(TEXT("考官：") + S.Zh);
	if (!Desk.IsOver() || bWas || Coach.Is()) return;
	if (Desk.IsLed() && Desk.IsStopped()) { Open(EAsk::Stopped); return; }     // the picture stays, and the learner chooses
	bSheet = true; SheetAt = 0;
	Note(Desk.IsTips() ? FString(TEXT("路线走完了")) : Desk.Judge.Paper.Ended() ? FString::Printf(TEXT("考官：考试中止。%s"), *FExamDesk::Say(Desk.Judge.Paper.Ended()->R->Zh)) : FString(TEXT("考官：辛苦了，考试结束")));
}

void AExamPawn::Struck(const UPrimitiveComponent* What, double Lost)
{
	const FString Name = Yard ? Yard->SolidName(What) : FString();
	if (Name.IsEmpty()) return;
	Knocks.push_back({TCHAR_TO_UTF8(*Name), Lost * 3.6});
	const double Clock = GetWorld()->GetTimeSeconds();
	if (!Hits.Num() || Hits.Last() != Name || Clock - LastHit > 1.5)          // leaning against it is one touch, not one in every frame
	{
		Hits.Add(Name);
		Sound->Thud = (float)FMath::Clamp(0.4 + Lost * 0.2, 0.0, 1.0);
		Note(FString::Printf(TEXT("车身碰到「%s」  %.1f km/h"), *Name, Lost * 3.6), 2);
	}
	LastHit = Clock;
}

double AExamPawn::GroundZ(double X, double Y, double From) const { return Yard ? Yard->Sim.Under(X, Y, Car.Yaw).Z : 0.0; }

bool AExamPawn::InMirror(int32 Mirror, const FVector& Point, FVector2D& At) const
{
	const FTransform Frame = Chassis->GetComponentTransform();
	return School->InMirror(Mirror, Frame.InverseTransformPosition(Eye->GetComponentLocation()), Frame.InverseTransformPosition(Point), At);
}

void AExamPawn::Camera(float Dt)
{
	if (Film.bOn && FilmCamera(Dt)) return;
	if (FreeAngle > 0)
	{
		const FVector From = Ginza::Pos(FreeFrom.X, FreeFrom.Y, FreeFrom.Z);
		Eye->SetWorldLocationAndRotation(From, (Ginza::Pos(FreeTo.X, FreeTo.Y, FreeTo.Z) - From).Rotation());
		Eye->SetFieldOfView(FreeAngle);
		bSnap = false;
		return;
	}
	if (!bTop && IsOnFoot())
	{
		const double C = std::cos(Car.Yaw), S = std::sin(Car.Yaw), X = Board.X + Shape.HullAhead, Px = Car.X + X * C - Board.Y * S, Py = Car.Y + X * S + Board.Y * C;
		const double Z = Yard ? Yard->Sim.Under(Px, Py, Car.Yaw).Z : 0.0;
		StandZ = bSnap ? Z : FMath::FInterpTo(StandZ, Z, Dt, 9.0);
		Eye->SetWorldLocationAndRotation(Ginza::Pos(Px, Py, StandZ + sim::Boarding::Eye), FRotator(Board.Pitch, Ginza::Yaw(Car.Yaw).Yaw + Board.Yaw, 0));
		Eye->SetFieldOfView(78.f);
		if (bSnap) if (const APlayerController* PC = GetController<APlayerController>(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
		bSnap = false;
		const FTransform Frame = Chassis->GetComponentTransform();
		School->Mirrors(Frame.InverseTransformPosition(Eye->GetComponentLocation()), Frame.InverseTransformVectorNoScale(Eye->GetForwardVector()));
		return;
	}
	if (!bTop)
	{
		ATaxiPawn::Camera(Dt);
		if (View != 0) return;
		Eye->AddWorldOffset(Chassis->GetComponentTransform().TransformVectorNoScale(SeatShift()));
		const FTransform Frame = Chassis->GetComponentTransform();
		const FVector Ahead = Frame.InverseTransformVectorNoScale(Eye->GetForwardVector());
		const FVector Flat = FVector(Ahead.X, Ahead.Y, 0).GetSafeNormal();
		Eye->AddWorldOffset(Frame.TransformVectorNoScale((Flat - FVector::ForwardVector) * 9));      // the eyes sit in front of the neck they turn about
		School->Mirrors(Frame.InverseTransformPosition(Eye->GetComponentLocation()), Ahead);
		return;
	}
	Eye->SetWorldLocationAndRotation(Ginza::Pos(Car.X, Car.Y, Body + 9.0), FRotator(-90, Ginza::Yaw(Car.Yaw).Yaw, 0));
	Eye->SetFieldOfView(70.f);
	bSnap = false;
}
