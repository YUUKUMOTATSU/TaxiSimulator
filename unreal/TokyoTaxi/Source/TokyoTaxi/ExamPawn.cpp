#include "ExamPawn.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"

namespace
{
struct FBind { FKey Key; uint32 Act; };
struct FButton { bool bDown; uint32 Act; };
const TCHAR* GearName(sim::Gear G) { return G == sim::Gear::P ? TEXT("P") : G == sim::Gear::R ? TEXT("R") : G == sim::Gear::N ? TEXT("N") : TEXT("D"); }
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
	if (Yard) Car.Road = &Yard->Sim;
	Gauges.Against = Set->KerbTouch; Gauges.Away = Set->KerbTouch * 3; Gauges.UpShare = Set->KerbUp; Gauges.Forget = Set->RollForget;
	Hands.Fine = Set->SteerFine; Hands.Turn = Set->SteerTurn; Hands.Back = Set->SteerBack;
	Meter.Set(sim::Flag::Off);
	Super::BeginPlay();
	GoTo(0);
	SetView(0);
}

void AExamPawn::Note(const FString& Text, int32 Level)
{
	Notes.Insert({Text, Level, GetWorld()->GetTimeSeconds()}, 0);
	if (Notes.Num() > 6) Notes.SetNum(6);
	UE_LOG(LogGinza, Display, TEXT("exam: %s"), *Text);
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
	Teleport(X, Y, Yaw);
	Car.G = sim::Gear::P;
	bHand = true;
	Hands.At = 0;
	Blinker = 0;
	Gauges.Reset();
	Notes.Reset();
}

void AExamPawn::SelectGear(sim::Gear G)
{
	if (G == Car.G) return;
	if (G != sim::Gear::N && Car.Speed() > 0.3) { Note(FString::Printf(TEXT("车还在动，不能换到 %s"), GearName(G))); return; }
	Car.G = G;
}

uint32 AExamPawn::Read(sim::CarInput& In, float Dt)
{
	uint32 A = 0;
	const APlayerController* PC = GetController<APlayerController>();
	const UExamSettings* Set = GetDefault<UExamSettings>();
	PollPad(PC);
	const sim::Pad& P = PadNow;
	double Stick = -P.Lx, LookX = 0, LookY = 0;
	bool bHold = P.L3;
	In.Throttle = sim::Pedal(P.R2, Set->ThrottleFine);
	In.Brake = sim::Pedal(P.L2, Set->BrakeFine);
	if (PC)
	{
		const FBind Keys[] =
		{
			{EKeys::C, ActView}, {EKeys::Q, ActLeft}, {EKeys::E, ActRight}, {EKeys::V, ActBack}, {EKeys::H, ActHorn}, {EKeys::F1, ActHelp}, {EKeys::F2, ActHud},
			{EKeys::One, ExP}, {EKeys::Two, ExR}, {EKeys::Three, ExN}, {EKeys::Four, ExD}, {EKeys::SpaceBar, ExHand}, {EKeys::T, ExNext}, {EKeys::BackSpace, ExBack},
		};
		for (const FBind& K : Keys) if (PC->IsInputKeyDown(K.Key)) A |= K.Act;
		const auto Down = [PC](FKey X, FKey Y) { return PC->IsInputKeyDown(X) || PC->IsInputKeyDown(Y); };
		if (Down(EKeys::W, EKeys::Up)) In.Throttle = FMath::Max(In.Throttle, Set->KeyThrottle);
		if (Down(EKeys::S, EKeys::Down)) In.Brake = FMath::Max(In.Brake, Set->KeyBrake);
		else if (PC->IsInputKeyDown(EKeys::X)) In.Brake = FMath::Max(In.Brake, Set->KeyLightBrake);
		if (FMath::Abs(Stick) < 0.01) Stick = (Down(EKeys::A, EKeys::Left) ? 1 : 0) - (Down(EKeys::D, EKeys::Right) ? 1 : 0);
		bHold |= PC->IsInputKeyDown(EKeys::LeftShift);
		float Mx = 0, My = 0;
		PC->GetInputMouseDelta(Mx, My);
		LookX = Mx * 1.6; LookY = My * 1.6;
	}
	const FButton Buttons[] = {{P.Create, ActView}, {P.L1, ActLeft}, {P.R1, ActRight}, {P.Up, ExUp}, {P.Down, ExDown}, {P.Cross, ExHand}, {P.Options, ExNext}};
	for (const FButton& B : Buttons) if (B.bDown) A |= B.Act;

	Hands.Step(Stick, bHold, Dt);
	In.Steer = Hands.At;
	const bool bBoth = sim::OneFoot(In.Throttle, In.Brake);
	if (bBoth && !bBothFeet) Note(TEXT("油门和刹车一起踩：只算刹车"));
	bBothFeet = bBoth;

	// the stick is the head: let go and it looks ahead again; the mouse stays where it was left
	if (bPad || FMath::Abs(P.Rx) > 0.02f || FMath::Abs(P.Ry) > 0.02f)
	{
		LookYaw = FMath::FInterpTo(LookYaw, P.Rx * Set->LookSide, Dt, 12.0);
		LookPitch = FMath::FInterpTo(LookPitch, P.Ry * 30.0, Dt, 12.0);
	}
	LookYaw = FMath::Clamp(LookYaw + LookX, -Set->LookSide, Set->LookSide);
	LookPitch = FMath::Clamp(LookPitch + LookY, -45.0, 40.0);

	if (Script)
	{
		In = sim::CarInput();
		LookYaw = LookPitch = 0;
		Script(In);
		A = 0;
	}
	In.HandBrake = bHand;
	Pedals = In;
	return A;
}

