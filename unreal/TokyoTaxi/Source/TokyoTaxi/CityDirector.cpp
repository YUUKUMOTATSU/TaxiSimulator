#include "CityDirector.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TaxiPawn.h"
#include "UnrealClient.h"

namespace
{
double Num(const TArray<TSharedPtr<FJsonValue>>& A, int32 I) { return A.IsValidIndex(I) ? A[I]->AsNumber() : 0.0; }
std::string Str(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }

// EV100 limits, sun illuminance (lux) and the glow the city throws into the haze (cd/m2)
struct FMood { double Hour; float EvMin, EvMax, Bias, Lux; FLinearColor Haze; };
const FMood Moods[3] =
{
	{14.0, 11.5f, 15.0f, 0.5f, 78000.f, FLinearColor(0, 0, 0)},
	{16.45, 7.5f, 12.0f, 0.3f, 60000.f, FLinearColor(0.4f, 0.3f, 0.25f)},
	{20.5, 4.5f, 7.0f, -0.2f, 0.f, FLinearColor(0.20f, 0.16f, 0.13f)},
};
}

ACityDirector::ACityDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

ACityDirector* ACityDirector::Get(const UWorld* World)
{
	if (!World) return nullptr;
	TActorIterator<ACityDirector> It(World);
	return It ? *It : nullptr;
}

double ACityDirector::Hour() const { return Moods[(int32)Time].Hour; }

void ACityDirector::BeginPlay()
{
	Super::BeginPlay();
	Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ginza/Materials/MPC_Weather.MPC_Weather"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (ADirectionalLight* D = Cast<ADirectionalLight>(A)) Sun = D;
		else if (AExponentialHeightFog* F = Cast<AExponentialHeightFog>(A)) Fog = F;
		else if (APostProcessVolume* P = Cast<APostProcessVolume>(A)) Grade = P;
		else if (ASkyLight* S = Cast<ASkyLight>(A)) Sky = S;
		if (A->ActorHasTag(TEXT("NightLight"))) NightLights.Add(A);
	}
	RainMesh = Ginza::AddMesh(this, RootComponent, TEXT("rain"));
	if (RainMesh)
	{
		RainMesh->SetCastShadow(false);
		RainMesh->SetBoundsScale(6.f);
		RainMaterial = Ginza::Lamp(RainMesh, TEXT("rain"));
	}
	Area = Ginza::Area(this);
	Load();
	bTour = FParse::Param(FCommandLine::Get(), TEXT("GinzaTour"));
	FString Start;
	if (FParse::Value(FCommandLine::Get(), TEXT("GinzaTime="), Start)) Time = Start == TEXT("night") ? EGinzaTime::Night : Start == TEXT("dusk") ? EGinzaTime::Dusk : EGinzaTime::Day;
	bRain = FParse::Param(FCommandLine::Get(), TEXT("GinzaRain"));
	Rain = Wet = bRain ? 1.f : 0.f;
	Look();
}

