#include "ExamGround.h"

namespace Ground
{
using sim::Outline;
using sim::Point;

namespace
{
double Length(const Point& A, const Point& B) { return std::hypot(B.first - A.first, B.second - A.second); }
FVector At(const Point& P, double Z) { return FVector(P.first, P.second, Z); }

/** The distance to the next kerb, and whether a place is road. */
struct FRoad
{
	const sim::Course& Map;
	double Edge(double X, double Y) const
	{
		double Best = 1e9;
		for (const sim::Island& I : Map.Islands) { double A, B; Best = FMath::Min(Best, FMath::Abs(I.Edge(X, Y, A, B))); }
		return Best;
	}
	bool Is(double X, double Y) const { for (const sim::Island& I : Map.Islands) if (I.Inside(X, Y)) return false; return true; }
};

/** A band along a line on the ground, Width wide, strong in its middle; Strength at every point. */
void Band(FBuilder& B, const TCHAR* Material, const Outline& P, const TArray<float>& Strength, double Width, double Z, const sim::Course& Map)
{
	TArray<FVector> L, R;
	for (size_t K = 0; K < P.size(); ++K)
	{
		const Point &A = P[K ? K - 1 : 0], &C = P[FMath::Min(K + 1, P.size() - 1)];
		const double D = FMath::Max(Length(A, C), 1e-6), Nx = -(C.second - A.second) / D * Width / 2, Ny = (C.first - A.first) / D * Width / 2;
		L.Add(FVector(P[K].first + Nx, P[K].second + Ny, Map.Height(P[K].first + Nx, P[K].second + Ny) + Z));
		R.Add(FVector(P[K].first - Nx, P[K].second - Ny, Map.Height(P[K].first - Nx, P[K].second - Ny) + Z));
	}
	for (int32 K = 1; K < L.Num(); ++K)
		if (Strength[K - 1] > 0 || Strength[K] > 0) B.Stain(Material, {R[K - 1], R[K], L[K], L[K - 1]}, {{Strength[K - 1], 0}, {Strength[K], 0}, {Strength[K], 1}, {Strength[K - 1], 1}});
}

void Blot(FBuilder& B, const TCHAR* Material, double X, double Y, double R, float Strength, double Z, FRandomStream& Dice)
{
	const int32 N = 14;
	TArray<FVector> Ring;
	for (int32 K = 0; K < N; ++K) { const double A = K * UE_DOUBLE_TWO_PI / N, Q = R * Dice.FRandRange(0.72f, 1.f); Ring.Add(FVector(X + Q * std::cos(A), Y + Q * std::sin(A), Z)); }
	for (int32 K = 0; K < N; ++K) { const FVector M(X, Y, Z); B.Stain(Material, {M, Ring[K], Ring[(K + 1) % N], M}, {{Strength, 0.5f}, {Strength, 0}, {Strength, 0}, {Strength, 0.5f}}); }
}
}

Outline Inset(const Outline& P, double D)
{
	Outline O;
	const size_t N = P.size();
	for (size_t I = 0; I < N; ++I)
	{
		const Point &A = P[(I + N - 1) % N], &B = P[I], &C = P[(I + 1) % N];
		const double La = std::hypot(B.first - A.first, B.second - A.second), Lb = std::hypot(C.first - B.first, C.second - B.second);
		const double Nx = -(B.second - A.second) / La, Ny = (B.first - A.first) / La, Mx = -(C.second - B.second) / Lb, My = (C.first - B.first) / Lb;
		const double K = D / FMath::Max(0.2, 1 + Nx * Mx + Ny * My);
		O.push_back({B.first + (Nx + Mx) * K, B.second + (Ny + My) * K});
	}
	return O;
}

void FBuilder::Stain(const TCHAR* Material, const FVector (&P)[4], const FVector2f (&Uv)[4])
{
	FPolygonGroupID* G = Groups.Find(Material);
	if (!G)
	{
		G = &Groups.Add(Material, D.CreatePolygonGroup());
		Attr.GetPolygonGroupMaterialSlotNames()[*G] = Material;
	}
	const FVector Up = FVector::CrossProduct(P[2] - P[0], P[3] - P[1]).GetSafeNormal(), Along = (P[1] - P[0]).GetSafeNormal();
	TArray<FVertexInstanceID> Loop;
	for (int32 K = 0; K < 4; ++K)
	{
		if (K == 3 && P[3].Equals(P[0], 1e-9)) break;                         // a triangle
		const FVertexID V = D.CreateVertex();
		Attr.GetVertexPositions()[V] = FVector3f(Ginza::Pos(P[K].X, P[K].Y, P[K].Z));
		const FVertexInstanceID W = D.CreateVertexInstance(V);
		Attr.GetVertexInstanceNormals()[W] = FVector3f(Up.X, -Up.Y, Up.Z);
		Attr.GetVertexInstanceTangents()[W] = FVector3f(Along.X, -Along.Y, Along.Z);
		Attr.GetVertexInstanceBinormalSigns()[W] = 1.f;
		Attr.GetVertexInstanceColors()[W] = FVector4f(1, 1, 1, 1);
		Attr.GetVertexInstanceUVs().Set(W, 0, Uv[K]);
		Loop.Add(W);
	}
	D.CreatePolygon(*G, Loop);
}

void Kerb(FBuilder& Stone, FBuilder& Stains, const sim::Island& I, TFunctionRef<double(size_t)> Foot)
{
	const double S = I.Around ? -1 : 1, H = I.High;                          // the ground around the course lies outside its outline
	const double In[] = {0, 0, 0.007, 0.024, 0.15}, Up[] = {-1, H - 0.024, H - 0.007, H, H};
	TArray<Outline> Rings;
	for (const double D : In) Rings.Add(D ? Inset(I.Pts, D * S) : I.Pts);
	const size_t N = I.Pts.size();
	const auto Corner = [&](int32 R, size_t K) { return At(Rings[R][K], R ? Foot(K) + Up[R] : 0); };
	for (size_t K = 0, J = N - 1; K < N; J = K++)
		for (int32 R = 0; R < 4; ++R)
		{
			const FVector A = Corner(R, J), B = Corner(R, K), C = Corner(R + 1, K), D = Corner(R + 1, J);
			if (I.Around) Stone.Face(TEXT("kerb"), {B, A, D, C}, R < 2); else Stone.Face(TEXT("kerb"), {A, B, C, D}, R < 2);
		}
	// the joints, and stones that have aged each in their own way
	FRandomStream Dice(FCrc::StrCrc32(I.Id.c_str()) + (int32)N);
	double Next = 0.3, Run = 0;
	for (size_t K = 0, J = N - 1; K < N; J = K++)
	{
		const double L = Length(I.Pts[J], I.Pts[K]);
		if (L < 1e-6) continue;
		const auto On = [&](int32 R, double Q) { const FVector A = Corner(R, J), B = Corner(R, K); return A + (B - A) * Q; };
		const FVector Way = (At(I.Pts[K], 0) - At(I.Pts[J], 0)) / L, Out = FVector(Way.Y, -Way.X, 0) * S;
		const auto Lift = [&](int32 R) { return Out * (R < 3 ? 0.001 : 0) + FVector(0, 0, R > 1 ? 0.001 : 0); };
		const auto Slice = [&](const TCHAR* Material, double From, double To, float Strong)
		{
			for (int32 R = 0; R < 4; ++R)
			{
				const FVector A = On(R, From / L) + Lift(R), B = On(R, To / L) + Lift(R), C = On(R + 1, To / L) + Lift(R + 1), D = On(R + 1, From / L) + Lift(R + 1);
				const FVector2f U0(Strong, 0), U1(Strong, 1);
				if (I.Around) Stains.Stain(Material, {B, A, D, C}, {U1, U0, U0, U1}); else Stains.Stain(Material, {A, B, C, D}, {U0, U1, U1, U0});
			}
		};
		for (; Next <= Run + L; Next += 0.6) if (Next - Run > 0.006 && Run + L - Next > 0.006) Slice(TEXT("stain_joint"), Next - Run - 0.006, Next - Run + 0.006, 1);
		if (L > 0.5) for (double Q = 0.6 - std::fmod(Run + 0.3, 0.6); Q + 0.6 < L; Q += 0.6) if (Dice.FRand() < 0.4f) Slice(TEXT("stain_age"), Q + 0.004, Q + 0.596, Dice.FRandRange(0.2f, 1.f));
		Run += L;
	}
}

void Wear(FBuilder& B, const sim::Course& Map)
{
	const FRoad Road{Map};
	FRandomStream Dice(26);
	const double Low = 0.0072;                                               // just above the paint: tyres take the lines along
	// dirt lies along the kerbs, where nobody drives
	for (const sim::Island& I : Map.Islands)
	{
		const double S = I.Around ? 1 : -1;
		const Outline Far = Inset(I.Pts, 0.32 * S);
		for (size_t K = 0, J = I.Pts.size() - 1; K < I.Pts.size(); J = K++)
		{
			const auto Lay = [&](const Point& P, const Point& M) { return At(P, Map.Height(P.first + (M.first - P.first) * 1e-3, P.second + (M.second - P.second) * 1e-3) + 0.002); };
			const FVector A = Lay(I.Pts[J], Far[J]), C = Lay(I.Pts[K], Far[K]), D = Lay(Far[K], Far[K]), E = Lay(Far[J], Far[J]);
			if (I.Around) B.Stain(TEXT("stain_dust"), {A, C, D, E}, {{1, 0.5f}, {1, 0.5f}, {1, 0}, {1, 0}}); else B.Stain(TEXT("stain_dust"), {C, A, E, D}, {{1, 0.5f}, {1, 0.5f}, {1, 0}, {1, 0}});
		}
	}
	// the trails of the tyres on every way that is driven, no darker where many of them lie on each other
	TMap<FIntPoint, int32> Cells;
	int32 Of = 0;
	for (const sim::Route& R : Map.Routes)
	{
		++Of;
		for (const double Side : {-0.735, 0.735})
		{
			Outline P; TArray<float> Strong;
			double Run = 0, Next = 0;
			for (size_t K = 1; K < R.Way.size(); ++K)
			{
				const Point &A = R.Way[K - 1], &C = R.Way[K];
				const double L = Length(A, C);
				if (L < 1e-9) continue;
				for (; Next <= Run + L; Next += 0.5)
				{
					const double T = (Next - Run) / L, Off = Side + 0.10 * std::sin(Next * 0.11 + Of) + 0.05 * std::sin(Next * 0.37 + Of * 2);
					const double X = A.first + (C.first - A.first) * T - (C.second - A.second) / L * Off, Y = A.second + (C.second - A.second) * T + (C.first - A.first) / L * Off;
					const int32 Was = Cells.FindOrAdd(FIntPoint(FMath::FloorToInt32(X / 0.4), FMath::FloorToInt32(Y / 0.4)), Of);
					P.push_back({X, Y});
					Strong.Add(Was == Of && Road.Is(X, Y) ? 0.75f + 0.25f * (float)std::sin(Next * 0.21 + Of) : 0.f);
				}
				Run += L;
			}
			if (P.size() > 2) Band(B, TEXT("stain_tyre"), P, Strong, 0.34, Low, Map);
		}
	}
	// cracks: most of them closed with tar
	for (int32 Tries = 0, Done = 0; Done < 110 && Tries < 4000; ++Tries)
	{
		const sim::Island& I = Map.Islands[0];
		double X = Dice.FRandRange(0.f, 90.f), Y = Dice.FRandRange(0.f, 115.f), Way = (Dice.RandRange(0, 3) + Dice.FRandRange(-0.12f, 0.12f)) * UE_DOUBLE_HALF_PI;
		if (!Map.Outer || I.Inside(X, Y) || !Road.Is(X, Y) || Map.Height(X, Y) > 0) continue;
		Outline P; TArray<float> Strong;
		const int32 N = Dice.RandRange(12, 90);
		for (int32 K = 0; K < N && Road.Is(X, Y) && Road.Edge(X, Y) > 0.03 && Map.Height(X, Y) <= 0; ++K)
		{
			P.push_back({X, Y}); Strong.Add(FMath::Min(1.f, K * 0.25f));
			Way += Dice.FRandRange(-0.34f, 0.34f);
			X += 0.12 * std::cos(Way); Y += 0.12 * std::sin(Way);
			if (K % 9 == 8) Way = FMath::RoundToDouble(Way / UE_DOUBLE_HALF_PI) * UE_DOUBLE_HALF_PI * 0.5 + Way * 0.5;      // it goes on in its direction
		}
		if (P.size() < 8) continue;
		for (int32 K = 0; K < 4; ++K) Strong[Strong.Num() - 1 - K] = K * 0.25f;
		const bool bTar = Dice.FRand() < 0.6f;
		Band(B, bTar ? TEXT("stain_tar") : TEXT("stain_crack"), P, Strong, bTar ? Dice.FRandRange(0.045f, 0.08f) : 0.016, 0.002, Map);
		++Done;
	}
	// oil and water drip where cars stand: at the stop lines, at the start, in the car park
	const auto Drips = [&](double X, double Y, double Yaw, int32 N)
	{
		for (int32 K = 0; K < N; ++K)
		{
			const double A = Dice.FRandRange(-1.6f, 1.6f), D = Dice.FRandRange(-0.35f, 0.35f), Px = X + A * std::cos(Yaw) - D * std::sin(Yaw), Py = Y + A * std::sin(Yaw) + D * std::cos(Yaw), R = Dice.FRandRange(0.03f, 0.16f);
			if (Road.Is(Px, Py) && Road.Edge(Px, Py) > R) Blot(B, TEXT("stain_oil"), Px, Py, R, Dice.FRandRange(0.35f, 1.f), Low + Map.Height(Px, Py), Dice);
		}
	};
	for (const sim::Prop& P : Map.Props)
		if (P.Mesh == "sign_stop") for (int32 K = 0; K < 3; ++K) { const double A = 2.4, D = -1.5 - K * 1.6, C = std::cos(P.Yaw), S = std::sin(P.Yaw); Drips(P.X + A * C - D * S, P.Y + A * S + D * C, P.Yaw + UE_DOUBLE_HALF_PI, 5); }      // the sign stands on the left
		else if (P.Mesh == "parked_car") Drips(P.X, P.Y, P.Yaw, 7);
	for (const sim::Spot& S : Map.Spots) Drips(S.X + 1.2 * std::cos(S.Yaw), S.Y + 1.2 * std::sin(S.Yaw), S.Yaw, 6);
}

void Grass(const sim::Course& Map, TArray<FTransform>& Tufts, TArray<FTransform>& Weeds)
{
	FRandomStream Dice(7);
	const auto Stand = [&](double X, double Y, double Z, float Small, float Big)
	{
		const float S = Dice.FRandRange(Small, Big);
		return FTransform(FRotator(0, Dice.FRandRange(0.f, 360.f), 0), Ginza::Pos(X, Y, Z), FVector(FMath::Lerp(1.f, S, 0.5f), FMath::Lerp(1.f, S, 0.5f), S));
	};
	// what covers the lawn: pavers, the car park of the motorcycles, the feet of houses, trunks and posts
	const auto Covered = [&](double X, double Y)
	{
		for (const sim::Paint& P : Map.Paints) { if (P.Lift <= 0) continue; sim::Island I; I.Pts = P.Pts; I.Close(); double A, B; if (I.Inside(X, Y) || FMath::Abs(I.Edge(X, Y, A, B)) < 0.3) return true; }
		for (const sim::Solid& S : Map.Solids) if (S.L > 0.3 && S.Gap(X, Y, 0, 0.12, 0.12) < 0) return true;
		return false;
	};
	const double Step = 0.42;
	for (const sim::Island& I : Map.Islands)
	{
		if (I.Top != "lawn") continue;
		double X0 = 1e9, Y0 = 1e9, X1 = -1e9, Y1 = -1e9;
		for (const Point& P : I.Pts) { X0 = FMath::Min(X0, P.first); X1 = FMath::Max(X1, P.first); Y0 = FMath::Min(Y0, P.second); Y1 = FMath::Max(Y1, P.second); }
		if (I.Around) { X0 -= 4; Y0 -= 4; X1 += 4; Y1 += 4; }
		for (double Y = Y0; Y < Y1; Y += Step)
			for (double X = X0; X < X1; X += Step)
			{
				const double Px = X + Dice.FRandRange(-0.18f, 0.18f), Py = Y + Dice.FRandRange(-0.18f, 0.18f);
				double A, B;
				if (!I.Inside(Px, Py)) continue;
				const double Edge = FMath::Abs(I.Edge(Px, Py, A, B));
				if (Edge < 0.36 || (I.Around && Edge > 4) || Covered(Px, Py)) continue;
				Tufts.Add(Stand(Px, Py, Map.Height(Px, Py) + I.High, 0.6f, 1.25f));
			}
		// weeds in the joint between kerb and road
		for (size_t K = 0, J = I.Pts.size() - 1; K < I.Pts.size(); J = K++)
		{
			const double L = Length(I.Pts[J], I.Pts[K]);
			for (double Q = Dice.FRandRange(0.f, 3.f); Q < L; Q += Dice.FRandRange(0.5f, 9.f))
			{
				const double Nx = (I.Pts[K].second - I.Pts[J].second) / L * (I.Around ? -0.02 : 0.02), Ny = -(I.Pts[K].first - I.Pts[J].first) / L * (I.Around ? -0.02 : 0.02);
				const double Px = I.Pts[J].first + (I.Pts[K].first - I.Pts[J].first) * Q / L + Nx, Py = I.Pts[J].second + (I.Pts[K].second - I.Pts[J].second) * Q / L + Ny;
				Weeds.Add(Stand(Px, Py, Map.Height(Px, Py), 0.5f, 1.3f));
			}
		}
	}
}
}
