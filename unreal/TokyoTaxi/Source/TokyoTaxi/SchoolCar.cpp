#include "SchoolCar.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"
#include "Sim/School.h"

namespace
{
const TCHAR* MirrorNames[3] = {TEXT("room"), TEXT("left"), TEXT("right")};
const TCHAR* NeedleNames[3] = {TEXT("speed"), TEXT("rpm"), TEXT("fuel")};
constexpr double MirrorEv = 13;                                               // the mirrors' pictures are taken with this exposure and brightened back

TSharedPtr<FJsonObject> Open(const FString& Path)
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogGinza, Error, TEXT("school car: %s is missing - run unreal/build.ps1 -Area exam"), *Path); return nullptr; }
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { UE_LOG(LogGinza, Error, TEXT("school car: %s: %s"), *Path, *Reader->GetErrorMessage()); return nullptr; }
	return Root;
}
double At(const TArray<TSharedPtr<FJsonValue>>& A, int32 I) { return A.IsValidIndex(I) ? A[I]->AsNumber() : 0.0; }
FVector Way(const TArray<TSharedPtr<FJsonValue>>& A) { return FVector(At(A, 0), -At(A, 1), At(A, 2)).GetSafeNormal(); }
/** Right-handed turn in the slice frame about an axis that is already given in Unreal's. */
FQuat Around(const FVector& Axis, double Degrees) { return FQuat(Axis, -FMath::DegreesToRadians(Degrees)); }
}

FVector USchoolCar::Spot(const TArray<TSharedPtr<FJsonValue>>& A) { return Ginza::Pos(At(A, 0), At(A, 1), At(A, 2)); }

bool USchoolCar::Load(FCarShape& Shape, sim::CarSpec& S)
{
	const TSharedPtr<FJsonObject> Numbers = Open(FPaths::ProjectContentDir() / TEXT("Exam/school_car.json"));
	Data = Open(FPaths::ProjectContentDir() / TEXT("Data/school.json"));
	if (!Numbers || !Data) { Data.Reset(); return false; }
	const FJsonObject &Size = *Numbers->GetObjectField(TEXT("size")), &Drive = *Numbers->GetObjectField(TEXT("drive"));

	sim::CarNumbers N;
	N.WheelBase = Size.GetNumberField(TEXT("wheelbase")); N.TrackFront = Size.GetNumberField(TEXT("track_front")); N.TrackRear = Size.GetNumberField(TEXT("track_rear")); N.Tyre = Size.GetNumberField(TEXT("tyre_radius"));
	N.Mass = Drive.GetNumberField(TEXT("mass")); N.Nose = Drive.GetNumberField(TEXT("front_weight")); N.Turning = Drive.GetNumberField(TEXT("turning_radius")); N.Turns = Drive.GetNumberField(TEXT("steering_turns"));
	N.Power = Drive.GetNumberField(TEXT("power")); N.Traction = Drive.GetNumberField(TEXT("traction")); N.Creep = Drive.GetNumberField(TEXT("creep")); N.CreepTo = Drive.GetNumberField(TEXT("creep_to"));
	S = sim::SpecOf(N);
	Nose = Size.GetNumberField(TEXT("front_overhang")); Long = Size.GetNumberField(TEXT("length")); Wide = Size.GetNumberField(TEXT("width"));
	TyreWidth = Size.GetNumberField(TEXT("tyre_width")); Idle = Drive.GetNumberField(TEXT("idle_rpm"));

	const UExamSettings* Set = GetDefault<UExamSettings>();
	const TArray<TSharedPtr<FJsonValue>>& Half = Data->GetArrayField(TEXT("hull"));
	Shape.Axle = S.WheelBase / 2; Shape.HalfTrack = S.Track / 2; Shape.Tyre = S.Tyre; Shape.CgAhead = S.WheelBase / 2 - S.Front;
	Shape.HullZ = Data->GetNumberField(TEXT("hull_z")); Shape.HullAhead = Data->GetNumberField(TEXT("hull_x")) - Shape.CgAhead;
	Shape.Hull = FVector(At(Half, 0), At(Half, 1), At(Half, 2)) * 100;
	Shape.Eye = Spot(Data->GetArrayField(TEXT("eye"))) + FVector(-Set->SeatBack, 0, Set->SeatUp);
	Shape.Bonnet = Spot(Data->GetArrayField(TEXT("bonnet")));
	const FVector Beam = Spot(Data->GetArrayField(TEXT("beams"))[0]->AsArray());
	Shape.Beam = FVector(Beam.X, FMath::Abs(Beam.Y), Beam.Z);
	Shape.Fov = Set->Fov; Shape.Tilt = Set->EyeTilt; Shape.Look = Set->LookIntoBend;
	return true;
}

