#include "TaxiPawn.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CityDirector.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GinzaUnits.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TaxiSynth.h"

namespace
{
constexpr double SteerTilt = 0.42;
struct FBind { FKey Key; uint32 Act; };
struct FButton { bool bDown; uint32 Act; };
double Smooth(double T) { T = FMath::Clamp(T, 0.0, 1.0); return T * T * (3 - 2 * T); }
}

ATaxiPawn::ATaxiPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->SetBoxExtent(Shape.Hull);
	Hull->SetCollisionProfileName(TEXT("Pawn"));
	Hull->SetMobility(EComponentMobility::Movable);
	RootComponent = Hull;
	Axles = CreateDefaultSubobject<USceneComponent>(TEXT("Axles"));
	Axles->SetupAttachment(Hull);
	Chassis = CreateDefaultSubobject<USceneComponent>(TEXT("Chassis"));
	Chassis->SetupAttachment(Axles);
	Eye = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
	Eye->SetupAttachment(Hull);
	Eye->SetUsingAbsoluteLocation(true);
	Eye->SetUsingAbsoluteRotation(true);
	Sound = CreateDefaultSubobject<UTaxiSynth>(TEXT("Sound"));
	Sound->SetupAttachment(Hull);
	for (int32 I = 0; I < 2; ++I)
	{
		Beam[I] = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("Beam%d"), I));
		Beam[I]->SetupAttachment(Chassis);
		Beam[I]->SetRelativeLocationAndRotation(Shape.Beam * FVector(1, I ? 1 : -1, 1), FRotator(-2.2, I ? 1.5 : -1.5, 0));
		Beam[I]->IntensityUnits = ELightUnits::Lumens;
		Beam[I]->Intensity = 1500;
		Beam[I]->AttenuationRadius = 6000;
		Beam[I]->OuterConeAngle = 38;
		Beam[I]->InnerConeAngle = 6;
		Beam[I]->SourceRadius = 5;
		Beam[I]->SetVisibility(false);
	}
}

void ATaxiPawn::BeginPlay()
{
	Super::BeginPlay();
	City = ACityDirector::Get(GetWorld());
	Hull->SetBoxExtent(Shape.Hull);
	for (int32 I = 0; I < 2; ++I) Beam[I]->SetRelativeLocation(Shape.Beam * FVector(1, I ? 1 : -1, 1));
	BuildCar();
	const FVector P = GetActorLocation();
	Teleport(P.X / 100, -P.Y / 100, -FMath::DegreesToRadians(GetActorRotation().Yaw));
	Sound->Start();
}

/** F1 to F5 and the semicolon switch the engine's debug views (wireframe, unlit...) in every build but Shipping; here they belong to the game. */
void ATaxiPawn::PossessedBy(AController* Driver)
{
	Super::PossessedBy(Driver);
	const APlayerController* PC = Cast<APlayerController>(Driver);
	if (!PC || !PC->PlayerInput) return;
	PC->PlayerInput->DebugExecBindings.RemoveAll([](const FKeyBind& B) { return B.Key == EKeys::F1 || B.Key == EKeys::F2 || B.Key == EKeys::F3 || B.Key == EKeys::F4 || B.Key == EKeys::F5 || B.Key == EKeys::Semicolon; });
}

