#pragma once
// The driving school's course as the wheels feel it: kerbed islands and slopes. No engine types; metres, z up.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>
#include "Vehicle.h"

namespace sim
{
// Outline with rounded corners: every point is x, y and the radius there (0: sharp). Steps per corner; 0: as many as it takes to stay within 2 mm of the arc.
// Only: this one corner, for lines that do not close.
struct Corner { double X, Y, R; };
inline std::vector<std::pair<double, double>> Rounded(const std::vector<Corner>& C, int Steps = 8, int Only = -1, double Slack = 0.002)
{
	std::vector<std::pair<double, double>> O;
	const size_t N = C.size();
	for (size_t I = 0; I < N; ++I)
	{
		if (Only >= 0 && (int)I != Only) continue;
		const Corner &P = C[(I + N - 1) % N], &Q = C[I], &S = C[(I + 1) % N];
		const double La = std::hypot(P.X - Q.X, P.Y - Q.Y), Lb = std::hypot(S.X - Q.X, S.Y - Q.Y);
		const double Ax = (P.X - Q.X) / La, Ay = (P.Y - Q.Y) / La, Bx = (S.X - Q.X) / Lb, By = (S.Y - Q.Y) / Lb;
		const double Half = std::acos(Clamp(Ax * Bx + Ay * By, -1, 1)) / 2, Cut = Q.R / std::tan(Half);
		if (Q.R <= 0 || Half > 1.55 || Cut > std::min(La, Lb) + 1e-6) { O.push_back({Q.X, Q.Y}); continue; }
		const double Mx = Ax + Bx, My = Ay + By, M = std::hypot(Mx, My), Far = Q.R / std::sin(Half), Cx = Q.X + Mx / M * Far, Cy = Q.Y + My / M * Far;
		const double A0 = std::atan2(Q.Y + Ay * Cut - Cy, Q.X + Ax * Cut - Cx), Turn = Wrap(std::atan2(Q.Y + By * Cut - Cy, Q.X + Bx * Cut - Cx) - A0);
		const int M1 = Steps > 0 ? Steps : std::max(2, (int)std::ceil(std::abs(Turn) / 2 / std::acos(1 - std::min(Slack / Q.R, 0.3))));
		for (int K = 0; K <= M1; ++K) O.push_back({Cx + Q.R * std::cos(A0 + Turn * K / M1), Cy + Q.R * std::sin(A0 + Turn * K / M1)});
	}
	return O;
}

struct Island                                   // raised area with a kerb all round
{
	std::string Id;
	std::vector<std::pair<double, double>> Pts; // outline, either way round
	double High = 0.10;
	bool Around = false;                        // raised outside of the outline instead of inside: the ground around a course
	std::string Top = "lawn";                  // what covers it
	double X0 = 1e9, Y0 = 1e9, X1 = -1e9, Y1 = -1e9;

