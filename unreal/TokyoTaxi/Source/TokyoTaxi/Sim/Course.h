#pragma once
// The whole course from one file, Content/Exam/<name>.json: what the wheels feel (Yard), what is painted, what stands about, and the ways through it. No engine types.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "Json.h"
#include "Traffic.h"
#include "Yard.h"

namespace sim
{
using Point = std::pair<double, double>;
using Outline = std::vector<Point>;

inline double SignedArea(const Outline& P)      // positive: counter-clockwise
{
	double A = 0;
	for (size_t I = 0, J = P.size() - 1; I < P.size(); J = I++) A += P[J].first * P[I].second - P[I].first * P[J].second;
	return A / 2;
}
inline bool Within(const Outline& P, double X, double Y)
{
	bool In = false;
	for (size_t I = 0, J = P.size() - 1; I < P.size(); J = I++)
		if ((P[I].second > Y) != (P[J].second > Y) && X < (P[J].first - P[I].first) * (Y - P[I].second) / (P[J].second - P[I].second) + P[I].first) In = !In;
	return In;
}
inline Outline Clean(const Outline& P, bool Closed = true)      // without points that lie on one another
{
	Outline O;
	for (const Point& Q : P) if (O.empty() || std::hypot(Q.first - O.back().first, Q.second - O.back().second) > 1e-6) O.push_back(Q);
	while (Closed && O.size() > 1 && std::hypot(O[0].first - O.back().first, O[0].second - O.back().second) <= 1e-6) O.pop_back();
	return O;
}

// A line with rounded bends from its first to its last point. Slack: how far the pieces of a bend may be away from it. Whoever drives along the line needs it finer than the eye does, or the wheel turns a little at every joint.
inline constexpr double FineLine = 5e-5;
inline Outline Bent(const std::vector<Corner>& C, double Slack = 0.002)
{
	if (C.size() < 3) { Outline O; for (const Corner& P : C) O.push_back({P.X, P.Y}); return O; }
	Outline O = {{C.front().X, C.front().Y}};
	for (size_t I = 1; I + 1 < C.size(); ++I)
	{
		const Outline Arc = Rounded({C[I - 1], C[I], C[I + 1]}, 0, 1, Slack);
		O.insert(O.end(), Arc.begin(), Arc.end());
	}
	O.push_back({C.back().X, C.back().Y});
	return Clean(O, false);
}

// The corners of the line that runs D to the left of this one. A bend without a radius keeps its corner outside and gets the radius Inner on its inside.
inline std::vector<Corner> Beside(const std::vector<Corner>& C, double D, double Inner = 0)
{
	std::vector<Corner> O;
	const size_t N = C.size();
	for (size_t I = 0; I < N; ++I)
	{
		const Corner &P = C[I ? I - 1 : 0], &Q = C[I], &S = C[I + 1 < N ? I + 1 : I];
		double Ax = Q.X - P.X, Ay = Q.Y - P.Y, Bx = S.X - Q.X, By = S.Y - Q.Y;
		const double La = std::hypot(Ax, Ay), Lb = std::hypot(Bx, By);
		if (La < 1e-9) { Ax = Bx / Lb; Ay = By / Lb; } else { Ax /= La; Ay /= La; }
		if (Lb < 1e-9) { Bx = Ax; By = Ay; } else { Bx /= Lb; By /= Lb; }
		const double Turn = Ax * By - Ay * Bx, K = D / std::max(1 + Ax * Bx + Ay * By, 0.02);
		const double R = std::abs(Turn) < 1e-9 ? 0 : Q.R > 0 ? std::max(0.0, Turn > 0 ? Q.R - D : Q.R + D) : Turn * D > 0 ? Inner : 0;
		O.push_back({Q.X - (Ay + By) * K, Q.Y + (Ax + Bx) * K, R});
	}
	return O;
}

// What is left of A without B, in one or more pieces. The outlines may cross but must not run along each other.
inline std::vector<Outline> Minus(Outline A, Outline B)
{
	if (SignedArea(A) < 0) std::reverse(A.begin(), A.end());
	if (SignedArea(B) < 0) std::reverse(B.begin(), B.end());
	const size_t Na = A.size(), Nb = B.size();
	struct Cut { double T; Point P; };
	std::vector<std::vector<Cut>> Ca(Na), Cb(Nb);
	for (size_t I = 0; I < Na; ++I)
		for (size_t J = 0; J < Nb; ++J)
		{
			const Point &P = A[I], &Q = A[(I + 1) % Na], &R = B[J], &S = B[(J + 1) % Nb];
			const double Px = Q.first - P.first, Py = Q.second - P.second, Rx = S.first - R.first, Ry = S.second - R.second, K = Px * Ry - Py * Rx;
			if (std::abs(K) < 1e-14) continue;
			const double T = ((R.first - P.first) * Ry - (R.second - P.second) * Rx) / K, U = ((R.first - P.first) * Py - (R.second - P.second) * Px) / K;
			if (T < 0 || T >= 1 || U < 0 || U >= 1) continue;
			const Point X = {P.first + Px * T, P.second + Py * T};
			Ca[I].push_back({T, X}); Cb[J].push_back({U, X});
		}
	struct Piece { Point P, Q; bool Used = false; };
	std::vector<Piece> All;
	const auto Split = [&All](const Outline& O, std::vector<std::vector<Cut>>& C, const Outline& Other, bool KeepInside)
	{
		for (size_t I = 0; I < O.size(); ++I)
		{
			std::sort(C[I].begin(), C[I].end(), [](const Cut& X, const Cut& Y) { return X.T < Y.T; });
			Point P = O[I];
			C[I].push_back({1, O[(I + 1) % O.size()]});
			for (const Cut& X : C[I])
			{
				if (std::hypot(X.P.first - P.first, X.P.second - P.second) > 1e-9 && Within(Other, (P.first + X.P.first) / 2, (P.second + X.P.second) / 2) == KeepInside) { if (KeepInside) All.push_back({X.P, P}); else All.push_back({P, X.P}); }
				P = X.P;
			}
		}
	};
	Split(A, Ca, B, false);
	Split(B, Cb, A, true);
	std::vector<Outline> Out;
	for (size_t First = 0; First < All.size(); ++First)
	{
		if (All[First].Used) continue;
		Outline O;
		for (size_t Now = First; Now < All.size();)
		{
			All[Now].Used = true;
			O.push_back(All[Now].P);
			const Point End = All[Now].Q;
			size_t Next = All.size();
			double Best = 1e-6;
			for (size_t I = 0; I < All.size(); ++I)
			{
				const double D = All[I].Used ? 1 : std::hypot(All[I].P.first - End.first, All[I].P.second - End.second);
				if (D < Best) { Best = D; Next = I; }
			}
			Now = Next;
		}
		O = Clean(O);
		if (O.size() > 2 && std::abs(SignedArea(O)) > 1e-3) Out.push_back(O);
	}
	return Out;
}

struct Paint { std::string Color; Outline Pts; int Layer = 0; double Lift = 0; };       // flat on the road, or Lift above it; a higher layer lies over a lower one
struct Prop { std::string Mesh; double X = 0, Y = 0, Z = 0, Yaw = 0, Pitch = 0; };      // radians; pitch: its +x end up
struct Head { std::string Mesh, Phase; double X = 0, Y = 0, Z = 0, Yaw = 0; };           // of a signal; a yaw of 0 looks towards -y
struct Spot { std::string Id, Hint; double X = 0, Y = 0, Yaw = 0; };          // places to practise from
struct Post { double X, Y, Z; };
struct Bar { double X0, Y0, X1, Y1, Z; };                                    // from post to post
struct Passage { std::string Id; double Width = 3.5; std::vector<Corner> Middle; Outline Edge; };      // a narrow course: its middle line, and the surface cut out of the block
struct Route { std::string Id; Outline Way; double Kmh = 20; };              // a way to drive, along the middle of the rear axle

struct Solid                                    // something the body of the car can hit
{
	std::string Id;
	double X = 0, Y = 0, Yaw = 0, L = 1, W = 1, H = 1, Z = 0;                // size along its own x and y, height, and what it stands on
	// How far a rectangle (the car: middle, yaw, half length, half width) is away; below 0: it overlaps.
	double Gap(double Cx, double Cy, double Cyaw, double Hl, double Hw) const
	{
		double Best = -1e9;
		for (const double A : {Yaw, Yaw + 1.5707963267949, Cyaw, Cyaw + 1.5707963267949})
		{
			const double C = std::cos(A), S = std::sin(A);
			const auto Reach = [&](double T, double Half, double Side) { return Half * std::abs(std::cos(T - A)) + Side * std::abs(std::sin(T - A)); };
			Best = std::max(Best, std::abs((Cx - X) * C + (Cy - Y) * S) - Reach(Yaw, L / 2, W / 2) - Reach(Cyaw, Hl, Hw));
		}
		return Best;
	}
};

struct Course : Yard
{
	std::string Title;
	double High = 0.10;
	double Ground[4] = {0, 0, 0, 0};            // asphalt from x, y to x, y when the course has no outline of its own
	double SunFrom = 28, SunHeight = 36;        // degrees: the direction it stands in, its height
	bool Outer = false;                         // the first island is then everything around the course
	std::vector<Passage> Passages;
	std::vector<Paint> Paints;
	std::vector<Prop> Props;
	std::vector<Head> Heads;
	Signals Clock;
	std::vector<Post> Posts;
	std::vector<Bar> Bars;
	std::vector<Solid> Solids;
	std::vector<Route> Routes;
	std::vector<Spot> Spots;