void AExamPawn::Press(uint32 E)
{
	if (E & ActView)
	{
		if (bTop) { SetTopView(false); SetView(0); }
		else if (View == 2) SetTopView(true);
		else SetView(View + 1);
	}
	ATaxiPawn::Press(E & (ActLeft | ActRight | ActHud | ActHelp));
	if (E & ExUp) SelectGear((sim::Gear)FMath::Max(0, (int32)Car.G - 1));
	if (E & ExDown) SelectGear((sim::Gear)FMath::Min(3, (int32)Car.G + 1));
	if (E & ExP) SelectGear(sim::Gear::P);
	if (E & ExR) SelectGear(sim::Gear::R);
	if (E & ExN) SelectGear(sim::Gear::N);
	if (E & ExD) SelectGear(sim::Gear::D);
	if (E & ExHand) bHand = !bHand;
	if (E & ExNext) GoTo(Spot + 1);
	if (E & ExBack) GoTo(Spot);
}

void AExamPawn::Drive(const sim::CarInput& In, float Dt)
{
	ATaxiPawn::Drive(In, Dt);
	Gauges.Step(Car);
	for (const sim::KerbEvent& E : Gauges.News)
	{
		const FString Kerb = Yard ? Yard->KerbName(E.Kerb) : FString();
		if (E.Is == sim::Contact::Clear) { Note(FString::Printf(TEXT("%s 离开路缘"), WheelName(E.Wheel))); continue; }
		if (E.Was == sim::Contact::Up) { Note(FString::Printf(TEXT("%s 退回路面，还贴着路缘"), WheelName(E.Wheel))); continue; }
		const bool bUp = E.Is == sim::Contact::Up;
		Note(FString::Printf(TEXT("%s %s「%s」  %.1f km/h"), WheelName(E.Wheel), bUp ? TEXT("压上") : TEXT("碰到"), *Kerb, FMath::Abs(E.Kmh)), bUp ? 2 : 1);
		Bump = FMath::Max(Bump, bUp ? 0.9f : 0.35f);
	}
}

double AExamPawn::GroundZ(double X, double Y, double From) const { return Yard ? Yard->Sim.Under(X, Y, Car.Yaw).Z : 0.0; }

void AExamPawn::Camera(float Dt)
{
	if (!bTop) { ATaxiPawn::Camera(Dt); return; }
	Eye->SetWorldLocationAndRotation(Ginza::Pos(Car.X, Car.Y, Body + 9.0), FRotator(-90, Ginza::Yaw(Car.Yaw).Yaw, 0));
	Eye->SetFieldOfView(70.f);
	bSnap = false;
}