void ATaxiPawn::BuildCar()
{
	const FString Id = TEXT("car00");
	UStaticMeshComponent* Shell = Ginza::AddMesh(this, Chassis, Id + TEXT("_body"));
	UStaticMeshComponent* Glass = Ginza::AddMesh(this, Chassis, Id + TEXT("_body_glass"));
	Ginza::AddMesh(this, Chassis, Id + TEXT("_interior"));
	Ginza::AddMesh(this, Chassis, Id + TEXT("_interior_glass"));
	UStaticMeshComponent* Sign = Ginza::AddMesh(this, Chassis, Id + TEXT("_andon"), Ginza::Pos(0.3, 0, 1.752));
	for (const TCHAR* N : {TEXT("_door"), TEXT("_door_glass")})
		if (UStaticMeshComponent* D = Ginza::AddMesh(this, Chassis, Id + N)) Doors.Add(D);
	Steering = Ginza::AddMesh(this, Chassis, Id + TEXT("_steer"), Ginza::Pos(0.63, -0.36, 0.925));
	for (int32 I = 0; I < 4; ++I) Wheel[I] = Ginza::AddMesh(this, Axles, Id + TEXT("_wheel"));
	TailLamp = Ginza::Lamp(Shell, TEXT("tail_lamp"));
	HeadLamp = Ginza::Lamp(Shell, TEXT("head_lamp"));
	AmberLeft = Ginza::Lamp(Glass, TEXT("amber_lens_l"));
	AmberRight = Ginza::Lamp(Glass, TEXT("amber_lens_r"));
	Andon = Ginza::Lamp(Sign, TEXT("sign_white_soft"));

	for (int32 I = 0; I < 10; ++I) DigitMesh.Add(Ginza::LoadMesh(this, FString::Printf(TEXT("digit_%d"), I)));
	for (int32 I = 0; I < 5; ++I)                                        // I counts from the right; the driver's right is +Y
	{
		Digits[I] = Ginza::AddMesh(this, Chassis, TEXT("digit_0"), Ginza::Pos(0.7835, 0.05, 1.03) + FVector(0, 4.4 - 2.2 * I, 0));
		if (Digits[I]) Digits[I]->SetVisibility(false);
	}
	const TCHAR* Names[4] = {TEXT("flag_vacant"), TEXT("flag_hired"), TEXT("flag_pay"), TEXT("flag_off")};
	for (int32 I = 0; I < 4; ++I)
	{
		Flags[I] = Ginza::AddMesh(this, Chassis, Names[I]);
		if (Flags[I]) Flags[I]->SetVisibility(false);
	}
}

FVector ATaxiPawn::GetDrive() const
{
	const double C = std::cos(Car.Yaw), S = std::sin(Car.Yaw);
	return FVector(Car.U * C - Car.V * S, -(Car.U * S + Car.V * C), 0);
}

double ATaxiPawn::GroundZ(double X, double Y, double From) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(GinzaWheel), true, this);
	const FVector P = Ginza::Pos(X, Y);
	return GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, From * 100 + 60), P + FVector(0, 0, From * 100 - 120), ECC_Visibility, Q) ? H.ImpactPoint.Z / 100 : 0.0;
}

void ATaxiPawn::Teleport(double X, double Y, double Yaw)
{
	Car.X = X; Car.Y = Y; Car.Yaw = Yaw;
	Car.U = Car.V = Car.R = Car.Steer = Car.Pitch = Car.Roll = Car.PitchV = Car.RollV = 0;
	SetActorLocationAndRotation(Ginza::Pos(X + Shape.HullAhead * std::cos(Yaw), Y + Shape.HullAhead * std::sin(Yaw), Shape.HullZ), Ginza::Yaw(Yaw), false, nullptr, ETeleportType::TeleportPhysics);
	Body = 0.15;
	Ground(0, true);
	bSnap = true;
}

void ATaxiPawn::Tick(float DtIn)
{
	Super::Tick(DtIn);
	const float Dt = FMath::Min(DtIn, 1.f / 15);
	if (!City) City = ACityDirector::Get(GetWorld());
	if (City) Meter.T = City->Tariff;
	sim::CarInput In;
	const uint32 Now = Read(In, DtIn);
	Press(Now & ~Held);
	Held = Now;
	Drive(In, Dt);
	Ground(Dt, false);
	Place(Dt);
	Lamps(Dt);
	ShowMeter();
	Camera(DtIn);

	Sound->Speed = (float)FMath::Abs(Car.U);
	Sound->Pull = (float)FMath::Abs(Car.Pull);
	Sound->Slip = Car.Slipping ? 1.f : 0.f;
	Sound->Inside = IsInside() ? 1.f : 0.f;
	Sound->bHorn = (Now & ActHorn) != 0;
	Sound->bBlink = Blinker != 0 || bHazard;
	if (City) { Sound->Rain = City->RainNow(); Sound->Wet = City->Wetness(); }
	Bump = FMath::FInterpTo(Bump, 0.f, Dt, 8.f);
	const FColor Bar = Meter.State == sim::Flag::Hired ? FColor(0, 90, 255) : Meter.State == sim::Flag::Pay ? FColor(255, 160, 0) : Meter.State == sim::Flag::Off ? FColor(30, 30, 30) : FColor(255, 20, 0);
	if (bPad) Pad.Feel(GetWorld()->GetRealTimeSeconds(), FMath::Min(1.f, Bump), Car.Slipping ? 0.35f : FMath::Min(0.12f, (float)FMath::Abs(Car.U) * 0.003f), Bar, 0.35f);
}