void ACityDirector::Load()
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / (Area == TEXT("Ginza") ? FString(TEXT("level.json")) : FString::Printf(TEXT("level_%s.json"), *Area.ToLower()));
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogGinza, Error, TEXT("cannot read %s - run unreal/build.ps1"), *Path);
		return;
	}
	North = Root->GetNumberField(TEXT("north"));
	Latitude = Root->GetNumberField(TEXT("latitude"));
	Root->TryGetStringField(TEXT("title"), Title);
	const TArray<TSharedPtr<FJsonValue>>* Dark;
	if (Root->TryGetArrayField(TEXT("night"), Dark)) for (const TSharedPtr<FJsonValue>& V : *Dark) Night.Add(V->AsNumber());
	const TSharedPtr<FJsonObject>* Rate;
	if (Root->TryGetObjectField(TEXT("tariff"), Rate))
	{
		Tariff.Base = (*Rate)->GetIntegerField(TEXT("base")); Tariff.Add = (*Rate)->GetIntegerField(TEXT("add"));
		Tariff.BaseM = (*Rate)->GetNumberField(TEXT("base_m")); Tariff.AddM = (*Rate)->GetNumberField(TEXT("add_m")); Tariff.SlowS = (*Rate)->GetNumberField(TEXT("slow_s"));
	}
	const TArray<TSharedPtr<FJsonValue>>* Offsets;
	if (Root->TryGetArrayField(TEXT("offset"), Offsets)) for (const TSharedPtr<FJsonValue>& V : *Offsets) Signals.Offset.push_back(V->AsNumber());
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("cycle")))
	{
		const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray();
		Signals.Cycle.push_back({Str(P[0]->AsString()), P[1]->AsNumber()});
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("lanes")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("pts"));
		const TArray<TSharedPtr<FJsonValue>> &A = P[0]->AsArray(), &B = P.Last()->AsArray();
		sim::Lane L;
		L.Id = Str(O->GetStringField(TEXT("id")));
		L.X0 = Num(A, 0); L.Y0 = Num(A, 1); L.X1 = Num(B, 0); L.Y1 = Num(B, 1);
		for (int32 I = 1; I + 1 < P.Num(); ++I) L.Via.push_back({Num(P[I]->AsArray(), 0), Num(P[I]->AsArray(), 1)});
		L.Limit = O->GetNumberField(TEXT("speed")) / 3.6;
		for (const TSharedPtr<FJsonValue>& S : O->GetArrayField(TEXT("stops"))) L.Stops.push_back({Num(S->AsArray(), 0), Str(S->AsArray()[1]->AsString())});
		Traffic.Lanes.push_back(L);
	}
	const TArray<TSharedPtr<FJsonValue>>* Places;
	if (Root->TryGetArrayField(TEXT("sights"), Places))
		for (const TSharedPtr<FJsonValue>& V : *Places)
		{
			const TSharedPtr<FJsonObject>& O = V->AsObject();
			const TArray<TSharedPtr<FJsonValue>> &E = O->GetArrayField(TEXT("eye")), &A = O->GetArrayField(TEXT("at"));
			const FString Light = O->GetStringField(TEXT("light"));
			Sights.Add({O->GetStringField(TEXT("name")), Ginza::Pos(Num(E, 0), Num(E, 1), Num(E, 2)), Ginza::Pos(Num(A, 0), Num(A, 1), Num(A, 2)),
				Light == TEXT("night") ? EGinzaTime::Night : Light == TEXT("dusk") ? EGinzaTime::Dusk : EGinzaTime::Day, (float)O->GetNumberField(TEXT("fov"))});
		}
	AddHeads(*Root);
	AddTraffic(*Root);
	UE_LOG(LogGinza, Display, TEXT("%d lanes, %d signal heads, %d cars, %d night lights"), (int32)Traffic.Lanes.size(), Heads.Num(), Rigs.Num(), NightLights.Num());
}

void ACityDirector::AddHeads(const FJsonObject& Root)
{
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("signals")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("pos"));
		const FString Prop = O->GetStringField(TEXT("prop"));
		UStaticMeshComponent* C = Ginza::AddMesh(this, RootComponent, Prop, Ginza::Pos(Num(P, 0), Num(P, 1), Num(P, 2)), FRotator(0, -O->GetNumberField(TEXT("yaw")), 0));
		FHead H;
		H.Phase = Str(O->GetStringField(TEXT("phase")));
		H.bPed = Prop.Contains(TEXT("ped"));
		H.Lamp[0] = Ginza::Lamp(C, H.bPed ? TEXT("sig_ped_green") : TEXT("sig_green"));
		H.Lamp[1] = H.bPed ? nullptr : Ginza::Lamp(C, TEXT("sig_yellow"));
		H.Lamp[2] = Ginza::Lamp(C, H.bPed ? TEXT("sig_ped_red") : TEXT("sig_red"));
		Heads.Add(H);
	}
}

