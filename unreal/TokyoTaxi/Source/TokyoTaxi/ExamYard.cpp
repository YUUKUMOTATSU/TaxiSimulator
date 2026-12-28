#include "ExamYard.h"
#include "Components/BoxComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ExamGround.h"
#include "ExamOthers.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TaxiPawn.h"

namespace
{
void Tune(const TCHAR* Name, int32 Value) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByCode); }
// All light in every frame instead of a share of it: the whole sky, every surface, every probe.
void Anew(bool bOn)
{
	Tune(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice"), bOn ? 0 : 1);
	Tune(TEXT("r.LumenScene.Lighting.ForceLightingUpdate"), bOn ? 1 : 0);
	Tune(TEXT("r.Lumen.RadianceCache.ForceFullUpdate"), bOn ? 1 : 0);
}

using sim::Outline;
using sim::Point;
using Ground::FBuilder;
using Ground::Inset;
constexpr double Thin = 0.006;                                              // paint above the asphalt
constexpr double Far = 3000;                                                // where the meadow ends, lost in the haze

FString Say(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }
}

AExamYard::AExamYard()
{
	PrimaryActorTick.bCanEverTick = true;
	Shape = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);              // the wheels ask Sim, not the mesh
	RootComponent = Shape;
	Meadow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Meadow"));
	Meadow->SetupAttachment(Shape);
	Meadow->SetMobility(EComponentMobility::Movable);
	Meadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Meadow->SetCastShadow(false);
	Marks = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marks"));
	Marks->SetupAttachment(Shape);
	Marks->SetMobility(EComponentMobility::Movable);
	Marks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marks->SetCastShadow(false);
	Floor = CreateDefaultSubobject<UBoxComponent>(TEXT("Floor"));
	Floor->SetupAttachment(Shape);
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->SetBoxExtent(FVector(30000, 30000, 50));
	Floor->SetRelativeLocation(FVector(0, 0, -50));
	Floor->SetCollisionProfileName(TEXT("BlockAll"));                        // keeps the chase camera above the ground
}

AExamYard* AExamYard::Get(const UWorld* World)
{
	if (!World) return nullptr;
	TActorIterator<AExamYard> It(World);
	return It ? *It : nullptr;
}

FString AExamYard::KerbName(int32 Kerb) const
{
	return Kerb >= 0 && Kerb < (int32)Sim.Islands.size() ? FString(UTF8_TO_TCHAR(Sim.Islands[Kerb].Id.c_str())) : FString();
}

FString AExamYard::SolidName(const UPrimitiveComponent* Hit) const
{
	const FString* Name = Solids.Find(Hit);
	return Name ? *Name : Others ? Others->NameOf(Hit) : FString();
}

bool AExamYard::Open(const FString& Name)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Exam") / (Name + TEXT(".json"));
	TArray<uint8> Bytes;
	std::string Error;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path)) { UE_LOG(LogGinza, Error, TEXT("exam: cannot read %s"), *Path); return false; }
	Text.assign((const char*)Bytes.GetData(), Bytes.Num());
	const bool bRead = Sim.Read(Text, Error);
	++Opened;
	if (!bRead) UE_LOG(LogGinza, Error, TEXT("exam: %s: %s"), *Path, *Say(Error));
	Title = Say(Sim.Title);
	Spots.Reset();
	for (const sim::Spot& S : Sim.Spots) Spots.Add({Say(S.Id), Say(S.Hint), S.X, S.Y, S.Yaw});
	Build();
	Furnish();
	Sky();
	if (!Others) Others = GetWorld()->SpawnActor<AExamOthers>();
	Others->Fleet = sim::Fleet();
	Others->Ground = &Sim;
	UE_LOG(LogGinza, Display, TEXT("exam: %s, %d kerbs, %d slopes, %d spots, %d things, %d signal heads"), *Name, (int32)Sim.Islands.size(), (int32)Sim.Ramps.size(), Spots.Num(), (int32)Sim.Props.size(), Heads.Num());
	return bRead;
}

