#include "ExamCheck.h"
#include "ExamVoice.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "ExamPawn.h"
#include "ExamOthers.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SchoolCar.h"
#include "UnrealClient.h"
#include <algorithm>

namespace
{
FString Wheels(const AExamPawn& Me)
{
	FString S;
	for (int32 I = 0; I < 4; ++I)
	{
		const sim::Contact C = Me.GetGauges().Wheel[I].Is;
		if (C != sim::Contact::Clear) S += (S.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(AExamPawn::WheelName(I)) + (C == sim::Contact::Up ? TEXT(" up") : TEXT(" touches"));
	}
	return S.IsEmpty() ? FString(TEXT("no wheel")) : S;
}
bool Only(const AExamPawn& Me, std::initializer_list<int32> Which, sim::Contact Is)
{
	for (int32 I = 0; I < 4; ++I)
	{
		bool bIn = false;
		for (const int32 W : Which) bIn |= W == I;
		if (Me.GetGauges().Wheel[I].Is != (bIn ? Is : sim::Contact::Clear)) return false;
	}
	return true;
}
void Send(AExamPawn& Me, const FKey& Key, EInputEvent Event, float Amount)
{
	if (APlayerController* PC = Me.GetController<APlayerController>()) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, Event, Amount, false, FPlatformTime::Cycles64()));
}
/** Keeps a key or button down while bDown. */
void Hold(AExamPawn& Me, const FKey& Key, bool bDown)
{
	const APlayerController* PC = Me.GetController<APlayerController>();
	if (PC && PC->IsInputKeyDown(Key) != bDown) Send(Me, Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f);
}
FString Controls(const AExamPawn& Me)
{
	return FString::Printf(TEXT("%s, handbrake %s, brake %.1f %%, wheel %.0f deg, blinker %d, %.1f km/h"), UTF8_TO_TCHAR(sim::GearName(Me.GetCar().G)), Me.IsHandBrakeOn() ? TEXT("on") : TEXT("off"), Me.GetBrake() * 100, FMath::RadiansToDegrees(Me.GetCar().WheelTurn()), Me.GetBlinker(), Me.GetCar().Kmh());
}
FString Cabin(const AExamPawn& Me)
{
	const USchoolCar& C = *Me.GetSchoolCar();
	FString Lit;
	for (const TCHAR* L : {TEXT("tell_left"), TEXT("tell_right"), TEXT("tell_brake"), TEXT("tell_brake2"), TEXT("tell_belt"), TEXT("tell_engine"), TEXT("tell_oil"), TEXT("tell_battery"), TEXT("tell_lamps"), TEXT("tell_hazard"), TEXT("tell_start"), TEXT("stop_lamp")}) if (C.IsLit(L)) Lit += FString(TEXT(" ")) + L;
	return FString::Printf(TEXT("handbrake lever %.2f, selector %.1f deg, stalk %.1f, wheel %.0f deg, %.0f rpm, instructor reads %d km/h, lit:%s"), C.HandAngle(), C.SelectorAngle(), C.StalkAngle(), FMath::RadiansToDegrees(Me.GetCar().WheelTurn()), Me.GetDash().Rpm, C.ShownSpeed(), Lit.IsEmpty() ? TEXT(" nothing") : *Lit);
}
/** Lit exactly these? The blinking ones are left out. */
bool Lamps(const AExamPawn& Me, std::initializer_list<const TCHAR*> Want)
{
	for (const TCHAR* L : {TEXT("tell_brake"), TEXT("tell_brake2"), TEXT("tell_belt"), TEXT("tell_engine"), TEXT("tell_oil"), TEXT("tell_battery"), TEXT("tell_lamps"), TEXT("tell_start"), TEXT("stop_lamp")})
	{
		bool bIn = false;
		for (const TCHAR* W : Want) bIn |= FCString::Strcmp(W, L) == 0;
		if (Me.GetSchoolCar()->IsLit(L) != bIn) return false;
	}
	return true;
}
FString Join(std::vector<std::string> V)
{
	std::sort(V.begin(), V.end());
	std::string S;
	for (const std::string& Q : V) S += (S.empty() ? "" : " ") + Q;
	return S.empty() ? FString(TEXT("nothing")) : FString(UTF8_TO_TCHAR(S.c_str()));
}
void Go(AExamPawn& Me, sim::Gear G = sim::Gear::D) { Me.SelectGear(G); Me.SetHandBrake(false); }
}

// The car is calculated in steps of 4 ms whatever the clock does, so the scenes may run fast.
static constexpr float Hurry = 3.f, Rush = 6.f;                              // Rush: on the long ways

AExamCheck::AExamCheck()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void AExamCheck::BeginPlay()
{
	Super::BeginPlay();
	bDrives = FParse::Param(FCommandLine::Get(), TEXT("ExamDrives"));
	FString Which, Of;
	if (FParse::Value(FCommandLine::Get(), TEXT("ExamLessons="), Which) && Which.Split(TEXT("/"), &Which, &Of)) { Part = FCString::Atoi(*Which); Parts = FMath::Max(1, FCString::Atoi(*Of)); bDrives = true; }
	if (FParse::Value(FCommandLine::Get(), TEXT("ExamTests="), Which) && Which.Split(TEXT("/"), &Which, &Of)) { Part = FCString::Atoi(*Which); Parts = FMath::Max(1, FCString::Atoi(*Of)); bDrives = bTests = true; return; }
	if (FParse::Value(FCommandLine::Get(), TEXT("ExamShows="), Which) && Which.Split(TEXT("/"), &Which, &Of)) { Part = FCString::Atoi(*Which); Parts = FMath::Max(1, FCString::Atoi(*Of)); bDrives = bShows = true; AddShows(true); return; }
	const auto Words = [](const TCHAR* Name) { TArray<uint8> Bytes; FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Exam") / Name)); return std::string((const char*)Bytes.GetData(), Bytes.Num()); };
	std::string Error;
	if (Book.Read(Words(TEXT("points.csv")), Error) && Plan.Read(Words(TEXT("course.json")), Error)) Lessons.Reset(new sim::Lessons(Plan, Book));
	else { UE_LOG(LogGinza, Error, TEXT("exam check: no lessons: %s"), UTF8_TO_TCHAR(Error.c_str())); }
	if (Parts) { if (Lessons) AddLessons(); return; }
	if (bDrives) { AddDrives(); return; }
	if (FString File; FParse::Value(FCommandLine::Get(), TEXT("ExamPlaces="), File)) { AddPlaces(File); return; }
	Add();
	Course = Scenes.Num();
	AddCourse();
	AddOthers();
	AddWeather();
	AddCar();
	if (Lessons) AddDesk();
	AddBoarding();
	AddPractice();
	AddShows(false);
	FString Only;                                                            // -ExamOnly=board+rail: just the scenes whose names begin like this
	if (!FParse::Value(FCommandLine::Get(), TEXT("ExamOnly="), Only)) return;
	TArray<FString> Begins;
	Only.ParseIntoArray(Begins, TEXT("+"));
	for (int32 I = Scenes.Num() - 1; I >= 0; --I) if (!Begins.ContainsByPredicate([&](const FString& B) { return FString(Scenes[I].Name).StartsWith(B); })) { Scenes.RemoveAt(I); if (I < Course) --Course; }
}

void AExamCheck::Add()
{
	using sim::Contact;
	const auto Speed = [](const AExamPawn& Me, double From, double To, FString& Found) { const double V = Me.GetCar().Kmh(); Found = FString::Printf(TEXT("%.2f km/h"), V); return V > From && V < To; };

	// the cabin: every lever, pedal and lamp follows what the driver does
	Scenes.Add({TEXT("cabin_parked"), 0, 0, -25, 0, 0, [](double, AExamPawn&, sim::CarInput& In) { In.Brake = 0.5; }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); const USchoolCar& C = *Me.GetSchoolCar(); return C.HandAngle() == 1 && FMath::IsNearlyEqual(C.SelectorAngle(), 21, 0.1) && Lamps(Me, {TEXT("tell_brake"), TEXT("tell_brake2"), TEXT("stop_lamp")}); }});
	Scenes.Add({TEXT("cabin_left_turn"), 0, 0, -25, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { Go(Me); Me.SetBlinker(1); In.Steer = FMath::Min(T * 0.4, 0.3); }, [](double T, const AExamPawn& Me) { return T > 2.5 && Me.GetSchoolCar()->IsLit(TEXT("tell_left")); },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); const USchoolCar& C = *Me.GetSchoolCar(); return C.HandAngle() == 0 && FMath::IsNearlyEqual(C.SelectorAngle(), -6, 0.1) && C.StalkAngle() == 1 && C.IsLit(TEXT("tell_left2")) && !C.IsLit(TEXT("tell_right")) && Me.GetCar().WheelTurn() > 1.5 && FMath::Abs(C.ShownSpeed() - Me.GetCar().Kmh()) < 1 && Lamps(Me, {}); }});
	Scenes.Add({TEXT("cabin_levers"), 0, 0, -25, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { Me.SelectGear(sim::Gear::R); Me.SetBlinker(-1); In.Brake = 0.3; Me.Look(-32, -42); }, [](double T, const AExamPawn& Me) { return T > 2 && Me.GetSchoolCar()->IsLit(TEXT("tell_right")); },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); const USchoolCar& C = *Me.GetSchoolCar(); return C.HandAngle() == 1 && FMath::IsNearlyEqual(C.SelectorAngle(), 11.5, 0.1) && C.StalkAngle() == -1 && C.IsLit(TEXT("tell_right2")) && !C.IsLit(TEXT("tell_left")); }});
	Scenes.Add({TEXT("cabin_levers_down"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { Me.SelectGear(sim::Gear::D); Me.SetHandBrake(false); Me.SetBlinker(0); In.Brake = 0.3; Me.Look(-32, -42); }, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); const USchoolCar& C = *Me.GetSchoolCar(); return C.HandAngle() == 0 && FMath::IsNearlyEqual(C.SelectorAngle(), -6, 0.1) && C.StalkAngle() == 0 && Lamps(Me, {TEXT("tell_brake2"), TEXT("stop_lamp")}); }});
	Scenes.Add({TEXT("cabin_pedals"), 0, 0, -25, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.8; Me.Look(4, -30); }, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); return true; }});
	const auto Turned = [this](const TCHAR* Name, double Yaw, double Pitch) { Scenes.Add({Name, 0, 0, -25, 0, 0, [Yaw, Pitch](double, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.3; Me.Look(Yaw, Pitch); }, [](double T, const AExamPawn&) { return T > 1.2; }, [](const AExamPawn&, FString& F) { F = TEXT("for the eye"); return true; }}); };
	Turned(TEXT("look_left"), -62, -3); Turned(TEXT("look_right"), 52, -6); Turned(TEXT("look_back_left"), -138, -4); Turned(TEXT("look_back_right"), 128, -4);
	// a red and white post stands behind the car: it has to be in each mirror where the laws of reflection put it
	for (int32 I = 0; I < 3; ++I)
	{
		static const TCHAR* Names[3] = {TEXT("mirror_room"), TEXT("mirror_left"), TEXT("mirror_right")};
		static const double Beside[3] = {0.0, 2.6, -2.6}, Yaws[3] = {-22, -52, 46};
		const double Side = Beside[I], Head = Yaws[I];
		Scenes.Add({Names[I], 0, 25 + 8, -22.6 - Side, 0, 0, [Head](double, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.3; Me.Look(Head, 0); }, [](double T, const AExamPawn&) { return T > 1.5; },
			[I](const AExamPawn& Me, FString& F)
			{
				const USchoolCar& C = *Me.GetSchoolCar();
				FVector2D Low, High;
				const bool bSeen = Me.InMirror(I, Ginza::Pos(25, -22.6, 0.85), Low) & Me.InMirror(I, Ginza::Pos(25, -22.6, 1.15), High);
				if (!bSeen) { F = FString::Printf(TEXT("the post is not in it: %.2f %.2f"), Low.X, Low.Y); return false; }
				const FVector2D Mid = (Low + High) / 2, Half(0.004, 0.004);
				const FLinearColor On = C.MirrorColor(I, Mid - Half, Mid + Half), Near = C.MirrorColor(I, Mid - Half + FVector2D(0.06, 0), Mid + Half + FVector2D(0.06, 0));
				F = FString::Printf(TEXT("post at %.3f %.3f of the picture: red share %.2f there, %.2f beside it; %d pictures taken"), Mid.X, Mid.Y, On.R / FMath::Max(On.R + On.G + On.B, 1e-6f), Near.R / FMath::Max(Near.R + Near.G + Near.B, 1e-6f), C.MirrorPictures());
				return On.R > 0.45f * (On.R + On.G + On.B) && Near.R < 0.42f * (Near.R + Near.G + Near.B) && On.R > 0;
			}});
	}
	// the start button, the belt and the lamps, pressed on the keyboard
	Scenes.Add({TEXT("start_button_power"), 0, 0, -25, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::I, (T > 0.6 && T < 1.2) || (T > 2 && T < 2.6)); Hold(Me, EKeys::B, T > 0.6 && T < 1.2); Hold(Me, EKeys::F, T > 0.6 && T < 1.2); }, [](double T, const AExamPawn&) { return T > 5; },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); return Me.GetDash().Live() && !Me.GetDash().Runs() && Me.GetDash().Rpm < 5 && Lamps(Me, {TEXT("tell_brake"), TEXT("tell_belt"), TEXT("tell_engine"), TEXT("tell_oil"), TEXT("tell_battery"), TEXT("tell_lamps"), TEXT("tell_start")}); }, true});
	Scenes.Add({TEXT("start_button_engine"), 0, Stay, 0, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&) { const bool bPush = T > 0.8 && T < 1.4; Hold(Me, EKeys::S, T < 2.6); Hold(Me, EKeys::I, bPush); Hold(Me, EKeys::B, bPush); Hold(Me, EKeys::F, bPush); Hold(Me, EKeys::G, bPush); }, [](double T, const AExamPawn& Me) { return T > 5 && Me.GetSchoolCar()->IsLit(TEXT("tell_hazard")); },
		[](const AExamPawn& Me, FString& F) { F = Cabin(Me); const USchoolCar& C = *Me.GetSchoolCar(); return Me.GetDash().Runs() && FMath::Abs(Me.GetDash().Rpm - Me.GetDash().Idle) < 40 && C.IsLit(TEXT("tell_left")) && C.IsLit(TEXT("tell_right")) && Lamps(Me, {TEXT("tell_brake")}); }, true});
	Scenes.Add({TEXT("creep"), 0, 0, -25, 0, 0, [](double, AExamPawn& Me, sim::CarInput&) { Go(Me); }, [](double T, const AExamPawn&) { return T > 4.5; },
		[Speed](const AExamPawn& Me, FString& F) { return Speed(Me, 4, 7, F); }});
	Scenes.Add({TEXT("creep_light_brake"), 0, 0, -25, 0, 1, [](double T, AExamPawn& Me, sim::CarInput& In) { Go(Me); In.Brake = T > 2.5 ? 0.03 : 0; }, [](double T, const AExamPawn&) { return T > 6.5; },
		[Speed](const AExamPawn& Me, FString& F) { return Speed(Me, 1.5, 3.5, F); }});
	Scenes.Add({TEXT("brake_holds"), 0, 0, -25, 0, 1, [](double T, AExamPawn& Me, sim::CarInput& In) { Go(Me); In.Brake = T > 2 ? 0.08 : 0; }, [](double T, const AExamPawn&) { return T > 5.5; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%.3f km/h, selector still in %s"), Me.GetCar().Kmh(), Me.GetCar().G == sim::Gear::D ? TEXT("D") : TEXT("another gear")); return Me.GetCar().U == 0 && Me.GetCar().G == sim::Gear::D; }});
	Scenes.Add({TEXT("hill_roll_back"), 2, 10, -13, 0, 1,
		[](double T, AExamPawn& Me, sim::CarInput& In) { Go(Me, sim::Gear::N); const double U = Me.GetCar().U; In.Brake = T < 0.8 || Me.GetGauges().RolledBack + U * U / 17 > 0.39 ? 1 : 0; }, [](double T, const AExamPawn& Me) { return T > 6 || (Me.GetGauges().RolledBack > 0.3 && Me.GetCar().U == 0); },
		[](const AExamPawn& Me, FString& F) { const double Real = 10 - Me.GetCar().X, D = Me.GetGauges().RolledBack; F = FString::Printf(TEXT("%.3f m back, gauge %.3f m, slope %.1f %%"), Real, D, Me.GetGauges().Slope * 100); return FMath::Abs(Real - D) < 0.005 && D > 0.35 && D < 0.45; }});
	Scenes.Add({TEXT("hill_start"), 2, 8, -13, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput& In) { Me.SelectGear(sim::Gear::D); Me.SetHandBrake(T < 1.2); In.Throttle = T > 0.6 ? 0.6 : 0; }, [](double T, const AExamPawn& Me) { return T > 5 || Me.GetCar().X > 9.2; },
		[](const AExamPawn& Me, FString& F) { const double Up = Me.GetCar().X - 8, D = Me.GetGauges().RolledBack; F = FString::Printf(TEXT("%.2f m up, %.3f m back"), Up, D); return Up > 1 && D == 0; }});
	Scenes.Add({TEXT("front_wheels_touch"), 0, 36.5, -25, 0, 3, [](double, AExamPawn& Me, sim::CarInput&) { Go(Me); }, [](double T, const AExamPawn& Me) { return T > 10 || (T > 3 && FMath::Abs(Me.GetCar().U) < 0.01 && Me.GetGauges().Wheel[0].Is != Contact::Clear); },
		[](const AExamPawn& Me, FString& F) { F = Wheels(Me); return Only(Me, {0, 1}, Contact::Touch) && FMath::Abs(Me.GetCar().Kmh()) < 0.1; }});
	Scenes.Add({TEXT("front_right_touches"), 1, 3, -0.74, -3, 3, [](double, AExamPawn& Me, sim::CarInput&) { Go(Me); }, [](double T, const AExamPawn& Me) { return T > 12 || Me.GetGauges().Wheel[1].Is != Contact::Clear; },
		[](const AExamPawn& Me, FString& F) { F = Wheels(Me); return Only(Me, {1}, Contact::Touch); }});
	const auto Cut = [](double, AExamPawn& Me, sim::CarInput& In) { Go(Me); In.Steer = Me.GetCar().X > 11.6 ? 1 : 0; if (Me.GetGauges().Wheel[2].Rolled > 0.25) In.Brake = 0.5; };
	const auto Up = [](double T, const AExamPawn& Me) { return T > 25 || (Me.GetGauges().Wheel[2].Is == Contact::Up && Me.GetCar().U == 0); };
	const auto Rear = [](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%s, %.2f m on it"), *Wheels(Me), Me.GetGauges().Wheel[2].Rolled); return Only(Me, {2}, Contact::Up); };
	// from the keys to the car: D, handbrake off, wheel to the left and held there, left blinker, light brake
	Scenes.Add({TEXT("keyboard"), 0, 0, -25, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&)
		{
			Hold(Me, EKeys::S, T < 0.9); Hold(Me, EKeys::Four, T > 0.3 && T < 0.5); Hold(Me, EKeys::SpaceBar, T > 0.6 && T < 0.8); Hold(Me, EKeys::Q, T > 0.6 && T < 0.8);
			Hold(Me, EKeys::A, T > 1 && T < 1.4); Hold(Me, EKeys::LeftShift, T > 1.3 && T < 4); Hold(Me, EKeys::X, T > 2.5 && T < 4);
		}, [](double T, const AExamPawn&) { return T > 3.8; },
		[](const AExamPawn& Me, FString& F) { F = Controls(Me); return Me.GetCar().G == sim::Gear::D && !Me.IsHandBrakeOn() && FMath::IsNearlyEqual(Me.GetBrake(), 0.03, 1e-6) && Me.GetCar().WheelTurn() > 1.5 && Me.GetBlinker() == 1 && Me.GetCar().U > 0.2; }, true});
	Scenes.Add({TEXT("gamepad"), 0, 0, -25, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&)
		{
			for (const FKey& K : {EKeys::A, EKeys::X, EKeys::LeftShift}) Hold(Me, K, false);
			Send(Me, EKeys::Gamepad_LeftTriggerAxis, IE_Axis, T < 1.6 ? 0.6f : T < 4 ? 0.2f : 0.f);
			Send(Me, EKeys::Gamepad_LeftX, IE_Axis, T > 2 && T < 4 ? 0.8f : 0.f);
			Hold(Me, EKeys::Gamepad_DPad_Down, (T > 0.3 && T < 0.45) || (T > 0.6 && T < 0.75) || (T > 0.9 && T < 1.05));
			Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 1.2 && T < 1.35); Hold(Me, EKeys::Gamepad_RightShoulder, T > 1.2 && T < 1.35);
		}, [](double T, const AExamPawn&) { return T > 3.8; },
		[](const AExamPawn& Me, FString& F) { F = Controls(Me); return Me.GetCar().G == sim::Gear::D && !Me.IsHandBrakeOn() && Me.GetBrake() > 0.02 && Me.GetBrake() < 0.04 && Me.GetCar().WheelTurn() < -1 && Me.GetBlinker() == -1 && Me.GetCar().U > 0.2; }, true});
	Scenes.Add({TEXT("rear_left_up"), 1, 9, 0, 0, 3, Cut, Up, Rear});
	Scenes.Add({TEXT("rear_left_up_behind"), 1, Stay, 0, 0, 1, Cut, [](double T, const AExamPawn&) { return T > 1; }, Rear});
}