	// What something stands on here.
	double Stand(double X, double Y) const { double Z = Height(X, Y); for (const Island& I : Islands) if (I.Inside(X, Y)) return Z + I.High; return Z; }
	const Passage* Find(const std::string& Id) const { for (const Passage& P : Passages) if (P.Id == Id) return &P; return nullptr; }
	const Route* Way(const std::string& Id) const { for (const Route& R : Routes) if (R.Id == Id) return &R; return nullptr; }

	bool Read(const std::string& Text, std::string& Error)
	{
		const double Tyre = Radius, Flank = Half;
		*this = Course();
		Radius = Tyre; Half = Flank;
		Json J;
		if (!Json::Parse(Text, J, Error)) return false;
		Wrong.clear();
		Title = J["title"].Text();
		High = J["kerb"].Num(0.10);
		for (size_t I = 0; I < 4; ++I) Ground[I] = J["ground"].At(I).Num();
		if (J.Has("sun")) { SunFrom = J["sun"]["from"].Num(); SunHeight = J["sun"]["height"].Num(); }
		if (J.Has("outer")) { Outer = true; Raise(J["outer"], Clean(Rounded(Corners(J["outer"]["pts"]), 0)), High); Islands.back().Around = true; }
		for (const Json& O : J["islands"].A) Raise(O, Clean(Rounded(Corners(O["pts"]), 0)), High);
		for (const Json& O : J["blocks"].A) Block(O);
		for (const Json& O : J["ramps"].A) Climb(O);
		for (Island& I : Islands) I.Close();
		for (const Json& O : J["areas"].A) Paints.push_back({O["color"].Text("white"), Clean(Rounded(Corners(O["pts"]), 0)), 0, O["lift"].Num()});
		for (const Json& O : J["zebras"].A) Zebra(O);
		for (const Json& O : J["hatches"].A) Hatch(O);
		for (const Json& O : J["lines"].A) Line(O);
		for (const Json& O : J["props"].A) Place(O, J["solid"]);
		for (const Json& O : J["rows"].A) Row(O, J["solid"]);
		for (const Json& O : J["solids"].A) { const Json &P = O["at"], &S = O["size"]; Solids.push_back({O["id"].Text(), P.At(0).Num(), P.At(1).Num(), Rad(P.At(2).Num()), S.At(0).Num(), S.At(1).Num(), S.At(2).Num(), Stand(P.At(0).Num(), P.At(1).Num())}); }
		for (const Json& O : J["posts"].A) { Post P{O.At(0).Num(), O.At(1).Num(), 0}; P.Z = Stand(P.X, P.Y); Posts.push_back(P); Solids.push_back({"标杆", P.X, P.Y, 0, 0.06, 0.06, 1.6, P.Z}); }
		for (const Json& O : J["bars"].A)
		{
			Bar B{O.At(0).Num(), O.At(1).Num(), O.At(2).Num(), O.At(3).Num(), 0};
			B.Z = std::max(Stand(B.X0, B.Y0), Stand(B.X1, B.Y1));
			Bars.push_back(B);
			Solids.push_back({"标杆", (B.X0 + B.X1) / 2, (B.Y0 + B.Y1) / 2, std::atan2(B.Y1 - B.Y0, B.X1 - B.X0), std::hypot(B.X1 - B.X0, B.Y1 - B.Y0), 0.05, 1.6, B.Z});
		}
		for (const Json& O : J["signals"]["heads"].A) { const Json& P = O["at"]; Heads.push_back({O["mesh"].Text(), O["phase"].Text(), P.At(0).Num(), P.At(1).Num(), P.At(2).Num(), Rad(P.At(3).Num())}); }
		for (const Json& O : J["signals"]["cycle"].A) Clock.Cycle.push_back({O.At(0).Text(), O.At(1).Num()});
		for (const Json& O : J["routes"].A) Drive(O);
		for (const Json& O : J["spots"].A) { const Json& P = O["at"]; Spots.push_back({O["id"].Text(), O["hint"].Text(), P.At(0).Num(), P.At(1).Num(), Rad(P.At(2).Num())}); }
		if (Spots.empty()) Wrong += " no spots;";
		Error = Wrong;
		return Wrong.empty();
	}

private:
	std::string Wrong;
	static double Rad(double Degrees) { return Degrees * 3.14159265358979 / 180; }

