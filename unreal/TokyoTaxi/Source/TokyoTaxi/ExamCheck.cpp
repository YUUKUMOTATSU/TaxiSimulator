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
	const auto Cut = [](double, AExamPawn& Me, sim::CarInput& In) { Go(Me); In.Steer = Me.GetCar().X > 10.9 ? 1 : 0; if (Me.GetGauges().Wheel[2].Rolled > 0.25) In.Brake = 0.5; };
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