void ATaxiPawn::PollPad(const APlayerController* PC)
{
	bPad = !bNoPad && Pad.Poll(GetWorld()->GetRealTimeSeconds(), PadNow);
	if (bPad || !PC) return;
	PadNow = sim::Pad();                                                 // any XInput pad
	const auto Axis = [PC](FKey K) { const float V = PC->GetInputAnalogKeyState(K); return FMath::Abs(V) < 0.1f ? 0.f : V; };
	PadNow.Lx = Axis(EKeys::Gamepad_LeftX); PadNow.Ly = Axis(EKeys::Gamepad_LeftY); PadNow.Rx = Axis(EKeys::Gamepad_RightX); PadNow.Ry = Axis(EKeys::Gamepad_RightY);
	PadNow.L2 = Axis(EKeys::Gamepad_LeftTriggerAxis); PadNow.R2 = Axis(EKeys::Gamepad_RightTriggerAxis);
	PadNow.Cross = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom); PadNow.Circle = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
	PadNow.Square = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left); PadNow.Triangle = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top);
	PadNow.L1 = PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder); PadNow.R1 = PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder);
	PadNow.L3 = PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick); PadNow.R3 = PC->IsInputKeyDown(EKeys::Gamepad_RightThumbstick);
	PadNow.Up = PC->IsInputKeyDown(EKeys::Gamepad_DPad_Up); PadNow.Down = PC->IsInputKeyDown(EKeys::Gamepad_DPad_Down);
	PadNow.Left = PC->IsInputKeyDown(EKeys::Gamepad_DPad_Left); PadNow.Right = PC->IsInputKeyDown(EKeys::Gamepad_DPad_Right);
	PadNow.Create = PC->IsInputKeyDown(EKeys::Gamepad_Special_Left); PadNow.Options = PC->IsInputKeyDown(EKeys::Gamepad_Special_Right);
}