	static std::vector<Corner> Corners(const Json& L)
	{
		std::vector<Corner> C;
		for (const Json& P : L.A) C.push_back({P.At(0).Num(), P.At(1).Num(), P.At(2).Num()});
		return C;
	}
	void Raise(const Json& O, Outline P, double H)
	{
		if (P.size() < 3) { Wrong += " " + O["id"].Text() + " has no outline;"; return; }
		if (SignedArea(P) < 0) std::reverse(P.begin(), P.end());
		Island I;
		I.Id = O["id"].Text(); I.High = H; I.Top = O["top"].Text("lawn"); I.Pts = P;
		Islands.push_back(I);
	}

	// A line given as a start (x, y, direction) and steps: 5 = straight on, ["left", degrees, radius], ["right", ...].
	static std::vector<Corner> Walk(const Json& From, const Json& Go)
	{
		double X = From.At(0).Num(), Y = From.At(1).Num(), A = Rad(From.At(2).Num());
		std::vector<Corner> C = {{X, Y, 0}};
		for (const Json& S : Go.A)
		{
			if (S.Is == Json::Kind::Number) { X += std::cos(A) * S.N; Y += std::sin(A) * S.N; continue; }
			const double Turn = Rad(S.At(1).Num()) * (S.At(0).Text() == "right" ? -1 : 1), R = S.At(2).Num(), Cut = R * std::tan(std::abs(Turn) / 2);
			X += std::cos(A) * Cut; Y += std::sin(A) * Cut;
			C.push_back({X, Y, R});
			A += Turn;
			X += std::cos(A) * Cut; Y += std::sin(A) * Cut;
		}
		C.push_back({X, Y, 0});
		return C;
	}

