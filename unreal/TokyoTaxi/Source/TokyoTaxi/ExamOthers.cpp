#include "ExamOthers.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sim/Course.h"

namespace
{
constexpr double Base2 = 2.6, HalfTrack = 0.7375, Tyre = 0.302;                // wheelbase, half the track and radius of the tyres of the school's cars
constexpr double Hip = 0.895, Knee = 0.425, Side = 0.088, ShoulderX = -0.012, ShoulderY = 0.184, ShoulderZ = 1.376, Elbow = 0.285;      // tools/school/people.py
}

AExamOthers::AExamOthers()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

FString AExamOthers::NameOf(const UPrimitiveComponent* What) const
{
	for (const FCar& C : Cars) if (C.Box == What && What) return TEXT("别的教习车");
	for (const FPerson& P : People) if (P.Box == What && What) return TEXT("行人");
	return FString();
}

USceneComponent* AExamOthers::Stand()
{
	USceneComponent* C = NewObject<USceneComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	All.Add(C);
	return C;
}

UBoxComponent* AExamOthers::Block(USceneComponent* On, const FVector& Half)
{
	UBoxComponent* C = NewObject<UBoxComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetBoxExtent(Half * 100);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetupAttachment(On);
	C->SetRelativeLocation(FVector(0, 0, Half.Z * 100 + 8));
	C->RegisterComponent();
	All.Add(C);
	return C;
}

void AExamOthers::Put(USceneComponent* Base, UBoxComponent* Box, bool bThere, bool bSolid)
{
	if (Base->IsVisible() != bThere) Base->SetVisibility(bThere, true);
	const ECollisionEnabled::Type Want = bThere && bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	if (Box->GetCollisionEnabled() != Want) Box->SetCollisionEnabled(Want);
}

void AExamOthers::Tick(float Dt)
{
	Super::Tick(Dt);
	const std::vector<sim::Mover> Now = bFilm ? Film : Fleet.Is() ? Fleet.All() : std::vector<sim::Mover>();
	const double Step = bHeld ? 0 : Dt;
	Clock += Step;
	Seen = 0;
	TArray<bool> HereC, HereP;
	HereC.Init(false, Cars.Num()); HereP.Init(false, People.Num());
	for (const sim::Mover& M : Now)
	{
		if (M.Id < 0 || M.Id > 30) continue;
		TArray<bool>& Here = M.Walks ? HereP : HereC;
		while (Here.Num() <= M.Id) Here.Add(false);
		Here[M.Id] = true;
		++Seen;
		if (M.Walks)
		{
			while (People.Num() <= M.Id)
			{
				FPerson& P = People.AddDefaulted_GetRef();
				const FString Name = FString(TEXT("School/walker_")) + TCHAR("bca"[(People.Num() - 1) % 3]) + TEXT("_");
				P.Base = Stand();
				const auto Part = [this, &Name](USceneComponent* On, const TCHAR* Which, const FVector& At) { UStaticMeshComponent* C = On ? Ginza::AddMesh(this, On, Name + Which, At) : nullptr; if (C) All.Add(C); return C; };
				P.Body = Part(P.Base, TEXT("body"), FVector::ZeroVector);
				for (int32 I = 0; I < 2; ++I)
				{
					const double S = I ? -1 : 1;
					P.Thigh[I] = Part(P.Base, TEXT("thigh"), Ginza::Pos(0, S * Side, Hip));
					P.Shin[I] = Part(P.Thigh[I], TEXT("shin"), Ginza::Pos(0, 0, -Knee));
					P.Arm[I] = Part(P.Body, TEXT("arm"), Ginza::Pos(ShoulderX, S * ShoulderY, ShoulderZ));
					P.Fore[I] = Part(P.Arm[I], TEXT("forearm"), Ginza::Pos(0, 0, -Elbow));
				}
				P.Box = Block(P.Base, FVector(0.25, 0.25, 0.85));
			}
			Person(People[M.Id], M, Step);
			Put(People[M.Id].Base, People[M.Id].Box, true, !bFilm);
			continue;
		}
		while (Cars.Num() <= M.Id)
		{
			FCar& C = Cars.AddDefaulted_GetRef();
			C.Base = Stand();
			UStaticMeshComponent* Shell = Ginza::AddMesh(this, C.Base, TEXT("School/other_car"));
			UStaticMeshComponent* Glass = Ginza::AddMesh(this, C.Base, TEXT("School/other_car_glass"));
			if (Shell) All.Add(Shell);
			if (Glass) All.Add(Glass);
			for (int32 I = 0; I < 4; ++I) if ((C.Wheel[I] = Ginza::AddMesh(this, C.Base, TEXT("School/wheel"))) != nullptr) All.Add(C.Wheel[I]);
			C.Stop = Ginza::Lamp(Shell, TEXT("stop_lamp")); C.Tail = Ginza::Lamp(Shell, TEXT("tail_lamp")); C.Head = Ginza::Lamp(Shell, TEXT("head_lamp"));
			Ginza::Glow(Ginza::Lamp(Shell, TEXT("back_lamp")), 0);               // none of them ever reverses
			C.Left = Ginza::Lamp(Glass, TEXT("amber_lens_l")); C.Right = Ginza::Lamp(Glass, TEXT("amber_lens_r"));
			C.Beam = NewObject<USpotLightComponent>(this);                       // one for both headlamps
			C.Beam->SetMobility(EComponentMobility::Movable);
			C.Beam->SetupAttachment(C.Base);
			C.Beam->SetRelativeLocationAndRotation(FVector((sim::Fleet::Long / 2 + sim::Fleet::Mid - Base2 / 2) * 100 + 6, 0, 66), FRotator(-3.2, 0, 0));
			C.Beam->SetIntensityUnits(ELightUnits::Lumens);
			C.Beam->SetIntensity(3600);
			C.Beam->SetLightColor(FLinearColor(1.f, 0.93f, 0.84f));
			C.Beam->SetAttenuationRadius(3600);
			C.Beam->SetOuterConeAngle(40);
			C.Beam->SetInnerConeAngle(6);
			C.Beam->SetSourceRadius(20);
			C.Beam->SetVisibility(false);
			C.Beam->RegisterComponent();
			All.Add(C.Beam);
			C.Box = Block(C.Base, FVector(sim::Fleet::Long / 2, sim::Fleet::Wide / 2, 0.68));
			C.Box->SetRelativeLocation(C.Box->GetRelativeLocation() + FVector((sim::Fleet::Mid - Base2 / 2) * 100, 0, 0));
		}
		Car(Cars[M.Id], M, Step);
		Put(Cars[M.Id].Base, Cars[M.Id].Box, true, !bFilm);
		Cars[M.Id].Beam->SetVisibility(bNight);                               // after Put, which shows all that hangs on it
	}
	for (int32 I = 0; I < Cars.Num(); ++I) if (I >= HereC.Num() || !HereC[I]) { Put(Cars[I].Base, Cars[I].Box, false, false); Cars[I].X = 1e9; }
	for (int32 I = 0; I < People.Num(); ++I) if (I >= HereP.Num() || !HereP[I]) { Put(People[I].Base, People[I].Box, false, false); People[I].X = 1e9; }
}