void AExamYard::Build()
{
	FBuilder B, Stains, Field;                                                // Field: the meadow, kilometres wide; it casts no shadow, or the shadow maps would have to cover all of it
	if (Sim.Outer)
	{
		// the ground around the course lies as high as its kerb: one piece with a hole from the edge to a box round it, and four from there to the horizon
		const sim::Island& I = Sim.Islands[0];
		const double X0 = I.X0 - 30, Y0 = I.Y0 - 30, X1 = I.X1 + 30, Y1 = I.Y1 + 30;
		TArray<FVector> Road, Hole;
		for (const Point& P : I.Pts) Road.Add(FVector(P.first, P.second, 0));
		const Outline Out = Inset(I.Pts, -0.15);
		for (size_t K = Out.size(); K-- > 0;) Hole.Add(FVector(Out[K].first, Out[K].second, I.High));
		B.Cover(TEXT("asphalt"), {Road});
		Field.Cover(TEXT("lawn"), {{FVector(X0, Y0, I.High), FVector(X1, Y0, I.High), FVector(X1, Y1, I.High), FVector(X0, Y1, I.High)}, Hole});
		Field.Flat(TEXT("lawn"), {{-Far, -Far}, {Far, -Far}, {X1, Y0}, {X0, Y0}}, I.High);
		Field.Flat(TEXT("lawn"), {{Far, -Far}, {Far, Far}, {X1, Y1}, {X1, Y0}}, I.High);
		Field.Flat(TEXT("lawn"), {{Far, Far}, {-Far, Far}, {X0, Y1}, {X1, Y1}}, I.High);
		Field.Flat(TEXT("lawn"), {{-Far, Far}, {-Far, -Far}, {X0, Y0}, {X0, Y1}}, I.High);
		Ground::Kerb(B, Stains, I, [](size_t) { return 0.0; });
	}
	else
	{
		Field.Flat(TEXT("lawn"), {{-280, -280}, {280, -280}, {280, 280}, {-280, 280}}, -0.03);
		B.Flat(TEXT("asphalt"), {{Sim.Ground[0], Sim.Ground[1]}, {Sim.Ground[2], Sim.Ground[1]}, {Sim.Ground[2], Sim.Ground[3]}, {Sim.Ground[0], Sim.Ground[3]}}, 0);
	}
	for (const sim::Island& I : Sim.Islands)
	{
		if (I.Around) continue;
		// the base of an island on a slope follows it: every outline point asks for its own height
		const auto Base = [this](double X, double Y, double Mx, double My) { return Sim.Height(X + (Mx - X) * 1e-3, Y + (My - Y) * 1e-3); };
		double Mx = 0, My = 0;
		for (const Point& P : I.Pts) { Mx += P.first / I.Pts.size(); My += P.second / I.Pts.size(); }
		const Outline In = Inset(I.Pts, 0.15);
		TArray<FVector> Top;
		const auto Foot = [&](size_t K) { return Base(I.Pts[K].first, I.Pts[K].second, Mx, My); };
		for (size_t K = 0; K < I.Pts.size(); ++K) Top.Add(FVector(In[K].first, In[K].second, Foot(K) + I.High));
		Ground::Kerb(B, Stains, I, Foot);
		B.Cover(*Say(I.Top), {Top});
	}
	for (const sim::Ramp& R : Sim.Ramps)
	{
		const double L = std::hypot(R.X1 - R.X0, R.Y1 - R.Y0), Cx = (R.X1 - R.X0) / L, Cy = (R.Y1 - R.Y0) / L, W = R.Width / 2;
		const auto At3 = [&](double S, double D, double Z) { return FVector(R.X0 + S * Cx - D * Cy, R.Y0 + S * Cy + D * Cx, Z); };
		for (size_t K = 1; K < R.Profile.size(); ++K)
		{
			const Point &P = R.Profile[K - 1], &Q = R.Profile[K];
			B.Face(TEXT("asphalt_new"), {At3(P.first, -W, P.second), At3(Q.first, -W, Q.second), At3(Q.first, W, Q.second), At3(P.first, W, P.second)}, false);
		}
	}
	for (const sim::Paint& P : Sim.Paints)
	{
		TArray<FVector> Q;
		for (const Point& V : P.Pts) Q.Add(FVector(V.first, V.second, Sim.Height(V.first, V.second) + P.Lift + Thin * (P.Layer ? 1.0 : 0.5)));
		B.Face(P.Lift > 0 ? *Say(P.Color) : *(TEXT("paint_") + Say(P.Color)), Q, false);
	}
	for (const sim::Post& P : Sim.Posts)
	{
		const double R = 0.03;
		Outline Ring;
		for (int32 K = 0; K < 12; ++K) Ring.push_back({P.X + R * std::cos(K * UE_DOUBLE_PI / 6), P.Y + R * std::sin(K * UE_DOUBLE_PI / 6)});
		for (int32 Part = 0; Part < 4; ++Part)                                // red and white, 1.6 m
			for (size_t K = 0, J = Ring.size() - 1; K < Ring.size(); J = K++)
			{
				const double Z0 = P.Z + Part * 0.4, Z1 = Z0 + 0.4;
				B.Face(Part % 2 ? TEXT("panel_white") : TEXT("panel_red"), {FVector(Ring[J].first, Ring[J].second, Z0), FVector(Ring[K].first, Ring[K].second, Z0), FVector(Ring[K].first, Ring[K].second, Z1), FVector(Ring[J].first, Ring[J].second, Z1)}, true);
			}
	}
	for (const sim::Bar& P : Sim.Bars)                                        // hangs between two posts, a metre up
	{
		const FVector A(P.X0, P.Y0, P.Z + 1.0), Way = FVector(P.X1, P.Y1, P.Z + 1.0) - A, Side = FVector(-Way.Y, Way.X, 0).GetSafeNormal() * 0.018, Up(0, 0, 0.018);
		const int32 N = FMath::Max(2, FMath::RoundToInt32(Way.Size() / 0.5));
		const FVector Edge[4] = {Side - Up, Side + Up, -Side + Up, -Side - Up};
		for (int32 K = 0; K < N; ++K)
			for (int32 E = 0; E < 4; ++E)
			{
				const FVector P0 = A + Way * K / N, P1 = A + Way * (K + 1) / N, &U = Edge[E], &V = Edge[(E + 1) % 4];
				B.Face(K % 2 ? TEXT("panel_white") : TEXT("panel_red"), {P0 + U, P0 + V, P1 + V, P1 + U}, true);
			}
	}

	const auto Show = [this](FBuilder& From, UStaticMeshComponent* In)
	{
		UStaticMesh* Mesh = NewObject<UStaticMesh>(this);
		for (const TPair<FName, FPolygonGroupID>& P : From.Groups)
		{
			const FString Path = FString::Printf(TEXT("/Game/Ginza/Materials/MI_%s.MI_%s"), *P.Key.ToString(), *P.Key.ToString());
			UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) UE_LOG(LogGinza, Warning, TEXT("missing material %s - run unreal/build.ps1"), *Path);
			Mesh->GetStaticMaterials().Add(FStaticMaterial(M, P.Key, P.Key));
		}
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true;
		Params.bMarkPackageDirty = false;
		Params.bCommitMeshDescription = false;
		Mesh->BuildFromMeshDescriptions({&From.D}, Params);
		In->SetStaticMesh(Mesh);
	};
	Ground::Wear(Stains, Sim);
	Show(B, Shape);
	Show(Stains, Marks);
	Show(Field, Meadow);
}