	// A block of raised ground with passages cut through it. At an open end the kerbs run out into the edge of the block with the radius "mouth"; "skew" turns that edge when the passage does not meet it at a right angle.
	void Block(const Json& O)
	{
		std::vector<Outline> Left = {Clean(Rounded(Corners(O["pts"]), 0))};
		for (const Json& L : O["passages"].A)
		{
			Passage P;
			P.Id = L["id"].Text(); P.Width = L["width"].Num(3.5); P.Middle = Walk(L["from"], L["go"]);
			const double H = P.Width / 2, Inner = L["inner"].Num(1), Mouth = L["mouth"].Num(2);
			const std::vector<Corner> Port = Beside(P.Middle, H, Inner), Star = Beside(P.Middle, -H, Inner);
			// the end E of the middle line, looking out of the passage; the corners there on the left and then on the right
			const auto End = [&](const Corner& E, const Corner& Before, bool Closed, double Skew, std::vector<Corner>& Out)
			{
				const double A = std::atan2(E.Y - Before.Y, E.X - Before.X), C = std::cos(A), S = std::sin(A), T = std::tan(Rad(Skew)), Past = 1e-3;
				const auto Put = [&](double Along, double Side, double R) { Out.push_back({E.X + C * Along - S * Side, E.Y + S * Along + C * Side, R}); };
				if (Closed) { Put(0, H, 0); Put(0, -H, 0); return; }
				const double Wide = H + Mouth * 2 + 0.5;                      // the edge of the block, a millimetre outside of it, runs along Side * T
				Put(Past + T * H, H, Mouth); Put(Past + T * Wide, Wide, 0); Put(3 + T * Wide, Wide, 0); Put(3 - T * Wide, -Wide, 0); Put(Past - T * Wide, -Wide, 0); Put(Past - T * H, -H, Mouth);
			};
			std::vector<Corner> Ring;
			const size_t N = P.Middle.size();
			for (size_t I = 1; I + 1 < N; ++I) Ring.push_back(Port[I]);
			End(P.Middle[N - 1], P.Middle[N - 2], L["end"].Text() == "closed", L["skew"].Num(), Ring);
			for (size_t I = N - 2; I > 0; --I) Ring.push_back(Star[I]);
			End(P.Middle[0], P.Middle[1], false, L["skew_in"].Num(), Ring);
			P.Edge = Clean(Rounded(Ring, 0));
			std::vector<Outline> Next;
			for (const Outline& Q : Left) for (const Outline& R : Minus(Q, P.Edge)) Next.push_back(R);
			Left = Next;
			Passages.push_back(P);
		}
		for (const Outline& Q : Left) Raise(O, Q, High);
	}

