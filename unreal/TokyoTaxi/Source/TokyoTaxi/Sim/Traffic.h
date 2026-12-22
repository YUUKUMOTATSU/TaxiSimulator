#pragma once
// Signals and lane-following traffic (intelligent driver model). Metres, seconds.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace sim
{
enum class Lamp { Green, Yellow, Red };

struct Signals
{
	struct Slot { std::string Name; double Seconds; };
	std::vector<Slot> Cycle;                    // "A" green for A, "Ay" amber, "r" all red
	double T = 0;

	void Step(double Dt) { double L = Length(); if (L > 0) T = std::fmod(T + Dt, L); }
	double Length() const { double L = 0; for (const Slot& S : Cycle) L += S.Seconds; return L; }
	const std::string& Now() const
	{
		static const std::string None = "r";
		double Q = T;
		for (const Slot& S : Cycle) { if (Q < S.Seconds) return S.Name; Q -= S.Seconds; }
		return None;
	}
	// The two side streets (C, D) share the clock: main street with A, their own arms (Cx, Dx) with B.
	static std::string Group(const std::string& P) { return P == "A" || P == "B" ? P : P.size() == 2 && P[1] == 'x' ? "B" : "A"; }
	Lamp Car(const std::string& Phase) const
	{
		const std::string G = Group(Phase), N = Now();
		return N == G ? Lamp::Green : N == G + "y" ? Lamp::Yellow : Lamp::Red;
	}
	// Walk while the parallel traffic has green, minus a clearing time; -1 = blinking.
	int Walk(const std::string& Phase) const
	{
		const std::string G = Group(Phase);
		double Q = T;
		for (const Slot& S : Cycle)
		{
			if (Q < S.Seconds) return S.Name != G ? 0 : S.Seconds - Q > 7 ? 1 : S.Seconds - Q > 2 ? -1 : 0;
			Q -= S.Seconds;
		}
		return 0;
	}
};

struct Stop { double S; std::string Phase; };

struct Lane
{
	std::string Id;
	double X0 = 0, Y0 = 0, X1 = 0, Y1 = 0, Limit = 40 / 3.6;
	std::vector<Stop> Stops;
	double Length() const { return std::hypot(X1 - X0, Y1 - Y0); }
	double Yaw() const { return std::atan2(Y1 - Y0, X1 - X0); }
	void At(double S, double& X, double& Y) const { const double Q = S / Length(); X = X0 + (X1 - X0) * Q; Y = Y0 + (Y1 - Y0) * Q; }
	// Distance along the lane and to its left.
	void Local(double X, double Y, double& S, double& D) const
	{
		const double C = std::cos(Yaw()), N = std::sin(Yaw());
		S = (X - X0) * C + (Y - Y0) * N; D = -(X - X0) * N + (Y - Y0) * C;
	}
};

struct Npc
{
	int Lane = 0, Model = 0;
	double S = 0, V = 0, A = 0, Front = 2.2, Rear = 2.2;     // reach ahead of and behind the reference point
	double Temper = 1.0, Spin = 0;
	bool Braking = false, Teleported = false;
};

struct Blocker { double X, Y, Yaw, Vx, Vy, Front, Rear, HalfWidth; };   // the player's car

struct Traffic
{
	std::vector<Lane> Lanes;
	std::vector<Npc> Cars;
	unsigned Seed = 7;

	double Rand() { Seed = Seed * 1664525u + 1013904223u; return (Seed >> 8) / 16777216.0; }

	static double Idm(double V, double V0, double Gap, double Dv)
	{
		const double Amax = 1.5, B = 2.0, T = 1.35, S0 = 1.9;
		const double Star = S0 + std::max(0.0, V * T + V * Dv / (2 * std::sqrt(Amax * B)));
		const double G = std::max(Gap, 0.05);
		return Amax * (1 - std::pow(V / std::max(V0, 0.1), 4) - std::pow(Star / G, 2));
	}

	void Step(double Dt, const Signals& Sig, const std::vector<Blocker>& Block)
	{
		for (size_t I = 0; I < Cars.size(); ++I)
		{
			Npc& C = Cars[I];
			const Lane& L = Lanes[C.Lane];
			const double V0 = L.Limit * C.Temper, Nose = C.S + C.Front;
			double A = Idm(C.V, V0, 1e4, 0);
			for (size_t J = 0; J < Cars.size(); ++J)
			{
				const Npc& O = Cars[J];
				if (J == I || O.Lane != C.Lane || O.S <= C.S) continue;
				A = std::min(A, Idm(C.V, V0, O.S - O.Rear - Nose, C.V - O.V));
			}
			for (const Blocker& B : Block)
			{
				double S, D;
				L.Local(B.X, B.Y, S, D);
				const double Rel = B.Yaw - L.Yaw(), Cs = std::abs(std::cos(Rel)), Sn = std::abs(std::sin(Rel));
				const double Half = Cs * std::max(B.Front, B.Rear) + Sn * B.HalfWidth, Wide = Sn * std::max(B.Front, B.Rear) + Cs * B.HalfWidth;
				if (S <= C.S || std::abs(D) > Wide + 1.05) continue;
				const double Along = B.Vx * std::cos(L.Yaw()) + B.Vy * std::sin(L.Yaw());
				A = std::min(A, Idm(C.V, V0, S - Half - Nose, C.V - Along));
			}
			for (const Stop& P : L.Stops)
			{
				const double G = P.S - Nose;
				if (G < -0.5) continue;
				const Lamp Q = Sig.Car(P.Phase);
				if (Q == Lamp::Green) continue;
				if (Q == Lamp::Yellow && C.V * C.V / (2 * 2.8) > G) continue;                // too late to stop
				if (Q == Lamp::Red && C.V * C.V / (2 * 7.0) > G + 0.5) continue;
				A = std::min(A, Idm(C.V, V0, G + 1.4, C.V));
			}
			A = std::max(A, -7.5);
			C.A += (A - C.A) * std::min(1.0, Dt * 6);
			C.Braking = C.A < -0.5 || (C.V < 0.2 && A <= 0.05);
		}
		for (Npc& C : Cars)
		{
			C.V = std::max(0.0, C.V + C.A * Dt);
			C.S += C.V * Dt;
			C.Spin = std::fmod(C.Spin + C.V / 0.32 * Dt, 6.28318530717959);
			C.Teleported = false;
			if (C.S + C.Rear > Lanes[C.Lane].Length()) Recycle(C, Block);
		}
	}

	// Self-driving for demos and automated tests: keeps to a lane, its signals and the car ahead.
	void Pilot(const Blocker& Me, double U, const Signals& Sig, double& Throttle, double& Brake, double& Steer) const
	{
		int Best = 0; double S = 0, D = 1e9;
		for (size_t I = 0; I < Lanes.size(); ++I)
		{
			double Q, E;
			Lanes[I].Local(Me.X, Me.Y, Q, E);
			if (std::cos(Me.Yaw - Lanes[I].Yaw()) > 0.5 && std::abs(E) < std::abs(D)) { Best = (int)I; S = Q; D = E; }
		}
		const Lane& L = Lanes[Best];
		const double Ahead = 5 + U * 0.9, Err = std::remainder(Me.Yaw - L.Yaw(), 6.28318530717959);
		const double Al = std::atan2(-D, Ahead) - Err, Dist = std::hypot(D, Ahead);
		Steer = std::max(-1.0, std::min(1.0, std::atan(2 * 2.75 * std::sin(Al) / Dist) / 0.61));
		double A = Idm(U, L.Limit, 1e4, 0);
		for (const Npc& O : Cars) if (O.Lane == Best && O.S > S) A = std::min(A, Idm(U, L.Limit, O.S - O.Rear - S - Me.Front, U - O.V));
		for (const Stop& P : L.Stops)
		{
			const double G = P.S - S - Me.Front;
			if (G > -0.5 && Sig.Car(P.Phase) != Lamp::Green && !(Sig.Car(P.Phase) == Lamp::Yellow && U * U / 5 > G)) A = std::min(A, Idm(U, L.Limit, G + 1.4, U));
		}
		Throttle = std::max(0.0, std::min(1.0, A / 3.0 + (A > 0 ? 0.04 : 0)));
		Brake = A < -0.15 ? std::min(1.0, -A / 8.5) : U < 0.4 && A < 0.1 ? 0.2 : 0;
	}

	// Back to the start of a lane with room, out of the player's sight.
	void Recycle(Npc& C, const std::vector<Blocker>&)
	{
		const double Ang = Lanes[C.Lane].Yaw();
		for (int K = 0; K < 12; ++K)
		{
			const int L = K < 8 ? (int)(Rand() * Lanes.size()) % (int)Lanes.size() : C.Lane;
			(void)Ang;
			double Near = 1e9, Vn = 0;
			for (const Npc& O : Cars) if (&O != &C && O.Lane == L && O.S - O.Rear < Near) { Near = O.S - O.Rear; Vn = O.V; }
			if (Near < C.Front + C.Rear + 14) continue;
			C.Lane = L; C.S = C.Rear; C.V = std::min(Lanes[L].Limit * C.Temper * 0.8, Near < 60 ? Vn + 1 : 1e9); C.A = 0; C.Teleported = true;
			return;
		}
		C.S = Lanes[C.Lane].Length() - C.Rear;                                              // wait for room
		C.V = 0;
	}
};
}