UStaticMeshComponent* USchoolCar::Part(const TCHAR* Name, const TCHAR* Key)
{
	FVector Where = FVector::ZeroVector;
	if (Key)
	{
		const FJsonObject& O = *Data->GetObjectField(Key);
		Where = Spot(O.GetArrayField(TEXT("at")));
		FPart P;
		P.Axis = Way(O.GetArrayField(TEXT("axis")));
		O.TryGetNumberField(TEXT("move"), P.Move);
		Moving.Add(Key, P);
	}
	UStaticMeshComponent* C = Ginza::AddMesh(GetOwner(), Base, FString(TEXT("School/")) + Name, Where);
	if (C && Key) Parts.Add(Key, C);
	return C;
}

void USchoolCar::Build(USceneComponent* Chassis)
{
	if (!Data) return;
	Base = Chassis;
	Shell = Part(TEXT("body"));
	Glass = Part(TEXT("body_glass"));
	Part(TEXT("interior"));
	Part(TEXT("interior_glass"));
	if (Data->HasField(TEXT("door")))
	{
		Door = Part(TEXT("door"), TEXT("door"));
		const FJsonObject &D = *Data->GetObjectField(TEXT("door")), &G = *Data->GetObjectField(TEXT("pane"));
		Hinge = Spot(D.GetArrayField(TEXT("at")));
		Reach = D.GetNumberField(TEXT("reach"));
		Moving.Add(TEXT("pane"), {Way(G.GetArrayField(TEXT("axis"))), G.GetNumberField(TEXT("move"))});
		if (Door) Pane = Ginza::AddMesh(GetOwner(), Door, TEXT("School/door_glass"), Spot(G.GetArrayField(TEXT("at"))) - Hinge);
		if (Pane) Parts.Add(TEXT("pane"), Pane);
	}
	BeltOn = Part(TEXT("belt_on"));
	BeltOff = Part(TEXT("belt_off"));
	for (const TCHAR* N : {TEXT("steer"), TEXT("blinker"), TEXT("wiper"), TEXT("selector"), TEXT("handbrake"), TEXT("throttle"), TEXT("brake"), TEXT("brake2"), TEXT("wipe_driver"), TEXT("wipe_side")}) Part(N, N);
	Column = Spot(Data->GetObjectField(TEXT("steer"))->GetArrayField(TEXT("at")));
	const FJsonObject& Lever = *Data->GetObjectField(TEXT("selector"));
	const TCHAR* Gears[5] = {TEXT("P"), TEXT("R"), TEXT("N"), TEXT("D"), TEXT("B")};
	for (int32 I = 0; I < 5; ++I) Selector[I] = Lever.GetNumberField(Gears[I]);
	SelectorNow = Selector[0];

	if (UStaticMeshComponent* L = Part(TEXT("lamps")))
	{
		L->SetCastShadow(false);
		for (const FName& Slot : L->GetMaterialSlotNames()) Lamps.Add(Slot, Ginza::Lamp(L, *Slot.ToString()));
	}
	Lamps.Add(TEXT("stop_lamp"), Ginza::Lamp(Shell, TEXT("stop_lamp")));

	const FJsonObject& Dials = *Data->GetObjectField(TEXT("needles"));
	for (int32 I = 0; I < 3; ++I)
	{
		const FJsonObject& O = *Dials.GetObjectField(NeedleNames[I]);
		Needles[I] = {Way(O.GetArrayField(TEXT("axis"))), O.GetNumberField(TEXT("zero")), O.GetNumberField(TEXT("per")), O.GetNumberField(TEXT("top"))};
		Hands[I] = Ginza::AddMesh(GetOwner(), Base, TEXT("School/") + O.GetStringField(TEXT("mesh")), Spot(O.GetArrayField(TEXT("at"))));
		if (Hands[I]) Hands[I]->SetVisibleInRayTracing(false);                 // the hood keeps them out of the windscreen, for the rays it is too thin
	}
	for (int32 I = 0; I < 10; ++I)
	{
		Segments.Add(Ginza::LoadMesh(this, FString::Printf(TEXT("School/seg_%d"), I)));
		Inks.Add(Ginza::LoadMesh(this, FString::Printf(TEXT("School/ink_%d"), I)));
	}
	for (const TCHAR* G : Gears) Letters.Add(Ginza::LoadMesh(this, FString(TEXT("School/gear_")) + G));
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("speed"))) SpeedDigits.Add(Ginza::AddMesh(GetOwner(), Base, TEXT("School/seg_0"), Spot(V->AsArray())));
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("trip"))) TripDigits.Add(Ginza::AddMesh(GetOwner(), Base, TEXT("School/ink_0"), Spot(V->AsArray())));
	Parts.Add(TEXT("point"), Ginza::AddMesh(GetOwner(), Base, TEXT("School/ink_point"), Spot(Data->GetArrayField(TEXT("point")))));
	GearLetter = Ginza::AddMesh(GetOwner(), Base, TEXT("School/gear_P"), Spot(Data->GetArrayField(TEXT("gear"))));

	Wipe();

	const UExamSettings* Set = GetDefault<UExamSettings>();
	// The light of the sky that comes in through all windows and is thrown about inside: too fine for the engine, so a soft lamp without shadows stands in for it. It reaches the car only.
	Soft = NewObject<UPointLightComponent>(GetOwner());
	Soft->SetupAttachment(Base);
	Soft->SetRelativeLocation(FVector(-5, 0, 98));
	Soft->bUseInverseSquaredFalloff = false;
	Soft->LightFalloffExponent = 0.6f;
	Soft->AttenuationRadius = 240;
	Soft->Intensity = (float)Set->CabinLight;                                 // lux
	Soft->LightColor = FColor(225, 236, 255);
	Soft->SpecularScale = 0;
	Soft->CastShadows = false;
	Soft->LightingChannels.bChannel0 = false;
	Soft->LightingChannels.bChannel1 = true;
	Soft->RegisterComponent();
	TInlineComponentArray<UStaticMeshComponent*> All(GetOwner());
	for (UStaticMeshComponent* C : All) C->SetLightingChannels(true, true, false);

	const FJsonObject& Panes = *Data->GetObjectField(TEXT("mirrors"));
	for (int32 I = 0; I < 3; ++I)
	{
		const FJsonObject& O = *Panes.GetObjectField(MirrorNames[I]);
		FMirror& M = Glasses[I];
		M.At = Spot(O.GetArrayField(TEXT("at")));
		M.Normal = Way(O.GetArrayField(TEXT("n")));
		M.Up = (FVector::UpVector - M.Normal * M.Normal.Z).GetSafeNormal();
		M.Wide = O.GetNumberField(TEXT("w")) * 100; M.High = O.GetNumberField(TEXT("h")) * 100; M.Bend = O.GetNumberField(TEXT("bend")) * 100;
		M.Spot = M.At; M.Facing = M.Normal;
		UStaticMeshComponent* Face = Faces[I] = Ginza::AddMesh(GetOwner(), Base, FString(TEXT("School/mirror_")) + MirrorNames[I], M.At);
		if (!Face || Set->MirrorPixels < 16) continue;
		Face->SetCastShadow(false);

		UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(this);
		T->RenderTargetFormat = RTF_RGBA16f;
		T->ClearColor = FLinearColor::Black;
		const double Fine = Set->MirrorPixels / 24.5 * (I ? 1.3 : 1.0);         // the side mirrors are further away but show more
		T->InitAutoFormat(FMath::Max(16, FMath::RoundToInt(M.Wide * Fine)), FMath::Max(16, FMath::RoundToInt(M.High * Fine)));
		Targets[I] = T;
		if (UMaterialInstanceDynamic* D = Face->CreateDynamicMaterialInstance(0))
		{
			D->SetTextureParameterValue(TEXT("View"), T);
			D->SetScalarParameterValue(TEXT("Gain"), (float)(1.2 * FMath::Pow(2.0, MirrorEv) * Set->MirrorBright));
		}

		USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(GetOwner());
		C->SetupAttachment(Base);
		C->TextureTarget = T;
		C->CaptureSource = SCS_FinalColorHDR;
		C->bCaptureEveryFrame = C->bCaptureOnMovement = false;
		C->bAlwaysPersistRenderingState = true;
		C->bUseCustomProjectionMatrix = true;
		C->bUseRayTracingIfEnabled = false;
		C->LODDistanceFactor = 1.5f;
		// a small picture that is taken often: sun, sky and shadows, nothing that needs many frames to settle
		FEngineShowFlags& F = C->ShowFlags;
		F.SetLumenGlobalIllumination(false); F.SetLumenReflections(false); F.SetMegaLights(false); F.SetTemporalAA(false); F.SetMotionBlur(false); F.SetBloom(false); F.SetLensFlares(false);
		F.SetAmbientOcclusion(true); F.SetVolumetricFog(false); F.SetLocalExposure(false); F.SetVignette(false); F.SetEyeAdaptation(true);
		FPostProcessSettings& P = C->PostProcessSettings;
		P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = P.bOverride_AutoExposureBias = true;
		P.AutoExposureMinBrightness = P.AutoExposureMaxBrightness = (float)MirrorEv;
		P.AutoExposureBias = 0;
		C->PostProcessBlendWeight = 1;
		if (Glass) C->HiddenComponents.Add(Glass);
		if (Pane) C->HiddenComponents.Add(Pane);
		C->HiddenComponents.Add(Face);
		C->RegisterComponent();
		Views[I] = C;
	}
}