/** What stands on the ground: one instanced component for each mesh, a box for whatever the car can hit, the heads of the signals on their own. */
void AExamYard::Furnish()
{
	for (UPrimitiveComponent* C : Things) if (C) C->DestroyComponent();
	for (USpotLightComponent* L : Lamps) if (L) L->DestroyComponent();
	Lamps.Reset();
	Things.Reset(); Solids.Reset(); Heads.Reset(); Arms.Reset();
	RailLamp[0] = RailLamp[1] = nullptr; RailLit = -1;
	MissingMeshes = 0;
	TMap<FString, UInstancedStaticMeshComponent*> Kinds;
	for (const sim::Prop& P : Sim.Props)
	{
		const FString Name = Say(P.Mesh);
		UInstancedStaticMeshComponent** Known = Kinds.Find(Name);
		if (!Known)
		{
			UInstancedStaticMeshComponent* C = nullptr;
			if (UStaticMesh* M = Ginza::LoadMesh(this, TEXT("School/") + Name))
			{
				C = NewObject<UInstancedStaticMeshComponent>(this);
				C->SetMobility(EComponentMobility::Movable);
				C->SetStaticMesh(M);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetupAttachment(Shape);
				if (Name.EndsWith(TEXT("_glass"))) C->SetCastShadow(false);
				C->RegisterComponent();
				Things.Add(C);
			}
			else ++MissingMeshes;
			Known = &Kinds.Add(Name, C);
		}
		if (*Known) (*Known)->AddInstance(FTransform(Ginza::Yaw(P.Yaw) + FRotator(FMath::RadiansToDegrees(P.Pitch), 0, 0), Ginza::Pos(P.X, P.Y, P.Z)));
	}
	TArray<FTransform> Tufts, Weeds;
	Ground::Grass(Sim, Tufts, Weeds);
	for (const bool bWeed : {false, true})
	{
		UStaticMesh* M = Ginza::LoadMesh(this, bWeed ? TEXT("School/weed") : TEXT("School/grass_tuft"));
		if (!M) { ++MissingMeshes; continue; }
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Shape);
		C->SetCastShadow(false);
		C->SetCullDistances(2200, 3200);
		C->RegisterComponent();
		C->AddInstances(bWeed ? Weeds : Tufts, false);
		Things.Add(C);
	}
	for (const sim::Prop& P : Sim.Props)
	{
		if (P.Mesh != "yard_lamp") continue;                                  // it hangs 1.2 m out and shines down, a little further out
		USpotLightComponent* L = NewObject<USpotLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Shape);
		L->SetRelativeLocationAndRotation(Ginza::Pos(P.X + 1.22 * std::cos(P.Yaw), P.Y + 1.22 * std::sin(P.Yaw), P.Z + 8.1), FRotator(-72, Ginza::Yaw(P.Yaw).Yaw, 0));
		L->SetIntensityUnits(ELightUnits::Lumens);
		L->SetIntensity(10000);
		L->SetLightColor(FLinearColor(1.f, 0.86f, 0.68f));
		L->SetAttenuationRadius(3200);
		L->SetOuterConeAngle(74);
		L->SetInnerConeAngle(30);
		L->SetSourceRadius(12);
		L->SetVisibility(bDark);
		L->RegisterComponent();
		Lamps.Add(L);
	}
	for (const sim::Prop& P : Sim.Props)
	{
		if (P.Mesh != "rail_gate") continue;
		const double Side = -0.22;                                            // the arm turns beside the box
		UStaticMeshComponent* C = Ginza::AddMesh(this, Shape, TEXT("School/rail_arm"), Ginza::Pos(P.X - Side * std::sin(P.Yaw), P.Y + Side * std::cos(P.Yaw), P.Z + 0.88), Ginza::Yaw(P.Yaw));
		if (!C) { ++MissingMeshes; continue; }
		Things.Add(C); Arms.Add(C);
	}
	if (UInstancedStaticMeshComponent** C = Kinds.Find(TEXT("rail_alarm")); C && *C) { RailLamp[0] = Ginza::Lamp(*C, TEXT("rail_lamp_l")); RailLamp[1] = Ginza::Lamp(*C, TEXT("rail_lamp_r")); }
	for (const sim::Solid& S : Sim.Solids)
	{
		UBoxComponent* C = NewObject<UBoxComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetBoxExtent(FVector(S.L, S.W, S.H) * 50);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetupAttachment(Shape);
		C->SetRelativeLocationAndRotation(Ginza::Pos(S.X, S.Y, S.Z + S.H / 2), Ginza::Yaw(S.Yaw));
		C->RegisterComponent();
		Things.Add(C);
		Solids.Add(C, Say(S.Id));
	}
	for (const sim::Head& H : Sim.Heads)
	{
		UStaticMeshComponent* C = Ginza::AddMesh(this, Shape, TEXT("School/") + Say(H.Mesh), Ginza::Pos(H.X, H.Y, H.Z), Ginza::Yaw(H.Yaw));
		if (!C) { ++MissingMeshes; continue; }
		Things.Add(C);
		FHead& N = Heads.AddDefaulted_GetRef();
		N.Phase = H.Phase;
		N.bWalk = C->GetMaterialIndex(TEXT("sig_ped_green")) != INDEX_NONE;
		N.Lamp[0] = Ginza::Lamp(C, N.bWalk ? TEXT("sig_ped_green") : TEXT("sig_green"));
		N.Lamp[1] = N.bWalk ? nullptr : Ginza::Lamp(C, TEXT("sig_yellow"));
		N.Lamp[2] = Ginza::Lamp(C, N.bWalk ? TEXT("sig_ped_red") : TEXT("sig_red"));
	}
	ShowSignals();
}

