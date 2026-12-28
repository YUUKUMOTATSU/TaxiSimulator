#pragma once
// Signals and lane-following traffic (intelligent driver model). Metres, seconds.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace sim
{
enum class Lamp { Green, Yellow, Red };

// The lamp on the slope has no clock: it turns red for whoever comes up, and green again when he has stood there for a while.
struct Sensor
{
	enum class Mode { Stops, Goes, Turns } Is = Mode::Stops;      // red for everybody; for nobody; for every other one
	bool There = false, Shut = false, Open = false;               // somebody is there; it is not green for him; the next one may go straight on
	double T = 0, Stood = 0;
	static constexpr double Amber = 2, Wait = 10, Most = 45;

	void Step(bool Near, bool Rests, double Dt)
	{
		if (!Near) { There = Shut = false; return; }
		if (!There) { There = true; T = Stood = 0; Shut = Is == Mode::Stops || (Is == Mode::Turns && !Open); Open = Shut; }
		T += Dt; Stood = Rests ? Stood + Dt : 0;
		if (Stood > Wait || T > Most) Shut = false;
	}
	void Show(Lamp L) { There = true; Shut = L != Lamp::Green; T = L == Lamp::Yellow ? 0 : Amber; }      // as it was, for a film
	Lamp Now() const { return !Shut ? Lamp::Green : T < Amber ? Lamp::Yellow : Lamp::Red; }
};

struct Signals
{
	struct Slot { std::string Name; double Seconds; };
	std::vector<Slot> Cycle;                    // "A" green for A, "Ay" amber, "r" all red
	std::vector<double> Offset;                 // seconds each crossing is ahead of the clock; phase "A2" is phase A of crossing 2
	double T = 0;
	mutable Sensor Slope;                       // phase "S"; the examiner sees who comes

	void Step(double Dt) { double L = Length(); if (L > 0) T = std::fmod(T + Dt, L); }
	double Length() const { double L = 0; for (const Slot& S : Cycle) L += S.Seconds; return L; }
	static bool Numbered(const std::string& P) { return P.size() == 2 && P[1] >= '0' && P[1] <= '9'; }
	double Clock(const std::string& P) const
	{
		const size_t I = Numbered(P) ? (size_t)(P[1] - '0') : Offset.size();
		return I < Offset.size() ? std::fmod(T + Offset[I], Length()) : T;
	}
	const std::string& Now(double Q) const
	{
		static const std::string None = "r";
		for (const Slot& S : Cycle) { if (Q < S.Seconds) return S.Name; Q -= S.Seconds; }
		return None;
	}
	// The two side streets (C, D) share the clock: main street with A, their own arms (Cx, Dx) with B.
	static std::string Group(const std::string& P) { return Numbered(P) ? P.substr(0, 1) : P == "A" || P == "B" ? P : P.size() == 2 && P[1] == 'x' ? "B" : "A"; }
	Lamp Car(const std::string& Phase) const
	{
		if (Phase == "S") return Slope.Now();
		const std::string G = Group(Phase), N = Now(Clock(Phase));
		return N == G ? Lamp::Green : N == G + "y" ? Lamp::Yellow : Lamp::Red;
	}
	// Walk while the parallel traffic has green, minus a clearing time; -1 = blinking.
	int Walk(const std::string& Phase) const
	{
		if (Phase == "S") return 1;                                           // nobody walks there
		const std::string G = Group(Phase);
		double Q = Clock(Phase);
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
	struct Point { double X, Y, S = 0, Cap = 1e3; };       // S = metres from the start, Cap = fastest speed through the bend here
	std::string Id;
	double X0 = 0, Y0 = 0, X1 = 0, Y1 = 0, Limit = 40 / 3.6;
	std::vector<Point> Via;                                 // points between the two ends, if the lane bends
	std::vector<Stop> Stops;

	const std::vector<Point>& Path() const
	{
		if (!Line.empty()) return Line;
		Line.push_back({X0, Y0});
		for (const Point& P : Via) Line.push_back({P.X, P.Y});
		Line.push_back({X1, Y1});
		for (size_t I = 1; I < Line.size(); ++I) Line[I].S = Line[I - 1].S + std::hypot(Line[I].X - Line[I - 1].X, Line[I].Y - Line[I - 1].Y);
		for (size_t I = 1; I + 1 < Line.size(); ++I)
		{
			const double Turn = std::abs(std::remainder(Dir(I) - Dir(I - 1), 6.28318530717959)), R = (Line[I + 1].S - Line[I - 1].S) / 2 / std::max(Turn, 1e-6);
			Line[I].Cap = std::sqrt(2.2 * R);
		}
		return Line;
	}
	double Length() const { return Path().back().S; }
	size_t Leg(double S) const { const std::vector<Point>& L = Path(); size_t I = 0; while (I + 2 < L.size() && S > L[I + 1].S) ++I; return I; }
	// Heading at a distance; turns gradually from the middle of one piece to the middle of the next.
	double Yaw(double S = 0) const
	{
		const std::vector<Point>& L = Path();
		const size_t I = Leg(S);
		const double Mid = (L[I].S + L[I + 1].S) / 2, Here = Dir(I);
		const size_t J = S < Mid ? (I ? I - 1 : I) : std::min(I + 1, L.size() - 2);
		if (J == I) return Here;
		return Here + std::remainder(Dir(J) - Here, 6.28318530717959) * std::min(1.0, std::abs(S - Mid) / std::abs((L[J].S + L[J + 1].S) / 2 - Mid));
	}
	void At(double S, double& X, double& Y) const
	{
		const std::vector<Point>& L = Path();
		const size_t I = Leg(S);
		const double Q = (S - L[I].S) / (L[I + 1].S - L[I].S);
		X = L[I].X + (L[I + 1].X - L[I].X) * Q; Y = L[I].Y + (L[I + 1].Y - L[I].Y) * Q;
	}
	// Distance along the lane and to its left.
	void Local(double X, double Y, double& S, double& D) const
	{
		const std::vector<Point>& L = Path();
		double Best = 1e18;
		for (size_t I = 0; I + 1 < L.size(); ++I)
		{
			const double A = Dir(I), C = std::cos(A), N = std::sin(A), Len = L[I + 1].S - L[I].S, Dx = X - L[I].X, Dy = Y - L[I].Y, Q = Dx * C + Dy * N, E = -Dx * N + Dy * C;
			const double Off = (Q < 0 && I ? -Q : Q > Len && I + 2 < L.size() ? Q - Len : 0), Far = std::hypot(Off, E);
			if (Far >= Best) continue;
			Best = Far; S = L[I].S + (Off > 0 ? (Q < 0 ? 0 : Len) : Q); D = Off > 0 ? (E < 0 ? -Far : Far) : E;
		}
	}

private:
	mutable std::vector<Point> Line;
	double Dir(size_t I) const { return std::atan2(Line[I + 1].Y - Line[I].Y, Line[I + 1].X - Line[I].X); }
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

	// Slows down in time for the bends ahead.
	static double Bend(const Lane& L, double S, double V)
	{
		double A = 1e3;
		for (const Lane::Point& P : L.Path())
		{
			const double Way = P.S - S;
			if (Way < -4 || Way > 60 || V <= P.Cap) continue;
			const double Need = (V * V - P.Cap * P.Cap) / (2 * std::max(Way, 1.0));
			if (Need > 1.4 || Way < 2) A = std::min(A, -std::min(Need, 3.5));
		}
		return A;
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
				const double Here = L.Yaw(S), Rel = B.Yaw - Here, Cs = std::abs(std::cos(Rel)), Sn = std::abs(std::sin(Rel));
				const double Half = Cs * std::max(B.Front, B.Rear) + Sn * B.HalfWidth, Wide = Sn * std::max(B.Front, B.Rear) + Cs * B.HalfWidth;
				if (S <= C.S || std::abs(D) > Wide + 1.05) continue;
				const double Along = B.Vx * std::cos(Here) + B.Vy * std::sin(Here);
				A = std::min(A, Idm(C.V, V0, S - Half - Nose, C.V - Along));
			}
			A = std::min(A, Bend(L, C.S, C.V));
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
			if (std::cos(Me.Yaw - Lanes[I].Yaw(Q)) > 0.5 && std::abs(E) < std::abs(D)) { Best = (int)I; S = Q; D = E; }
		}
		const Lane& L = Lanes[Best];
		const double Turn = std::abs(std::remainder(L.Yaw(S + 5 + U * 0.9) - L.Yaw(S), 6.28318530717959));
		const double Ahead = Turn > 0.15 ? 4 + U * 0.5 : 5 + U * 0.9;          // look less far ahead in a bend, or the car cuts it
		double Tx, Ty;
		L.At(S + Ahead, Tx, Ty);
		const double Al = std::remainder(std::atan2(Ty - Me.Y, Tx - Me.X) - Me.Yaw, 6.28318530717959), Dist = std::hypot(Tx - Me.X, Ty - Me.Y);
		Steer = std::max(-1.0, std::min(1.0, std::atan(2 * 2.75 * std::sin(Al) / Dist) / 0.61));
		double A = std::min(Idm(U, L.Limit, 1e4, 0), Bend(L, S, U));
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
		for (int K = 0; K < 12; ++K)
		{
			const int L = K < 8 ? (int)(Rand() * Lanes.size()) % (int)Lanes.size() : C.Lane;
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
