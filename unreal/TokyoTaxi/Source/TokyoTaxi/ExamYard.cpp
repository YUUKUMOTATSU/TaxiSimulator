#include "ExamYard.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GinzaUnits.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshAttributes.h"

namespace
{
using FPoint = std::pair<double, double>;
using FOutline = std::vector<FPoint>;
constexpr double Thin = 0.006;                                              // paint above the asphalt

double At(const TArray<TSharedPtr<FJsonValue>>& A, int32 I) { return A.IsValidIndex(I) ? A[I]->AsNumber() : 0.0; }
std::string Str(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }

double Area(const FOutline& P)
{
	double A = 0;
	for (size_t I = 0, J = P.size() - 1; I < P.size(); J = I++) A += P[J].first * P[I].second - P[I].first * P[J].second;
	return A / 2;
}

// Outline moved inwards by D (counter-clockwise outlines).
FOutline Inset(const FOutline& P, double D)
{
	FOutline O;
	const size_t N = P.size();
	for (size_t I = 0; I < N; ++I)
	{
		const FPoint &A = P[(I + N - 1) % N], &B = P[I], &C = P[(I + 1) % N];
		const double La = std::hypot(B.first - A.first, B.second - A.second), Lb = std::hypot(C.first - B.first, C.second - B.second);
		const double Nx = -(B.second - A.second) / La, Ny = (B.first - A.first) / La, Mx = -(C.second - B.second) / Lb, My = (C.first - B.first) / Lb;
		const double K = D / FMath::Max(0.2, 1 + Nx * Mx + Ny * My);
		O.push_back({B.first + (Nx + Mx) * K, B.second + (Ny + My) * K});
	}
	return O;
}

/** Polygons in the slice frame (counter-clockwise seen from outside), one mesh section per material. */
struct FBuilder
{
	FMeshDescription D;
	FStaticMeshAttributes Attr;
	TMap<FName, FPolygonGroupID> Groups;
	FBuilder() : Attr(D) { Attr.Register(); }

	void Face(const TCHAR* Material, const TArray<FVector>& P, bool bWall)
	{
		FPolygonGroupID* G = Groups.Find(Material);
		if (!G)
		{
			G = &Groups.Add(Material, D.CreatePolygonGroup());
			Attr.GetPolygonGroupMaterialSlotNames()[*G] = Material;
		}
		FVector Up = FVector::ZeroVector;                                    // Newell: also right for outlines with dents
		for (int32 I = 0, J = P.Num() - 1; I < P.Num(); J = I++) Up += FVector((P[J].Y - P[I].Y) * (P[J].Z + P[I].Z), (P[J].Z - P[I].Z) * (P[J].X + P[I].X), (P[J].X - P[I].X) * (P[J].Y + P[I].Y));
		Up.Normalize();
		const FVector Along = bWall ? (P[1] - P[0]).GetSafeNormal() : FVector(1, 0, 0);
		TArray<FVertexInstanceID> Loop;
		for (const FVector& Q : P)
		{
			const FVertexID V = D.CreateVertex();
			Attr.GetVertexPositions()[V] = FVector3f(Ginza::Pos(Q.X, Q.Y, Q.Z));
			const FVertexInstanceID W = D.CreateVertexInstance(V);
			Attr.GetVertexInstanceNormals()[W] = FVector3f(Up.X, -Up.Y, Up.Z);
			Attr.GetVertexInstanceTangents()[W] = FVector3f(Along.X, -Along.Y, Along.Z);
			Attr.GetVertexInstanceBinormalSigns()[W] = 1.f;
			Attr.GetVertexInstanceColors()[W] = FVector4f(1, 1, 1, 1);
			Attr.GetVertexInstanceUVs().Set(W, 0, bWall ? FVector2f(FVector::DotProduct(Q, Along), -Q.Z) : FVector2f(Q.X, -Q.Y));
			Loop.Add(W);
		}
		D.CreatePolygon(*G, Loop);
	}
	void Flat(const TCHAR* Material, const FOutline& P, double Z) { TArray<FVector> Q; for (const FPoint& V : P) Q.Add(FVector(V.first, V.second, Z)); Face(Material, Q, false); }
	void Strip(const TCHAR* Material, double X0, double Y0, double X1, double Y1, double Width, double Z)
	{
		const double L = FMath::Max(std::hypot(X1 - X0, Y1 - Y0), 1e-6), Nx = -(Y1 - Y0) / L * Width / 2, Ny = (X1 - X0) / L * Width / 2;
		Flat(Material, {{X0 - Nx, Y0 - Ny}, {X1 - Nx, Y1 - Ny}, {X1 + Nx, Y1 + Ny}, {X0 + Nx, Y0 + Ny}}, Z);
	}
};
}