void AExamYard::ShowSignals()
{
	const double Up = FMath::SmoothStep(0.0, 1.0, Rail.Arm) * 86;
	for (UStaticMeshComponent* C : Arms) if (C && !FMath::IsNearlyEqual(C->GetRelativeRotation().Pitch, Up, 1e-3)) C->SetRelativeRotation(FRotator(Up, C->GetRelativeRotation().Yaw, 0));
	if (RailLit != Rail.Lamp()) { RailLit = Rail.Lamp(); for (int32 I = 0; I < 2; ++I) Ginza::Glow(RailLamp[I], RailLit == I + 1 ? 1.f : 0.f); }
	for (FHead& H : Heads)
	{
		int32 On = (int32)Sim.Clock.Car(H.Phase);
		if (H.bWalk)
		{
			const int32 W = Sim.Clock.Walk(H.Phase);                          // -1: about to end, blinking
			On = W == 0 ? 2 : W > 0 || std::fmod(Sim.Clock.T, 0.8) < 0.4 ? 0 : 3;
		}
		if (On == H.Lit) continue;
		H.Lit = On;
		for (int32 I = 0; I < 3; ++I) Ginza::Glow(H.Lamp[I], I == On ? 1.f : 0.f);
	}
}

double AExamYard::ArmAngle() const { return Arms.Num() && Arms[0] ? Arms[0]->GetRelativeRotation().Pitch : -1; }