	void Climb(const Json& O)
	{
		Ramp R;
		R.Id = O["id"].Text();
		R.X0 = O["from"].At(0).Num(); R.Y0 = O["from"].At(1).Num(); R.X1 = O["to"].At(0).Num(); R.Y1 = O["to"].At(1).Num(); R.Width = O["width"].Num();
		for (const Json& P : O["profile"].A) R.Profile.push_back({P.At(0).Num(), P.At(1).Num()});
		Ramps.push_back(R);
		// a kerb along both sides, one piece per slope so that its top stays flat across
		const double Wide = O["kerb"].Num(), L = std::hypot(R.X1 - R.X0, R.Y1 - R.Y0), Cx = (R.X1 - R.X0) / L, Cy = (R.Y1 - R.Y0) / L;
		for (size_t K = 1; K < R.Profile.size(); ++K)
			for (const double Side : {1.0, -1.0})
			{
				const double S0 = R.Profile[K - 1].first, S1 = R.Profile[K].first, D0 = Side * (R.Width / 2 - Wide), D1 = Side * R.Width / 2;
				Outline P;
				for (const Point& Q : Outline{{S0, D0}, {S1, D0}, {S1, D1}, {S0, D1}}) P.push_back({R.X0 + Q.first * Cx - Q.second * Cy, R.Y0 + Q.first * Cy + Q.second * Cx});
				Raise(O, P, High);
				Islands.back().Id = R.Id + (Side > 0 ? "左侧" : "右侧");
				Islands.back().Top = "kerb";
			}
	}

	// Stripes across a road: "from" and "to" are the ends of the crossing's middle line, the stripes stand across it.
	void Zebra(const Json& O)
	{
		const double X0 = O["from"].At(0).Num(), Y0 = O["from"].At(1).Num(), Dx = O["to"].At(0).Num() - X0, Dy = O["to"].At(1).Num() - Y0, L = std::hypot(Dx, Dy), Cx = Dx / L, Cy = Dy / L;
		const double H = O["width"].Num(3) / 2, S = O["stripe"].Num(0.45), G = O["gap"].Num(0.45);
		const int N = std::max(1, (int)std::floor((L + G) / (S + G)));
		const double First = (L - N * S - (N - 1) * G) / 2;
		for (int I = 0; I < N; ++I)
		{
			Outline P;
			const double A = First + I * (S + G);
			for (const Point& Q : Outline{{A, -H}, {A + S, -H}, {A + S, H}, {A, H}}) P.push_back({X0 + Q.first * Cx - Q.second * Cy, Y0 + Q.first * Cy + Q.second * Cx});
			Paints.push_back({O["color"].Text("white"), P, 1});
		}
	}