uint32 ATaxiPawn::Read(sim::CarInput& In, float Dt)
{
	uint32 A = 0;
	const APlayerController* PC = GetController<APlayerController>();
	PollPad(PC);
	double LookX = 0, LookY = 0;
	if (PC)
	{
		const FBind Keys[] =
		{
			{EKeys::C, ActView}, {EKeys::T, ActMeter}, {EKeys::G, ActDoor}, {EKeys::B, ActOff}, {EKeys::R, ActGear}, {EKeys::Q, ActLeft}, {EKeys::E, ActRight}, {EKeys::F, ActLamps},
			{EKeys::H, ActHorn}, {EKeys::V, ActBack}, {EKeys::N, ActTime}, {EKeys::K, ActRain}, {EKeys::P, ActPilot}, {EKeys::BackSpace, ActReset}, {EKeys::F1, ActHelp}, {EKeys::F2, ActHud},
		};
		for (const FBind& K : Keys) if (PC->IsInputKeyDown(K.Key)) A |= K.Act;
		const auto Down = [PC](FKey X, FKey Y) { return PC->IsInputKeyDown(X) || PC->IsInputKeyDown(Y); };
		In.Throttle = Down(EKeys::W, EKeys::Up) ? 0.85 : 0;
		In.Brake = Down(EKeys::S, EKeys::Down) ? 0.7 : 0;
		In.Steer = (Down(EKeys::A, EKeys::Left) ? 1 : 0) - (Down(EKeys::D, EKeys::Right) ? 1 : 0);
		In.HandBrake = PC->IsInputKeyDown(EKeys::SpaceBar);
		In.Keys = true;
		float Mx = 0, My = 0;
		PC->GetInputMouseDelta(Mx, My);
		LookX = Mx * 1.6; LookY = My * 1.6;
	}
	const sim::Pad& P = PadNow;
	const FButton Buttons[] = {{P.Up, ActView}, {P.Triangle, ActMeter}, {P.Square, ActDoor}, {P.Create, ActOff}, {P.Right, ActGear}, {P.L1, ActLeft}, {P.R1, ActRight}, {P.Left, ActLamps},
		{P.L3, ActHorn}, {P.R3, ActBack}, {P.Touch, ActTime}, {P.Down, ActRain}, {P.Options, ActPilot}};
	for (const FButton& B : Buttons) if (B.bDown) A |= B.Act;
	if (FMath::Abs(P.Lx) > 0.02f || P.L2 > 0.02f || P.R2 > 0.02f) bDrivenByKeys = false;
	else if (In.Throttle > 0 || In.Brake > 0 || In.Steer != 0) bDrivenByKeys = true;
	if (!bDrivenByKeys)
	{
		In.Throttle = FMath::Max(In.Throttle, (double)P.R2);
		In.Brake = FMath::Max(In.Brake, (double)P.L2 * P.L2 * 0.4 + P.L2 * 0.6);
		if (In.Steer == 0)                                               // finer around the centre, less lock at speed
		{
			const double X = -P.Lx, Q = FMath::Sign(X) * FMath::Pow(FMath::Abs(X), 1.7);
			In.Steer = Q / (1 + FMath::Square(Car.U / 11));
			In.Keys = false;
		}
	}
	In.HandBrake |= P.Cross;
	LookX += P.Rx * 150 * Dt; LookY += P.Ry * 90 * Dt;
	if (LookX != 0 || LookY != 0) IdleLook = 0; else IdleLook += Dt;
	if (City && City->Touring()) LookX = LookY = 0;                      // a mouse that moves during the tour must not turn the pictures
	LookYaw = FMath::Clamp(LookYaw + LookX, -160.0, 160.0);
	LookPitch = FMath::Clamp(LookPitch + LookY, -45.0, 40.0);
	if (IdleLook > 2.5 && FMath::Abs(Car.U) > 2) { LookYaw = FMath::FInterpTo(LookYaw, 0.0, Dt, 3.0); LookPitch = FMath::FInterpTo(LookPitch, 0.0, Dt, 3.0); }

	if (In.Throttle > 0.3 || In.Brake > 0.3) bPilot = false;              // the driver takes over
	if (bPilot && City && !City->Traffic.Lanes.empty())
	{
		const sim::Blocker Me{Car.X, Car.Y, Car.Yaw, 0, 0, 2.15, 2.25, 0.86};
		City->Traffic.Pilot(Me, Car.U, City->Signals, In.Throttle, In.Brake, In.Steer);
		In.Keys = In.HandBrake = false;
		if (Car.G != sim::Gear::D && FMath::Abs(Car.U) < 0.5) Car.G = sim::Gear::D;
	}
	return A;
}

void ATaxiPawn::Press(uint32 E)
{
	using sim::Flag;
	if (E & ActView) SetView(View + 1);
	if (E & ActMeter)
	{
		Meter.Set(Meter.State == Flag::Vacant || Meter.State == Flag::Off ? Flag::Hired : Meter.State == Flag::Hired ? Flag::Pay : Flag::Vacant);
		++Sound->Beeps;
	}
	if (E & ActOff && Meter.State != Flag::Hired && Meter.State != Flag::Pay) { Meter.Set(Meter.State == Flag::Off ? Flag::Vacant : Flag::Off); ++Sound->Beeps; }
	if (E & ActDoor && (DoorWant > 0.5f || Car.Speed() < 0.3)) DoorWant = DoorWant > 0.5f ? 0.f : 1.f;
	if (E & ActGear && FMath::Abs(Car.U) < 0.6) Car.G = Car.G == sim::Gear::R ? sim::Gear::D : sim::Gear::R;
	if (E & ActLeft) { Blinker = Blinker == 1 ? 0 : 1; BlinkClock = BlinkTurned = 0; }
	if (E & ActRight) { Blinker = Blinker == -1 ? 0 : -1; BlinkClock = BlinkTurned = 0; }
	if (E & ActLamps) { bLampsOn = !(bLampsAuto ? City && City->LampsOn() : bLampsOn); bLampsAuto = false; }
	if (E & ActPilot) bPilot = !bPilot;
	if (E & ActHud) bShowHud = !bShowHud;
	if (E & ActHelp) bShowHelp = !bShowHelp;
	if (City)
	{
		if (E & ActTime) { City->NextTime(); bLampsAuto = true; }
		if (E & ActRain) City->ToggleRain();
		if (E & ActReset) { double X, Y, A; City->Nearest(Car.X, Car.Y, Car.Yaw, X, Y, A); Teleport(X, Y, A); }
	}
}