void AExamCheck::Follow(AExamPawn& Me, sim::CarInput& In)
{
	Go(Me);
	In = Pilot.Step(Me.GetCar());
	for (int32 I = 0; I < 4; ++I)
	{
		const sim::WheelState& W = Me.GetGauges().Wheel[I];
		Nearest = FMath::Min(Nearest, W.Under.Gap);
		if (W.Is != sim::Contact::Clear && Trouble.IsEmpty()) Trouble = FString::Printf(TEXT("%s at %.1f %.1f"), *Wheels(Me), Me.GetCar().X, Me.GetCar().Y);
	}
	if (Me.GetStruck().Num() && Trouble.IsEmpty()) Trouble = FString::Printf(TEXT("ran into %s at %.1f %.1f"), *Me.GetStruck()[0], Me.GetCar().X, Me.GetCar().Y);
}

void AExamCheck::AddCourse()
{
	// pictures; what they show is for the eye
	const auto Look = [this](const TCHAR* Name, const FVector& From, const FVector& To, float Angle, int32 Spot = 0)
	{
		FScene S{Name, Spot, 40, 114.15, 0, 1, [](double, AExamPawn&, sim::CarInput& In) { In.Brake = 0.5; }, [](double T, const AExamPawn&) { return T > 2.4; }, [](const AExamPawn&, FString& F) { F = TEXT("for the eye"); return true; }};
		S.From = From; S.To = To; S.Angle = Angle;
		Scenes.Add(S);
	};
	{
		FScene S{TEXT("course_built"), 0, 40, 114.15, 0, 1, [](double, AExamPawn&, sim::CarInput& In) { In.Brake = 0.5; }, [](double T, const AExamPawn&) { return T > 6; },
			[](const AExamPawn& Me, FString& F) { const AExamYard& Y = *Me.GetYard(); F = FString::Printf(TEXT("%d kerbs, %d things, %d boxes to run into, %d meshes missing, signals %s"), (int32)Y.Sim.Islands.size(), (int32)Y.Sim.Props.size(), (int32)Y.Sim.Solids.size(), Y.MissingMeshes, *Y.SignalsNow()); return Y.MissingMeshes == 0 && Y.Sim.Routes.size() > 10; }};
		S.From = FVector(61, 57, 150); S.To = FVector(61, 57.1, 0); S.Angle = 60;
		Scenes.Add(S);
	}
	Look(TEXT("view_south"), FVector(-14, -26, 34), FVector(44, 50, 0), 70);
	Look(TEXT("view_east"), FVector(118, 50, 26), FVector(50, 58, 0), 70);
	Look(TEXT("view_s"), FVector(30, 70, 13), FVector(15, 80, 0), 70);
	Look(TEXT("view_crank"), FVector(50, 15, 12), FVector(37, 30, 0), 70);
	Look(TEXT("view_hill"), FVector(75.5, 12, 4), FVector(84.5, 38, 1), 65);
	Look(TEXT("view_slope_signal"), FVector(82.7, 29.5, 2.4), FVector(82.0, 47.6, 4.2), 60);
	Look(TEXT("view_slope_foot"), FVector(82.6, 47.5, 3.0), FVector(84.4, 62, 0.9), 70);
	Look(TEXT("view_rail"), FVector(51, 37, 2.2), FVector(62, 36.8, 1.2), 75);
	Look(TEXT("view_signal"), FVector(22.65, 33, 1.4), FVector(23.4, 50, 2.6), 70);
	Look(TEXT("view_start"), FVector(32, 107.8, 2.2), FVector(42, 114.8, 1.5), 75);
	Look(TEXT("view_riders"), FVector(79, 66, 15), FVector(106, 82, 0), 75);
	Look(TEXT("view_number"), FVector(27.2, 70.4, 1.35), FVector(31.2, 73.6, 1.2), 60);
	Look(TEXT("view_roof"), FVector(7.2, 22, 2.0), FVector(-1.4, 38, 0.8), 70);
	Look(TEXT("view_park"), FVector(3.5, 9, 8), FVector(15, 27, 0), 70);

	// half way round the bends, from the driver's seat and from above; one that names the same way as the scene before goes on from there
	static const struct { const TCHAR* Name; const char* Way; int32 Spot; double At; int32 View; } Stops[] =
	{
		{TEXT("seat_s1"), "S 路 1", 1, 24, 0}, {TEXT("top_s1"), "S 路 1", 1, 31, 3}, {TEXT("seat_crank1"), "直角弯 1", 3, 19, 0}, {TEXT("top_crank1"), "直角弯 1", 3, 22, 3}, {TEXT("seat_hill"), "坡道从南", 5, 46, 0}, {TEXT("seat_rail"), "道口向东", 7, 21, 0}, {TEXT("seat_signal"), "干道向北", 8, 19, 0}, {TEXT("seat_loop"), "外周路顺时针", 9, 22, 0},
	};
	for (const auto& W : Stops)
	{
		const double At = W.At;
		FScene S{W.Name, W.Spot, 0, 0, 0, W.View, nullptr, [this, At](double T, const AExamPawn&) { return T > 60 || Pilot.At > At || !Trouble.IsEmpty(); },
			[this](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%.1f m, %.1f km/h, nearest kerb %.2f m%s"), Pilot.At, Me.GetCar().Kmh(), Nearest, *Trouble); return Trouble.IsEmpty(); }};
		S.Route = W.Way;
		Scenes.Add(S);
	}
	// the wrong way through the crank and straight on in its corner, forwards and backwards: the bumper meets the bar, the car stops there and says what it hit
	const auto Stopped = [](double T, const AExamPawn& Me) { return T > 12 || (Me.GetStruck().Num() && T > 5); };
	const auto Bar = [](const AExamPawn& Me, double Bumper, double Want, FString& F)
	{
		F = FString::Printf(TEXT("%d touches, first %s, bumper at y = %.2f, the bar at %.2f, %.2f km/h"), Me.GetStruck().Num(), Me.GetStruck().Num() ? *Me.GetStruck()[0] : TEXT("nothing"), Bumper, Want, Me.GetCar().Kmh());
		return Me.GetStruck().Num() && Me.GetStruck()[0] == TEXT("标杆") && FMath::Abs(Bumper - Want) < 0.05;
	};
	Scenes.Add({TEXT("crank_bar_hit"), 3, 37.4, 34, 90, 3, [](double, AExamPawn& Me, sim::CarInput& In) { Go(Me); In.Throttle = Me.GetCar().Kmh() < 5 ? 0.1 : 0; }, Stopped,
		[Bar](const AExamPawn& Me, FString& F) { return Bar(Me, Me.GetCar().Y + Me.GetCar().S.Front + 0.84, 41.46, F); }});
	Scenes.Add({TEXT("crank_bar_rear"), 3, 37.4, 34.5, -90, 3, [](double, AExamPawn& Me, sim::CarInput& In) { Go(Me, sim::Gear::R); In.Throttle = FMath::Abs(Me.GetCar().Kmh()) < 5 ? 0.1 : 0; }, Stopped,
		[Bar](const AExamPawn& Me, FString& F) { const sim::CarSpec& S = Me.GetCar().S; return Bar(Me, Me.GetCar().Y + S.WheelBase - S.Front + 0.96, 41.46, F); }});
}

void AExamCheck::AddPlaces(const FString& File)
{
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *File);
	Labels.Reserve(Lines.Num());
	Course = 0;
	for (const FString& Line : Lines)
	{
		TArray<FString> P;
		Line.ParseIntoArrayWS(P);
		const bool bNight = P.Remove(TEXT("night")) > 0, bRain = P.Remove(TEXT("rain")) > 0;
		if (P.Num() < 4) continue;
		Labels.Add(P[0]);
		const double Turn = P.Num() > 4 ? FCString::Atod(*P[4]) : 0, Nod = P.Num() > 5 ? FCString::Atod(*P[5]) : 0;
		Scenes.Add({*Labels.Last(), 0, FCString::Atod(*P[1]), FCString::Atod(*P[2]), FCString::Atod(*P[3]), 0, [Turn, Nod](double, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.5; Me.Look(Turn, Nod); },
			[bNight, bRain](double T, const AExamPawn&) { return T > (bRain ? 3.6 : bNight ? 2.6 : 1.6); }, [](const AExamPawn&, FString& F) { F = TEXT("for the eye"); return true; }});
		Scenes.Last().bNight = bNight; Scenes.Last().bRain = bRain;
	}
}

void AExamCheck::Learn(AExamPawn& Me, sim::CarInput& In)
{
	if (!Pupil) return;
	const FExamDesk& Desk = Me.GetDesk();
	if (Desk.IsLed()) while (Along.size() < Desk.Marks.Count) Along.push_back(Pupil->Eye.At);
	AExamYard* Yard = Me.GetYard();
	if (bRing && Desk.Lead.Leg() && Desk.Lead.Leg()->M.From.On == Desk.Judge.Map.RailOn) { Yard->Rail.Begin(); bRing = false; }
	Pupil->Rings = Yard->Rail.Closed();
	if (bMinds)
	{
		Eyes.Step(Yard->Others->Fleet, Yard->Sim.Clock, Pupil->Eye.At + Pupil->Front, Me.GetCar().U);
		Pupil->Far = Eyes.Far; Pupil->Speed = Eyes.Speed; Pupil->Free = Eyes.Free; Pupil->Behind = Eyes.Behind;
	}
	const sim::Orders O = Pupil->Step(Me.GetCar(), Me.GetGauges(), Me.GetYard()->Sim.Clock, Step);
	for (const sim::Act& A : O.Touched) Me.Touch(A);
	Me.Look(O.Look, O.Nod);
	In = O.In;
	if (Over < 0 && (O.Over || Me.GetDesk().Judge.Paper.Ended())) Over = Clock;
}

bool AExamCheck::Graded(const AExamPawn& Me, FString& Found) const
{
	const sim::Lesson& L = *Pupil->L;
	const sim::Sheet& S = Me.GetDesk().Judge.Paper;
	std::vector<std::string> Got;
	for (const sim::Fault& F : S.List) Got.push_back(F.R->Key);
	const bool bOk = (Over >= 0 || S.Ended()) && Join(Got) == Join(L.Want) && (S.Score() == L.Score || L.Ends) && (S.Ended() != nullptr) == L.Ends && S.Missing().empty();
	Found = FString::Printf(TEXT("%s: %s, %d points%s, %.0f s"), UTF8_TO_TCHAR(L.Id.c_str()), *Join(Got), S.Score(), S.Ended() ? TEXT(", stopped") : TEXT(""), Clock);
	if (!bOk) Found += FString::Printf(TEXT(", wanted %s, %d"), *Join(L.Want), L.Score);
	return bOk;
}

void AExamCheck::AddLessons()
{
	for (size_t I = (size_t)FMath::Max(0, Part - 1); I < Lessons->All.size(); I += (size_t)Parts)
	{
		FScene S{TEXT("lesson"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Me) { return T > 150 || (Over >= 0 && T > Over + 0.5) || Me.GetDesk().Judge.Paper.Ended(); }, [this](const AExamPawn& Me, FString& F) { return Graded(Me, F); }};
		S.Lesson = Lessons->All[I].Id.c_str();
		Scenes.Add(S);
	}
}

void AExamCheck::FHands::Step(AExamPawn& Me, double Dt)
{
	if (Done()) return;
	T += Dt;
	if (!List[At].Do(Me, T)) return;
	UE_LOG(LogGinza, Display, TEXT("exam check: %s done after %.1f s"), List[At].Name, T);
	++At; T = 0;
	for (const FKey& K : {EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY}) Send(Me, K, IE_Axis, 0.f);
	for (const FKey& K : {EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_Special_Right, EKeys::Gamepad_LeftShoulder}) Hold(Me, K, false);
}

void AExamCheck::Board(bool bAll)
{
	using EPhase = sim::Boarding::Phase; using EItem = sim::Boarding::Item;
	Hands = FHands();
	const auto Do = [this](const TCHAR* Name, TFunction<bool(AExamPawn&, double)> F) { Hands.List.Add({Name, MoveTemp(F)}); };
	const auto Axis = [](AExamPawn& Me, const FKey& K, double V) { Send(Me, K, IE_Axis, FMath::Abs(V) < 0.02 ? 0.f : (float)(FMath::Sign(V) * (0.3 + 0.7 * FMath::Min(FMath::Abs(V), 1.0)))); };      // over the dead zone of the stick
	// the head to an angle; true when it is there
	const auto Head = [Axis](AExamPawn& Me, double Yaw, double Pitch)
	{
		const sim::Boarding& B = Me.GetBoard();
		const double A = FRotator::NormalizeAxis(Yaw - B.Yaw), C = Pitch - B.Pitch;
		Axis(Me, EKeys::Gamepad_RightX, FMath::Abs(A) < 3 ? 0 : A / 60); Axis(Me, EKeys::Gamepad_RightY, FMath::Abs(C) < 3 ? 0 : C / 40);
		return FMath::Abs(A) < 4 && FMath::Abs(C) < 4;
	};
	const auto Walk = [Axis](AExamPawn& Me, double X, double Y)
	{
		const sim::Boarding& B = Me.GetBoard();
		const double Dx = X - B.X, Dy = Y - B.Y, Far = std::hypot(Dx, Dy), A = -FMath::DegreesToRadians(B.Yaw), K = FMath::Min(1.0, Far * 2) / FMath::Max(Far, 1e-6);
		Axis(Me, EKeys::Gamepad_LeftY, Far < 0.12 ? 0 : (Dx * std::cos(A) + Dy * std::sin(A)) * K); Axis(Me, EKeys::Gamepad_LeftX, Far < 0.12 ? 0 : (Dx * std::sin(A) - Dy * std::cos(A)) * K);
		return Far < 0.12;
	};
	Do(TEXT("menu button held"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_Special_Right, true); return Me.GetPage() == AExamPawn::EPage::Main || T > 4; });
	Do(TEXT("menu there"), [](AExamPawn&, double T) { return T > 0.3; });
	Do(TEXT("down to the test"), [](AExamPawn& Me, double T) { const bool bThere = Me.GetRows().IsValidIndex(Me.GetRow()) && Me.GetRows()[Me.GetRow()].Id == TEXT("page:test"); Hold(Me, EKeys::Gamepad_DPad_Down, !bThere && std::fmod(T, 0.3) > 0.15); return (bThere && T > 0.1) || T > 6; });
	Do(TEXT("the map of the route"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 0.2 && T < 0.4); return (Me.GetPage() == AExamPawn::EPage::Route && T > 0.8) || T > 3; });
	Do(TEXT("the test"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 0.2); return Me.GetDesk().IsTest() || T > 3; });
	Do(TEXT("a moment"), [](AExamPawn&, double T) { return T > 0.5; });
	static const TCHAR* Looks[4] = {TEXT("front"), TEXT("left side"), TEXT("rear"), TEXT("right side")};
	for (int32 I = 0; I < 4; ++I)
	{
		const auto Spot = [](const AExamPawn& Me, int32 K, bool bCorner)
		{
			const sim::Body& H = Me.GetBoard().Hull;
			const double Hx = H.Long / 2 + 0.9, Hy = H.Wide / 2 + 0.9;
			static const double Sx[4] = {1, 0, -1, 0}, Sy[4] = {0, 1, 0, -1}, Cx[4] = {1, -1, -1, 1}, Cy[4] = {1, 1, -1, -1};
			return bCorner ? FVector2D(Cx[K] * Hx, Cy[K] * Hy) : FVector2D(Sx[K] * Hx, Sy[K] * Hy);
		};
		if (I) Do(TEXT("corner"), [=](AExamPawn& Me, double T) { const FVector2D P = Spot(Me, I - 1, true); Head(Me, FMath::RadiansToDegrees(-std::atan2(P.Y - Me.GetBoard().Y, P.X - Me.GetBoard().X)), 5); return Walk(Me, P.X, P.Y) || T > 12; });
		Do(TEXT("side"), [=](AExamPawn& Me, double T) { const FVector2D P = Spot(Me, I, false); return Walk(Me, P.X, P.Y) || T > 12; });
		Do(Looks[I], [=](AExamPawn& Me, double T) { static const double Face[4] = {180, 90, 0, -90}; Head(Me, Face[I], -40); return (int32)Me.GetBoard().Round.size() > I || T > 5; });
	}
	Do(TEXT("to the door"), [=](AExamPawn& Me, double T) { Head(Me, -90, 5); return Walk(Me, 0.1, -Me.GetBoard().Hull.Wide / 2 - 0.7) || T > 8; });
	Do(TEXT("look behind"), [=](AExamPawn& Me, double T) { return (Head(Me, 165, -5) && T > 1) || T > 4; });
	Do(TEXT("open"), [=](AExamPawn& Me, double T) { Head(Me, -80, -20); Hold(Me, EKeys::Gamepad_FaceButton_Right, true); return Me.GetBoard().Door >= sim::Boarding::Wide + 0.03 || T > 8; });
	Do(TEXT("open wide"), [](AExamPawn&, double T) { return T > 0.4; });
	Do(TEXT("in"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.2); return !Me.IsOnFoot() || T > 3; });
	Do(TEXT("seated"), [](AExamPawn&, double T) { return T > 1; });
	Do(TEXT("almost shut"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, true); return Me.GetBoard().Door < 0.115 || T > 6; });
	const auto Back = [Axis](AExamPawn& Me, double T) { Axis(Me, EKeys::Gamepad_RightX, 1); return T > 1.2; };
	Do(TEXT("look back"), Back);
	Do(TEXT("shut"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.4); return Me.GetBoard().Door <= 0 || T > 6; });
	const auto Menu = [Do](bool bOn) { Do(TEXT("menu"), [bOn](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Left, T > 0.3); return (T > 0.4 && Me.GetBoard().Menu == bOn) || T > 3; }); Do(TEXT("menu there"), [](AExamPawn&, double T) { return T > 0.3; }); };
	const auto Set = [Do, Axis](const TCHAR* Name, EItem What, double To)
	{
		Do(TEXT("down the menu"), [What](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_DPad_Down, Me.GetBoard().Chosen != What && std::fmod(T, 0.3) > 0.15); return (Me.GetBoard().Chosen == What && T > 0.1) || T > 6; });
		Do(Name, [=](AExamPawn& Me, double T)
		{
			const sim::Boarding& B = Me.GetBoard();
			if (What <= EItem::Wheel)
			{
				const double At = What == EItem::Seat ? B.Seat.At : What == EItem::Back ? B.Rest.At : B.Wheel.At;
				Axis(Me, EKeys::Gamepad_LeftX, FMath::Abs(To - At) < 0.02 ? 0 : (To - At) * 3);
				return FMath::Abs(To - At) < 0.03 || T > 5;
			}
			Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 0.2);
			return What <= EItem::Right ? FMath::Abs(B.Off[(int32)What - (int32)EItem::Room]) < 0.01 || T > 6 : T > 0.4;
		});
	};
	Menu(true);
	Set(TEXT("seat"), EItem::Seat, 0.5); Set(TEXT("backrest"), EItem::Back, 0.5); Set(TEXT("wheel"), EItem::Wheel, 0.5);
	Set(TEXT("room mirror"), EItem::Room, 0); Set(TEXT("left mirror"), EItem::Left, 0); Set(TEXT("right mirror"), EItem::Right, 0);
	Set(TEXT("lock"), EItem::Lock, 0);
	Menu(false);
	Do(TEXT("belt"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_DPad_Right, T > 0.2); return Me.GetDash().Belt || T > 3; });
	Do(TEXT("foot on the brake"), [](AExamPawn& Me, double T) { Send(Me, EKeys::Gamepad_LeftTriggerAxis, IE_Axis, 0.8f); return T > 0.5; });
	Do(TEXT("engine"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Top, T > 0.1); return Me.GetDash().Runs() || T > 3; });
	Do(TEXT("dials"), [Axis](AExamPawn& Me, double T) { Axis(Me, EKeys::Gamepad_RightY, -1); return T > 1.2; });
	if (!bAll) return;

	Do(TEXT("drive"), [this](AExamPawn& Me, double T)      // the same driver as in the other whole tests
	{
		if (!Me.Script) Me.Script = [this, &Me](sim::CarInput& In) { Learn(Me, In); };
		return Me.GetDesk().Lead.Is == sim::Guide::Stage::Out || Me.GetDesk().IsOver() || T > 1500;
	});
	Do(TEXT("still the foot on the brake"), [](AExamPawn& Me, double T) { if (T > 0.06) Me.Script = nullptr; return T > 0.4; });
	Do(TEXT("turn signal"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_LeftShoulder, Me.GetBlinker() > 0 && T > 0.1); return (T > 0.3 && !Me.GetBlinker()) || T > 2; });
	Do(TEXT("engine off"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Top, T > 0.1); return !Me.GetDash().Live() || T > 3; });
	Do(TEXT("foot away"), [](AExamPawn& Me, double T) { Send(Me, EKeys::Gamepad_LeftTriggerAxis, IE_Axis, 0.f); return T > 0.3; });
	Menu(true);
	Set(TEXT("seat back"), EItem::Seat, 0.98); Set(TEXT("backrest down"), EItem::Back, 0.9); Set(TEXT("unlock"), EItem::Lock, 0);
	Menu(false);
	Do(TEXT("belt off"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_DPad_Right, T > 0.2); return !Me.GetDash().Belt || T > 3; });
	Do(TEXT("right mirror"), [](AExamPawn& Me, double T) { Send(Me, EKeys::Gamepad_RightX, IE_Axis, 0.5f); return T > 0.8; });
	Do(TEXT("right rear"), Back);
	Do(TEXT("a gap"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, true); return Me.GetBoard().Door > 0.085 || T > 4; });
	Do(TEXT("right rear again"), Back);
	Do(TEXT("open for getting out"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.2); return Me.GetBoard().Door >= sim::Boarding::Wide + 0.03 || T > 8; });
	Do(TEXT("a moment"), [](AExamPawn&, double T) { return T > 0.3; });
	Do(TEXT("out"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.2); return Me.IsOnFoot() || T > 3; });
	Do(TEXT("a moment"), [](AExamPawn&, double T) { return T > 0.5; });
	Do(TEXT("almost shut again"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, true); return Me.GetBoard().Door < 0.115 || T > 6; });
	Do(TEXT("look behind again"), [=](AExamPawn& Me, double T) { return (Head(Me, 165, -5) && T > 1) || T > 4; });
	Do(TEXT("shut again"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.2); return Me.GetBoard().Door <= 0 || T > 6; });
	Do(TEXT("lock it"), [](AExamPawn& Me, double T) { Hold(Me, EKeys::Gamepad_FaceButton_Left, T > 0.2 && T < 0.4); return T > 0.6; });
	Do(TEXT("the result"), [](AExamPawn& Me, double T) { return Me.GetDesk().IsOver() || T > 20; });
}