AExamYard::AExamYard()
{
	Shape = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);              // the wheels ask Sim, not the mesh
	RootComponent = Shape;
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

bool AExamYard::Open(const FString& Name)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Exam") / (Name + TEXT(".json"));
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogGinza, Error, TEXT("exam: cannot read %s"), *Path); return false; }
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { UE_LOG(LogGinza, Error, TEXT("exam: %s: %s"), *Path, *Reader->GetErrorMessage()); return false; }
	Read(*Root);
	Build(*Root);
	Sky();
	UE_LOG(LogGinza, Display, TEXT("exam: %s, %d kerbs, %d slopes, %d spots"), *Name, (int32)Sim.Islands.size(), (int32)Sim.Ramps.size(), Spots.Num());
	return Spots.Num() > 0;
}

void AExamYard::Read(const FJsonObject& Root)
{
	Title = Root.GetStringField(TEXT("title"));
	const double High = Root.GetNumberField(TEXT("kerb"));
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("islands")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		std::vector<sim::Corner> C;
		for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("pts"))) C.push_back({At(P->AsArray(), 0), At(P->AsArray(), 1), At(P->AsArray(), 2)});
		sim::Island I;
		I.Id = Str(O->GetStringField(TEXT("id")));
		I.High = High;
		I.Pts = sim::Rounded(C);
		if (Area(I.Pts) < 0) std::reverse(I.Pts.begin(), I.Pts.end());
		Sim.Islands.push_back(I);
	}
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("ramps")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const TArray<TSharedPtr<FJsonValue>> &A = O->GetArrayField(TEXT("from")), &B = O->GetArrayField(TEXT("to"));
		sim::Ramp R;
		R.Id = Str(O->GetStringField(TEXT("id")));
		R.X0 = At(A, 0); R.Y0 = At(A, 1); R.X1 = At(B, 0); R.Y1 = At(B, 1);
		R.Width = O->GetNumberField(TEXT("width"));
		for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("profile"))) R.Profile.push_back({At(P->AsArray(), 0), At(P->AsArray(), 1)});
		Sim.Ramps.push_back(R);
		// a kerb along both sides, one piece per slope so that its top stays flat across
		const double Wide = O->GetNumberField(TEXT("kerb")), L = std::hypot(R.X1 - R.X0, R.Y1 - R.Y0), Cx = (R.X1 - R.X0) / L, Cy = (R.Y1 - R.Y0) / L;
		for (size_t K = 1; K < R.Profile.size(); ++K)
			for (const double Side : {1.0, -1.0})
			{
				sim::Island I;
				I.Id = R.Id + Str(Side > 0 ? TEXT("左侧") : TEXT("右侧"));
				I.High = High;
				const double S0 = R.Profile[K - 1].first, S1 = R.Profile[K].first, D0 = Side * (R.Width / 2 - Wide), D1 = Side * R.Width / 2;
				for (const FPoint& P : FOutline{{S0, D0}, {S1, D0}, {S1, D1}, {S0, D1}}) I.Pts.push_back({R.X0 + P.first * Cx - P.second * Cy, R.Y0 + P.first * Cy + P.second * Cx});
				if (Area(I.Pts) < 0) std::reverse(I.Pts.begin(), I.Pts.end());
				Sim.Islands.push_back(I);
			}
	}
	for (sim::Island& I : Sim.Islands) I.Close();
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("spots")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("at"));
		Spots.Add({O->GetStringField(TEXT("id")), O->GetStringField(TEXT("hint")), At(P, 0), At(P, 1), FMath::DegreesToRadians(At(P, 2))});
	}
}

