#include "ExamPawn.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"
#include "SchoolCar.h"
#include "TaxiSynth.h"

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
	School = NewObject<USchoolCar>(this);
	School->RegisterComponent();
	const bool bCar = School->Load(Shape, Car.S);
	Dash.Idle = Dash.Rpm = School->Idle;
	if (Yard) { Yard->Sim.Radius = Car.S.Tyre; Yard->Sim.Half = School->TyreWidth / 2; Car.Road = &Yard->Sim; }
	Gauges.Against = Set->KerbTouch; Gauges.Away = Set->KerbTouch * 3; Gauges.UpShare = Set->KerbUp; Gauges.Forget = Set->RollForget;
	Hands.Fine = Set->SteerFine; Hands.Turn = Set->SteerTurn; Hands.Back = Set->SteerBack;
	Meter.Set(sim::Flag::Off);
	Super::BeginPlay();
	GoTo(0);
	SetView(0);
	if (!bCar) Note(TEXT("教习车还没有生成：先运行 build.ps1 -Area exam"), 2);
}

void AExamPawn::BuildCar()
{
	School->Build(Chassis);
	for (int32 I = 0; I < 4; ++I) Wheel[I] = Ginza::AddMesh(this, Axles, TEXT("School/wheel"));
	TailLamp = Ginza::Lamp(School->GetShell(), TEXT("tail_lamp"));
	HeadLamp = Ginza::Lamp(School->GetShell(), TEXT("head_lamp"));
	AmberLeft = Ginza::Lamp(School->GetGlass(), TEXT("amber_lens_l"));
	AmberRight = Ginza::Lamp(School->GetGlass(), TEXT("amber_lens_r"));
}

void AExamPawn::Tick(float Dt)
{
	Super::Tick(Dt);
	Sound->Rpm = (float)Dash.Rpm;
	Sound->bBlink = bHazard || (Blinker && Dash.Live());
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
	bHazard = false;
	Dash.Key = sim::Dash::Power::Run; Dash.Belt = true; Dash.Kmh = 0;
	Gauges.Reset();
	Notes.Reset();
	Hits.Reset();
}

void AExamPawn::SelectGear(sim::Gear G)
{
	if (G == Car.G) return;
	if (G != sim::Gear::N && Car.Speed() > 0.3) { Note(FString::Printf(TEXT("车还在动，不能换到 %s"), GearName(G))); return; }
	Car.G = G;
	++Sound->Knocks;
}

void AExamPawn::Shift(sim::Gear G)
{
	if (Car.G == sim::Gear::P && G != sim::Gear::P && (Pedals.Brake < 0.02 || !Dash.Live())) { Note(Dash.Live() ? TEXT("挡杆锁在 P：先踩住刹车") : TEXT("挡杆锁在 P：先踩住刹车按启动键")); return; }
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

void AExamPawn::PushStart()
{
	++Sound->Knocks;
	switch (Dash.Button(Car, Pedals.Brake))
	{
	case sim::Dash::Press::Started: Note(TEXT("发动机启动")); break;
	case sim::Dash::Press::Stopped: Note(TEXT("熄火，电源关闭")); break;
	case sim::Dash::Press::NeedP: Note(Dash.Runs() ? TEXT("停稳挂到 P 才能熄火") : TEXT("挂到 P 才能启动")); break;
	default: Note(TEXT("只通了电：踩住刹车再按才启动")); break;
	}
}

void AExamPawn::Lamps(float Dt)
{
	const int32 Lever = Blinker;
	if (!Dash.Live()) Blinker = 0;                                           // the lever stays where it is, but nothing flashes
	ATaxiPawn::Lamps(Dt);
	if (!Dash.Live()) Blinker = Lever;
	else if (Lever && !Blinker) ++Sound->Knocks;                             // it sprang back
	Ginza::Glow(TailLamp, Pedals.Brake > 0.02 ? 6.f : bLampsShown ? 1.f : 0.f);
	FCabin In;
	In.Wheel = Car.WheelTurn();
	In.Throttle = Pedals.Throttle; In.Brake = Pedals.Brake;
	In.Stalk = Blinker; In.Gear = Car.G;
	In.bHazard = bHazard; In.bHand = bHand; In.bLamps = bLampsShown;
	In.bFlashLeft = bBlinkOn && (bHazard || Blinker > 0); In.bFlashRight = bBlinkOn && (bHazard || Blinker < 0);
	School->Show(In, Dash, Car, Dt);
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
			{EKeys::I, ExStart}, {EKeys::B, ExBelt}, {EKeys::G, ExHazard}, {EKeys::F, ActLamps},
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
	const FButton Buttons[] = {{P.Create, ActView}, {P.L1, ActLeft}, {P.R1, ActRight}, {P.Up, ExUp}, {P.Down, ExDown}, {P.Cross, ExHand}, {P.Options, ExNext}, {P.Triangle, ExStart}, {P.Right, ExBelt}, {P.Square, ExHazard}};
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
	ATaxiPawn::Press(E & (ActLamps | ActHud | ActHelp));
	if (E & ActLeft) SetBlinker(Blinker == 1 ? 0 : 1);
	if (E & ActRight) SetBlinker(Blinker == -1 ? 0 : -1);
	if (E & ExUp) Shift((sim::Gear)FMath::Max(0, (int32)Car.G - 1));
	if (E & ExDown) Shift((sim::Gear)FMath::Min(3, (int32)Car.G + 1));
	if (E & ExP) Shift(sim::Gear::P);
	if (E & ExR) Shift(sim::Gear::R);
	if (E & ExN) Shift(sim::Gear::N);
	if (E & ExD) Shift(sim::Gear::D);
	if (E & ExHand) SetHandBrake(!bHand);
	if (E & ExStart) PushStart();
	if (E & ExBelt) SetBelt(!Dash.Belt);
	if (E & ExHazard) { bHazard = !bHazard; BlinkClock = 0; ++Sound->Knocks; }
	if (E & ExNext) GoTo(Spot + 1);
	if (E & ExBack) GoTo(Spot);
}

void AExamPawn::Drive(const sim::CarInput& In, float Dt)
{
	Car.Engine = Dash.Runs();
	ATaxiPawn::Drive(In, Dt);
	Dash.Step(Car, In.Throttle, Dt);
	const double Was = Driven;
	Driven += FMath::Abs(Car.U) * Dt;
	if (Was < 5 && Driven >= 5) bShowHelp = false;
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

void AExamPawn::Struck(const UPrimitiveComponent* What, double Lost)
{
	const FString Name = Yard ? Yard->SolidName(What) : FString();
	if (Name.IsEmpty()) return;
	const double Clock = GetWorld()->GetTimeSeconds();
	if (!Hits.Num() || Hits.Last() != Name || Clock - LastHit > 1.5)          // leaning against it is one touch, not one in every frame
	{
		Hits.Add(Name);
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
	if (FreeAngle > 0)
	{
		const FVector From = Ginza::Pos(FreeFrom.X, FreeFrom.Y, FreeFrom.Z);
		Eye->SetWorldLocationAndRotation(From, (Ginza::Pos(FreeTo.X, FreeTo.Y, FreeTo.Z) - From).Rotation());
		Eye->SetFieldOfView(FreeAngle);
		bSnap = false;
		return;
	}
	if (!bTop)
	{
		ATaxiPawn::Camera(Dt);
		if (View != 0) return;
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