	// Slanting stripes over a convex area that nobody has to drive on: "angle" of the stripes, their "width", and "step" from one to the next.
	void Hatch(const Json& O)
	{
		const Outline P = Clean(Rounded(Corners(O["pts"]), 0));
		const double A = Rad(O["angle"].Num(45)), Nx = -std::sin(A), Ny = std::cos(A), W = O["width"].Num(0.3), Step = std::max(O["step"].Num(1.2), 0.2);
		const auto Cut = [&](const Outline& Q, double D, double Side)         // what lies on that side of a line along the stripes
		{
			Outline R;
			for (size_t I = 0, K = Q.size() - 1; I < Q.size(); K = I++)
			{
				const double U = (Q[K].first * Nx + Q[K].second * Ny - D) * Side, V = (Q[I].first * Nx + Q[I].second * Ny - D) * Side;
				if ((U < 0) != (V < 0)) { const double T = U / (U - V); R.push_back({Q[K].first + (Q[I].first - Q[K].first) * T, Q[K].second + (Q[I].second - Q[K].second) * T}); }
				if (V >= 0) R.push_back(Q[I]);
			}
			return R;
		};
		double Low = 1e9, High_ = -1e9;
		for (const Point& Q : P) { const double D = Q.first * Nx + Q.second * Ny; Low = std::min(Low, D); High_ = std::max(High_, D); }
		for (double D = Low + Step / 2; D < High_; D += Step)
		{
			const Outline S = Clean(Cut(Cut(P, D, 1), D + W, -1));
			if (S.size() > 2 && std::abs(SignedArea(S)) > 0.01) Paints.push_back({O["color"].Text("white"), S, 1, O["lift"].Num()});
		}
	}

	// "path" with corner radii, "width", "dash": [stroke, gap], "repeat": [dx, dy, times], "lift" as of an area.
	void Line(const Json& O)
	{
		const double W = O["width"].Num(0.15) / 2, On = O["dash"].At(0).Num(), Off = O["dash"].At(1).Num();
		const Json& Again = O["repeat"];
		for (int K = 0; K < std::max(1, (int)Again.At(2).Num()); ++K)
		{
			std::vector<Corner> C = Corners(O["path"]);
			for (Corner& Q : C) { Q.X += Again.At(0).Num() * K; Q.Y += Again.At(1).Num() * K; }
			const Outline P = Bent(C);
			double S = 0;
			for (size_t I = 1; I < P.size(); ++I)
			{
				// each piece ends where its neighbours do: across the middle of the bend between them
				const auto Side = [&P](size_t At, double& Nx, double& Ny)
				{
					const Point &A = P[At ? At - 1 : 0], &B = P[At], &D = P[std::min(At + 1, P.size() - 1)];
					double Ax = B.first - A.first, Ay = B.second - A.second, Bx = D.first - B.first, By = D.second - B.second;
					const double La = std::max(std::hypot(Ax, Ay), 1e-12), Lb = std::max(std::hypot(Bx, By), 1e-12);
					Ax /= La; Ay /= La; Bx /= Lb; By /= Lb;
					const double Mx = Ax + Bx, My = Ay + By, Q = (Ax * Mx + Ay * My) > 0.01 && At && At + 1 < P.size() ? 2 / (Mx * Mx + My * My) : 1;
					Nx = -My * Q; Ny = Mx * Q;
				};
				const Point &A = P[I - 1], &B = P[I];
				const double L = std::hypot(B.first - A.first, B.second - A.second);
				double Na[2], Nb[2];
				Side(I - 1, Na[0], Na[1]); Side(I, Nb[0], Nb[1]);
				const auto At = [&](double T, double D) { return Point{A.first + (B.first - A.first) * T + (Na[0] + (Nb[0] - Na[0]) * T) * D, A.second + (B.second - A.second) * T + (Na[1] + (Nb[1] - Na[1]) * T) * D}; };
				const auto Stroke = [&](double T0, double T1) { if ((T1 - T0) * L > 1e-3) Paints.push_back({O["color"].Text("white"), {At(T0, -W), At(T1, -W), At(T1, W), At(T0, W)}, 1, O["lift"].Num()}); };
				if (On <= 0) Stroke(0, 1);
				else for (double Q = std::floor(S / (On + Off)) * (On + Off); Q < S + L; Q += On + Off) Stroke(Clamp((Q - S) / L, 0, 1), Clamp((Q + On - S) / L, 0, 1));
				S += L;
			}
		}
	}