FString AExamYard::SignalsNow() const
{
	FString S;
	for (const FHead& H : Heads) S += H.Lit == 0 ? TEXT("G") : H.Lit == 1 ? TEXT("Y") : H.Lit == 2 ? TEXT("R") : TEXT("-");
	return S;
}

void AExamYard::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bHeld) { Sim.Clock.Step(Dt); Rail.Step(Dt, bNear); }
	if (Fresh > 0)
	{
		const double Was = Fresh;
		Fresh -= FMath::Min(Dt, 0.05f);                                      // a long frame, as when the game has just begun, is one frame all the same
		if (Was > 1.5 && Fresh <= 1.5) Tune(TEXT("r.LumenScene.SurfaceCache.Reset"), 1);      // the sky's light comes some frames after the sun's
		if (Fresh <= 0) Anew(false);
	}
	Others->bHeld = bHeld;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ATaxiPawn* Me = PC ? Cast<ATaxiPawn>(PC->GetPawn()) : nullptr;
	Air.Step(bWet, bDark ? 1.f : 0.f, Me && !bHeld ? Me->GetDrive() * 0.7 : FVector::ZeroVector, Me && Me->IsInside() ? 260.f : 60.f, Dt);
	ShowSignals();
}

/** A clear day; the light is the same as in the street at 14:00, from where the file says. */
void AExamYard::Sky()
{
	const FRotator Way(-Sim.SunHeight, 180 - Sim.SunFrom, 0);
	if (Sun) { Sun->SetActorRotation(Way); SetWeather(bDark, bWet); return; }
	UWorld* World = GetWorld();
	Sun = World->SpawnActor<ADirectionalLight>();
	UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensity(78000);
	L->SetLightSourceAngle(0.53f);
	L->SetAtmosphereSunLight(true);
	Sun->SetActorRotation(Way);
	Air_ = World->SpawnActor<ASkyAtmosphere>();
	Clouds = World->SpawnActor<AVolumetricCloud>();
	Haze = World->SpawnActor<AExponentialHeightFog>();
	ASkyLight* Dome = World->SpawnActor<ASkyLight>();
	Dome->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Dome->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	APostProcessVolume* Look = Grade = World->SpawnActor<APostProcessVolume>();
	Look->bUnbound = true;
	FPostProcessSettings& S = Look->Settings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
	S.AutoExposureMinBrightness = 11.5f; S.AutoExposureMaxBrightness = 15.f; S.AutoExposureBias = 0.5f;
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;             // slow driving: every edge has to stay sharp
	Air.Open(this, TEXT("School/rain"));
	Tune(TEXT("r.Lumen.Reflections.ScreenTraces"), 0);                         // they showed the instruments in the windscreen, through the hood; the rays know better
	Tune(TEXT("r.Lumen.Reflections.SampleSceneColorAtHit"), 0);
	SetWeather(bDark, bWet);
}