void USchoolCar::SetDaylight(double Share, double Ev)
{
	const UExamSettings* Set = GetDefault<UExamSettings>();
	if (Soft) Soft->SetIntensity((float)(Set->CabinLight * Share));
	for (int32 I = 0; I < 3; ++I)
	{
		if (UMaterialInstanceDynamic* D = Faces[I] ? Cast<UMaterialInstanceDynamic>(Faces[I]->GetMaterial(0)) : nullptr) D->SetScalarParameterValue(TEXT("Gain"), (float)(1.2 * FMath::Pow(2.0, Ev) * Set->MirrorBright));
		if (Views[I]) Views[I]->PostProcessSettings.AutoExposureMinBrightness = Views[I]->PostProcessSettings.AutoExposureMaxBrightness = (float)Ev;
	}
}

void USchoolCar::Turn(const TCHAR* Name, double Degrees)
{
	const FPart* P = Moving.Find(Name);
	const TObjectPtr<UStaticMeshComponent>* C = Parts.Find(Name);
	if (P && C && *C) (*C)->SetRelativeRotation(Around(P->Axis, Degrees));
}

void USchoolCar::Wipe()
{
	Screen = Ginza::Lamp(Glass, TEXT("car_glass_front"));
	const TCHAR* Names[] = {TEXT("wipe_driver"), TEXT("wipe_side")};
	for (int32 I = 0; I < 2 && Screen; ++I)
	{
		const TSharedPtr<FJsonObject>* O = nullptr;
		const FPart* P = Moving.Find(Names[I]);
		if (!P || !Data->TryGetObjectField(Names[I], O) || !(*O)->HasField(TEXT("rest"))) { Screen = nullptr; return; }
		const auto Set = [this, I](const TCHAR* Key, const FVector& V) { Screen->SetVectorParameterValue(*FString::Printf(TEXT("%s%d"), Key, I), FLinearColor(V)); };
		const TArray<TSharedPtr<FJsonValue>>& Span = (*O)->GetArrayField(TEXT("span"));
		const FQuat Way = Around(P->Axis, P->Move);
		Set(TEXT("At"), Spot((*O)->GetArrayField(TEXT("at"))));
		Set(TEXT("Ax"), Way.GetRotationAxis());
		Set(TEXT("To"), Spot((*O)->GetArrayField(TEXT("rest"))).GetSafeNormal());
		Set(TEXT("Sp"), FVector(Span[0]->AsNumber() * 100, Span[1]->AsNumber() * 100 + 1, Way.GetAngle()));      // GetAngle is positive about GetRotationAxis
	}
}