void ACityDirector::AddTraffic(const FJsonObject& Root)
{
	TMap<FString, TSharedPtr<FJsonObject>> Specs;
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("cars"))) Specs.Add(V->AsObject()->GetStringField(TEXT("id")), V->AsObject());
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("parked")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		bool bPlayer = false;
		if (O->TryGetBoolField(TEXT("player"), bPlayer) && bPlayer) continue;
		const FString Id = O->GetStringField(TEXT("id"));
		const TSharedPtr<FJsonObject>* Spec = Specs.Find(Id);
		if (!Spec) continue;
		const double X = O->GetNumberField(TEXT("x")), Y = O->GetNumberField(TEXT("y")), Yaw = FMath::DegreesToRadians(O->GetNumberField(TEXT("yaw")));

		sim::Npc N;
		double Best = 1e9;
		for (size_t I = 0; I < Traffic.Lanes.size(); ++I)
		{
			double S, D;
			Traffic.Lanes[I].Local(X, Y, S, D);
			if (std::cos(Yaw - Traffic.Lanes[I].Yaw(S)) > 0.7 && std::abs(D) < Best) { Best = std::abs(D); N.Lane = (int)I; N.S = S; }
		}
		N.Model = Rigs.Num();
		N.Front = (*Spec)->GetNumberField(TEXT("front"));
		N.Rear = -(*Spec)->GetNumberField(TEXT("rear"));
		N.Temper = 0.88 + 0.22 * Traffic.Rand();
		Traffic.Cars.push_back(N);

		FRig R;
		const double Wide = (*Spec)->GetNumberField(TEXT("width")), High = (*Spec)->GetNumberField(TEXT("height")), Base = (*Spec)->GetNumberField(TEXT("wheelbase")), Track = (*Spec)->GetNumberField(TEXT("track"));
		R.Tyre = (*Spec)->GetNumberField(TEXT("tyre"));
		R.Box = NewObject<UBoxComponent>(this);
		R.Box->SetMobility(EComponentMobility::Movable);
		R.Box->SetBoxExtent(FVector((N.Front + N.Rear) * 50, Wide * 50, High * 40));
		R.Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		R.Box->SetCollisionObjectType(ECC_WorldDynamic);
		R.Box->SetCollisionResponseToAllChannels(ECR_Block);
		R.Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		R.Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		R.Box->SetupAttachment(RootComponent);
		R.Box->RegisterComponent();
		R.Chassis = NewObject<USceneComponent>(this);
		R.Chassis->SetMobility(EComponentMobility::Movable);
		R.Chassis->SetupAttachment(RootComponent);
		R.Chassis->RegisterComponent();
		UStaticMeshComponent* Body = Ginza::AddMesh(this, R.Chassis, Id + TEXT("_body"));
		Ginza::AddMesh(this, R.Chassis, Id + TEXT("_body_glass"));
		for (int32 W = 0; W < 4; ++W)
		{
			const double Sx = W < 2 ? 1 : -1, Sy = W % 2 ? -1 : 1;
			R.Wheel[W] = Ginza::AddMesh(this, R.Chassis, Id + TEXT("_wheel"), Ginza::Pos(Sx * Base / 2, Sy * Track / 2, R.Tyre), FRotator(0, Sy > 0 ? 0 : 180, 0));
		}
		R.Tail = Ginza::Lamp(Body, TEXT("tail_lamp"));
		R.Head = Ginza::Lamp(Body, TEXT("head_lamp"));
		R.Beam = NewObject<USpotLightComponent>(this);
		R.Beam->SetMobility(EComponentMobility::Movable);
		R.Beam->SetupAttachment(R.Chassis);
		R.Beam->SetRelativeLocationAndRotation(Ginza::Pos(N.Front + 0.05, 0, 0.68), FRotator(-3, 0, 0));
		R.Beam->SetIntensityUnits(ELightUnits::Lumens);
		R.Beam->SetIntensity(1800);
		R.Beam->SetAttenuationRadius(3500);
		R.Beam->SetOuterConeAngle(40);
		R.Beam->SetInnerConeAngle(8);
		R.Beam->SetSourceRadius(6);
		R.Beam->SetVisibility(false);
		R.Beam->RegisterComponent();
		Rigs.Add(R);
	}
}

void ACityDirector::Tick(float Dt)
{
	Super::Tick(Dt);
	const double Step = FMath::Min(Dt, 0.1f);
	Signals.Step(Step);
	Traffic.Step(Step, Signals, Blockers);
	PlaceTraffic(Step);
	ShowSignals();
	Weather(Dt);
	if (bTour) Tour(Dt);
}