void AExamYard::SetWeather(bool bNight, bool bRain, bool bAtOnce)
{
	bDark = bNight; bWet = bRain;
	if (bAtOnce) Air.Rain = Air.Wet = bRain ? 1.f : 0.f;
	if (Others) Others->bNight = bNight;
	for (USpotLightComponent* L : Lamps) if (L) L->SetVisibility(bNight);
	if (!Sun || !Grade || !Haze) return;
	// a dry day is what it always was: sun, blue sky, no haze. In the rain the clouds are closed: hardly any sun, and the light comes from everywhere.
	ULightComponent* L = Sun->GetLightComponent();
	L->SetVisibility(!bNight);
	const double Dim = bRain ? 9 : 1;
	L->SetIntensity(bRain ? 1000 : 78000);                                     // it casts no shadow then and would shine through the roof onto the instruments: nearly all of it comes from the sky
	Air_->GetComponent()->SetSkyLuminanceFactor(FLinearColor::White * Dim);
	L->SetCastShadows(!bRain);
	Clouds->GetRootComponent()->SetVisibility(!bNight && !bRain, true);
	Air_->GetComponent()->SetMieScatteringScale(bRain ? 0.12f : 0.003996f);
	Air_->GetComponent()->SetMieAnisotropy(bRain ? 0.2f : 0.8f);
	UExponentialHeightFogComponent* F = Haze->GetComponent();
	F->SetVisibility(bNight || bRain);
	F->SetFogDensity(bRain ? 0.012f : 0.004f);
	F->SetFogInscatteringColor(bNight ? FLinearColor(0.030f, 0.026f, 0.024f) * (bRain ? 1.8f : 1.f) : FLinearColor(0, 0, 0));
	FPostProcessSettings& S = Grade->Settings;
	S.AutoExposureMinBrightness = bNight ? 2.2f : bRain ? 9.f : 11.5f;
	S.AutoExposureMaxBrightness = bNight ? 5.f : bRain ? 13.f : 15.f;
	S.AutoExposureBias = bNight ? 0.4f : bRain ? 0.8f : 0.5f;
	// the light that surfaces and probes have kept from before would go on shining for many seconds
	if (bAtOnce) { Tune(TEXT("r.LumenScene.SurfaceCache.Reset"), 1); Anew(true); Fresh = 2; }
}