	void Close() { for (const auto& P : Pts) { X0 = std::min(X0, P.first); Y0 = std::min(Y0, P.second); X1 = std::max(X1, P.first); Y1 = std::max(Y1, P.second); } }
	bool Inside(double X, double Y) const
	{
		bool In = false;
		for (size_t I = 0, J = Pts.size() - 1; I < Pts.size(); J = I++)
			if ((Pts[I].second > Y) != (Pts[J].second > Y) && X < (Pts[J].first - Pts[I].first) * (Y - Pts[I].second) / (Pts[J].second - Pts[I].second) + Pts[I].first) In = !In;
		return In != Around;
	}
	// Nearest point of the kerb.
	double Edge(double X, double Y, double& Ex, double& Ey) const
	{
		double Best = 1e18;
		for (size_t I = 0, J = Pts.size() - 1; I < Pts.size(); J = I++)
		{
			const double Ax = Pts[J].first, Ay = Pts[J].second, Bx = Pts[I].first, By = Pts[I].second;
			const double Ox = std::max(std::max(std::min(Ax, Bx) - X, X - std::max(Ax, Bx)), 0.0), Oy = std::max(std::max(std::min(Ay, By) - Y, Y - std::max(Ay, By)), 0.0);
			if (Ox * Ox + Oy * Oy >= Best) continue;                          // not even the box round this piece is near enough: four wheels ask for this a thousand times a second
			const double Dx = Bx - Ax, Dy = By - Ay, T = Clamp(((X - Ax) * Dx + (Y - Ay) * Dy) / std::max(Dx * Dx + Dy * Dy, 1e-12), 0, 1);
			const double Qx = Ax + Dx * T, Qy = Ay + Dy * T, D = (X - Qx) * (X - Qx) + (Y - Qy) * (Y - Qy);
			if (D < Best) { Best = D; Ex = Qx; Ey = Qy; }
		}
		return std::sqrt(Best);
	}
};

struct Ramp                                     // a road that climbs along a line; flat ground beside it
{
	std::string Id;
	double X0 = 0, Y0 = 0, X1 = 1, Y1 = 0, Width = 7;
	std::vector<std::pair<double, double>> Profile;             // distance from (X0, Y0), height

	double Height(double X, double Y) const
	{
		const double L = std::hypot(X1 - X0, Y1 - Y0), Cx = (X1 - X0) / L, Cy = (Y1 - Y0) / L;
		const double S = (X - X0) * Cx + (Y - Y0) * Cy, D = (Y - Y0) * Cx - (X - X0) * Cy;
		if (std::abs(D) > Width / 2 || Profile.empty() || S <= Profile.front().first || S >= Profile.back().first) return 0;
		size_t I = 1;
		while (Profile[I].first < S) ++I;
		const auto &A = Profile[I - 1], &B = Profile[I];
		return A.second + (B.second - A.second) * (S - A.first) / (B.first - A.first);
	}
};

struct Yard : Ground
{
	static constexpr double See = 1.0;          // how far away a kerb is still measured
	double Radius = 0.305, Half = 0.0925;       // tyre: 185/60 R15
	std::vector<Island> Islands;
	std::vector<Ramp> Ramps;

	double Height(double X, double Y) const { double Z = 0; for (const Ramp& R : Ramps) Z = std::max(Z, R.Height(X, Y)); return Z; }

	// A round tyre meets the edge of a kerb before its middle is above it: it touches, climbs over the last hand's breadth, and is up.
	Tread Under(double X, double Y, double Yaw) const override
	{
		Tread T;
		T.Z = Height(X, Y);
		for (size_t K = 0; K < Islands.size(); ++K)
		{
			const Island& I = Islands[K];
			if (!I.Around && (X < I.X0 - See || X > I.X1 + See || Y < I.Y0 - See || Y > I.Y1 + See)) continue;
			double Ex = 0, Ey = 0;
			const double D = I.Edge(X, Y, Ex, Ey);
			double Gap, Lift = 0;
			if (I.Inside(X, Y)) { Gap = -D - Half; Lift = I.High; }
			else
			{
				const double Low = Radius - I.High, Ahead = std::sqrt(Radius * Radius - Low * Low);              // half the tyre's length at the height of the kerb
				const double Along = D > 1e-9 ? std::abs((Ex - X) * std::cos(Yaw) + (Ey - Y) * std::sin(Yaw)) / D : 1;
				const double Reach = Ahead * Along + Half * std::sqrt(std::max(0.0, 1 - Along * Along));
				Gap = D - Reach;
				if (Gap < 0) { const double Q = D / Reach * Ahead; Lift = std::max(0.0, I.High + std::sqrt(Radius * Radius - Q * Q) - Radius); }
			}
			if (Gap < T.Gap) { T.Gap = Gap; T.Kerb = (int)K; T.High = I.High; }
			T.Lift = std::max(T.Lift, Lift);
		}
		T.Z += T.Lift;
		return T;
	}
};
}