void AExamOthers::Car(FCar& C, const sim::Mover& M, double Dt)
{
	const double Cs = std::cos(M.Yaw), Sn = std::sin(M.Yaw), Way = (M.X - C.X) * Cs + (M.Y - C.Y) * Sn, Turned = sim::Wrap(M.Yaw - C.Yaw);
	const bool bJump = std::hypot(M.X - C.X, M.Y - C.Y) > 2.5;               // it was put somewhere else
	if (bJump) { C.Dive = C.Lean = C.Steer = 0; C.V = M.V; }
	else if (Dt > 1e-5)
	{
		C.Spin = std::fmod(C.Spin + Way / Tyre, 2 * PI);
		if (Way > 0.004) C.Steer = FMath::FInterpTo(C.Steer, FMath::Clamp(std::atan(Base2 * Turned / Way), -0.62, 0.62), Dt, 7.0);
		const double Pull = FMath::Clamp((M.V - C.V) / Dt, -6.0, 3.0), Out = M.V * Turned / Dt;
		C.Dive = FMath::FInterpTo(C.Dive, Pull * 0.36, Dt, 5.0);              // degrees, nose up; and to the outside of the bend
		C.Lean = FMath::FInterpTo(C.Lean, FMath::Clamp(Out, -4.0, 4.0) * 0.6, Dt, 4.0);
		C.V = M.V;
	}
	C.X = M.X; C.Y = M.Y; C.Yaw = M.Yaw;
	const double Mx = M.X + (Base2 / 2 - sim::Fleet::Mid) * Cs, My = M.Y + (Base2 / 2 - sim::Fleet::Mid) * Sn;      // the middle between the axles
	double H[4] = {};
	for (int32 I = 0; I < 4 && Ground; ++I) { const double Lx = I < 2 ? Base2 / 2 : -Base2 / 2, Ly = I % 2 ? -HalfTrack : HalfTrack; H[I] = Ground->Under(Mx + Lx * Cs - Ly * Sn, My + Lx * Sn + Ly * Cs, M.Yaw).Z; }
	const double Front = (H[0] + H[1]) / 2, Rear = (H[2] + H[3]) / 2, Mean = (Front + Rear) / 2, Climb = std::atan((Front - Rear) / Base2);
	C.Base->SetRelativeLocationAndRotation(Ginza::Pos(Mx, My, Mean), FRotator(FMath::RadiansToDegrees(Climb) + C.Dive, Ginza::Yaw(M.Yaw).Yaw, C.Lean));
	const double Roll = FMath::RadiansToDegrees(C.Spin), Turn = -FMath::RadiansToDegrees(C.Steer);
	for (int32 I = 0; I < 4; ++I)
	{
		if (!C.Wheel[I]) continue;
		const bool bRight = I % 2 == 1;
		C.Wheel[I]->SetRelativeLocation(Ginza::Pos(I < 2 ? Base2 / 2 : -Base2 / 2, bRight ? -HalfTrack : HalfTrack, Tyre - (I < 2 ? 1 : -1) * Base2 / 2 * FMath::DegreesToRadians(C.Dive)));
		C.Wheel[I]->SetRelativeRotation(FRotator(bRight ? Roll : -Roll, (I < 2 ? Turn : 0) + (bRight ? 180 : 0), 0).Quaternion());
	}
	const bool bOn = std::fmod(Clock + M.Id * 0.23, 0.7) < 0.36;
	const int32 Lit = (M.Brakes ? 1 : 0) | (M.Lamp > 0 && bOn ? 2 : 0) | (M.Lamp < 0 && bOn ? 4 : 0) | (bNight ? 8 : 0);
	if (Lit == C.Lit) return;
	C.Lit = Lit;
	Ginza::Glow(C.Stop, Lit & 1 ? 1.f : 0.f); Ginza::Glow(C.Tail, Lit & 1 ? 6.f : Lit & 8 ? 1.f : 0.f); Ginza::Glow(C.Head, Lit & 8 ? 1.f : 0.f);
	Ginza::Glow(C.Left, Lit & 2 ? 7000.f : 0.f); Ginza::Glow(C.Right, Lit & 4 ? 7000.f : 0.f);
}