	void Stands(const std::string& Mesh, const std::string& Name, double X, double Y, double Yaw, double Z, const Json& Sizes)
	{
		const Json& S = Sizes[Mesh.c_str()];
		if (S.Is == Json::Kind::List) Solids.push_back({S.At(3).Text(Name.empty() ? Mesh : Name), X, Y, Yaw, S.At(0).Num(), S.At(1).Num(), S.At(2).Num(), Z});
	}
	void Place(const Json& O, const Json& Sizes)
	{
		const std::vector<Json> One = {O["mesh"]};
		const std::vector<Json>& Meshes = O["mesh"].Is == Json::Kind::List ? O["mesh"].A : One;
		const std::vector<Json> Single = {O["at"]};
		for (const Json& P : O["at"].At(0).Is == Json::Kind::List ? O["at"].A : Single)      // one place or several
			for (const Json& M : Meshes)
			{
				const double X = P.At(0).Num(), Y = P.At(1).Num(), Yaw = Rad(P.At(2).Num()), Z = O["z"].Num(Stand(X, Y));
				Props.push_back({M.Text(), X, Y, Z, Yaw});
				Stands(M.Text(), O["id"].Text(), X, Y, Yaw, Z, Sizes);
			}
	}
	// The same thing again and again along a path, "step" apart, each turned along it; with "tilt" also up and down with the ground. "mix": several kinds that take turns.
	void Row(const Json& O, const Json& Sizes)
	{
		const Outline P = Bent(Corners(O["path"]));
		const double Step = std::max(O["step"].Num(2), 0.1), Turn = Rad(O["turn"].Num());
		const std::vector<Json>& Mix = O["mix"].A;
		size_t Count = 0;
		double Next = O["first"].Num(Step / 2), S = 0;
		for (size_t I = 1; I < P.size(); ++I)
		{
			const double Dx = P[I].first - P[I - 1].first, Dy = P[I].second - P[I - 1].second, L = std::hypot(Dx, Dy);
			for (; Next <= S + L; Next += Step)
			{
				const double T = (Next - S) / L, X = P[I - 1].first + Dx * T, Y = P[I - 1].second + Dy * T, Yaw = std::atan2(Dy, Dx) + Turn, Z = O["z"].Num(Stand(X, Y));
				const double Cx = Dx / L * Step / 2 * 0.98, Cy = Dy / L * Step / 2 * 0.98;
				const std::string Mesh = Mix.empty() ? O["mesh"].Text() : Mix[Count++ % Mix.size()].Text();
				Props.push_back({Mesh, X, Y, Z, Yaw, O["tilt"].Num() ? std::atan2(Stand(X + Cx, Y + Cy) - Stand(X - Cx, Y - Cy), Step * 0.98) : 0});
				Stands(Mesh, O["id"].Text(), X, Y, Yaw, Z, Sizes);
			}
			S += L;
		}
	}

	// "before", the passages named in "through", "after".
	void Drive(const Json& O)
	{
		std::vector<Corner> C = Corners(O["before"]);
		if (O.Has("through"))
		{
			const Passage* P = Find(O["through"].Text());
			if (!P) { Wrong += " " + O["id"].Text() + " goes through an unknown passage;"; return; }
			for (size_t I = 1; I + 1 < P->Middle.size(); ++I) { Corner Q = P->Middle[I]; if (Q.R <= 0) Q.R = O["bend"].Num(4.6); C.push_back(Q); }
		}
		for (const Corner& Q : Corners(O["after"])) C.push_back(Q);
		Route R;
		R.Id = O["id"].Text(); R.Kmh = O["kmh"].Num(20); R.Way = Bent(C, FineLine);
		if (R.Way.size() < 2) { Wrong += " " + R.Id + " has no way;"; return; }
		Routes.push_back(R);
	}
};

// Drives a car along a route: looks a little ahead, slows down for bends. For the checks, not for the player.
struct Pilot
{
	const Route* R = nullptr;
	double At = 0, Length = 0, Off = 0;         // metres along the way; its length; how far the rear axle is beside it now
	size_t Leg = 1;
	std::vector<double> Sum;                    // metres up to each point of the way