void ACityDirector::PlaceTraffic(double Dt)
{
	const bool bLamps = LampsOn();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(GinzaTraffic), true, this);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* View = PC ? PC->PlayerCameraManager : nullptr;
	for (const sim::Npc& N : Traffic.Cars)
	{
		FRig& R = Rigs[N.Model];
		const sim::Lane& L = Traffic.Lanes[N.Lane];
		double X, Y;
		L.At(N.S, X, Y);
		FVector P = Ginza::Pos(X, Y);
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 80), P - FVector(0, 0, 80), ECC_Visibility, Q)) P.Z = H.ImpactPoint.Z;
		const FRotator Rot(FMath::RadiansToDegrees(N.A * 0.004), Ginza::Yaw(L.Yaw(N.S)).Yaw, 0);
		R.Chassis->SetWorldLocationAndRotation(P, Rot);
		const double Mid = (N.Front - N.Rear) * 50;
		R.Box->SetWorldLocationAndRotation(P + Rot.Vector() * Mid + FVector(0, 0, 90), FRotator(0, Rot.Yaw, 0));
		const double Turn = FMath::RadiansToDegrees(N.Spin * 0.32 / R.Tyre);
		for (int32 W = 0; W < 4; ++W)
			if (R.Wheel[W]) R.Wheel[W]->SetRelativeRotation(FRotator(W % 2 ? Turn : -Turn, W % 2 ? 180 : 0, 0).Quaternion());
		const float Tail = N.Braking ? 6.f : bLamps ? 1.f : 0.f;
		if (Tail != R.TailNow)
		{
			R.TailNow = Tail;
			Ginza::Glow(R.Tail, Tail);
			Ginza::Glow(R.Head, bLamps ? 1.f : 0.f);
		}
		if (R.Beam->IsVisible() != bLamps) { R.Beam->SetVisibility(bLamps); R.TailNow = -1; }

		// at a red light the chase camera ends up inside the car behind: do not draw that car as long as it is
		if (!View) continue;
		const FVector Eye = R.Chassis->GetComponentTransform().InverseTransformPosition(View->GetCameraLocation()), Half = R.Box->GetUnscaledBoxExtent();
		const double Edge = R.bHidden ? 45 : 30;                         // a little more to come back, so that it does not flicker
		const bool bInside = Eye.X > -N.Rear * 100 - Edge && Eye.X < N.Front * 100 + Edge && FMath::Abs(Eye.Y) < Half.Y + Edge && Eye.Z < Half.Z * 2.5 + Edge;
		if (bInside == R.bHidden) continue;
		R.bHidden = bInside;
		UE_LOG(LogGinza, Verbose, TEXT("car %d %s, camera at %s"), N.Model, bInside ? TEXT("hidden") : TEXT("shown"), *Eye.ToCompactString());
		TArray<USceneComponent*> Parts;
		R.Chassis->GetChildrenComponents(false, Parts);
		for (USceneComponent* C : Parts) if (UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(C)) Mesh->SetVisibility(!bInside);
	}
}

void ACityDirector::ShowSignals()
{
	for (FHead& H : Heads)
	{
		int32 On;                                                       // 0 green, 1 yellow, 2 red, 3 dark (blinking man)
		if (H.bPed)
		{
			const int W = Signals.Walk(H.Phase);
			On = W == 0 ? 2 : W == 1 ? 0 : FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.0) < 0.5 ? 0 : 3;
		}
		else On = (int32)Signals.Car(H.Phase);
		if (On == H.Shown) continue;
		H.Shown = On;
		for (int32 I = 0; I < 3; ++I) Ginza::Glow(H.Lamp[I], I == On ? 1.f : 0.f);
	}
}

FRotator ACityDirector::SunRotation(double Clock) const
{
	// early November; the same formula as build_level.py
	const double Lat = FMath::DegreesToRadians(Latitude), Dec = FMath::DegreesToRadians(-14.5), H = FMath::DegreesToRadians((Clock - 11.4) * 15);
	const double Alt = std::asin(std::sin(Lat) * std::sin(Dec) + std::cos(Lat) * std::cos(Dec) * std::cos(H));
	const double Az = std::atan2(std::sin(H), std::cos(H) * std::sin(Lat) - std::tan(Dec) * std::cos(Lat)) + UE_DOUBLE_PI;
	const double A = FMath::DegreesToRadians(North) - Az;
	const FVector D(std::cos(Alt) * std::cos(A), -std::cos(Alt) * std::sin(A), std::sin(Alt));
	return (-D).Rotation();
}

void ACityDirector::SetTime(EGinzaTime T)
{
	Time = T;
	Look();
}