void AExamOthers::Person(FPerson& P, const sim::Mover& M, double Dt)
{
	const double Way = std::hypot(M.X - P.X, M.Y - P.Y);
	if (Way > 1) P.Go = 0;                                                   // put somewhere else
	else if (Dt > 1e-5)
	{
		P.Stride = std::fmod(P.Stride + Way / 1.42 * 2 * PI, 2 * PI);
		P.Go = FMath::FInterpTo(P.Go, FMath::Clamp(Way / Dt / 1.15, 0.0, 1.15), Dt, 6.0);
	}
	P.X = M.X; P.Y = M.Y;
	double Low = 0;                                                          // of the lower sole, below the hips
	for (int32 I = 0; I < 2; ++I)
	{
		const double A = P.Stride + (I ? PI : 0), Swing = FMath::Max(0.0, std::cos(A - 0.15));
		const double H = P.Go * (23 * std::sin(A) + 3), K = 3 + P.Go * (5 + 50 * Swing * Swing);
		const double Hr = FMath::DegreesToRadians(H), Sr = FMath::DegreesToRadians(H - K), Shank = Hip - Knee;
		for (const double Foot : {-0.08, 0.11}) Low = FMath::Min(Low, -Knee * std::cos(Hr) - Shank * std::cos(Sr) + Foot * std::sin(Sr));
		if (P.Thigh[I]) P.Thigh[I]->SetRelativeRotation(FRotator(H, 0, 0));
		if (P.Shin[I]) P.Shin[I]->SetRelativeRotation(FRotator(-K, 0, 0));
		if (P.Arm[I]) P.Arm[I]->SetRelativeRotation(FRotator(-P.Go * 19 * std::sin(A) + 1, 0, 0));
		if (P.Fore[I]) P.Fore[I]->SetRelativeRotation(FRotator(9 + P.Go * (13 - 7 * std::sin(A)), 0, 0));
	}
	if (P.Body) P.Body->SetRelativeRotation(FRotator(-1.5 * P.Go, 3.5 * P.Go * std::sin(P.Stride), 0));
	const double Z = Ground ? Ground->Under(M.X, M.Y, M.Yaw).Z : 0;
	P.Base->SetRelativeLocationAndRotation(Ginza::Pos(M.X, M.Y, Z - Low - Hip), Ginza::Yaw(M.Yaw));
}