void AExamCheck::AddBoarding()
{
	Scenes.Add({TEXT("voice"), 0, 0, -25, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.5; if (T < 0.05) Me.GetDesk().Voice(TEXT("next_left")); }, [](double T, const AExamPawn&) { return T > 3; },
		[](const AExamPawn& Me, FString& F)
		{
			int32 N = 0; double Short = 1e9, Long = 0;
			for (const auto& P : Me.GetDesk().Speech.All) { const FString K = FExamDesk::Say(P.Key); if (!Me.GetVoice()->Has(K)) continue; ++N; Short = FMath::Min(Short, Me.GetVoice()->Seconds(K)); Long = FMath::Max(Long, Me.GetVoice()->Seconds(K)); }
			F = N ? FString::Printf(TEXT("%d sentences, %.1f to %.1f s, %d samples played"), N, Short, Long, Me.GetVoice()->Spoken.load()) : FString(TEXT("no voice yet, only subtitles"));
			return !N ? !FPaths::DirectoryExists(UExamVoice::Folder()) : (N == (int32)Me.GetDesk().Speech.All.size() && Short > 0.4 && Long < 20);
		}});
	for (const bool bRings : {false, true})
		Scenes.Add({bRings ? TEXT("rail_rings") : TEXT("rail_quiet"), 0, 53.4, 37.9, 0, 0, [bRings](double T, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.5; if (bRings && T > 0.3 && !Me.GetYard()->Rail.Rings()) Me.GetYard()->Rail.Begin(); }, [bRings](double T, const AExamPawn& Me) { return bRings ? T > 20 || Me.GetYard()->Rail.Rang > 9.2 : T > 1.5; },
			[bRings](const AExamPawn& Me, FString& F)
			{
				const AExamYard& Y = *Me.GetYard();
				F = FString::Printf(TEXT("arms at %.1f deg, lamp %d, %s"), Y.ArmAngle(), Y.Rail.Lamp(), Y.Rail.Closed() ? TEXT("closed") : TEXT("open"));
				return bRings ? FMath::IsNearlyZero(Y.ArmAngle(), 0.01) && Y.Rail.Lamp() == 1 && Y.Rail.Closed() : FMath::IsNearlyEqual(Y.ArmAngle(), 86, 0.1) && !Y.Rail.Lamp() && !Y.Rail.Closed();
			}});
	// the way in, by pad; each picture goes on where the one before stopped
	static const struct { const TCHAR* Name; const TCHAR* After; } Stops[] = {{TEXT("board_front"), TEXT("front")}, {TEXT("board_rear"), TEXT("rear")}, {TEXT("board_door"), TEXT("open wide")}, {TEXT("board_gap"), TEXT("look back")}, {TEXT("board_seat"), TEXT("backrest")},
		{TEXT("board_mirror"), TEXT("left mirror")}, {TEXT("board_ready"), TEXT("dials")}};
	for (const auto& Q : Stops)
	{
		const TCHAR* After = Q.After;
		const bool bFirst = &Q == Stops, bLast = !FCString::Strcmp(After, TEXT("dials"));
		Scenes.Add({Q.Name, 0, bFirst ? 40 : Stay, 114.15, 0, 0, [this, bFirst](double T, AExamPawn& Me, sim::CarInput&) { if (bFirst && Hands.List.IsEmpty()) Board(false); else if (T > 0.5) Hands.Step(Me, Step); }, [this, After](double T, const AExamPawn&) { return T > 60 || Hands.Past(After); },
			[this, bLast](const AExamPawn& Me, FString& F)
			{
				const sim::Boarding& B = Me.GetBoard();
				int32 Hints = (int32)Me.GetDesk().Judge.Paper.List.size();
				F = FString::Printf(TEXT("after %s: %d sides seen, door %.2f m at %.0f deg, seat %.2f %.2f %.2f, mirrors %.1f %.1f %.1f, %s, %d lines on the sheet"), Hands.At ? Hands.List[Hands.At - 1].Name : TEXT("nothing"), (int32)B.Round.size(), B.Door, Me.GetSchoolCar()->DoorAngle(), B.Seat.At, B.Rest.At, B.Wheel.At, B.Off[0], B.Off[1], B.Off[2], B.Locked ? TEXT("locked") : TEXT("not locked"), Hints);
				return Me.GetDesk().IsLed() && Hints == 0 && (!bLast || (B.Fits() && B.Aligned() && B.Locked && Me.GetDash().Runs() && Me.GetDash().Belt));
			}, true});
	}
	Scenes.Add({TEXT("menu_pause"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::Gamepad_Special_Right, T > 0.6 && T < 0.8); Hold(Me, EKeys::Gamepad_DPad_Down, T > 1.2 && T < 1.4); }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("menu %d, line %d of %d, the clock at %.2f s"), (int32)Me.GetAsk(), Me.GetChosen() + 1, Me.GetChoices().Num(), Me.GetDesk().Judge.T); return Me.GetAsk() == AExamPawn::EAsk::Pause && Me.GetChosen() == 1 && Me.GetChoices().Num() == 3; }, true});
	Scenes.Add({TEXT("menu_stopped"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&)
		{
			Hold(Me, EKeys::Gamepad_DPad_Down, false); Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 0.5 && T < 0.7);
			if (T > 1 && !Me.GetDesk().IsStopped()) Me.GetDesk().Judge.Note("no_stop");
		}, [](double T, const AExamPawn&) { return T > 3; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("menu %d with %d lines"), (int32)Me.GetAsk(), Me.GetChoices().Num()); return Me.GetAsk() == AExamPawn::EAsk::Stopped && Me.GetDesk().IsOver() && !Me.IsSheetShown(); }, true});
	Scenes.Add({TEXT("practice_again"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::Gamepad_DPad_Up, T > 0.5 && T < 0.7); Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 1 && T < 1.2); Send(Me, EKeys::Gamepad_LeftTriggerAxis, IE_Axis, 0.f); }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { F = Me.GetDesk().IsTest() ? TEXT("still a test") : TEXT("practice again"); return !Me.GetDesk().IsTest() && Me.GetAsk() == AExamPawn::EAsk::None && Me.GetBoard().Fits(); }, true});
}