void ACityDirector::Look()
{
	FMood M = Moods[(int32)Time];
	if (Time == EGinzaTime::Night && Night.Num() == 4) { M.EvMin = Night[0]; M.EvMax = Night[1]; M.Bias = Night[2]; M.Haze *= Night[3]; }
	const bool bLamps = LampsOn();
	if (Sun)
	{
		Sun->SetActorRotation(SunRotation(M.Hour));
		ULightComponent* L = Sun->GetLightComponent();
		L->SetIntensity(M.Lux * (bRain ? 0.05f : 1.f));
		L->SetVisibility(M.Lux > 0);
	}
	if (Fog)
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetFogDensity(bRain ? 0.022f : 0.006f);
		F->SetFogInscatteringColor(M.Haze * (bRain ? 1.8f : 1.f));
	}
	if (Grade)
	{
		FPostProcessSettings& S = Grade->Settings;
		const float Down = bRain && Time == EGinzaTime::Day ? 2.f : 0.f;
		S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
		S.AutoExposureMinBrightness = M.EvMin - Down;
		S.AutoExposureMaxBrightness = M.EvMax - Down;
		S.AutoExposureBias = M.Bias;
	}
	for (AActor* A : NightLights)
		if (A) if (ULightComponent* L = A->FindComponentByClass<ULightComponent>()) L->SetVisibility(bLamps);
}

void ACityDirector::Weather(float Dt)
{
	Rain = FMath::FInterpConstantTo(Rain, bRain ? 1.f : 0.f, Dt, 0.35f);
	Wet = FMath::FInterpConstantTo(Wet, bRain ? 1.f : 0.f, Dt, bRain ? 0.2f : 0.05f);
	if (Collection)
	{
		if (UMaterialParameterCollectionInstance* I = GetWorld()->GetParameterCollectionInstance(Collection))
		{
			I->SetScalarParameterValue(TEXT("Night"), Time == EGinzaTime::Day ? (bRain ? 0.5f : 0.f) : 1.f);
			I->SetScalarParameterValue(TEXT("Wet"), Wet);
			I->SetScalarParameterValue(TEXT("Rain"), Rain);
		}
	}
	if (!RainMesh) return;
	RainMesh->SetVisibility(Rain > 0.01f);
	if (Rain <= 0.01f) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	// the material wraps every streak around the camera in a 22 x 22 x 9 m box, so whole-box steps of the mesh do not show
	const FVector C = PC->PlayerCameraManager->GetCameraLocation();
	RainMesh->SetWorldLocation(FVector(FMath::RoundToDouble(C.X / 2200) * 2200, FMath::RoundToDouble(C.Y / 2200) * 2200, FMath::FloorToDouble(C.Z / 900) * 900));
	if (const ATaxiPawn* Me = Cast<ATaxiPawn>(PC->GetPawn()); Me && RainMaterial)
	{
		RainMaterial->SetVectorParameterValue(TEXT("Drift"), FLinearColor(Me->GetDrive() * 0.7));
		RainMaterial->SetScalarParameterValue(TEXT("Near"), Me->IsInside() ? 260.f : 60.f);
	}
}

bool ACityDirector::TrafficVelocity(const UPrimitiveComponent* Box, double& Vx, double& Vy) const
{
	for (const sim::Npc& N : Traffic.Cars)
	{
		if (Rigs[N.Model].Box != Box) continue;
		const double A = Traffic.Lanes[N.Lane].Yaw(N.S);
		Vx = N.V * std::cos(A); Vy = N.V * std::sin(A);
		return true;
	}
	return false;
}

void ACityDirector::Nearest(double X, double Y, double Yaw, double& NewX, double& NewY, double& NewYaw) const
{
	double Best = 1e18;
	for (size_t I = 0; I < Traffic.Lanes.size(); ++I)
	{
		const sim::Lane& L = Traffic.Lanes[I];
		double S, D;
		L.Local(X, Y, S, D);
		for (double Q = 10; Q < L.Length() - 40; Q += 4)
		{
			const double Cost = std::hypot(Q - S, D) + (std::cos(Yaw - L.Yaw(Q)) > 0.5 ? 0 : 25);
			if (Cost >= Best) continue;
			bool bFree = true;
			for (const sim::Npc& N : Traffic.Cars) if (N.Lane == (int)I && std::abs(N.S - Q) < N.Front + N.Rear + 6) bFree = false;
			if (!bFree) continue;
			Best = Cost;
			L.At(Q, NewX, NewY);
			NewYaw = L.Yaw(Q);
		}
	}
}