	explicit Pilot(const Route* Way = nullptr) : R(Way) { if (R) for (size_t I = 0; I < R->Way.size(); ++I) Sum.push_back(I ? Length += Span(I) : 0); }
	double Span(size_t I) const { return std::hypot(R->Way[I].first - R->Way[I - 1].first, R->Way[I].second - R->Way[I - 1].second); }
	bool Done(double Rest = 1.0) const { return At > Length - Rest; }
	Point Place(double S) const
	{
		if (R->Way.size() < 2) return R->Way.back();
		const size_t I = Piece(S);
		const double T = (S - Sum[I - 1]) / (Sum[I] - Sum[I - 1]);           // runs on straight before the beginning and behind the end
		return {R->Way[I - 1].first + (R->Way[I].first - R->Way[I - 1].first) * T, R->Way[I - 1].second + (R->Way[I].second - R->Way[I - 1].second) * T};
	}
	size_t Piece(double S) const { return (size_t)Clamp((double)(std::lower_bound(Sum.begin(), Sum.end(), S) - Sum.begin()), 1, (double)Sum.size() - 1); }      // the point behind S
	double Heading(double S) const { const Point P = Place(S - 0.05), Q = Place(S + 0.05); return std::atan2(Q.second - P.second, Q.first - P.first); }
	// The pose of a car standing at S.
	void Pose(const CarSpec& Spec, double S, double& X, double& Y, double& Yaw) const { const Point P = Place(S); Yaw = Heading(S); const double B = Spec.WheelBase - Spec.Front; X = P.first + B * std::cos(Yaw); Y = P.second + B * std::sin(Yaw); }

	CarInput Step(const Car& C, double Lag = 0)     // Lag: seconds until the wheel has followed
	{
		const double B = C.S.WheelBase - C.S.Front, X = C.X - B * std::cos(C.Yaw), Y = C.Y - B * std::sin(C.Yaw);
		double Best = 1e9;
		for (size_t I = Piece(At - 1); I < R->Way.size() && Sum[I - 1] < At + 4; ++I)      // the nearest point near where it was last
		{
			const double L = Span(I), Base = Sum[I - 1];
			if (Base + L > At - 1 && Base < At + 4)
			{
				const Point &P = R->Way[I - 1], &Q = R->Way[I];
				const double T = Clamp(((X - P.first) * (Q.first - P.first) + (Y - P.second) * (Q.second - P.second)) / (L * L), 0, 1), D = std::hypot(P.first + (Q.first - P.first) * T - X, P.second + (Q.second - P.second) * T - Y);
				if (D < Best - 1e-9) { Best = D; Now = Base + L * T; }
			}
		}
		At = Now; Off = Best;
		const double V = std::abs(C.U), Look = Clamp(0.9 + 0.55 * V, 1.3, 7);
		const double On = V * Lag, Bent_ = On * std::tan(C.Steer) / C.S.WheelBase, Fx = X + On * std::cos(C.Yaw + Bent_ / 2), Fy = Y + On * std::sin(C.Yaw + Bent_ / 2);
		const Point P = Place(At + On + Look);                               // runs on straight behind the end
		const double A = Wrap(std::atan2(P.second - Fy, P.first - Fx) - C.Yaw - Bent_), D = std::max(std::hypot(P.first - Fx, P.second - Fy), 0.5);
		CarInput In;
		In.Steer = Clamp(std::atan(2 * C.S.WheelBase * std::sin(A) / D) / C.S.MaxSteer, -1, 1);
		double Want = R->Kmh / 3.6;
		for (double S = 0; S < 3 + V * V / 2.4; S += 0.8)                    // what the bends ahead allow, with 1.2 m/s2 to slow down
		{
			const double Bend = std::abs(Wrap(Heading(At + S + 1) - Heading(At + S - 1))) / 2;
			if (Bend > 1e-3) Want = std::min(Want, std::sqrt(std::pow(std::max(1.5, std::sqrt(1.3 / Bend) * (Bend > 0.12 ? 0.62 : 1)), 2) + 2 * 1.2 * std::max(0.0, S - 1)));
		}
		const double E = Want - C.U;
		Hold = Clamp(Hold + E * 0.004, -0.1, 0.5);
		const double Push = E * 0.25 + Hold;
		In.Throttle = Clamp(Push, 0, 0.8); In.Brake = Clamp(-Push * 0.5, 0, 0.6);
		return In;
	}

private:
	double Now = 0, Hold = 0;
};
}