bool AExamCheck::MakeTrips(AExamPawn& Me, int32 Way)
{
	FExamDesk& Desk = Me.GetDesk();
	if (!Desk.HasRoute()) { UE_LOG(LogGinza, Error, TEXT("exam check: no route")); return false; }
	if (Trips && TripWay == Way) return true;
	TripWay = Way;
	Desk.Take(Way);
	Driver.Reset(new sim::Chauffeur{Me.GetYard()->Sim, Desk.Judge.Map, Desk.Net, Desk.Way, Me.GetSchoolCar()->Wide});
	Trips.Reset(new sim::Trips(*Driver, Desk.Judge.Book));
	return true;
}

void AExamCheck::AddTests(AExamPawn& Me)
{
	const int32 First = Me.GetDesk().GetWay();                                // the one named on the command line, or the first
	if (!MakeTrips(Me, First)) return;
	int32 N = 0;
	const auto Mine = [this, &N] { return N++ % Parts == Part - 1; };
	if (Mine())
	{
		FScene S{TEXT("by_pad"), 0, 40, 114.15, 0, 0, [this](double T, AExamPawn& Pawn, sim::CarInput&)
			{
				if (Hands.List.IsEmpty()) { Board(true); Drive = Driver->Whole("by pad", {}); Pupil = MakeUnique<sim::Pupil>(Drive, Pawn.GetSchoolCar()->Nose + Pawn.GetCar().S.WheelBase); }
				else if (T > 0.5) Hands.Step(Pawn, Step);
			}, [this](double T, const AExamPawn&) { return T > 1700 || Hands.Done(); },
			[this](const AExamPawn& Pawn, FString& F)
			{
				const FExamDesk& D = Pawn.GetDesk();
				FString Got;
				for (const sim::Fault& Q : D.Judge.Paper.List) Got += FString::Printf(TEXT(" %d %s"), Q.At.Leg, UTF8_TO_TCHAR(Q.R->Key.c_str()));
				F = FString::Printf(TEXT("%s, %d points, %.0f m in %.0f s, sheet %s:%s"), D.IsOver() ? TEXT("over") : *(FString(TEXT("stuck at ")) + Hands.Name()), D.Judge.Paper.Score(), D.Judge.Odo, D.Judge.T, Pawn.IsSheetShown() ? TEXT("shown") : TEXT("hidden"), Got.IsEmpty() ? TEXT(" nothing") : *Got);
				return D.IsOver() && D.Judge.Paper.Passed() && D.Judge.Paper.List.empty() && Pawn.IsSheetShown() && D.Judge.Odo > 2000;
			}, true};
		Scenes.Add(S);
	}
	// the first route with every kind of mistake, the others without any
	TArray<TPair<int32, int32>> Tests;
	for (int32 I = 0; I < (int32)Trips->List.size(); ++I) if (Trips->List[I].Game) Tests.Add({First, I});
	for (int32 I = 1; I < Me.GetDesk().Ways.Num(); ++I) Tests.Add({(First + I) % Me.GetDesk().Ways.Num(), 0});
	for (const TPair<int32, int32>& Test : Tests)
	{
		if (!Mine()) continue;
		FScene S{TEXT("whole_test"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Pawn)
			{
				const FExamDesk& D = Pawn.GetDesk();
				if (!D.IsOver()) Over = -1; else if (Over < 0) Over = T;
				return T > 1500 || (Over >= 0 && T > Over + 1.5);
			}, [this](const AExamPawn& Pawn, FString& F) { return Tried(Pawn, F); }};
		S.Trip = Test.Value; S.Way = Test.Key;
		Scenes.Add(S);
	}
	// once more without a mistake, with other cars and people about
	for (int32 I = 0; I < 5; ++I)
	{
		if (!Mine()) continue;
		FScene S{TEXT("whole_test_among_others"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Pawn)
			{
				if (!Pawn.GetDesk().IsOver()) Over = -1; else if (Over < 0) Over = T;
				return T > 2600 || (Over >= 0 && T > Over + 1.5);
			}, [this](const AExamPawn& Pawn, FString& F) { const int32 N = Pawn.GetYard()->Others->Shown(); const bool bOk = Tried(Pawn, F); F += FString::Printf(TEXT(", %d others"), N); return bOk && N >= 6; }};
		S.Trip = 0; S.Way = (First + I) % Me.GetDesk().Ways.Num(); S.Among = I + 1; S.bNight = I == 1 || I == 3; S.bRain = I == 2 || I == 3;
		Scenes.Add(S);
	}
}

bool AExamCheck::Tried(const AExamPawn& Me, FString& Found)
{
	const sim::Trip& Q = Trips->List[Scenes[Now].Trip];
	const FExamDesk& D = Me.GetDesk();
	std::vector<std::string> Got;
	for (const sim::Fault& F : D.Judge.Paper.List) Got.push_back(std::to_string(F.At.Leg) + " " + F.R->Key);
	const std::string Has = sim::Trips::Sorted(Got), Want = sim::Trips::Sorted(Q.Want);
	const bool bOk = Has == Want && D.IsOver() && D.IsStopped() == Q.Ends && (!Scenes[Now].Among || Me.GetStruck().IsEmpty()) && StoppedBy.IsEmpty() == !Q.Again && (Q.Again || D.Lead.Losses == (Q.Wrong ? Q.Times : 0)) && Me.IsSheetShown() == !Q.Ends && D.Judge.Paper.Again == (Q.Again ? 1 : 0);
	Found = FString::Printf(TEXT("%s, %s: %d points, %.0f m in %.0f s, lost %d times%s: %s"), *D.Ways[D.GetWay()].Id, UTF8_TO_TCHAR(Q.Id.c_str()), D.Judge.Paper.Score(), D.Judge.Odo, D.Judge.T, D.Lead.Losses, StoppedBy.IsEmpty() ? TEXT("") : *(TEXT(", stopped by ") + StoppedBy), Has.empty() ? TEXT("nothing") : UTF8_TO_TCHAR(Has.c_str()));
	if (!bOk) for (const sim::Fault& F : D.Judge.Paper.List) Found += FString::Printf(TEXT(" [%s %.1f s (%.1f, %.1f) %.0f deg %.0f km/h %s]"), UTF8_TO_TCHAR(F.R->Key.c_str()), F.At.T, F.At.X, F.At.Y, FMath::RadiansToDegrees(F.At.Yaw), F.At.Kmh, UTF8_TO_TCHAR(F.At.Place.c_str()));
	if (!bOk) Found += FString(TEXT(", wanted ")) + UTF8_TO_TCHAR(Want.c_str());
	return bOk;
}