bool ACityDirector::TurnBack(double X, double Y, double Yaw, double& NewX, double& NewY, double& NewYaw) const
{
	bool bEnd = false;
	double Best = 1e18;
	for (const sim::Lane& L : Traffic.Lanes)
	{
		double S, D;
		L.Local(X, Y, S, D);
		if (std::abs(D) < 9 && std::cos(Yaw - L.Yaw(S)) > 0.5 && S > L.Length() - 12) bEnd = true;
	}
	if (!bEnd) return false;
	for (size_t I = 0; I < Traffic.Lanes.size(); ++I)
	{
		const sim::Lane& L = Traffic.Lanes[I];
		const double Far = std::hypot(L.X0 - X, L.Y0 - Y);
		bool bFree = true;
		for (const sim::Npc& N : Traffic.Cars) if (N.Lane == (int)I && N.S - N.Rear < 18) bFree = false;
		if (!bFree || Far >= Best) continue;
		Best = Far;
		L.At(6, NewX, NewY);
		NewYaw = L.Yaw(6);
	}
	return Best < 1e17;
}

/** One of the fixed views at the end of the tour. */
void ACityDirector::Show(const FSight& S)
{
	if (!TourCamera)
	{
		TourCamera = GetWorld()->SpawnActor<ACameraActor>();
		TourCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		GetWorld()->GetFirstPlayerController()->SetViewTarget(TourCamera);
	}
	TourCamera->SetActorLocationAndRotation(S.Eye, (S.At - S.Eye).Rotation());
	TourCamera->GetCameraComponent()->SetFieldOfView(S.Fov);
	if (bRain) SetRain(false), Wet = Rain = 0;
	if (Time != S.Light) SetTime(S.Light);
}

/** -GinzaTour: the car drives itself while pictures and frame rates are taken in every light, then the game closes. */
void ACityDirector::Tour(float Dt)
{
	static const EGinzaTime Times[] = {EGinzaTime::Day, EGinzaTime::Dusk, EGinzaTime::Night, EGinzaTime::Night};
	static const TCHAR* Names[] = {TEXT("day"), TEXT("dusk"), TEXT("night"), TEXT("rain")};
	static const TCHAR* Views[] = {TEXT("cockpit"), TEXT("chase"), TEXT("bonnet")};
	ATaxiPawn* Me = GetWorld()->GetFirstPlayerController() ? Cast<ATaxiPawn>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr;
	if (!Me) return;
	TourClock += Dt;
	++TourFrames;
	const int32 Last = 12 + Sights.Num();
	if (TourStep >= Last)
	{
		if (TourClock > 3) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		return;
	}
	const double Hold = TourStep < 0 ? 12.0 : TourStep >= 12 ? 9.0 : TourStep % 3 == 0 ? 11.0 : 6.0;                 // new light: give Lumen and the shaders time
	if (!bTourShot && TourClock < Hold) return;
	if (TourStep >= 0 && !bTourShot)
	{
		const FString Name = TourStep < 12 ? FString::Printf(TEXT("%s_%s"), Names[TourStep / 3], Views[TourStep % 3]) : Sights[TourStep - 12].Name;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (Area == TEXT("Ginza") ? FString() : Area) / (Name + TEXT(".png")), true, false);
		UE_LOG(LogGinza, Display, TEXT("tour %s: %.1f fps, %.0f km/h at %.0f, %.0f m"), *Name, TourFrames / TourClock, Me->Kmh(), Me->GetActorLocation().X / 100, -Me->GetActorLocation().Y / 100);
		bTourShot = true;
		return;
	}
	if (FScreenshotRequest::IsScreenshotRequested()) return;             // the picture is taken when this frame is drawn; change the view after that
	bTourShot = false;
	TourClock = 0;
	TourFrames = 0;
	if (++TourStep >= Last) return;                                      // the last picture still has to be written
	if (TourStep >= 12) { Show(Sights[TourStep - 12]); return; }
	Me->SetPilot(true);
	Me->SetView(TourStep % 3);
	if (TourStep % 3 == 0) { SetRain(TourStep / 3 == 3); SetTime(Times[TourStep / 3]); }
}