void ATaxiPawn::Drive(const sim::CarInput& InWanted, float Dt)
{
	sim::CarInput In = InWanted;
	if (DoorNow > 0.02f) { In.Throttle = 0; In.Brake = FMath::Max(In.Brake, 0.5); if (Car.G == sim::Gear::R) Swap(In.Throttle, In.Brake); }   // interlock, as on the real car
	if (City) Car.Grip = FMath::Lerp(1.0, 0.70, (double)City->Wetness());
	const double X0 = Car.X, Y0 = Car.Y;
	Car.Step(In, Dt);

	// the box carries the collision: its middle is that of the body, a little off the centre of gravity
	const double Ax = Shape.HullAhead * std::cos(Car.Yaw), Ay = Shape.HullAhead * std::sin(Car.Yaw);
	const auto Box = [this, Ax, Ay] { return Ginza::Pos(Car.X + Ax, Car.Y + Ay, Shape.HullZ + Body); };
	FHitResult H;
	SetActorLocationAndRotation(Box(), Ginza::Yaw(Car.Yaw), true, &H);
	for (int32 Try = 0; Try < 3 && H.bBlockingHit; ++Try)
	{
		FVector N = H.Normal;
		N.Z = 0;
		if (!N.Normalize()) break;
		double Vx = 0, Vy = 0;
		if (City) City->TrafficVelocity(H.GetComponent(), Vx, Vy);
		const double Lost = Car.Hit(N.X, -N.Y, Vx, Vy);
		Struck(H.GetComponent(), Lost);
		if (Lost > 0.4) Bump = FMath::Max(Bump, (float)FMath::Min(1.0, Lost / 5));
		const FVector Want = Box(), Here = GetActorLocation();
		FVector Rest = H.bStartPenetrating ? N * (H.PenetrationDepth + 0.5) : FVector::VectorPlaneProject(Want - Here, N) + N * 0.1;
		Rest.Z = 0;
		const bool bPushedOut = H.bStartPenetrating;
		H = FHitResult();
		SetActorLocation(Here + Rest, !bPushedOut, &H, bPushedOut ? ETeleportType::TeleportPhysics : ETeleportType::None);
		const FVector P = GetActorLocation();
		Car.X = P.X / 100 - Ax; Car.Y = -P.Y / 100 - Ay;
	}
	if (Meter.Run(std::hypot(Car.X - X0, Car.Y - Y0), Dt, FMath::Abs(Car.Kmh()), City ? City->Hour() : 12.0)) ++Sound->Beeps;

	if (!City) return;
	City->Blockers.assign(1, sim::Blocker{Car.X, Car.Y, Car.Yaw, Car.U * std::cos(Car.Yaw), Car.U * std::sin(Car.Yaw), 2.2, 2.3, 0.87});
	// the slice ends here: fade out and come back in the opposite direction
	APlayerController* PC = GetController<APlayerController>();
	if (FadeClock < 0)
	{
		double X, Y, A;
		if (City->TurnBack(Car.X, Car.Y, Car.Yaw, X, Y, A)) { FadeClock = 0; if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0, 1, 0.35f, FLinearColor::Black, false, true); }
	}
	else if ((FadeClock += Dt) > 0.4)
	{
		double X, Y, A;
		const double U = FMath::Max(Car.U, 0.0);
		if (City->TurnBack(Car.X, Car.Y, Car.Yaw, X, Y, A)) { Teleport(X, Y, A); Car.U = FMath::Min(U, 8.0); }
		else City->Nearest(Car.X, Car.Y, Car.Yaw, X, Y, A), Teleport(X, Y, A);
		FadeClock = -1;
		if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, 0.5f, FLinearColor::Black, false, false);
	}
}