void AExamCheck::AddDesk()
{
	using sim::Eyes; using sim::See;
	// keys and stick turn the head, and the examiner sees where the eyes rest
	Scenes.Add({TEXT("looks"), 0, 40, 114.15, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&)
		{
			Hold(Me, EKeys::S, T < 8);
			Hold(Me, EKeys::Z, T > 0.6 && T < 1.4); Hold(Me, EKeys::N, T > 1.6 && T < 2.4); Hold(Me, EKeys::K, T > 2.6 && T < 3.4);
			Send(Me, EKeys::Gamepad_RightX, IE_Axis, T > 3.6 && T < 4.4 ? 0.45f : T > 4.4 && T < 5.2 ? 0.7f : T > 5.2 && T < 7 ? 1.f : 0.f);
		}, [](double T, const AExamPawn&) { return T > 6.4; },
		[](const AExamPawn& Me, FString& F)
		{
			const Eyes& E = Me.GetDesk().Judge.Sight;
			bool bAll = true;
			for (const See S : {See::Room, See::BackLeft, See::Dials, See::RightMirror, See::Right, See::BackRight}) { const bool bSeen = E.Seen(Eyes::Bit(S), 0); bAll &= bSeen; F += FString(ANSI_TO_TCHAR(Eyes::Name(S))) + (bSeen ? TEXT(" seen, ") : TEXT(" NOT seen, ")); }
			F += FString(TEXT("now at ")) + ANSI_TO_TCHAR(Eyes::Name(E.Now.At));
			return bAll && !E.Seen(Eyes::Bits(See::LeftMirror, See::Left), 0) && E.Now.At == See::BackRight;
		}, true});
	Scenes.Add({TEXT("window_door"), 0, 40, 114.15, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&) { Send(Me, EKeys::Gamepad_RightX, IE_Axis, 0.f); Hold(Me, EKeys::S, T < 4); Hold(Me, EKeys::R, T > 0.8 && T < 1); Hold(Me, EKeys::Gamepad_FaceButton_Right, T > 1.2 && T < 2); }, [](double T, const AExamPawn&) { return T > 3; },
		[](const AExamPawn& Me, FString& F) { const sim::Dash& D = Me.GetDash(); const bool bLamp = Me.GetSchoolCar()->IsLit(TEXT("tell_door")); F = FString::Printf(TEXT("window %s, door %s, its lamp %s"), D.Window ? TEXT("down") : TEXT("up"), D.Door ? TEXT("open") : TEXT("shut"), bLamp ? TEXT("lit") : TEXT("dark")); return D.Window && D.Door && bLamp; }, true});
	// a mock test begins on foot, beside a cold car, and has no other view and no sheet
	Scenes.Add({TEXT("mock_test"), 0, 40, 114.15, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::S, false); Hold(Me, EKeys::F4, T > 0.8 && T < 1); Hold(Me, EKeys::C, T > 1.4 && T < 1.6); Hold(Me, EKeys::F3, T > 1.8 && T < 2); }, [](double T, const AExamPawn&) { return T > 3; },
		[](const AExamPawn& Me, FString& F)
		{
			F = FString::Printf(TEXT("%s, engine %s, belt %s, %s, sheet %s"), Me.GetDesk().IsTest() ? TEXT("test") : TEXT("practice"), Me.GetDash().Live() ? TEXT("on") : TEXT("off"), Me.GetDash().Belt ? TEXT("fastened") : TEXT("open"), Me.IsInside() ? TEXT("in the seat") : TEXT("outside"), Me.IsSheetShown() ? TEXT("shown") : TEXT("hidden"));
			const UGameViewportClient* Port = Me.GetWorld()->GetGameViewport();
			if (Port && Port->ViewModeIndex != VMI_Lit) { F += FString::Printf(TEXT(", but the engine shows view mode %d"), Port->ViewModeIndex); return false; }
			return Me.GetDesk().IsTest() && !Me.GetDesk().IsOver() && !Me.GetDash().Live() && !Me.GetDash().Belt && Me.IsOnFoot() && !Me.GetBoard().Fits() && Me.IsInside() && !Me.IsTopView() && !Me.IsSheetShown();
		}, true});
	Scenes.Add({TEXT("mock_test_left"), 0, Stay, 0, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput&) { for (const FKey& K : {EKeys::C, EKeys::F3}) Hold(Me, K, false); Hold(Me, EKeys::F4, (T > 0.6 && T < 0.8) || (T > 1.8 && T < 2)); Hold(Me, EKeys::Enter, T > 1.2 && T < 1.4); }, [](double T, const AExamPawn&) { return T > 2.8; },
		[](const AExamPawn& Me, FString& F) { const UGameViewportClient* Port = Me.GetWorld()->GetGameViewport(); F = FString::Printf(TEXT("%s, view mode %d"), Me.GetDesk().IsTest() ? TEXT("still a test") : TEXT("practice again"), Port ? Port->ViewModeIndex : -1); return Port && Port->ViewModeIndex == VMI_Lit && !Me.GetDesk().IsTest() && Me.GetDash().Runs() && Me.GetDash().Belt; }, true});
	// practice shows a mistake at once; the lesson makes five of them
	FScene Cards{TEXT("practice_cards"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Me) { return T > 60 || Me.GetDesk().Judge.Paper.List.size() >= 5; },
		[](const AExamPawn& Me, FString& F) { const FExamDesk& D = Me.GetDesk(); F = FString::Printf(TEXT("%d cards, %d points"), D.Cards.Num(), D.Judge.Paper.Score()); return D.Cards.Num() >= 5 && !D.IsOver() && !Me.IsSheetShown(); }};
	Cards.Lesson = "扣到 70 分以下就中止";
	Scenes.Add(Cards);
	// the same as a test: it stops below 70 points, the examiner brakes, the sheet comes up and the record is written
	FScene Stop{TEXT("mock_test_stopped"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Me) { return T > 90 || (Over >= 0 && T > Over + 1 && Me.GetDesk().GetAfter() >= sim::Record::Around); },
		[this](const AExamPawn& Me, FString& F)
		{
			const FExamDesk& D = Me.GetDesk();
			FString Text;
			const bool bFile = FFileHelper::LoadFileToString(Text, *D.File);
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines);
			const bool bWhole = bFile && Text.Contains(TEXT("考试中止")) && Text.Contains(TEXT("扣到合格线以下")) && FMath::Abs(Lines.Num() - (D.Judge.T + D.GetAfter()) * 10 - 14) < 8;
			F = FString::Printf(TEXT("%s, %.2f km/h, sheet %s, record of %d lines for %.0f s %s"), D.Judge.Paper.Ended() ? TEXT("stopped") : TEXT("goes on"), Me.GetCar().Kmh(), Me.IsSheetShown() ? TEXT("shown") : TEXT("hidden"), Lines.Num(), D.Judge.T, bWhole ? TEXT("is right") : TEXT("is WRONG"));
			return D.IsOver() && Me.IsSheetShown() && FMath::Abs(Me.GetCar().Kmh()) < 0.1 && bWhole;
		}};
	Stop.Lesson = Cards.Lesson; Stop.bTest = true;
	Scenes.Add(Stop);
	AddFilm();
	// and one that ends as it should: at the pole, out of the car, the door shut
	FScene Pass{TEXT("mock_test_passed"), 0, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn& Me) { return T > 90 || (Over >= 0 && T > Over + 1); },
		[](const AExamPawn& Me, FString& F)
		{
			const FExamDesk& D = Me.GetDesk();
			F = FString::Printf(TEXT("%s with %d points, sheet %s"), D.Judge.Paper.Passed() ? TEXT("passed") : TEXT("failed"), D.Judge.Paper.Score(), Me.IsSheetShown() ? TEXT("shown") : TEXT("hidden"));
			if (!D.File.IsEmpty()) IFileManager::Get().Delete(*D.File);
			return D.IsOver() && D.Judge.Done && D.Judge.Paper.Passed() && D.Judge.Paper.Score() == 100 && Me.IsSheetShown();
		}};
	Pass.Lesson = "终点：全部做对"; Pass.bTest = true;
	Scenes.Add(Pass);
	// a sheet with everything on it, more than it can hold
	Scenes.Add({TEXT("sheet_full"), 0, 40, 114.15, 0, 0,
		[](double T, AExamPawn& Me, sim::CarInput& In)
		{
			In.Brake = 0.5;
			sim::Sheet& S = Me.GetDesk().Judge.Paper;
			if (T < 1 || S.List.size()) return;
			double At = 3;
			for (const char* K : {"look_change", "change_signal_none", "roll_small", "hint_right_look", "narrow_none", "kerb_touch", "hint_middle", "look_rail", "pole", "turn_signal_none", "turn_signal_kept", "slow_turn", "left_wide", "hint_hill_hand", "brake_sharp", "task_speed", "bend_small", "side_gap", "park_far", "look_out"})
				S.Add(K, {At += 37.4, Me.GetCar().X, Me.GetCar().Y, 0, 21.7, "看不清左右的路口"}, 0.42, 0.3);
			Me.ShowSheet(true);
		}, [](double T, const AExamPawn&) { return T > 2; }, [](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("for the eye, %d lines"), (int32)Me.GetDesk().Judge.Paper.List.size()); return Me.GetDesk().Judge.Paper.List.size() == 20 && Me.GetDesk().Judge.Paper.Missing().empty(); }});
}

void AExamCheck::AddPractice()
{
	using EPage = AExamPawn::EPage;
	const auto OnRow = [](const AExamPawn& Me) { return Me.GetRows().IsValidIndex(Me.GetRow()) ? Me.GetRows()[Me.GetRow()].Id : FString(); };
	const FKey Menu = EKeys::Gamepad_Special_Right, A = EKeys::Gamepad_FaceButton_Bottom, B = EKeys::Gamepad_FaceButton_Right, Down = EKeys::Gamepad_DPad_Down;
	// night and rain chosen on the page of the route
	Scenes.Add({TEXT("menu_route"), 0, 40, 114.15, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&)
		{
			const FString Want = Me.GetPage() == EPage::Main ? TEXT("page:test") : !Me.GetYard()->IsNight() ? TEXT("night") : TEXT("rain");
			const bool bAll = Me.GetYard()->IsNight() && Me.GetYard()->IsRaining(), bThere = OnRow(Me) == Want, bPulse = std::fmod(T, 0.3) < 0.15;
			Hold(Me, Menu, T > 0.5 && T < 1.4);
			Hold(Me, Down, T > 1.6 && !bAll && !bThere && bPulse);
			Hold(Me, A, T > 1.6 && !bAll && bThere && bPulse);
		}, [](double T, const AExamPawn&) { return T > 7; },
		[=](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("page %d, on %s, %s, %s"), (int32)Me.GetPage(), *OnRow(Me), Me.GetYard()->IsNight() ? TEXT("night") : TEXT("day"), Me.GetYard()->IsRaining() ? TEXT("rain") : TEXT("dry")); return Me.GetPage() == EPage::Route && Me.GetYard()->IsNight() && Me.GetYard()->IsRaining(); }, true});
	Scenes.Add({TEXT("menu_main"), 0, 40, 114.15, 0, 0, [Menu](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Menu, T > 0.5 && T < 1.4); }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("page %d, %d rows, signals %s"), (int32)Me.GetPage(), Me.GetRows().Num(), Me.GetYard()->bHeld ? TEXT("held") : TEXT("running")); return Me.GetPage() == EPage::Main && Me.GetRows().Num() >= 8 && Me.GetYard()->bHeld; }, true});
	Scenes.Add({TEXT("menu_items"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { const FString Want = Me.GetPage() == EPage::Main ? TEXT("page:items") : TEXT("item:left"); const bool bThere = OnRow(Me) == Want, bPulse = std::fmod(T, 0.3) < 0.15; Hold(Me, Down, T > 0.4 && bPulse && !bThere); Hold(Me, A, T > 0.4 && bPulse && bThere && Me.GetPage() == EPage::Main); }, [=](double T, const AExamPawn& Me) { return (T > 1.5 && OnRow(Me) == TEXT("item:left")) || T > 9; },
		[=](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("page %d, %d rows, on %s"), (int32)Me.GetPage(), Me.GetRows().Num(), *OnRow(Me)); return Me.GetPage() == EPage::Items && Me.GetRows().Num() == (int32)Me.GetDesk().Items.All.size() && OnRow(Me) == TEXT("item:left"); }, true});
	Scenes.Add({TEXT("item_begins"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Down, false); Hold(Me, A, T > 0.4 && T < 0.6); }, [](double T, const AExamPawn&) { return T > 3; },
		[](const AExamPawn& Me, FString& F)
		{
			const sim::Drill& D = Me.GetDesk().Drill;
			const FString Hint = Me.Prompt();                                 // how to get out of P, with the names of this pad
			F = FString::Printf(TEXT("%s, step %d of %d, car at %.1f %.1f, handbrake %s"), D.What ? *FExamDesk::Say(D.What->Id) : TEXT("no item"), (int32)D.At + 1, D.What ? (int32)D.What->Steps.size() : 0, Me.GetCar().X, Me.GetCar().Y, Me.IsHandBrakeOn() ? TEXT("on") : TEXT("off"));
			return Me.GetPage() == EPage::None && D.What && D.What->Id == "left" && std::hypot(Me.GetCar().X - D.What->X, Me.GetCar().Y - D.What->Y) < 0.1 && Me.GetDesk().GetMode() == FExamDesk::EMode::Item && !D.At && Me.IsHandBrakeOn() && Hint.Contains(TEXT("L2")) && Hint.Contains(TEXT("十字键下"));
		}, true});
	// with a keyboard the same texts name its keys; the foot is on the accelerator, in vain
	Scenes.Add({TEXT("item_keys"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput& In) { Me.Hold(sim::Buttons::Set::Keys); Me.bShowHelp = true; In.Throttle = T > 0.5 ? 0.3 : 0; }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { const FString Hint = Me.Prompt(); F = FString::Printf(TEXT("%.2f km/h, the hint names S and 4: %d"), Me.GetCar().Kmh(), (int32)Hint.Contains(TEXT("（S）"))); return Hint.Contains(TEXT("（S）")) && Hint.Contains(TEXT("按 4")) && Me.GetCar().G == sim::Gear::P; }, true});
	Scenes.Add({TEXT("item_pad"), 0, Stay, 0, 0, 0, [](double, AExamPawn& Me, sim::CarInput&) { Me.Hold(sim::Buttons::Set::PlayStation); }, [](double T, const AExamPawn&) { return T > 0.5; },
		[](const AExamPawn& Me, FString& F) { F = TEXT("the pad's names are back, with its list of buttons"); return Me.Prompt().Contains(TEXT("L2")); }, true});
	// the same item driven as it should be: the steps go on by themselves
	for (const bool bEnd : {false, true})
	{
		FScene S{bEnd ? TEXT("item_done") : TEXT("item_steps"), 0, bEnd ? Stay : 0, 0, 0, 0, bEnd ? TFunction<void(double, AExamPawn&, sim::CarInput&)>([](double, AExamPawn&, sim::CarInput&) {}) : nullptr, [bEnd](double T, const AExamPawn& Me) { const sim::Drill& D = Me.GetDesk().Drill; return T > 60 || (bEnd ? D.Over() : D.At >= 3); },
			[bEnd](const AExamPawn& Me, FString& F) { const sim::Drill& D = Me.GetDesk().Drill; F = FString::Printf(TEXT("%d of %d steps, %d missed, %d lines on the sheet"), (int32)D.At, D.What ? (int32)D.What->Steps.size() : 0, D.Missed(), (int32)Me.GetDesk().Judge.Paper.List.size()); return D.What && (bEnd ? D.Over() : D.At == 3) && !D.Missed() && Me.GetDesk().Judge.Paper.List.empty(); }};
		if (!bEnd) { S.Lesson = "一时停止后左转：全部做对"; S.Item = "left"; }
		S.bKeepHands = bEnd;
		Scenes.Add(S);
	}
	// one key: back at the entrance
	Scenes.Add({TEXT("item_again"), 0, Stay, 0, 0, 0, [Menu](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Menu, T > 0.5 && T < 0.7); }, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { const sim::Drill& D = Me.GetDesk().Drill; F = FString::Printf(TEXT("step %d, car at %.1f %.1f"), (int32)D.At + 1, Me.GetCar().X, Me.GetCar().Y); return D.What && D.What->Id == "left" && !D.At && std::hypot(Me.GetCar().X - D.What->X, Me.GetCar().Y - D.What->Y) < 0.1; }, true});
	Scenes.Add({TEXT("item_from_above"), 0, Stay, 0, 0, 3, [](double, AExamPawn&, sim::CarInput&) {}, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { F = Me.IsTopView() ? TEXT("seen from above") : TEXT("not from above"); return Me.IsTopView() && Me.GetDesk().Drill.What; }, true});
	// the map before a test: the way on it, and another one
	for (const bool bOther : {false, true})
		Scenes.Add({bOther ? TEXT("route_other") : TEXT("route_page"), 0, bOther ? Stay : 40, 114.15, 0, 0, [bOther](double T, AExamPawn& Me, sim::CarInput&)
			{
				if (bOther) { if (T > 0.5 && !Me.GetDesk().GetWay()) Me.Pick(TEXT("way")); return; }
				if (T > 0.4 && Me.GetPage() == EPage::None) Me.OpenPage(EPage::Main);
				if (T > 0.8 && Me.GetPage() == EPage::Main) Me.Pick(TEXT("page:test"));
			}, [](double T, const AExamPawn&) { return T > 4; },
			[bOther](const AExamPawn& Me, FString& F)
			{
				const FExamDesk& D = Me.GetDesk();
				F = FString::Printf(TEXT("page %d, %d rows, route %d of %d: %s, %.0f m"), (int32)Me.GetPage(), Me.GetRows().Num(), D.GetWay() + 1, D.Ways.Num(), *FExamDesk::Say(D.Way.Title), D.Way.Length());
				return Me.GetPage() == EPage::Route && Me.GetRows().Num() >= 3 && D.Ways.Num() >= 3 && D.GetWay() == (bOther ? 1 : 0) && D.Way.Title == D.Ways[D.GetWay()].Tour.Title;
			}, true});
	// the route with cards: each part has its own, and what would end a test does not end it
	FScene Tips{TEXT("tips_card"), 0, 0, 0, 0, 0, nullptr, [](double T, const AExamPawn& Me) { if (T > 20 && T < 20.2) const_cast<AExamPawn&>(Me).GetDesk().Judge.Note("no_stop"); return T > 150 || (T > 21 && Me.GetDesk().CardId == TEXT("obstacle")); },
		[](const AExamPawn& Me, FString& F)
		{
			const FExamDesk& D = Me.GetDesk();
			F = FString::Printf(TEXT("card %s after %.0f s, %d lines on the sheet, %s"), *D.CardId, D.Judge.T, (int32)D.Judge.Paper.List.size(), D.IsOver() ? TEXT("over") : TEXT("goes on"));
			return D.IsTips() && !D.IsOver() && D.CardId == TEXT("obstacle") && D.Judge.Paper.Ended() && D.Judge.T > 21;
		}};
	Tips.Trip = 0; Tips.bTips = true;
	Scenes.Add(Tips);
}