void USchoolCar::Aim(const FCabin& In)
{
	for (int32 I = 0; I < 3; ++I)
	{
		const double Turned = I == 2 ? DoorNow : 0;
		if (Shown[I] == In.Askew[I] && (I != 2 || ShownDoor == Turned)) continue;
		Shown[I] = In.Askew[I];
		if (I == 2) ShownDoor = Turned;
		FMirror& M = Glasses[I];
		const FVector Up = (FVector::UpVector - M.Facing * M.Facing.Z).GetSafeNormal(), Right = FVector::CrossProduct(Up, M.Facing);
		const FQuat Hand = FQuat(Up, FMath::DegreesToRadians(In.Askew[I])) * FQuat(Right, FMath::DegreesToRadians(In.Askew[I] * 0.5)), Swung = Around(FVector::UpVector, Turned), Q = Swung * Hand;
		M.At = I == 2 ? Hinge + Swung.RotateVector(M.Spot - Hinge) : M.Spot;
		M.Normal = Q.RotateVector(M.Facing);
		M.Up = Q.RotateVector(Up);
		if (Faces[I]) Faces[I]->SetRelativeLocationAndRotation(M.At, Q);
	}
}

void USchoolCar::Light(FName Lamp, bool bOn, float Level)
{
	bool& Was = Lit.FindOrAdd(Lamp, !bOn);
	if (Was == bOn) return;
	Was = bOn;
	if (const TObjectPtr<UMaterialInstanceDynamic>* M = Lamps.Find(Lamp)) Ginza::Glow(*M, bOn ? Level : 0.f);
}