void ATaxiPawn::Ground(float Dt, bool bSnapNow)
{
	const double C = std::cos(Car.Yaw), S = std::sin(Car.Yaw), Mx = Car.X - Shape.CgAhead * C, My = Car.Y - Shape.CgAhead * S;
	double H[4];
	for (int32 I = 0; I < 4; ++I)                                        // front left, front right, rear left, rear right
	{
		const double Lx = I < 2 ? Shape.Axle : -Shape.Axle, Ly = I % 2 ? -Shape.HalfTrack : Shape.HalfTrack;
		H[I] = GroundZ(Mx + Lx * C - Ly * S, My + Lx * S + Ly * C, Body);
		const double Jump = FMath::Abs(H[I] - Wheels[I]);
		if (!bSnapNow && Jump > 0.05 && Car.Speed() > 1) Bump = FMath::Max(Bump, (float)FMath::Min(0.7, Jump * Car.Speed() * 0.6));
		Wheels[I] = bSnapNow ? H[I] : Wheels[I] + (H[I] - Wheels[I]) * FMath::Min(1.0, Dt * 26.0);
	}
	const double Mean = (Wheels[0] + Wheels[1] + Wheels[2] + Wheels[3]) / 4, K = bSnapNow ? 1.0 : FMath::Min(1.0, Dt * 11.0);
	Body += (Mean - Body) * K;
	BodyPitch += (std::atan2(Wheels[0] + Wheels[1] - Wheels[2] - Wheels[3], 4 * Shape.Axle) - BodyPitch) * K;
	BodyRoll += (std::atan2(Wheels[0] + Wheels[2] - Wheels[1] - Wheels[3], 4 * Shape.HalfTrack) - BodyRoll) * K;
}

void ATaxiPawn::Place(float Dt)
{
	const FVector P = GetActorLocation();
	Axles->SetRelativeLocation(FVector(-(Shape.CgAhead + Shape.HullAhead) * 100, 0, -P.Z + Body * 100));
	const double Buzz = std::sin(GetWorld()->GetTimeSeconds() * 31) * 0.0009 * FMath::Min(Car.Speed() / 12, 1.0);
	Chassis->SetRelativeLocation(FVector(0, 0, Buzz * 100));
	Chassis->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(BodyPitch - Car.Pitch), 0, FMath::RadiansToDegrees(BodyRoll + Car.Roll)));
	const double Spin = FMath::RadiansToDegrees(Car.Spin), Turn = -FMath::RadiansToDegrees(Car.Steer);
	for (int32 I = 0; I < 4; ++I)
	{
		if (!Wheel[I]) continue;
		const bool bRight = I % 2 == 1;
		Wheel[I]->SetRelativeLocation(Ginza::Pos(I < 2 ? Shape.Axle : -Shape.Axle, bRight ? -Shape.HalfTrack : Shape.HalfTrack, Shape.Tyre + Wheels[I] - Body));
		Wheel[I]->SetRelativeRotation(FRotator(bRight ? Spin : -Spin, (I < 2 ? Turn : 0) + (bRight ? 180 : 0), 0).Quaternion());   // the mesh shows its outside to the left
	}
	if (Steering) Steering->SetRelativeRotation(FQuat(FVector(std::cos(SteerTilt), 0, std::sin(SteerTilt)), Car.WheelTurn()));

	// rear left door: out by a hand's breadth, then back along the body
	if (Car.Speed() > 0.8) DoorWant = 0;
	DoorNow = FMath::FInterpConstantTo(DoorNow, DoorWant, Dt, 0.45f);
	const FVector Slide(-74 * Smooth((DoorNow - 0.08) / 0.92), -8 * Smooth(DoorNow / 0.18), 0);
	for (UStaticMeshComponent* D : Doors) D->SetRelativeLocation(Slide);
}