// The coach. In the pictures he is looked at in the middle of it; with -ExamShows=1/3 he shows everything to the end, and the examiner may find nothing.
void AExamCheck::AddShows(bool bAll)
{
	static const TCHAR* const Ids[] = {TEXT("board"), TEXT("start"), TEXT("obstacle"), TEXT("speed"), TEXT("bend"), TEXT("left"), TEXT("signal"), TEXT("right"), TEXT("s"), TEXT("crank"), TEXT("hill"), TEXT("rail"), TEXT("blind"), TEXT("reverse"), TEXT("goal")};
	const auto Tell = [](const AExamPawn& Me, FString& F)                     // true: nothing wrong up to now
	{
		const FExamDesk& D = Me.GetDesk();
		const sim::Coach& C = Me.GetCoach();
		std::vector<std::string> Got;
		for (const sim::Fault& Q : D.Judge.Paper.List) Got.push_back(Q.R->Key);
		F = FString::Printf(TEXT("%s: %.0f s, %d sentences, %d of %d steps, %d missed, written down: %s"), D.Drill.What ? *FExamDesk::Say(D.Drill.What->Id) : *FString::Printf(TEXT("route %d"), D.GetWay() + 1), C.T, (int32)C.Told, (int32)D.Drill.At, D.Drill.What ? (int32)D.Drill.What->Steps.size() : 0, D.Drill.Missed(), *Join(Got));
		return Me.IsShown() && Got.empty() && !D.Drill.Missed();
	};
	const auto Begin = [](const TCHAR* Id, int32 Way, int32 Seed) { return [Id, Way, Seed, Did = MakeShared<bool>(false)](double, AExamPawn& Me, sim::CarInput&) { if (*Did) return; *Did = true; if (Id) Me.Show(Id); else { Me.ShowRoute(Way); if (Seed) { Me.Meet(5, 2, (unsigned)Seed); Me.MindOthers(); } } }; };
	if (bAll)
	{
		int32 N = 0;
		const auto Mine = [&] { return N++ % Parts == Part - 1; };
		const auto Whole = [&](const TCHAR* Id, int32 Way, int32 Seed)
		{
			Scenes.Add({TEXT("demo"), 0, Stay, 0, 0, 0, Begin(Id, Way, Seed), [Id](double T, const AExamPawn& Me) { return T > (Id ? 200 : 1400) || Me.IsShowOver(); },
				[Tell, Id, Seed](const AExamPawn& Me, FString& F) { const bool bOk = Tell(Me, F) && Me.IsShowOver() && (!Id || Me.GetDesk().Drill.Over()); if (Seed) F += TEXT(", among others"); if (!Me.IsShowOver()) F += TEXT(", does not end"); return bOk; }, true});
		};
		for (int32 I = 0; I < 4; ++I) if (Mine()) Whole(nullptr, I, 0);
		for (int32 I = 0; I < 4; ++I) if (Mine()) Whole(nullptr, I, I + 1);
		for (const TCHAR* Id : Ids) if (Mine()) Whole(Id, 0, 0);
		return;
	}
	// a picture when he has said so many sentences, and so many seconds after that
	const auto Look = [&](const TCHAR* Name, const TCHAR* Id, int32 After, double Wait, int32 From = 0)
	{
		const TSharedRef<double> At = MakeShared<double>(-1);
		FScene S{Name, 0, Stay, 0, 0, From, nullptr, [At, After, Wait](double T, const AExamPawn& Me) { if (*At < 0 && (int32)Me.GetCoach().Told >= After) *At = Me.GetCoach().T; return T > 90 || (*At >= 0 && Me.GetCoach().T > *At + Wait); }, Tell, true};
		S.Drive = [Go = Begin(Id, 0, 0), From](double T, AExamPawn& Me, sim::CarInput& In) mutable { Go(T, Me, In); if (From == 3) Me.SetTopView(true); else if (From) Me.SetView(From); };
		Scenes.Add(S);
	};
	Look(TEXT("demo_board_walk"), TEXT("board"), 2, 2.0);
	Look(TEXT("demo_board_seat"), TEXT("board"), 12, 1.5);
	Look(TEXT("demo_start"), TEXT("start"), 6, 1.8);
	Look(TEXT("demo_left"), TEXT("left"), 6, 1.6);
	Look(TEXT("demo_s"), TEXT("s"), 4, 1.5);
	Look(TEXT("demo_s_above"), TEXT("s"), 5, 1.2, 3);
	Look(TEXT("demo_crank"), TEXT("crank"), 5, 1.5, 1);
	Look(TEXT("demo_hill_red"), TEXT("hill"), 5, 1.5);
	Look(TEXT("demo_hill"), TEXT("hill"), 6, 2.0);
	Look(TEXT("demo_hill_down"), TEXT("hill"), 9, 2.0);
	Look(TEXT("demo_hill_foot"), TEXT("hill"), 11, 2.0);
	Look(TEXT("demo_reverse"), TEXT("reverse"), 7, 6.0);
	Look(TEXT("demo_rail"), TEXT("rail"), 5, 1.0);
	// stopped, and taken over by the learner
	Scenes.Add({TEXT("demo_stopped"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::Gamepad_FaceButton_Bottom, T > 0.5 && T < 0.7); }, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%s, signals %s"), Me.IsShowStopped() ? TEXT("stopped") : TEXT("goes on"), Me.GetYard()->bHeld ? TEXT("held") : TEXT("running")); return Me.IsShowStopped() && Me.GetYard()->bHeld; }, true});
	Scenes.Add({TEXT("demo_mine"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, EKeys::Gamepad_FaceButton_Top, T > 0.5 && T < 0.7); }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { const sim::Drill& D = Me.GetDesk().Drill; F = FString::Printf(TEXT("%s, %s, step %d"), Me.IsShown() ? TEXT("he still drives") : TEXT("the learner drives"), D.What ? *FExamDesk::Say(D.What->Id) : TEXT("no item"), (int32)D.At + 1); return !Me.IsShown() && D.What && D.What->Id == "rail" && !D.At && FMath::IsNearlyEqual(Me.GetWorld()->GetWorldSettings()->TimeDilation, Hurry, 0.01f); }, true});
	Scenes.Add({TEXT("demo_page"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { if (T > 0.4 && Me.GetPage() == AExamPawn::EPage::None) Me.OpenPage(AExamPawn::EPage::Main); if (T > 0.8 && Me.GetPage() == AExamPawn::EPage::Main) Me.Pick(TEXT("page:shows")); }, [](double T, const AExamPawn&) { return T > 2; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("page %d, %d rows"), (int32)Me.GetPage(), Me.GetRows().Num()); return Me.GetPage() == AExamPawn::EPage::Shows && Me.GetRows().Num() == (int32)Me.GetDesk().Items.All.size() + Me.GetDesk().Ways.Num(); }, true});
}

// The learner's car from close by, to see how it is made.
void AExamCheck::AddCar()
{
	const auto Near = [this](const TCHAR* Name, const FVector& From, const FVector& To, float Angle, bool bNight = false, bool bBack = false)      // metres from the middle of the car: ahead, left, up; bBack: in reverse
	{
		FScene S{Name, 0, 40, 112.4, 0, 1, [bBack](double, AExamPawn& Me, sim::CarInput& In) { In.Brake = 0.5; Me.SetBlinker(1); if (bBack) Me.SelectGear(sim::Gear::R); }, [](double T, const AExamPawn&) { return T > 2.2; },
			[bBack](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("at %.2f %.2f, reversing lamps %s"), Me.GetCar().X, Me.GetCar().Y, Me.AreBackLampsOn() ? TEXT("on") : TEXT("off")); return Me.AreBackLampsOn() == bBack; }};
		S.From = From + FVector(40, 112.4, 0); S.To = To + FVector(40, 112.4, 0); S.Angle = Angle; S.bNight = bNight;
		Scenes.Add(S);
	};
	Near(TEXT("car_front"), FVector(4.6, -1.9, 1.35), FVector(0.3, 0, 0.7), 42);
	Near(TEXT("car_rear"), FVector(-4.5, 2.1, 1.45), FVector(-0.3, 0, 0.7), 42);
	Near(TEXT("car_side"), FVector(0.1, -4.6, 1.2), FVector(0, 0, 0.72), 54);
	Near(TEXT("car_nose"), FVector(3.3, -0.9, 0.85), FVector(1.9, -0.45, 0.62), 46);
	Near(TEXT("car_tail"), FVector(-3.4, -0.9, 1.05), FVector(-2.0, -0.35, 0.78), 46);
	Near(TEXT("car_wheel"), FVector(1.9, -1.9, 0.5), FVector(1.2, -0.8, 0.42), 46);
	Near(TEXT("car_door"), FVector(0.4, -2.1, 1.25), FVector(-0.1, -0.7, 0.9), 50);
	Near(TEXT("car_above"), FVector(2.6, -2.2, 2.6), FVector(0.2, 0, 1.0), 44);
	Near(TEXT("car_night"), FVector(4.6, -1.9, 1.35), FVector(0.3, 0, 0.7), 42, true);
	Near(TEXT("car_night_rear"), FVector(-4.5, 2.1, 1.45), FVector(-0.3, 0, 0.7), 42, true);
	Near(TEXT("car_night_back"), FVector(-5.6, -2.6, 1.7), FVector(-2.4, 0, 0.5), 50, true, true);
}