void USchoolCar::Show(const FCabin& In, const sim::Dash& Dash, const sim::Car& Car, float Dt)
{
	if (!Data || !Base) return;
	const auto Toward = [Dt](double& Now, double Want, double Speed) { Now = FMath::FInterpConstantTo(Now, Want, (double)Dt, Speed); return Now; };
	const auto Share = [this](const TCHAR* Name) { const FPart* P = Moving.Find(Name); return P ? P->Move : 0.0; };
	Turn(TEXT("steer"), -FMath::RadiansToDegrees(In.Wheel));
	Turn(TEXT("handbrake"), Share(TEXT("handbrake")) * Toward(HandNow, In.bHand ? 1 : 0, In.bHand ? 3.2 : 4.5));
	Turn(TEXT("selector"), Toward(SelectorNow, Selector[(int32)In.Gear], 70));
	Turn(TEXT("blinker"), -Share(TEXT("blinker")) * Toward(StalkNow, In.Stalk, 12));
	Turn(TEXT("wiper"), Share(TEXT("wiper")) * Toward(WiperLever, In.bWipe ? 1 : 0, 6));
	if ((In.bWipe && Dash.Live()) || WiperClock > 0) { WiperClock += Dt / 1.45; if (WiperClock >= 1) WiperClock = In.bWipe && Dash.Live() ? WiperClock - 1 : 0; }      // they always run back to where they rest
	WiperNow = (1 - std::cos(2 * PI * WiperClock)) / 2;
	for (const TCHAR* W : {TEXT("wipe_driver"), TEXT("wipe_side")}) Turn(W, Share(W) * WiperNow);
	if (Screen) { Screen->SetScalarParameterValue(TEXT("Wiped"), WiperClock > 0 ? 1.f : 0.f); Screen->SetScalarParameterValue(TEXT("Wipe"), (float)WiperClock); }
	if (const TObjectPtr<UStaticMeshComponent>* C = Parts.Find(TEXT("steer")); C && *C) (*C)->SetRelativeLocation(Column + FVector(0, 0, In.Tilt * 2.5));
	DoorNow = FMath::RadiansToDegrees(2 * std::asin(FMath::Clamp(In.Door / 2 / Reach, 0.0, 0.7)));
	Turn(TEXT("door"), DoorNow);
	Turn(TEXT("pane"), Share(TEXT("pane")) * Toward(PaneNow, In.bWindow ? 1 : 0, 0.45));
	Aim(In);
	Turn(TEXT("throttle"), Share(TEXT("throttle")) * Toward(ThrottleNow, In.Throttle, 6));
	Turn(TEXT("brake"), Share(TEXT("brake")) * Toward(BrakeNow, FMath::Sqrt(FMath::Clamp(FMath::Max(In.Brake, In.Helper), 0.0, 1.0)), 6));      // it gives at first, then only the force grows
	Turn(TEXT("brake2"), Share(TEXT("brake2")) * Toward(HelperNow, FMath::Sqrt(FMath::Clamp(In.Helper, 0.0, 1.0)), 6));

	const double Values[3] = {Dash.Kmh, Dash.Rpm / 1000, Dash.Live() ? Dash.Fuel : 0};
	for (int32 I = 0; I < 3; ++I) if (Hands[I]) Hands[I]->SetRelativeRotation(Around(Needles[I].Axis, Needles[I].Zero + Needles[I].Per * FMath::Clamp(Values[I], 0.0, Needles[I].Top)));

	const bool bLive = Dash.Live(), bStop = Car.Braking || In.Helper > 0.02;
	Light(TEXT("tell_left"), In.bFlashLeft); Light(TEXT("tell_right"), In.bFlashRight);
	Light(TEXT("tell_left2"), In.bFlashLeft); Light(TEXT("tell_right2"), In.bFlashRight);
	Light(TEXT("tell_hazard"), In.bHazard ? In.bFlashLeft : false);
	Light(TEXT("tell_brake"), Dash.LampBrake(In.bHand));
	Light(TEXT("tell_brake2"), In.Brake > 0.02 || In.Helper > 0.02);            // tells the instructor that the learner brakes
	Light(TEXT("tell_belt"), Dash.LampBelt());
	Light(TEXT("tell_door"), Dash.LampDoor());
	Light(TEXT("tell_bag"), false);
	for (const TCHAR* L : {TEXT("tell_engine"), TEXT("tell_oil"), TEXT("tell_battery")}) Light(L, Dash.LampEngine());
	Light(TEXT("tell_lamps"), In.bLamps && bLive);
	Light(TEXT("tell_start"), !Dash.Runs());
	Light(TEXT("stop_lamp"), bStop, 3.f);
	if (BeltOn) BeltOn->SetVisibility(Dash.Belt);
	if (BeltOff) BeltOff->SetVisibility(!Dash.Belt);

	const auto Figures = [](TArray<TObjectPtr<UStaticMeshComponent>>& Places, const TArray<TObjectPtr<UStaticMesh>>& Forms, int32 Value, int32 Least)
	{
		for (int32 I = 0, V = Value; I < Places.Num(); ++I, V /= 10)
		{
			if (!Places[I]) continue;
			Places[I]->SetVisibility(Value >= 0 && (I < Least || V > 0));
			if (Value >= 0 && Forms.IsValidIndex(V % 10) && Forms[V % 10]) Places[I]->SetStaticMesh(Forms[V % 10]);
		}
	};
	const int32 Speed = bLive ? FMath::RoundToInt(Dash.Kmh) : -1, Trip = bLive ? (int32)(Dash.Trip / 100) % 10000 : -1, Gear = bLive ? (int32)In.Gear : -1;
	if (Speed != SpeedShown) { SpeedShown = Speed; Figures(SpeedDigits, Segments, Speed, 1); }
	if (Trip != TripShown) { TripShown = Trip; Figures(TripDigits, Inks, Trip, 2); if (Parts[TEXT("point")]) Parts[TEXT("point")]->SetVisibility(Trip >= 0); }
	if (Gear != GearShown && GearLetter)
	{
		GearShown = Gear;
		GearLetter->SetVisibility(Gear >= 0);
		if (Letters.IsValidIndex(Gear) && Letters[Gear]) GearLetter->SetStaticMesh(Letters[Gear]);
	}
}

