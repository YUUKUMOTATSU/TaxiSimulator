#include "ExamCheck.h"
#include "Engine/World.h"
#include "ExamPawn.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "SchoolCar.h"
#include "UnrealClient.h"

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
	static const TCHAR* Gears[] = {TEXT("P"), TEXT("R"), TEXT("N"), TEXT("D")};
	return FString::Printf(TEXT("%s, handbrake %s, brake %.1f %%, wheel %.0f deg, blinker %d, %.1f km/h"), Gears[(int32)Me.GetCar().G], Me.IsHandBrakeOn() ? TEXT("on") : TEXT("off"), Me.GetBrake() * 100, FMath::RadiansToDegrees(Me.GetCar().WheelTurn()), Me.GetBlinker(), Me.GetCar().Kmh());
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
void Go(AExamPawn& Me, sim::Gear G = sim::Gear::D) { Me.SelectGear(G); Me.SetHandBrake(false); }
}

// The car is calculated in steps of 4 ms whatever the clock does, so the scenes may run fast.
static constexpr float Hurry = 3.f;

AExamCheck::AExamCheck()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void AExamCheck::BeginPlay()
{
	Super::BeginPlay();
	Add();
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

void AExamCheck::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AExamPawn* Me = PC ? Cast<AExamPawn>(PC->GetPawn()) : nullptr;
	if (!Me || !Me->GetYard()) return;
	Clock += Dt;
	++Frames;
	if (Now >= Scenes.Num()) { if (Clock > 1.5) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); return; }
	const auto Start = [this, Me](int32 I)
	{
		Now = I; Clock = 0; Frames = 0; bShot = false;
		Began = GetWorld()->GetRealTimeSeconds();
		UGameplayStatics::SetGlobalTimeDilation(this, Now < Scenes.Num() ? Hurry : 1.f);
		if (Now >= Scenes.Num())
		{
			UE_LOG(LogGinza, Display, TEXT("exam check: %d of %d passed"), Scenes.Num() - Failed, Scenes.Num());
			return;
		}
		const FScene& S = Scenes[Now];
		Me->SetTopView(S.View == 3);
		if (S.View < 3) Me->SetView(S.View);
		Me->NameSpot(S.Spot);
		Me->bShowHelp = false;
		if (S.X != Stay) Me->Park(S.X, S.Y, FMath::DegreesToRadians(S.Yaw));
		if (S.bByHand) Me->Script = nullptr;
		else Me->Script = [this, Me, I](sim::CarInput& In) { Scenes[I].Drive(Clock, *Me, In); };
	};
	if (Now < 0) { if (Clock > 6) Start(0); return; }                       // give the shaders and Lumen time
	if (bShot) { if (!FScreenshotRequest::IsScreenshotRequested()) Start(Now + 1); return; }
	const FScene& S = Scenes[Now];
	if (S.bByHand) { sim::CarInput Unused; S.Drive(Clock, *Me, Unused); }
	if (Clock < 0.5 || !S.Done(Clock, *Me)) return;
	FString Found;
	const bool bOk = S.Judge(*Me, Found);
	Failed += !bOk;
	UE_LOG(LogGinza, Display, TEXT("exam check %s %s: %s, %.0f fps"), bOk ? TEXT("ok  ") : TEXT("FAIL"), S.Name, *Found, Frames / FMath::Max(0.001, GetWorld()->GetRealTimeSeconds() - Began));
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / TEXT("Exam") / (FString(S.Name) + TEXT(".png")), true, false);
	bShot = true;
}