// Night and rain: pictures, and what they change.
void AExamCheck::AddWeather()
{
	const auto Say = [](const AExamPawn& Me) { const AExamYard& Y = *Me.GetYard(); return FString::Printf(TEXT("%s, %s, wet %.2f, lamps %s, wiper %.2f, grip %.2f"), Y.IsNight() ? TEXT("night") : TEXT("day"), Y.IsRaining() ? TEXT("rain") : TEXT("dry"), Y.Air.Wet, Me.AreLampsOn() ? TEXT("on") : TEXT("off"), Me.GetSchoolCar()->WiperAngle(), Me.GetCar().Grip); };
	const auto Look = [this, Say](const TCHAR* Name, bool bNight, bool bRain, double X, double Y, double Yaw, double Head, double Wait, std::vector<sim::Guest> Guests = {})
	{
		FScene S{Name, 0, X, Y, Yaw, 0, [Head, Guests](double, AExamPawn& Me, sim::CarInput& In) { if (!Guests.empty() && !Me.GetYard()->Others->Fleet.Is()) Me.Meet(Guests); Me.Look(Head, Head ? 0 : -2); In.Brake = 0.5; }, [Wait](double T, const AExamPawn&) { return T > Wait; },
			[Say, bNight, bRain](const AExamPawn& Me, FString& F) { F = Say(Me); return Me.GetYard()->IsNight() == bNight && Me.GetYard()->IsRaining() == bRain && Me.AreLampsOn() == bNight && FMath::IsNearlyEqual(Me.GetCar().Grip, bRain ? 0.7 : 1.0, 1e-3) && (bRain || Me.GetSchoolCar()->WiperAngle() == 0); }};
		S.bNight = bNight; S.bRain = bRain;
		Scenes.Add(S);
	};
	const std::vector<sim::Guest> Two = {{"干道", 1, 35.65, 0}, {"干道", -1, 60, 18}};
	Look(TEXT("night_seat"), true, false, 22.65, 21.65, 90, 0, 3, Two);
	Look(TEXT("night_mirror"), true, false, 22.65, 35, 90, -22, 2.5, {{"干道", 1, 22, 0}});
	Look(TEXT("night_hill"), true, false, 82.7, 15.5, 90, 0, 2.5);
	Look(TEXT("rain_seat"), false, true, 22.65, 21.65, 90, 0, 3.4, Two);
	Look(TEXT("rain_mirror"), false, true, 22.65, 35, 90, -22, 2.5, {{"干道", 1, 22, 0}});
	Look(TEXT("night_rain"), true, true, 22.65, 21.65, 90, 0, 3.7, Two);
	const auto Free = [this, Say](const TCHAR* Name, bool bNight, bool bRain, const FVector& From, const FVector& To, float Angle, std::vector<sim::Guest> Guests)
	{
		FScene S{Name, 0, 40, 114.15, 0, 1, [Guests](double, AExamPawn& Me, sim::CarInput& In) { if (!Me.GetYard()->Others->Fleet.Is()) Me.Meet(Guests); In.Brake = 0.5; }, [](double T, const AExamPawn&) { return T > 3; }, [Say, bNight, bRain](const AExamPawn& Me, FString& F) { F = Say(Me); return Me.GetYard()->IsNight() == bNight && Me.GetYard()->IsRaining() == bRain; }};
		S.From = From; S.To = To; S.Angle = Angle; S.bNight = bNight; S.bRain = bRain;
		Scenes.Add(S);
	};
	Free(TEXT("night_course"), true, false, FVector(-14, -26, 34), FVector(44, 50, 0), 70, Two);
	Free(TEXT("rain_course"), false, true, FVector(-14, -26, 34), FVector(44, 50, 0), 70, Two);
	Free(TEXT("night_street"), true, false, FVector(28.6, 17.5, 1.7), FVector(22.4, 34, 1), 65, Two);
	Free(TEXT("rain_street"), false, true, FVector(28.6, 17.5, 1.7), FVector(22.4, 34, 1), 65, Two);
	// from 30 km/h with the wheels about to lock: the wet road takes longer
	for (const bool bRain : {false, true})
	{
		FScene S{bRain ? TEXT("rain_brake") : TEXT("dry_brake"), 0, 22.65, 12, 90, 1, [this](double T, AExamPawn& Me, sim::CarInput& In) { Go(Me); if (T < 0.1) { Off = 0; Looked = 0; } if (!Looked && Me.GetCar().Kmh() < 30) { In.Throttle = 0.5; Off = Me.GetCar().Y; } else { Looked = 1; In.Brake = 1; } },
			[this](double T, const AExamPawn& Me) { return T > 20 || (Looked && Me.GetCar().Speed() < 0.05); }, [this, bRain](const AExamPawn& Me, FString& F) { const double Way = Me.GetCar().Y - Off; F = FString::Printf(TEXT("%.2f m from 30 km/h"), Way); return bRain ? Way > 5.0 && Way < 8.5 : Way > 3.5 && Way < 5.0; }};
		S.bRain = bRain;
		Scenes.Add(S);
	}
}

// The other cars and the people: pictures, and that they are solid.
void AExamCheck::AddOthers()
{
	const auto Come = [](AExamPawn& Me, const std::vector<sim::Guest>& Guests)
	{
		AExamYard& Y = *Me.GetYard();
		if (Y.Others->Fleet.Is()) return;
		Me.Meet(Guests);
		const std::string Green = Y.Others->Fleet.Phase(1);                   // people across the main street may walk from now on
		for (Y.Sim.Clock.T = 0; Y.Sim.Clock.T < Y.Sim.Clock.Length() - 1 && Y.Sim.Clock.Walk(Green) != 1; Y.Sim.Clock.T += 0.5) {}
	};
	const auto With = [this, Come](const TCHAR* Name, double X, double Y, double Yaw, std::vector<sim::Guest> Guests, double Wait, double HeadYaw, double HeadPitch, int32 View = 0)
	{
		Scenes.Add({Name, 0, X, Y, Yaw, View, [Come, Guests, HeadYaw, HeadPitch](double, AExamPawn& Me, sim::CarInput& In) { Come(Me, Guests); Me.Look(HeadYaw, HeadPitch); In.Brake = 0.5; }, [Wait](double T, const AExamPawn&) { return T > Wait; },
			[](const AExamPawn& Me, FString& F) { const AExamOthers& O = *Me.GetYard()->Others; F = FString::Printf(TEXT("%d in sight of %d, %d parts"), O.Shown(), (int32)O.Fleet.All().size(), O.Parts()); return O.Shown() > 0 && O.Shown() == (int32)O.Fleet.All().size(); }});
	};
	With(TEXT("others_ahead"), 22.65, 21.65, 90, {{"干道", 1, 35.65, 0}, {"干道", -1, 60, 18}}, 3, 0, -2);
	With(TEXT("others_zebra"), 22.65, 38.25, 90, {{"1", 1, 0, 0, true}, {"1", -1, 0.6, 0, true}}, 4.6, 0, -2);
	With(TEXT("others_mirror"), 22.65, 35, 90, {{"干道", 1, 22, 0}}, 2, -22, 0);
	const auto Free = [this, Come](const TCHAR* Name, const FVector& From, const FVector& To, float Angle, std::vector<sim::Guest> Guests, double Wait)
	{
		FScene S{Name, 0, 40, 114.15, 0, 1, [Come, Guests](double, AExamPawn& Me, sim::CarInput& In) { Come(Me, Guests); In.Brake = 0.5; }, [Wait](double T, const AExamPawn&) { return T > Wait; },
			[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%d in sight"), Me.GetYard()->Others->Shown()); return Me.GetYard()->Others->Shown() > 0; }};
		S.From = From; S.To = To; S.Angle = Angle;
		Scenes.Add(S);
	};
	Free(TEXT("others_car"), FVector(19.2, 34.6, 1.55), FVector(22.65, 29, 0.75), 55, {{"干道", 1, 26.5, 0}}, 2.5);
	Free(TEXT("others_back"), FVector(27.2, 21.5, 1.7), FVector(22.65, 27.2, 0.8), 55, {{"干道", 1, 26.5, 0}}, 2.5);
	Free(TEXT("others_people"), FVector(26.5, 47.1, 1.6), FVector(24.1, 42.5, 0.95), 55, {{"1", 1, 0, 0, true}, {"1", -1, 0, 0, true}}, 4.6);
	Free(TEXT("others_moving"), FVector(28.3, 30, 1.8), FVector(23, 24, 0.7), 65, {{"干道", 1, 8.5, 20}}, 2.2);
	// they are solid: the car runs into the one that stands there, slowly, and says what it was
	Scenes.Add({TEXT("others_hit"), 0, 22.65, 21.65, 90, 1, [](double, AExamPawn& Me, sim::CarInput& In) { if (!Me.GetYard()->Others->Fleet.Is()) Me.Meet({{"干道", 1, 35.65, 0}}); Go(Me); In.Throttle = Me.GetCar().Kmh() < 5 ? 0.1 : 0; }, [](double T, const AExamPawn& Me) { return T > 14 || (Me.GetStruck().Num() && T > 6); },
		[](const AExamPawn& Me, FString& F)
		{
			const double Nose = Me.GetCar().Y + Me.GetCar().S.Front + 0.84;
			const std::vector<sim::Mover> O = Me.GetYard()->Others->Fleet.All();
			const double Tail = O.empty() ? 0 : O[0].Y - O[0].L / 2;
			F = FString::Printf(TEXT("%d touches, first %s, bumper at y = %.2f, the other one's at %.2f"), Me.GetStruck().Num(), Me.GetStruck().Num() ? *Me.GetStruck()[0] : TEXT("nothing"), Nose, Tail);
			return Me.GetStruck().Num() && Me.GetStruck()[0] == TEXT("别的教习车") && FMath::Abs(Nose - Tail) < 0.12;
		}});
}

void AExamCheck::AddFilm()
{
	using EView = AExamPawn::FFilm::EView; using EPage = AExamPawn::EPage; using EAsk = AExamPawn::EAsk;
	const FKey A = EKeys::Gamepad_FaceButton_Bottom, B = EKeys::Gamepad_FaceButton_Right, Down = EKeys::Gamepad_DPad_Down, Look = EKeys::Gamepad_Special_Left;
	const auto Tell = [](const AExamPawn& Me) { const AExamPawn::FFilm& Q = Me.GetFilm(); return FString::Printf(TEXT("film %s, view %d, line %d of %d, %.1f s of %.1f to %.1f"), Q.bOn ? TEXT("on") : TEXT("off"), (int32)Q.View, Q.At + 1, (int32)Q.R.Misses.size(), Q.T, Q.Miss() ? Q.R.From(*Q.Miss()) : 0, Q.Miss() ? Q.R.To(*Q.Miss()) : 0); };
	// the second line of the sheet that has just come up, played up to the moment of the mistake
	Scenes.Add({TEXT("film_above"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Down, T > 0.4 && T < 0.6); Hold(Me, A, T > 0.9 && T < 1.1); }, [](double T, const AExamPawn& Me) { const AExamPawn::FFilm& Q = Me.GetFilm(); return T > 40 || (Q.Miss() && Q.bOn && Q.T >= Q.Miss()->T - 0.4); },
		[=](const AExamPawn& Me, FString& F)
		{
			const AExamPawn::FFilm& Q = Me.GetFilm();
			F = Tell(Me);
			if (!Q.bOn || !Q.Miss()) return false;
			const double Far = std::hypot(Me.GetCar().X - Q.Miss()->X, Me.GetCar().Y - Q.Miss()->Y);
			F += FString::Printf(TEXT(", the car %.1f m from the place of the mistake"), Far);
			return Q.View == EView::Above && Q.At == 1 && Q.bPlay && Q.Miss()->T - Q.R.From(*Q.Miss()) > FMath::Min(4.9, Q.Miss()->T - Q.R.Start() - 0.1) && Far < 6;
		}, true});
	Scenes.Add({TEXT("film_seat"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, A, T > 0.3 && T < 0.5); Hold(Me, Look, T > 0.7 && T < 0.9); }, [](double T, const AExamPawn&) { return T > 1.6; },
		[=](const AExamPawn& Me, FString& F) { F = Tell(Me); return Me.GetFilm().bOn && Me.GetFilm().View == EView::Seat && !Me.GetFilm().bPlay && Me.IsInside(); }, true});
	Scenes.Add({TEXT("film_others"), 0, Stay, 0, 0, 0, [](double, AExamPawn&, sim::CarInput&) {}, [](double T, const AExamPawn&) { return T > 0.6; },
		[](const AExamPawn& Me, FString& F) { const std::vector<sim::Mover> O = Me.GetFilm().R.Others(Me.GetFilm().T); F = FString::Printf(TEXT("%d in the record, %d shown"), (int32)O.size(), Me.GetYard()->Others->Shown()); return !O.empty() && Me.GetYard()->Others->Shown() == (int32)O.size(); }, true});
	Scenes.Add({TEXT("film_map"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, B, T > 0.4 && T < 0.6); }, [](double T, const AExamPawn&) { return T > 2; },
		[=](const AExamPawn& Me, FString& F) { F = Tell(Me); return Me.GetFilm().bOn && Me.GetFilm().View == EView::Map; }, true});
	// every line of it: at the moment of the mistake the car is where it was made
	Scenes.Add({TEXT("film_every_line"), 0, Stay, 0, 0, 0, [this](double T, AExamPawn& Me, sim::CarInput&)
		{
			const AExamPawn::FFilm& Q = Me.GetFilm();
			if (T < 0.3 || !Q.bOn) { Looked = 0; Off = 0; return; }
			if (Looked >= (int32)Q.R.Misses.size()) return;
			if (Q.View == EView::Map || Q.At != Looked) { Me.PlayFilm(Looked); return; }
			if (Q.T < FMath::Min(Q.Miss()->T, Q.R.End()) - 0.01) return;
			Off = FMath::Max(Off, std::hypot(Me.GetCar().X - Q.Miss()->X, Me.GetCar().Y - Q.Miss()->Y) - FMath::Abs(Me.GetCar().U) * 0.2);
			++Looked;
		}, [this](double T, const AExamPawn& Me) { return T > 150 || Looked >= (int32)Me.GetFilm().R.Misses.size(); },
		[this](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%d of %d lines, at most %.2f m off"), Looked, (int32)Me.GetFilm().R.Misses.size(), Off); return Looked >= 5 && Looked == (int32)Me.GetFilm().R.Misses.size() && Off < 0.6; }, true});
	Scenes.Add({TEXT("film_closed"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, B, (T > 0.3 && T < 0.5) || (T > 0.9 && T < 1.1)); }, [](double T, const AExamPawn&) { return T > 2; },
		[=](const AExamPawn& Me, FString& F) { F = Tell(Me) + FString::Printf(TEXT(", sheet %s on line %d, %.1f km/h"), Me.IsSheetShown() ? TEXT("shown") : TEXT("hidden"), Me.GetSheetAt() + 1, Me.GetCar().Kmh()); return !Me.GetFilm().bOn && Me.IsSheetShown() && Me.GetDesk().IsOver() && Me.GetSheetAt() == (int32)Me.GetDesk().Judge.Paper.List.size() - 1; }, true});
	// what to do next, and three questions about it: the first one is answered
	Scenes.Add({TEXT("menu_over"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, B, T > 0.4 && T < 0.6); Hold(Me, Down, T > 1 && T < 1.2); }, [](double T, const AExamPawn&) { return T > 1.8; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("menu %d, on %s"), (int32)Me.GetAsk(), Me.GetChoices().IsValidIndex(Me.GetChosen()) ? *Me.NameOf(Me.GetChoices()[Me.GetChosen()]) : TEXT("nothing")); return Me.GetAsk() == EAsk::Over && Me.GetChoices().IsValidIndex(Me.GetChosen()) && Me.GetChoices()[Me.GetChosen()] == AExamPawn::EChoice::Quiz; }, true});
	Scenes.Add({TEXT("quiz_asks"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Down, false); Hold(Me, A, T > 0.4 && T < 0.6); }, [](double T, const AExamPawn&) { return T > 1.5; },
		[](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("page %d, %d questions, %d rows"), (int32)Me.GetPage(), (int32)Me.GetAsked().size(), Me.GetRows().Num()); return Me.GetPage() == EPage::Quiz && Me.GetAsked().size() == 3 && Me.GetRows().Num() == 3 && Me.GetAskedAt() == 0; }, true});
	Scenes.Add({TEXT("quiz_answered"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, Down, T > 0.4 && T < 0.6); Hold(Me, A, T > 0.9 && T < 1.1); }, [](double T, const AExamPawn&) { return T > 1.8; },
		[](const AExamPawn& Me, FString& F) { const bool bGiven = Me.GetAsked().size() == 3 && Me.GetAsked()[0].Given == 1; F = bGiven ? (Me.GetAsked()[0].Right() ? TEXT("the second one, right") : TEXT("the second one, wrong")) : TEXT("no answer"); return bGiven && Me.GetRows().Num() == 1; }, true});
	Scenes.Add({TEXT("quiz_result"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, A, Me.GetAskedAt() < 3 && std::fmod(T, 0.4) > 0.2); }, [](double T, const AExamPawn& Me) { return T > 8 || (T > 1 && Me.GetAskedAt() >= 3); },
		[](const AExamPawn& Me, FString& F) { int32 N = 0, Right = 0; for (const sim::Quiz::Asked& Q : Me.GetAsked()) { N += Q.Given >= 0; Right += Q.Right(); } F = FString::Printf(TEXT("%d answers, %d right"), N, Right); return N == 3 && Me.GetPage() == EPage::Quiz; }, true});
	// the record of that test is in the book, and can be looked at from there
	Scenes.Add({TEXT("book"), 0, Stay, 0, 0, 0, [=](double T, AExamPawn& Me, sim::CarInput&) { Hold(Me, A, false); if (T > 0.5 && T < 0.6) Me.OpenPage(EPage::Main); if (T > 0.8 && Me.GetPage() == EPage::Main) Me.Pick(TEXT("page:book")); }, [](double T, const AExamPawn&) { return T > 1.8; },
		[](const AExamPawn& Me, FString& F)
		{
			const FExamDesk& D = Me.GetDesk();
			int32 Items = 0, Olds = 0;
			for (const AExamPawn::FRow& R : Me.GetRows()) { Items += R.Id.StartsWith(TEXT("item:")); Olds += R.Id.StartsWith(TEXT("old:")); }
			F = FString::Printf(TEXT("%d records, %d items with mistakes, the first costs %d"), Olds, Items, D.Costs.All.empty() ? 0 : D.Costs.All[0].Cost);
			return Me.GetPage() == EPage::Book && Olds == 1 && Items >= 1 && D.Costs.Drives == 1 && D.Costs.All[0].Cost > 0;
		}, true});
	Scenes.Add({TEXT("book_film"), 0, Stay, 0, 0, 0, [](double T, AExamPawn& Me, sim::CarInput&) { if (T > 0.4 && Me.GetPage() == EPage::Book) Me.Pick(TEXT("old:0")); }, [](double T, const AExamPawn&) { return T > 2; },
		[=](const AExamPawn& Me, FString& F)
		{
			F = Tell(Me);
			const bool bOk = Me.GetFilm().bOn && Me.GetFilm().View == EView::Map && Me.GetFilm().R.Misses.size() >= 5 && Me.GetFilm().Back == AExamPawn::FFilm::EBack::Book;
			IFileManager::Get().DeleteDirectory(*Me.GetDesk().Folder, false, true);      // made by this check, with nothing in it but the record of its test
			return bOk;
		}, true});
}