/** The picture is taken from where the eye seems to be behind the glass, and the glass is its frame. A curved mirror moves that point closer, so that more fits in. */
FVector USchoolCar::FMirror::From(const FVector& Eye) const
{
	const FVector Off = Eye - Normal * (2 * FVector::DotProduct(Eye - At, Normal)) - At;
	const double Far = Off.Size();
	return At + Off * (Bend > 0 ? Bend / (Bend + 2 * Far) : 1.0);
}

bool USchoolCar::InMirror(int32 I, const FVector& Eye, const FVector& Point, FVector2D& Where) const
{
	const FMirror& M = Glasses[I];
	const FVector V = M.From(Eye), Right = FVector::CrossProduct(M.Up, M.Normal), D = Point - V;
	const double Deep = FVector::DotProduct(D, M.Normal), Sheet = FVector::DotProduct(M.At - V, M.Normal);
	if (Deep <= Sheet) return false;
	const FVector Q = V + D * (Sheet / Deep) - M.At;
	Where = FVector2D(0.5 - FVector::DotProduct(Q, Right) / M.Wide, 0.5 - FVector::DotProduct(Q, M.Up) / M.High);     // the driver looks at it from the other side
	return Where.X > 0 && Where.X < 1 && Where.Y > 0 && Where.Y < 1;
}