void AExamYard::Build(const FJsonObject& Root)
{
	FBuilder B;
	const TArray<TSharedPtr<FJsonValue>>& G = Root.GetArrayField(TEXT("ground"));
	const double X0 = At(G, 0), Y0 = At(G, 1), X1 = At(G, 2), Y1 = At(G, 3);
	B.Flat(TEXT("grass"), {{-280, -280}, {280, -280}, {280, 280}, {-280, 280}}, -0.03);
	B.Flat(TEXT("asphalt"), {{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}}, 0);
	for (const sim::Island& I : Sim.Islands)
	{
		// the base of an island on a slope follows it: every outline point asks for its own height
		const auto Base = [this](double X, double Y, double Mx, double My) { return Sim.Height(X + (Mx - X) * 1e-3, Y + (My - Y) * 1e-3); };
		double Mx = 0, My = 0;
		for (const FPoint& P : I.Pts) { Mx += P.first / I.Pts.size(); My += P.second / I.Pts.size(); }
		const FOutline In = Inset(I.Pts, 0.15);
		TArray<FVector> Top;
		for (size_t K = 0, J = I.Pts.size() - 1; K < I.Pts.size(); J = K++)
		{
			const FPoint &P = I.Pts[J], &Q = I.Pts[K];
			const double Zp = Base(P.first, P.second, Mx, My), Zq = Base(Q.first, Q.second, Mx, My);
			B.Face(TEXT("kerb"), {FVector(P.first, P.second, 0), FVector(Q.first, Q.second, 0), FVector(Q.first, Q.second, Zq + I.High), FVector(P.first, P.second, Zp + I.High)}, true);
			B.Face(TEXT("kerb"), {FVector(P.first, P.second, Zp + I.High), FVector(Q.first, Q.second, Zq + I.High), FVector(In[K].first, In[K].second, Zq + I.High), FVector(In[J].first, In[J].second, Zp + I.High)}, false);
			Top.Add(FVector(In[K].first, In[K].second, Zq + I.High));
		}
		B.Face(I.Pts.size() > 4 ? TEXT("grass") : TEXT("kerb"), Top, false);
	}
	for (const sim::Ramp& R : Sim.Ramps)
	{
		const double L = std::hypot(R.X1 - R.X0, R.Y1 - R.Y0), Cx = (R.X1 - R.X0) / L, Cy = (R.Y1 - R.Y0) / L, W = R.Width / 2;
		const auto At3 = [&](double S, double D, double Z) { return FVector(R.X0 + S * Cx - D * Cy, R.Y0 + S * Cy + D * Cx, Z); };
		for (size_t K = 1; K < R.Profile.size(); ++K)
		{
			const FPoint &P = R.Profile[K - 1], &Q = R.Profile[K];
			B.Face(TEXT("asphalt_new"), {At3(P.first, -W, P.second), At3(Q.first, -W, Q.second), At3(Q.first, W, Q.second), At3(P.first, W, P.second)}, false);
		}
	}
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("lines")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const TArray<TSharedPtr<FJsonValue>> &P = O->GetArrayField(TEXT("from")), &Q = O->GetArrayField(TEXT("to"));
		B.Strip(TEXT("paint_white"), At(P, 0), At(P, 1), At(Q, 0), At(Q, 1), O->GetNumberField(TEXT("width")), Thin);
	}
	for (const TSharedPtr<FJsonValue>& V : Root.GetArrayField(TEXT("posts")))
	{
		const double X = At(V->AsArray(), 0), Y = At(V->AsArray(), 1), R = 0.03;
		FOutline Ring;
		for (int32 K = 0; K < 12; ++K) Ring.push_back({X + R * std::cos(K * UE_DOUBLE_PI / 6), Y + R * std::sin(K * UE_DOUBLE_PI / 6)});
		for (int32 Part = 0; Part < 4; ++Part)                                // red and white, 1.6 m
			for (size_t K = 0, J = Ring.size() - 1; K < Ring.size(); J = K++)
				B.Face(Part % 2 ? TEXT("panel_white") : TEXT("panel_red"), {FVector(Ring[J].first, Ring[J].second, Part * 0.4), FVector(Ring[K].first, Ring[K].second, Part * 0.4), FVector(Ring[K].first, Ring[K].second, Part * 0.4 + 0.4), FVector(Ring[J].first, Ring[J].second, Part * 0.4 + 0.4)}, true);
	}

	Mesh = NewObject<UStaticMesh>(this);
	for (const TPair<FName, FPolygonGroupID>& P : B.Groups)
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
	Mesh->BuildFromMeshDescriptions({&B.D}, Params);
	Shape->SetStaticMesh(Mesh);
}

/** A clear day; the same light as the street at 14:00. */
void AExamYard::Sky()
{
	UWorld* World = GetWorld();
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensity(78000);
	L->SetLightSourceAngle(0.53f);
	L->SetAtmosphereSunLight(true);
	Sun->SetActorRotation(FRotator(-36, 152, 0));
	World->SpawnActor<ASkyAtmosphere>();
	World->SpawnActor<AVolumetricCloud>();
	ASkyLight* Dome = World->SpawnActor<ASkyLight>();
	Dome->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Dome->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>();
	Fog->GetComponent()->SetFogDensity(0.006f);
	Fog->GetComponent()->SetFogHeightFalloff(0.05f);
	APostProcessVolume* Look = World->SpawnActor<APostProcessVolume>();
	Look->bUnbound = true;
	FPostProcessSettings& S = Look->Settings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
	S.AutoExposureMinBrightness = 11.5f; S.AutoExposureMaxBrightness = 15.f; S.AutoExposureBias = 0.5f;
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;             // slow driving: every edge has to stay sharp
}