void ATaxiPawn::Lamps(float Dt)
{
	const bool bOn = bLampsAuto ? City && City->LampsOn() : bLampsOn;
	if (Blinker)
	{
		BlinkClock += Dt;
		const double A = Car.Steer * Blinker;                            // self-cancelling after a real turn
		BlinkTurned = FMath::Max(BlinkTurned, A);
		if (BlinkTurned > 0.16 && A < 0.03) { Blinker = 0; BlinkTurned = 0; }
	}
	else if (bHazard) BlinkClock += Dt;
	bBlinkOn = (Blinker || bHazard) && FMath::Fmod(BlinkClock, 0.72) < 0.36;
	Ginza::Glow(AmberLeft, bBlinkOn && (Blinker > 0 || bHazard) ? 7000.f : 0.f);
	Ginza::Glow(AmberRight, bBlinkOn && (Blinker < 0 || bHazard) ? 7000.f : 0.f);
	Ginza::Glow(TailLamp, Car.Braking && Car.G != sim::Gear::P ? 6.f : bOn ? 1.f : 0.f);
	Ginza::Glow(Andon, Meter.State == sim::Flag::Vacant ? 1.f : 0.f);     // lit only while the taxi is free
	if (bOn == bLampsShown && !bFirstLamps) return;
	bFirstLamps = false;
	bLampsShown = bOn;
	Ginza::Glow(HeadLamp, bOn ? 1.f : 0.f);
	for (USpotLightComponent* B : Beam) B->SetVisibility(bOn);
}

void ATaxiPawn::ShowMeter()
{
	const int32 F = Meter.Fare(), S = (int32)Meter.State;
	if (S != ShownFlag)
	{
		ShownFlag = S;
		for (int32 I = 0; I < 4; ++I) if (Flags[I]) Flags[I]->SetVisibility(I == S);
	}
	if (F == ShownFare) return;
	ShownFare = F;
	for (int32 I = 0, V = F; I < 5; ++I, V /= 10)
	{
		if (!Digits[I]) continue;
		Digits[I]->SetVisibility(F > 0 && V > 0);
		if (UStaticMesh* M = DigitMesh[V % 10]) Digits[I]->SetStaticMesh(M);
	}
}

void ATaxiPawn::Camera(float Dt)
{
	const bool bBack = (Held & ActBack) != 0;
	const FTransform Frame = Chassis->GetComponentTransform();
	const double CarYaw = Ginza::Yaw(Car.Yaw).Yaw;
	if (View == 1)
	{
		// chase: behind the car, turning a little later than it does
		const double Want = CarYaw + (bBack ? 180 : 0);
		if (bSnap) ChaseYaw = Want;
		ChaseYaw += FRotator::NormalizeAxis(Want - ChaseYaw) * FMath::Min(1.0, Dt * (bBack ? 14.0 : 5.0));
		const FRotator R(FMath::Clamp(-9.0 + LookPitch, -60.0, 12.0), ChaseYaw + LookYaw, 0);
		const FVector Pivot = GetActorLocation() + FVector(0, 0, 55), Far = Pivot - R.Vector() * (610 + FMath::Min(Car.Speed() * 4, 70.0));
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(GinzaCamera), false, this);
		FVector At = Far;
		if (GetWorld()->SweepSingleByChannel(H, Pivot, Far, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22), Q) && !H.bStartPenetrating) At = H.Location;
		Eye->SetWorldLocationAndRotation(At, R);
		Eye->SetFieldOfView(FMath::Lerp(68.0, 76.0, FMath::Min(Car.Speed() / 25, 1.0)));
	}
	else
	{
		// the head leans against the acceleration and looks into the bend
		const FVector Lean = View == 0 ? FVector(-Car.Ax * 0.45, Car.Ay * 0.35, 0) : FVector::ZeroVector;
		HeadShift = bSnap ? Lean : FMath::VInterpTo(HeadShift, Lean, Dt, 5.f);
		const double Into = View == 0 ? -FMath::RadiansToDegrees(Car.Steer) * Shape.Look * FMath::Clamp(1 - Car.Speed() / 25, 0.2, 1.0) : 0;
		const FRotator Local(LookPitch + (View == 0 ? Shape.Tilt : -2.0), (bBack ? 180 : 0) + LookYaw + Into, 0);
		Eye->SetWorldLocationAndRotation(Frame.TransformPosition((View == 0 ? Shape.Eye : Shape.Bonnet) + HeadShift), Frame.GetRotation() * Local.Quaternion());
		Eye->SetFieldOfView(View == 0 ? (float)Shape.Fov : 72.f);
	}
	if (bSnap) if (const APlayerController* PC = GetController<APlayerController>(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	bSnap = false;
}