FLinearColor USchoolCar::MirrorColor(int32 I, const FVector2D& From, const FVector2D& To) const
{
	FLinearColor Sum(0, 0, 0, 0);
	TArray<FLinearColor> All;
	if (!Targets[I] || !Targets[I]->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(All)) return Sum;
	const int32 W = Targets[I]->SizeX, H = Targets[I]->SizeY;
	int32 N = 0;
	for (int32 Y = FMath::Clamp((int32)(From.Y * H), 0, H - 1); Y <= FMath::Clamp((int32)(To.Y * H), 0, H - 1); ++Y)
		for (int32 X = FMath::Clamp((int32)((1 - To.X) * W), 0, W - 1); X <= FMath::Clamp((int32)((1 - From.X) * W), 0, W - 1); ++X, ++N) Sum += All[Y * W + X];
	return Sum * (1.f / FMath::Max(N, 1));
}

void USchoolCar::Mirrors(const FVector& Eye, const FVector& Forward)
{
	// one picture a frame; a mirror that is being looked at gets more of them
	int32 Next = INDEX_NONE;
	double Most = 0;
	for (int32 I = 0; I < 3; ++I)
	{
		if (!Views[I]) continue;
		FMirror& M = Glasses[I];
		++M.Age;
		const double Seen = FVector::DotProduct((M.At - Eye).GetSafeNormal(), Forward), Due = M.Age / (Seen > 0.85 ? 1.0 : Seen > 0.5 ? 2.0 : 6.0);
		if (Due > Most) { Most = Due; Next = I; }
	}
	if (Next == INDEX_NONE || Most < 1) return;
	FMirror& M = Glasses[Next];
	M.Age = 0;
	++Pictures;

	const FVector V = M.From(Eye), Right = FVector::CrossProduct(M.Up, M.Normal), To = M.At - V;
	const double Deep = FVector::DotProduct(To, M.Normal), X = FVector::DotProduct(To, Right), Y = FVector::DotProduct(To, M.Up);
	if (Deep < 1) return;
	FMatrix P(EForceInit::ForceInitToZero);                                   // reversed depth without a far end, as the engine has it
	P.M[0][0] = 2 * Deep / M.Wide; P.M[1][1] = 2 * Deep / M.High;
	P.M[2][0] = -2 * X / M.Wide; P.M[2][1] = -2 * Y / M.High;
	P.M[2][3] = 1; P.M[3][2] = Deep + 1.5;                                    // nothing in front of the glass
	USceneCaptureComponent2D* C = Views[Next];
	C->CustomProjectionMatrix = P;
	C->FOVAngle = (float)FMath::RadiansToDegrees(2 * std::atan(M.Wide / 2 / Deep));
	C->SetRelativeLocationAndRotation(V, FRotationMatrix::MakeFromXZ(M.Normal, M.Up).ToQuat());
	C->CaptureSceneDeferred();
}