void AExamCheck::AddDrives()
{
	// every way through the course, driven by the same simple driver as in unreal/tests: no wheel touches a kerb, the body touches nothing
	static const struct { const TCHAR* Name; const char* Way; int32 Spot; } Ways[] =
	{
		{TEXT("drive_loop"), "外周路顺时针", 9}, {TEXT("drive_loop_back"), "外周路逆时针", 9}, {TEXT("drive_s1"), "S 路 1", 1}, {TEXT("drive_s2"), "S 路 2", 2}, {TEXT("drive_crank1"), "直角弯 1", 3}, {TEXT("drive_crank2"), "直角弯 2", 4},
		{TEXT("drive_hill_south"), "坡道从南", 5}, {TEXT("drive_hill_north"), "坡道从北", 6}, {TEXT("drive_rail_east"), "道口向东", 7}, {TEXT("drive_rail_west"), "道口向西", 7}, {TEXT("drive_trunk_east"), "干道向东", 8}, {TEXT("drive_trunk_north"), "干道向北", 8},
	};
	for (const auto& W : Ways)
	{
		FScene S{W.Name, W.Spot, 0, 0, 0, 0, nullptr, [this](double T, const AExamPawn&) { return T > 150 || Pilot.Done() || !Trouble.IsEmpty(); },
			[this](const AExamPawn& Me, FString& F) { F = FString::Printf(TEXT("%.0f of %.0f m in %.0f s, nearest kerb %.2f m%s%s"), Pilot.At, Pilot.Length, Clock, Nearest, Trouble.IsEmpty() ? TEXT("") : TEXT(", "), *Trouble); return Me.GetYard()->Sim.Routes.size() == UE_ARRAY_COUNT(Ways) && Pilot.Done() && Trouble.IsEmpty(); }};
		S.Route = W.Way;
		Scenes.Add(S);
	}
}

void AExamCheck::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AExamPawn* Me = PC ? Cast<AExamPawn>(PC->GetPawn()) : nullptr;
	if (!Me || !Me->GetYard()) return;
	Clock += FMath::Min(Dt, 0.1f);                                           // the long frames at the start are no time to look
	Step = Dt;
	++Frames;
	if (Now >= Scenes.Num()) { if (Clock > 1.5) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); return; }
	const auto Start = [this, Me](int32 I)
	{
		Now = I; Clock = 0; Frames = 0; bShot = false;
		Began = GetWorld()->GetRealTimeSeconds();
		const auto Fast = [this](float By)
		{
			if (FApp::UseFixedTimeStep()) By = 1;                            // runs as fast as it can anyway
			UGameplayStatics::SetGlobalTimeDilation(this, By);
			if (AWorldSettings* W = GetWorldSettings()) W->MaxUndilatedFrameTime = ATaxiPawn::Longest / By;      // on a busy computer the script must not be faster than the car, or its glances get too short
		};
		Fast(Now < Scenes.Num() ? Hurry : 1.f);
		if (Now >= Scenes.Num())
		{
			UE_LOG(LogGinza, Display, TEXT("exam check: %d of %d passed"), Scenes.Num() - Failed, Scenes.Num());
			return;
		}
		const FScene& S = Scenes[Now];
		if (Now == Course) AExamYard::Get(GetWorld())->Open(TEXT("course"));
		Nearest = 9; Trouble.Reset(); if (!S.bKeepHands) { Over = -1; Pupil.Reset(); }
		Me->SetFreeView(S.From, S.To, S.Angle);
		Me->SetTopView(S.View == 3);
		if (S.View < 3) Me->SetView(S.View);
		Me->NameSpot(S.Spot);
		Me->bShowHelp = false;
		Me->Misfit(false);
		if (S.X != Stay && !S.bKeepHands && (S.bNight != Me->GetYard()->IsNight() || S.bRain != Me->GetYard()->IsRaining())) Me->WishWeather(S.bNight, S.bRain);
		if (S.X != Stay && !S.bKeepHands) Me->SetLamps(S.bNight);
		if (S.X != Stay) Hands = FHands();
		Along.clear(); StoppedBy.Reset(); bRing = false;
		if (AExamYard* Yard = Me->GetYard()) { Yard->Rail.Set(sim::Crossing::Mode::Off); if (S.X != Stay && !S.bKeepHands) { Yard->Others->Fleet = sim::Fleet(); bMinds = false; } }
		if (S.Trip >= 0 && !MakeTrips(*Me, S.Way)) return;
		if (S.Trip >= 0)
		{
			const sim::Trip& Q = Trips->List[S.Trip];
			Drive = Driver->Whole(Q.Id, Q.Slips, Q.Wrong, Q.Times);
			Drive.Clock = Q.Clock; Drive.Exam = !Q.Keep;
			Pupil = MakeUnique<sim::Pupil>(Drive, Me->GetSchoolCar()->Nose + Me->GetCar().S.WheelBase);
			double X = 0, Y = 0, Yaw = 0;
			Pupil->Pose(Me->GetCar().S, X, Y, Yaw);
			Me->LeadCheck(Drive, X, Y, Yaw, S.bTips);
			bRing = Q.Rings || S.Among;
			if (S.Among) { Me->SetLamps(S.bNight); Me->Meet(4 + S.Among % 2, 2, (unsigned)S.Among); Eyes.Take(Me->GetYard()->Others->Fleet, Pupil->Now_.Way); bMinds = true; }
			for (const sim::Slip& E : Q.Slips) if (E.What == "seat") Me->Misfit(true);
		}
		else if (S.Lesson)
		{
			const sim::Lesson* L = nullptr;
			for (const sim::Lesson& Q : Lessons->All) if (Q.Id == S.Lesson || Q.Id.find(S.Lesson) != std::string::npos) { L = &Q; break; }
			if (!L) { UE_LOG(LogGinza, Error, TEXT("exam check: no such lesson")); return; }
			Pupil = MakeUnique<sim::Pupil>(*L, Me->GetSchoolCar()->Nose + Me->GetCar().S.WheelBase);
			double X = 0, Y = 0, Yaw = 0;
			Pupil->Pose(Me->GetCar().S, X, Y, Yaw);
			Me->Ready(*L, X, Y, Yaw);
			if (!L->Others.empty()) Me->Meet(L->Others);
			if (L->Dark) { Me->WishWeather(true, false); Me->SetLamps(L->Lights); }
			if (L->Minds) { Eyes.Take(Me->GetYard()->Others->Fleet, Pupil->Now_.Way); bMinds = true; }
			if (S.bTest) Me->Meet({{"外周路东侧", 1, 20, 20}, {"外周路西侧", 1, 30, 20}, {"干道", -1, 14, 0}, {"1", 1, 5, 0, true}});      // far from what the learner does, for the record
			if (S.bTest) { Me->GetDesk().bKeep = true; Me->GetDesk().Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("ExamCheck-%u"), FPlatformProcess::GetCurrentProcessId())); Me->GetDesk().Begin(true, TEXT("自检")); }
			if (S.Item) Me->GetDesk().Begin(FExamDesk::EMode::Item, TEXT("自检"), false, Me->GetDesk().Items.Find(S.Item));
			Fast(Hurry);
		}
		else if (S.Route && I && Scenes[I - 1].Route && !FCStringAnsi::Strcmp(S.Route, Scenes[I - 1].Route)) Fast(Rush);
		else if (S.Route)
		{
			const sim::Route* R = Me->GetYard()->Sim.Way(S.Route);
			if (!R) { UE_LOG(LogGinza, Error, TEXT("exam check: no way %s"), S.Name); Trouble = TEXT("no such way"); }
			Pilot = sim::Pilot(R);
			double X = 0, Y = 0, Yaw = 0;
			if (R) Pilot.Pose(Me->GetCar().S, 0.1, X, Y, Yaw);
			Me->Park(X, Y, Yaw);
			Fast(Rush);
		}
		else if (S.X != Stay) Me->Park(S.X, S.Y, FMath::DegreesToRadians(S.Yaw));
		if (S.bKeepHands) {}
		else if (S.bByHand) Me->Script = nullptr;
		else if (S.Lesson || S.Trip >= 0) Me->Script = [this, Me](sim::CarInput& In) { Learn(*Me, In); };
		else if (S.Route) Me->Script = [this, Me](sim::CarInput& In) { if (Pilot.R) Follow(*Me, In); };
		else Me->Script = [this, Me, I](sim::CarInput& In) { Scenes[I].Drive(Clock, *Me, In); };
	};
	if (Now < 0)                                                             // give the shaders and Lumen time
	{
		Me->IgnorePad();
		if (Clock <= (bDrives ? 0.5 : 6)) return;
		if (bTests || bShows) { AExamYard::Get(GetWorld())->Open(TEXT("course")); Me->GoTo(0); Course = -1; }
		if (bTests) AddTests(*Me);
		Start(0);
		return;
	}
	if (bShot) { if (!FScreenshotRequest::IsScreenshotRequested()) Start(Now + 1); return; }
	const FScene& S = Scenes[Now];
	if (S.bByHand) { sim::CarInput Unused; S.Drive(Clock, *Me, Unused); }
	if (S.Trip >= 0 && Trips->List[S.Trip].Again && Me->GetAsk() == AExamPawn::EAsk::Stopped && StoppedBy.IsEmpty() && Clock > 1)      // once more from the last good place, now without a mistake
	{
		const sim::Trip& Q = Trips->List[S.Trip];
		const FExamDesk& D = Me->GetDesk();
		StoppedBy = UTF8_TO_TCHAR(D.Judge.Paper.Ended()->R->Key.c_str());
		if (Me->Answer(AExamPawn::EChoice::Again) && D.Marks.All.back().Number < Along.size())
		{
			const double Far = Along[D.Marks.All.back().Number], Front = Me->GetSchoolCar()->Nose + Me->GetCar().S.WheelBase;
			Drive = Driver->Whole(Q.Id, {}, Q.Wrong, D.Marks.All.back().Lead.Losses);      // the same way up to there
			Rest = sim::Trips::Rest(Drive, D.Lead, Me->GetCar(), Far, Front);
			Pupil = MakeUnique<sim::Pupil>(Rest, Front);
			Pupil->Place(Far);
		}
	}
	if (Clock < 0.5 || !S.Done(Clock, *Me)) return;
	FString Found;
	const bool bOk = S.Judge(*Me, Found);
	if (S.bTest) Me->GetDesk().bKeep = false;
	Failed += !bOk;
	const FString Speed = FApp::UseFixedTimeStep() ? FString() : FString::Printf(TEXT(", %.0f fps"), Frames / FMath::Max(0.001, GetWorld()->GetRealTimeSeconds() - Began));
	UE_LOG(LogGinza, Display, TEXT("exam check %s %s: %s%s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), S.Name, *Found, *Speed);
	if (bDrives) { Start(Now + 1); return; }
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / TEXT("Exam") / (FString(S.Name) + TEXT(".png")), true, false);
	bShot = true;
}
