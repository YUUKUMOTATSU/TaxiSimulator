#pragma once
// The others on the course: school cars that drive about by the rules, and people who use the zebras. They know streets and crossings from Places.h and Roads (Tour.h), make way for one another and for the learner, and tell the examiner what the learner did to them. No engine types.
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "Tour.h"

namespace sim
{
// A way, one point every half metre: where the middle of the rear axle goes. Metres along it are those of the bumper, Reach in front of that axle.
struct Track
{
	static constexpr double Step = 0.5;
	struct Cross { int Zebra = -1; double S = 0, At = 0; };                   // a zebra under the way: where along the way, and where along the zebra
	struct Gate                                 // through one crossing, or past something that leaves room for one car only
	{
		int J = -1, From = 0, To = 0;           // crossing and its sides; or, behind the crossings, the obstacle: From 0 = it is in the way, 1 = in the way of the others
		double In = 0, Out = 0, Line = 0;       // the bumper comes in, comes out, and has to wait here
		bool Sign = false, Held = false, Stood = false;
		std::string Phase;                      // of its signal
		std::vector<Cross> Zebras;
	};
	double First = 0;                           // metres of the first point
	Outline P;
	std::vector<double> Cap;                    // m/s there
	std::vector<Gate> Gates;                    // in the order they come
	size_t Seen = 0;                            // points that have been looked at for gates

	double End() const { return First + ((double)P.size() - 1) * Step; }
	Point At(double S) const
	{
		const double Q = std::clamp((S - First) / Step, 0.0, (double)P.size() - 1.001);
		const size_t I = (size_t)Q;
		const double K = Q - (double)I;
		// round, not from corner to corner: or the car would tremble in every bend
		const Point &A = P[I ? I - 1 : 0], &B = P[I], &C = P[I + 1], &D = P[std::min(I + 2, P.size() - 1)];
		const auto Curve = [K](double A, double B, double C, double D) { return B + 0.5 * K * (C - A + K * (2 * A - 5 * B + 4 * C - D + K * (3 * (B - C) + D - A))); };
		return {Curve(A.first, B.first, C.first, D.first), Curve(A.second, B.second, C.second, D.second)};
	}
	double Heading(double S) const { const Point A = At(S - 0.4), B = At(S + 0.4); return std::atan2(B.second - A.second, B.first - A.first); }
	void Drop(double To)                        // what lies far behind
	{
		const size_t N = std::min(P.size() - 2, (size_t)std::max(0.0, (To - First) / Step));
		if (N < 40) return;
		P.erase(P.begin(), P.begin() + (long)N); if (!Cap.empty()) Cap.erase(Cap.begin(), Cap.begin() + (long)N);
		First += (double)N * Step; Seen -= std::min(Seen, N);
		while (!Gates.empty() && Gates.front().Out < First) Gates.erase(Gates.begin());
	}
};

struct Fleet
{
	static constexpr double Patience = 100;     // seconds: two rounds of the signals and somebody on the zebra
	static constexpr double Long = 4.40, Wide = 1.695, Reach = 3.44, Mid = 1.24;      // bumper and middle of the body in front of the rear axle
	double Fast = 24, Slow = 20;                // km/h on the wide streets and on the others

	struct Car_
	{
		Track T; Node N; double Tail = 0, Came = -1e9, Aside = 0, Frees = -1, Line = 1e9; Point Last{0, 0};                   // the street where its way ends so far, and how far along
		double B = 0, V = 0, A = 0, Rest = 0, Speed = 1, Rolled = 0, Steer = 0;
		bool Full = false;                                                    // waits for room behind the crossing
		int Lamp = 0; double Stops = 1e9;                                     // metres to the place where it will have to stand
		double Most = 0, After = 0; bool Holds = false;                                  // for an exercise: no faster than this, m/s; stands and stays
		bool Dodges = false, Lets = false; double From = 0, To = 0, Shift = 0, Think = 0;   // round something that stands in its lane; and that drives off just then
		double Known = 1e9, Pushed = 0; Bother::Why Why = Bother::Why::Crossing; bool Ahead = false;      // the learner in front of it: since when
		bool Backs = false;                                                   // to get room for going round
		std::string Cause;                                                    // what holds it up, for the checks
	};
	struct Walker_
	{
		double X = 0, Y = 0, Yaw = 0, V = 0, Rolled = 0, Rest = 0;
		int Corner = 0, Zebra = -1; bool Forth = true, Crosses = false, Wants = false;      // on this zebra, from its first end; is on it; stands at its edge
		std::vector<Point> Way;
	};
	std::vector<Car_> Cars;
	std::vector<Walker_> Walkers;
	int Moves = 0;                              // cars that had to be put somewhere else because they stood too long
	double T = 0;

	bool Is() const { return Map && (!Cars.empty() || !Walkers.empty()); }

	void Open(const Places& Where, const Roads& Streets, const Course& C, int Number, int People, unsigned Chance)
	{
		Map = &Where; Net = &Streets; Seed = Chance * 2654435761u + 12345u; T = 0; Moves = 0;
		Cars.clear(); Walkers.clear(); Ways.clear(); Edge_.clear();
		for (const Block& B : Map->Blocks)                                    // how near the middle of the street one has to drive to pass it
		{
			double Edge = 9;
			const Street& R = Map->Streets[(size_t)B.On];
			for (const size_t J : B.Things) { const Solid& S = C.Solids[J]; const double A = S.Yaw - R.Heading(1); Edge = std::min(Edge, R.Left(S.X, S.Y, B.Side) - std::abs(std::sin(A)) * S.L / 2 - std::abs(std::cos(A)) * S.W / 2); }
			Edge_.push_back(Edge - Wide / 2 - B.Gap - 0.1);
		}
		for (int I = 0; I < Number; ++I) { Cars.emplace_back(); Cars.back().Speed = 0.92 + 0.16 * Chance_(); Place(Cars.back(), Cars.size() - 1); }
		if (Map->Zebras.size() >= 4) for (int I = 0; I < People; ++I) { Walker_ W; W.Corner = (int)(Chance_() * 4) % 4; const Point P = Nook(W.Corner, 0.6 * I); W.X = P.first; W.Y = P.second; W.Rest = -8 * Chance_(); Walkers.push_back(W); }
	}
	// The same ones every time, for a single exercise.
	void Invite(const Places& Where, const Roads& Streets, const Course& C, const std::vector<Guest>& Guests)
	{
		Open(Where, Streets, C, 0, 0, 7);
		for (const Guest& G : Guests)
		{
			if (G.Walks)
			{
				Walker_ W;
				W.Zebra = std::atoi(G.Street.c_str()); if (W.Zebra >= (int)Map->Zebras.size()) continue;
				W.Forth = G.Way > 0; W.Rest = -G.S;
				const auto [A, B] = Ends(W.Zebra); const Point P = W.Forth ? A : B, Q = W.Forth ? B : A;
				W.X = P.first; W.Y = P.second; W.Yaw = std::atan2(Q.second - P.second, Q.first - P.first);
				double Best = 1e9; for (int K = 0; K < 4; ++K) { const Point N_ = Nook(K); const double D = std::hypot(N_.first - W.X, N_.second - W.Y); if (D < Best) { Best = D; W.Corner = K; } }
				Walkers.push_back(W);
				continue;
			}
			int On_ = -1; for (size_t I = 0; I < Map->Streets.size(); ++I) if (Map->Streets[I].Id == G.Street) On_ = (int)I;
			if (On_ < 0) continue;
			Car_ K; K.N = {On_, G.Way}; K.Most = G.Kmh / 3.6; K.Holds = G.Kmh <= 0;
			Set(K, G.S); K.V = K.Most; K.After = G.After;
			Cars.push_back(K);
		}
	}
	// Nobody within this many metres: the learner is put here.
	std::string Phase(int Zebra) const { return std::abs(std::cos(Map->Zebras[(size_t)Zebra].Yaw)) > 0.7 ? "B" : "A"; }      // the signal of a zebra: people cross the streets of phase A while B is green
	void Clear(double X, double Y, double Far = 32)
	{
		Me.X = X; Me.Y = Y; Me.Is = true;
		for (size_t I = 0; I < Cars.size(); ++I) { const Mover M = Body(I); if (std::hypot(M.X - X, M.Y - Y) < Far) Place(Cars[I], I); }
	}

	void Step(const Learner& Seen, const Signals& Clock, double Dt)
	{
		if (!Is()) return;
		T += Dt;
		Notice(Seen, Dt);
		for (int K = 0; K < 2; ++K) Lit_[K] = Clock.Car(K ? "A" : "B") == Lamp::Green ? Lit_[K] + Dt : 0;
		Bothers.clear();
		for (size_t I = 0; I < Walkers.size(); ++I) Walk(I, Clock, Dt);
		for (size_t I = 0; I < Cars.size(); ++I) Drive(I, Clock, Dt);
	}

	Mover Body(size_t I) const
	{
		const Car_& C = Cars[I];
		Mover M;
		const double S = C.B - Reach;
		const Point P = Spot(C, S);
		const Point A = Spot(C, S - 0.4), B = Spot(C, S + 0.4);
		M.Id = (int)I; M.Yaw = std::atan2(B.second - A.second, B.first - A.first);
		M.X = P.first + Mid * std::cos(M.Yaw); M.Y = P.second + Mid * std::sin(M.Yaw); M.V = C.V; M.L = Long; M.W = Wide;
		M.Lamp = C.Lamp; M.Brakes = C.A < -0.35 || C.V < 0.05; M.Rolled = C.Rolled; M.Steer = C.Steer;
		const double S1 = S + C.V; const Point P1 = Spot(C, S1), A1 = Spot(C, S1 - 0.4), B1 = Spot(C, S1 + 0.4);
		M.Yaw1 = std::atan2(B1.second - A1.second, B1.first - A1.first); M.X1 = P1.first + Mid * std::cos(M.Yaw1); M.Y1 = P1.second + Mid * std::sin(M.Yaw1);
		return M;
	}
	Mover Person(size_t I) const { const Walker_& W = Walkers[I]; Mover M; M.Id = (int)I; M.Walks = true; M.X = W.X; M.Y = W.Y; M.Yaw = W.Yaw; M.V = W.V; M.L = M.W = 0.5; M.Rolled = W.Rolled; M.X1 = M.X + M.V * std::cos(M.Yaw); M.Y1 = M.Y + M.V * std::sin(M.Yaw); M.Yaw1 = M.Yaw; if (!W.Crosses) { M.X1 = M.X; M.Y1 = M.Y; } return M; }      // who is not on the zebra will stop at its edge
	std::vector<Mover> All() const { std::vector<Mover> O; for (size_t I = 0; I < Cars.size(); ++I) O.push_back(Body(I)); for (size_t I = 0; I < Walkers.size(); ++I) O.push_back(Person(I)); return O; }
	static Solid Shape(const Mover& M) { return {M.Walks ? "行人" : "别的教习车", M.X, M.Y, M.Yaw, M.L, M.W, M.Walks ? 1.7 : 1.45, 0}; }

	// What the examiner sees. Seen as in the last Step.
	Others Look(const Signals& Clock) const
	{
		Others O;
		if (!Is() || !Me.Is) return O;
		O.Any = true; O.Bothers = Bothers;
		const double Bend = std::tan(Me.Steer) / 2.6;
		double X = Me.X + std::cos(Me.Yaw) * Long / 2, Y = Me.Y + std::sin(Me.Yaw) * Long / 2, A = Me.Yaw;
		std::vector<Mover>& Near = O.Near;
		for (const Mover& M : All()) if (std::hypot(M.X - Me.X, M.Y - Me.Y) < 45) Near.push_back(M);
		for (double D = 0; D < 36 && O.Ahead > 1e8; D += 0.5)
		{
			for (const Mover& M : Near) if (!M.Walks && std::abs(Wrap(M.Yaw - A)) < 1.0 && Off(M, X, Y) < 0.9) { O.Ahead = D + std::max(0.0, Off(M, X, Y)); O.AheadKmh = M.V * 3.6; break; }
			X += 0.5 * std::cos(A); Y += 0.5 * std::sin(A); A += Bend * 0.5;
		}
		for (const Mover& M : Near)
		{
			const double Gap = Shape(M).Gap(Me.X, Me.Y, Me.Yaw, Long / 2, Wide / 2);
			if (M.Walks) { O.Person = std::min(O.Person, Gap); continue; }
			const double Fx = (M.X - Me.X) * std::cos(Me.Yaw) + (M.Y - Me.Y) * std::sin(Me.Yaw);
			if (std::abs(Fx) < Long - 0.4 && std::abs(std::sin(M.Yaw - Me.Yaw)) < 0.35) O.Beside = std::min(O.Beside, Gap);
		}
		// a zebra under the bumper, and somebody on it within 5 m who is not already past
		const double Bx = Me.X + std::cos(Me.Yaw) * Long / 2, By = Me.Y + std::sin(Me.Yaw) * Long / 2;
		for (const Walker_& W : Walkers)
		{
			if (!W.Crosses) continue;
			const Solid& Z = Map->Zebras[(size_t)W.Zebra];
			const double Along = (Bx - Z.X) * std::cos(Z.Yaw) + (By - Z.Y) * std::sin(Z.Yaw), Across = std::abs(-(Bx - Z.X) * std::sin(Z.Yaw) + (By - Z.Y) * std::cos(Z.Yaw)), At = ((W.X - Z.X) * std::cos(Z.Yaw) + (W.Y - Z.Y) * std::sin(Z.Yaw) - Along) * (W.Forth ? 1 : -1);
			if (std::abs(Along) > Z.L / 2 + 0.5) continue;
			if (Across < Z.W / 2 + 0.2 && At > -5 && At < 1.2) O.Zebra = true;
			if (Across < Z.W / 2 + 9 && At > -7 && At < 2.2) O.Wait = true;
		}
		if (O.Ahead < 8 && O.AheadKmh < 6) O.Wait = true;
		if (!O.Wait && std::abs(Me.V) < 1.5) O.Wait = Waits(Clock);
		for (const Box& K : Map->Bends) if (K.Inside(Me.X, Me.Y)) { O.First = O.Wait || Waits(Clock); break; }
		return O;
	}

	// The scripted learner of the checks: its own way among the others.
	struct Escort
	{
		static bool Map_Tight(const Fleet& F, const Track::Gate& G) { return G.J < (int)F.Crossings() && F.Map->Junctions[(size_t)G.J].Tight; }
		// Out of a narrow road, and somebody comes round something that stands in the street, on the learner's side of it: does its front get in the way?
		bool Round(const Fleet& F, const Track::Gate& G, double B, double V) const
		{
			for (const Car_& Y : F.Cars)
			{
				if (Y.Rest > 6) continue;
				for (double Q = Y.B - Long; Q < Y.B + 34; Q += 1.2)
				{
					const Point K = Spot(Y, Q);
					if (std::hypot(K.first - T.At(G.Out).first, K.second - T.At(G.Out).second) > 14) continue;
					for (double S = std::max(G.In, B); S < G.Out + 9 && S < T.End(); S += 1)
					{
						const Point P = T.At(S - Reach); const double A = T.Heading(S - Reach);
						if (std::hypot(P.first + Reach * std::cos(A) - K.first, P.second + Reach * std::sin(A) - K.second) > 2.1 || std::cos(Y.T.Heading(Q) - A) > -0.3) continue;
						if (Takes(Q - Y.B, Y.V, 6) < Takes(S + Long - B, V, 3) + 1.5 && (Y.V < 0.5 ? 1e9 : (Q + Long + 1 - Y.B) / Y.V) > Takes(S - B, V, 4)) return true;
					}
				}
			}
			return false;
		}
		Track T;
		struct Merge { double In, Out; bool Goes = false; };       // across or into the lanes of a street where there is no crossing: from and to the slope
		std::vector<Merge> Merges;
		double Far = 1e9, Speed = 0;            // how far it may go on, and how fast it may still be there
		bool Free = true, Behind = false;       // the next crossing is free for it; somebody comes from behind and is about to pass
		void Take(const Fleet& F, const Outline& Way) { T = Track(); double L = 0; for (size_t I = 1; I < Way.size(); ++I) L += std::hypot(Way[I].first - Way[I - 1].first, Way[I].second - Way[I - 1].second); size_t I = 1; double Q = 0; for (double S = 0; S < L; S += Track::Step) { double D = std::hypot(Way[I].first - Way[I - 1].first, Way[I].second - Way[I - 1].second); while (S > Q + D && I + 1 < Way.size()) { Q += D; ++I; D = std::hypot(Way[I].first - Way[I - 1].first, Way[I].second - Way[I - 1].second); } const double K = D > 0 ? (S - Q) / D : 0; T.P.push_back({Way[I - 1].first + (Way[I].first - Way[I - 1].first) * K, Way[I - 1].second + (Way[I].second - Way[I - 1].second) * K}); } if (T.P.size() < 5) return; F.Scan(T); F.Joins(T, Merges); }
		void Step(const Fleet& F, const Signals& Clock, double B, double V)
		{
			Far = 1e9; Speed = 0; Free = true; Behind = false; bool Open = false;      // Open: it may leave the line where it is
			if (!F.Is() || T.P.size() < 5) return;
			const Front_ Q = F.Ahead(T, nullptr, B, V * V / 3 + 16, -1);
			if (Q.Gap < 1e8) { Far = Q.Gap - std::max(2.1, V * 3.6 - 13); Speed = Q.V; }
			for (Track::Gate& G : T.Gates)
			{
				if (B > G.Line + 0.6 && B < G.In + 3) break;                   // in it
				if (B > G.Line + 0.6 || G.Line - B > 34) continue;
				const bool Was = G.Held;
				G.Held = (Was && V > 0.5 && V * V / 4 > G.Line - B) || F.May(G, T, nullptr, B, V, Clock, -1, true, V < 0.3 ? Was ? 3.2 : 4.6 : Was ? 0.6 : 2.4) == Block_::None && !(Map_Tight(F, G) && Round(F, G, B, V));
				if (V < 1.6 && !G.Phase.empty() && B < G.Line - 0.05 && Left(Clock, G.Phase) < 2.5) G.Held = false;      // it had to stop there for other reasons, and the lamp has changed or is about to
				Open = G.Held && G.Line - B < 3;
				if (!G.Held) { Free = false; if (G.Line - B < Far) { Far = G.Line - B; Speed = 0; } }
				break;
			}
			for (Merge& M : Merges)
				if (B < M.In - 0.4 && M.In - B < 26 && !(M.Goes = (M.Goes && V > 0.5 && V * V / 3.4 > M.In - 1 - B) || !F.Crowded(T, M.In, M.Out, Takes(M.Out + Long - B, V, 3) + (M.Goes ? 0.5 : V < 0.3 ? 4 : 2)))) { if (!Open || M.In - B < 12) Free = false; if (M.In - 1 - B < Far) { Far = M.In - 1 - B; Speed = 0; } }
			for (const Track::Gate& G : T.Gates)                               // somebody has stepped on the zebra behind the corner
				for (const Track::Cross& Z : G.Zebras)
					if (Z.S > B && Z.S - B < 14) for (const Walker_& P : F.Walkers) if (P.Crosses && P.Zebra == Z.Zebra && F.Toward(P, Z) < 2.3 && F.Toward(P, Z) > -6 && Z.S - 2.1 - B < Far) { Far = Z.S - 2.1 - B; Speed = 0; }
			Behind = F.Coming(7.5);
		}
	};

private:
	enum class Block_ { None, Lamp, Sign, Taken, Priority, Room, People };
	struct Front_ { double Gap = 1e9, V = 0; int Who = -2; bool Over = false; };                 // -1: the learner; from 1000: people

	const Places* Map = nullptr;
	const Roads* Net = nullptr;
	unsigned Seed = 1;
	std::vector<double> Edge_;                                                // of each obstacle: left of the middle line when passing it
	mutable std::map<int, Outline> Ways;                                      // through each crossing
	std::vector<Bother> Bothers;
	Learner Me;
	double Lit_[2] = {0, 0};
	struct { int On = -1, Way = 1; double S = 0, D = 0, H = 0, Rest = 0; int In = -1, From = -1; double Slant = 0; } My;      // where the learner is; the crossing it is in, and the side it came from

	double Chance_() { Seed = Seed * 1103515245u + 12345u; return ((Seed >> 16) & 0x7fff) / 32768.0; }
	double Toward(const Walker_& P, const Track::Cross& Z) const { const Solid& Q = Map->Zebras[(size_t)Z.Zebra]; return ((P.X - Q.X) * std::cos(Q.Yaw) + (P.Y - Q.Y) * std::sin(Q.Yaw) - Z.At) * (P.Forth ? 1 : -1); }      // metres it has gone past that place on the zebra
	static double Lane(double Half) { return Half > 4.2 ? 2.2 : Half / 2; }
	static double Smooth(double X) { X = std::clamp(X, 0.0, 1.0); return X * X * (3 - 2 * X); }
	// From a point to the rectangle of a body.
	static double Off(const Mover& M, double X, double Y)
	{
		const double C = std::cos(M.Yaw), S = std::sin(M.Yaw), Dx = X - M.X, Dy = Y - M.Y, U = std::abs(Dx * C + Dy * S) - M.L / 2, V = std::abs(-Dx * S + Dy * C) - M.W / 2;
		return std::hypot(std::max(U, 0.0), std::max(V, 0.0)) + std::min(std::max(U, V), 0.0);
	}
	static double Side(const Car_& C, double S) { return C.Dodges ? C.Shift * Smooth((S - C.From) / 7) * Smooth((C.To - S) / 7) : 0; }      // S of a point on the way
	static Point Spot(const Car_& C, double S) { Point P = C.T.At(S); if (const double D = Side(C, S); D != 0) { const double A = C.T.Heading(S); P.first -= D * std::sin(A); P.second += D * std::cos(A); } return P; }
	// Metres between the whole body, when the bumper has come to S, and somebody: in a bend its front is outside of the way of the rear axle.
	static double Bare(const Track& W, const Car_* C, double S, const Mover& M) { const Point P = C ? Spot(*C, S - Reach) : W.At(S - Reach); const double A = W.Heading(S - Reach); return Shape(M).Gap(P.first + Mid * std::cos(A), P.second + Mid * std::sin(A), A, Long / 2, Wide / 2); }
	Mover Mine() const { Mover M; M.Id = -1; M.X = Me.X; M.Y = Me.Y; M.Yaw = Me.Yaw; M.V = Me.V; M.L = Long; M.W = Wide; return M; }
	size_t Crossings() const { return Map->Junctions.size(); }

	// ---- the way of a car
	Point On(const Node& N, double S, double D) const
	{
		const Street& R = Map->Streets[(size_t)N.On];
		const double A = R.Heading(N.Way), X = N.Way > 0 ? R.X0 : R.X1, Y = N.Way > 0 ? R.Y0 : R.Y1;
		return {X + S * std::cos(A) - D * std::sin(A), Y + S * std::sin(A) + D * std::cos(A)};
	}
	void Lay(Car_& C, const Point& To, double Cap)
	{
		const double L = std::hypot(To.first - C.Last.first, To.second - C.Last.second);
		if (L < 1e-9) return;
		const Point From = C.T.P.back();                                      // the last point of the row is less than a step away from Last
		Point P = From; double Left = std::hypot(To.first - P.first, To.second - P.second);
		while (Left >= Track::Step) { const double K = Track::Step / Left; P = {P.first + (To.first - P.first) * K, P.second + (To.second - P.second) * K}; C.T.P.push_back(P); C.T.Cap.push_back(Cap); Left -= Track::Step; }
		C.Last = To;
	}
	void Set(Car_& C, double S)                                               // on its street, the bumper there
	{
		C.Tail = S - Reach - 8; C.Last = On(C.N, C.Tail, Lane(Map->Streets[(size_t)C.N.On].Side(C.N.Way)));
		C.T = Track(); C.T.P.push_back(C.Last); C.T.Cap.push_back(Speed(C, C.N)); C.B = 8 + Reach;
		while (C.T.End() - C.B < 110) Extend(C);
		Scan(C.T); Quiet(C);
		for (Track::Gate& G : C.T.Gates) if (G.In < C.B) G.Held = true;
	}
	double Speed(const Car_& C, const Node& N) const { if (C.Most > 0) return C.Most; return (Map->Streets[(size_t)N.On].Wide() ? Fast : Slow) / 3.6 * C.Speed; }
	static double Past(double A, double Z, double S) { return Smooth((S - A + 10) / 8) * Smooth((Z + 13 - S) / 9); }      // how far out of the lane, 0 to 1, for what stands from A to Z
	double Beside(const Node& N, double S) const                              // where it drives there; what stands right behind a bend is passed out of the bend
	{
		const Street& R = Map->Streets[(size_t)N.On];
		const double D = Lane(R.Side(N.Way)); double Q = D;
		for (size_t I = 0; I < Map->Blocks.size(); ++I) if (const Block& B = Map->Blocks[I]; B.On == N.On && B.Side == N.Way && Edge_[I] < D) Q += (Edge_[I] - D) * Past(N.Way > 0 ? B.From : R.L - B.To, N.Way > 0 ? B.To : R.L - B.From, S);
		return Q;
	}
	void Straight(Car_& C, double To, double End = 1e9)                                         // along its street, round what stands there
	{
		const Street& R = Map->Streets[(size_t)C.N.On];
		const double D = Lane(R.Side(C.N.Way)), V = Speed(C, C.N);
		for (double S = C.Tail; S < To;)
		{
			S = std::min(S + 0.1, To);
			double Q = D, Cap = V, More = 0;
			for (size_t I = 0; I < Map->Blocks.size(); ++I)
			{
				const Block& B = Map->Blocks[I];
				if (B.On != C.N.On || Edge_[I] >= D) continue;
				const double A = C.N.Way > 0 ? B.From : R.L - B.To, Z = C.N.Way > 0 ? B.To : R.L - B.From, K = Past(A, Z, S);
				if (B.Side != C.N.Way) { if (R.Wide()) More += 0.5 * Smooth((S - A + 14) / 8) * Smooth((Z + 9 - S) / 8) * Smooth((S - C.Came) / 8) * Smooth((End - S) / 8); continue; }      // it stands on the other side: a little room for whoever comes round it
				Q += (Edge_[I] - D) * K; if (K > 0) Cap = std::min(Cap, 13 / 3.6);
			}
			C.Aside += std::clamp(More - C.Aside, -0.06, 0.06);
			Lay(C, On(C.N, S, Q + C.Aside), Cap);
		}
		C.Tail = std::max(C.Tail, To);
	}
	void Extend(Car_& C)
	{
		std::vector<const Move*> Best;
		double Near = 1e9;
		for (const Move& M : Net->All)
		{
			if (!(M.From == C.N) || M.Narrow || M.Slow || M.S < C.Tail - (M.Bend ? 1.5 : 0.5) || M.S > Near + 0.1) continue;      // a bend may begin while it still comes out of a turn
			if (M.S < Near - 0.1) Best.clear();
			Near = std::min(Near, M.S); Best.push_back(&M);
		}
		if (Best.empty()) { Straight(C, Map->Streets[(size_t)C.N.On].L - 3); C.T.P.push_back(C.T.P.back()); C.T.Cap.push_back(0); return; }
		double Sum = 0;
		const auto Weight = [&C](const Move& M) { return M.Bend || !M.Side ? C.Most > 0 ? 1e6 : 1.6 : 1.0; };
		for (const Move* M : Best) Sum += Weight(*M);
		double Q = Chance_() * Sum; const Move* M = Best.back();
		for (const Move* K : Best) if ((Q -= Weight(*K)) < 0) { M = K; break; }
		if (M->To.On == C.N.On) { Straight(C, M->ToS); return; }
		const Street &R = Map->Streets[(size_t)M->From.On], &S = Map->Streets[(size_t)M->To.On];
		const double A = R.Heading(M->From.Way), B = S.Heading(M->To.Way), Turn = Wrap(B - A);
		const Point U = On(M->From, 0, Beside(M->From, M->S)), V = On(M->To, 0, Beside(M->To, M->ToS));
		const double K = std::cos(A) * std::sin(B) - std::sin(A) * std::cos(B), Along = ((V.first - U.first) * std::sin(B) - (V.second - U.second) * std::cos(B)) / K;
		const Point X = {U.first + Along * std::cos(A), U.second + Along * std::sin(A)};
		const double Tan = std::tan(std::abs(Turn) / 2), Rad = M->Bend ? std::min(BendRadius(*Map, *M), std::max(Along - C.Tail, 6.0) / Tan) : std::min(Turn > 0 ? 4.6 : 5.9, std::max(Along - C.Tail, 3.6) / Tan), Cut = Rad * Tan;
		Straight(C, Along - Cut, Along - Cut);
		const double Cx = X.first - Cut * std::cos(A) - (Turn > 0 ? 1 : -1) * Rad * std::sin(A), Cy = X.second - Cut * std::sin(A) + (Turn > 0 ? 1 : -1) * Rad * std::cos(A);
		const double Cap = std::sqrt(1.5 * Rad);
		const int N = std::max(4, (int)(std::abs(Turn) * Rad / 0.05));
		for (int I = 1; I <= N; ++I) { const double H = A + Turn * I / N; Lay(C, {Cx + (Turn > 0 ? 1 : -1) * Rad * std::sin(H), Cy - (Turn > 0 ? 1 : -1) * Rad * std::cos(H)}, Cap); }
		C.N = M->To; C.Tail = (X.first - V.first) * std::cos(B) + (X.second - V.second) * std::sin(B) + Cut; C.Came = C.Tail; C.Aside = 0;
	}
	// Somewhere on a street, away from everybody.
	void Place(Car_& C, size_t Me_)
	{
		const double Speed_ = C.Speed;
		std::vector<Node> Streets;
		for (size_t I = 0; I < Map->Streets.size(); ++I) for (const int Way : {1, -1}) { bool Good = false; for (const Move& M : Net->All) Good |= M.From == Node{(int)I, Way} && !M.Narrow && !M.Slow; if (Good) Streets.push_back({(int)I, Way}); }
		for (int Try = 0; Try < 200; ++Try)
		{
			const Node N = Streets[(size_t)(Chance_() * (double)Streets.size()) % Streets.size()];
			const Street& R = Map->Streets[(size_t)N.On];
			double Last_ = 0; for (const Move& M : Net->All) if (M.From == N && !M.Narrow && !M.Slow) Last_ = std::max(Last_, M.S);
			const double S = 16 + Chance_() * (R.L - 32);
			if (S > Last_ - 9) continue;
			const Point P = On(N, S - Reach + Mid, Lane(R.Side(N.Way)));
			bool Bad = Me.Is && std::hypot(P.first - Me.X, P.second - Me.Y) < 38;
			for (const Junction& K : Map->Junctions) Bad |= P.first > K.X0 - 3.5 && P.first < K.X1 + 3.5 && P.second > K.Y0 - 3.5 && P.second < K.Y1 + 3.5;
			for (const StopLine& K : Map->Lines) Bad |= K.On == N.On && K.Way == N.Way && S > K.S - 5 && S < K.S + 8;
			for (const Box& K : Map->Bends) Bad |= K.Inside(P.first, P.second);
			for (const Block& K : Map->Blocks) Bad |= K.On == N.On && S > (N.Way > 0 ? K.From : R.L - K.To) - 20 && S < (N.Way > 0 ? K.To : R.L - K.From) + 20;
			for (size_t I = 0; I < Cars.size() && !Bad; ++I) if (I != Me_ && !Cars[I].T.P.empty()) { const Mover M = Body(I); Bad |= std::hypot(M.X - P.first, M.Y - P.second) < 17; }
			if (Bad) continue;
			C = Car_(); C.Speed = Speed_; C.N = N;
			Set(C, S);
			return;
		}
	}
	// Slower where one cannot see round the corner.
	void Quiet(Car_& C) const
	{
		for (const Track::Gate& G : C.T.Gates)
			if (G.J < (int)Crossings() && Map->Junctions[(size_t)G.J].Arms[G.From].Blind)
				for (double S = G.In - 7; S < G.Out; S += Track::Step) { const double K = (S - C.T.First) / Track::Step; if (K >= 0 && K < (double)C.T.Cap.size()) C.T.Cap[(size_t)K] = std::min(C.T.Cap[(size_t)K], 2.7); }
	}

	// The gates along a way.
	void Scan(Track& W) const
	{
		const double Quarter = 1.5707963267949, Near = 1.3;
		const auto Turned = [&](size_t I) { const Point &A = W.P[I ? I - 1 : 0], &B = W.P[std::min(I + 1, W.P.size() - 1)]; return std::atan2(B.second - A.second, B.first - A.first); };
		for (; W.Seen < W.P.size(); ++W.Seen)
		{
			const size_t I = W.Seen;
			const auto [X, Y] = W.P[I];
			const double S = W.First + (double)I * Track::Step;
			for (size_t J = 0; J < Crossings() + Map->Blocks.size(); ++J)
			{
				Track::Gate* G = nullptr;
				for (Track::Gate& Q : W.Gates) if (Q.J == (int)J && Q.Out == 0) G = &Q;
				bool In = false; int From = 0;
				if (J < Crossings())
				{
					const Junction& K = Map->Junctions[J];
					In = X > K.X0 - Near && X < K.X1 + Near && Y > K.Y0 - Near && Y < K.Y1 + Near;      // a little before it: a short left turn only cuts the corner of the box
					if (In && !G) { const double A = Turned(I); From = (int)std::lround(A / Quarter + 6) % 4; if (!K.Arms[From].Is) In = false; }
				}
				else
				{
					const Block& B = Map->Blocks[J - Crossings()];
					const Street& R = Map->Streets[(size_t)B.On];
					if (Edge_[J - Crossings()] - Wide + Lane(R.Side(-B.Side)) > 1.0) continue;      // room for two
					const double A = R.Along(X, Y, B.Side), Z0 = B.Side > 0 ? B.From : R.L - B.To, Z1 = B.Side > 0 ? B.To : R.L - B.From;
					In = R.Holds(X, Y) && A > Z0 - 11 && A < Z1 + 13 && std::abs(std::sin(Turned(I) - R.Heading(1))) < 0.4;
					From = std::cos(Turned(I) - R.Heading(B.Side)) > 0 ? 0 : 1;
				}
				if (In && !G)
				{
					Track::Gate N;
					N.J = (int)J; N.From = From; N.In = S + (J < Crossings() ? Near : 0); N.Line = N.In - (J < Crossings() ? 1.0 : From ? 3.0 : 5.0);
					if (J < Crossings())
					{
						const Arm& A = Map->Junctions[J].Arms[From];
						for (const StopLine& L : Map->Lines) if (A.On >= 0 && L.On == A.On && L.Way == A.Way && L.Is != StopLine::Kind::Rail && L.Place == Map->Junctions[J].Id) { N.Line = N.In - (A.Edge - L.S) - 0.35; N.Sign = L.Is == StopLine::Kind::Sign; N.Phase = L.Phase; }
					}
					W.Gates.push_back(N);
				}
				else if (!In && G)
				{
					G->Out = S - (J < Crossings() ? Near : 0);
					if (J < Crossings()) G->To = (int)std::lround(Turned(I) / Quarter + 4) % 4;
				}
			}
			for (size_t Z = 0; Z < Map->Zebras.size(); ++Z)                    // a zebra belongs to the crossing it lies at
			{
				const Solid& Q = Map->Zebras[Z];
				const double Dx = X - Q.X, Dy = Y - Q.Y, Along = Dx * std::cos(Q.Yaw) + Dy * std::sin(Q.Yaw), Across = -Dx * std::sin(Q.Yaw) + Dy * std::cos(Q.Yaw);
				if (std::abs(Along) > Q.L / 2 || std::abs(Across) > Track::Step * 0.51) continue;
				Zebra_ Z_{(int)Z, S, Along};
				Loose.push_back(Z_);
			}
			for (size_t Z = 0; Z < Loose.size();)
			{
				bool Taken = false;
				for (Track::Gate& G : W.Gates)
				{
					if (G.J >= (int)Crossings() || Loose[Z].S < G.In - 6 || (G.Out > 0 && Loose[Z].S > G.Out + 6)) continue;
					bool Known = false; for (const Track::Cross& Q : G.Zebras) Known |= Q.Zebra == Loose[Z].Zebra;
					if (!Known) G.Zebras.push_back({Loose[Z].Zebra, Loose[Z].S, Loose[Z].Along});
					Taken = true;
				}
				if (Taken || Loose[Z].S < S - 12) Loose.erase(Loose.begin() + (long)Z); else ++Z;
			}
		}
		Loose.clear();
	}
	// Where a way goes slanting over a street outside the crossings and bends.
	void Joins(const Track& W, std::vector<Escort::Merge>& To) const
	{
		To.clear();
		bool Was = false;
		std::vector<bool> Slope(W.P.size(), false);                           // near the ends of the slope: it begins in a bend
		for (const Move& M : Net->All)
			if (M.Slow && !M.Narrow && M.To.On != Map->RailOn && M.From.On != Map->RailOn && Map->Streets[(size_t)M.To.On].Id == "坡道")
				for (size_t I = 0; I < W.P.size(); ++I) { const Street& R = Map->Streets[(size_t)M.To.On]; const double A = R.Along(W.P[I].first, W.P[I].second, 1); if (A > 4 && A < R.L - 4 && R.Holds(W.P[I].first, W.P[I].second)) for (size_t K = I > 56 ? I - 56 : 0; K < std::min(W.P.size(), I + 56); ++K) Slope[K] = true; }
		for (size_t I = 1; I + 1 < W.P.size(); ++I)
		{
			const auto [X, Y] = W.P[I];
			const double A = std::atan2(W.P[I + 1].second - W.P[I - 1].second, W.P[I + 1].first - W.P[I - 1].first), S = W.First + (double)I * Track::Step;
			bool Is_ = false;
			for (const Street& R : Map->Streets) { const double Q = R.Along(X, Y, 1); Is_ |= Q > 2 && Q < R.L - 2 && R.Holds(X, Y) && std::abs(std::sin(A - R.Heading(1))) > 0.3; }
			for (const Junction& K : Map->Junctions) if (X > K.X0 - 8 && X < K.X1 + 8 && Y > K.Y0 - 8 && Y < K.Y1 + 8) Is_ = false;
			if (!Slope[I]) for (const Box& K : Map->Bends) if (K.Inside(X, Y)) Is_ = false;
			if (Is_ && !Was && (To.empty() || S - To.back().Out > 6)) To.push_back({S, S, false});
			if (Is_) To.back().Out = S;
			Was = Is_;
		}
	}
	// Does anybody come to this part of the way within so many seconds? Who queues behind the learner does not.
	bool Crowded(const Track& W, double In, double Out, double Seconds) const
	{
		for (const Car_& C : Cars)                                            // who has just set off will be faster soon
			for (double S = C.B - Long, Ends_ = C.B + (C.Rest > 4 ? 0 : std::max(3 * Seconds, 6 * (Seconds - 1) - std::pow(std::max(6 - C.V, 0.0), 2) / 2.4) + 3); S < Ends_ && S < C.T.End(); S += 1.2) { const Point P = Spot(C, S); if (S > C.B && Me.Is && std::hypot(P.first - Me.X, P.second - Me.Y) < 1.1) break; for (double Q = In; Q < Out + 5; Q += 1) { const Point K = W.At(Q); if (std::hypot(P.first - K.first, P.second - K.second) < 2.3) return true; } }
		return false;
	}
	static double Left(const Signals& C, const std::string& Phase)            // seconds the lamp stays green
	{
		double Q = C.Clock(Phase);
		for (const Signals::Slot& S : C.Cycle) { if (Q < S.Seconds) return S.Name == Signals::Group(Phase) ? S.Seconds - Q : 0; Q -= S.Seconds; }
		return 0;
	}
	double Green(const std::string& Phase) const { return Lit_[Phase == "A"]; }                          // seconds since the lamp has turned green
	struct Zebra_ { int Zebra; double S, Along; };
	mutable std::vector<Zebra_> Loose;

	// ---- who may go
	// The way through a crossing from side A to side B, in the lanes one usually takes.
	const Outline& Through(int J, int A, int B) const
	{
		const int Key = J * 16 + A * 4 + B;
		const auto Known = Ways.find(Key);
		if (Known != Ways.end()) return Known->second;
		const Junction& K = Map->Junctions[(size_t)J];
		const auto Line = [&](int Side, bool In) -> std::pair<Point, double>   // where it crosses the edge of the box, and its heading
		{
			const double H = (Side + (In ? 2 : 0)) * 1.5707963267949, D = K.Arms[Side].On >= 0 ? Lane(Map->Streets[(size_t)K.Arms[Side].On].Side(In ? K.Arms[Side].Way : -K.Arms[Side].Way)) : 0;
			const double Mx = Side == 0 ? K.X1 : Side == 2 ? K.X0 : K.Mx, My_ = Side == 1 ? K.Y1 : Side == 3 ? K.Y0 : K.My;
			return {{Mx - D * std::sin(H), My_ + D * std::cos(H)}, H};
		};
		const auto [P, Ha] = Line(A, true);
		const auto [Q, Hb] = Line(B, false);
		std::vector<Corner> C = {{P.first - 6 * std::cos(Ha), P.second - 6 * std::sin(Ha), 0}};
		const double Turn = std::sin(Hb - Ha);
		if (std::abs(Turn) > 0.5) { const double L = ((Q.first - P.first) * std::sin(Hb) - (Q.second - P.second) * std::cos(Hb)) / Turn; C.push_back({P.first + L * std::cos(Ha), P.second + L * std::sin(Ha), Turn > 0 ? 4.4 : 5.9}); }
		C.push_back({Q.first + 6 * std::cos(Hb), Q.second + 6 * std::sin(Hb), 0});
		const Outline W = Bent(C, FineLine);
		Outline O;
		double Next = 0;                                                      // metres to the next point
		for (size_t I = 1; I < W.size(); ++I)
		{
			const double L = std::hypot(W[I].first - W[I - 1].first, W[I].second - W[I - 1].second);
			for (; Next < L; Next += 0.35) { const Point X = {W[I - 1].first + (W[I].first - W[I - 1].first) * Next / L, W[I - 1].second + (W[I].second - W[I - 1].second) * Next / L}; if (X.first > K.X0 - 1.5 && X.first < K.X1 + 1.5 && X.second > K.Y0 - 1.5 && X.second < K.Y1 + 1.5) O.push_back(X); }
			Next -= L;
		}
		return Ways[Key] = O;
	}
	bool Meet(int J, int A, int B, int C, int D) const                        // the ways A to B and C to D
	{
		if (J >= (int)Crossings()) return A != C;
		if (A == C) return false;
		for (const Point& P : Through(J, A, B)) for (const Point& Q : Through(J, C, D)) if (std::hypot(P.first - Q.first, P.second - Q.second) < 2.15) return true;
		return false;
	}
	static int Way(int From, int To) { return (To - From + 6) % 4; }          // 0 straight on, 1 left, 3 right
	// Does somebody from A to B go before somebody from C to D?
	bool First(int J, int A, int B, int C, int D) const
	{
		if (J >= (int)Crossings()) return A == 1 && C == 0;
		const Junction& K = Map->Junctions[(size_t)J];
		const Arm &P = K.Arms[A], &Q = K.Arms[C];
		const bool Facing = (A + 2) % 4 == C;
		if (Signal(J)) return Facing && Way(C, D) == 3 && Way(A, B) != 3;
		if (P.Stop != Q.Stop) return Q.Stop;
		if ((P.Narrow != nullptr) != (Q.Narrow != nullptr)) return Q.Narrow != nullptr;
		if (Facing) return Way(C, D) == 3 && Way(A, B) != 3;
		return A == (C + 3) % 4;                                              // from the left
	}
	bool Signal(int J) const { for (const StopLine& L : Map->Lines) if (L.Is == StopLine::Kind::Signal && L.Place == Map->Junctions[(size_t)J].Id) return true; return false; }

	// Seconds to get this far from here.
	static double Takes(double Far, double V, double Top) { const double A = 1.1, S = (Top * Top - V * V) / (2 * A); if (Far <= 0) return 0; if (V >= Top) return Far / Top; return Far < S ? (-V + std::sqrt(V * V + 2 * A * Far)) / A : (Top - V) / A + (Far - S) / Top; }

	// The turns the learner may be about to take from side A of crossing J.
	// How far the learner has turned in the crossing it is in. What it still brings along from the turn before, where two crossings are close together, is none.
	double Veers(int From) const
	{
		const double Turn = Wrap(Me.Yaw - (From + 2) * 1.5707963267949);
		return Turn * My.Slant > 0 && std::abs(Turn) < std::abs(My.Slant) + 0.05 ? 0 : Turn;
	}
	std::vector<int> Turns(int J, int A) const
	{
		std::vector<int> O;
		const Junction& K = Map->Junctions[(size_t)J];
		const int Told = Me.Lamp ? Me.Lamp : 0;
		if (My.In == J) if (const double Turn = Veers(A); std::abs(Turn) > 0.3) { O.push_back((A + (Turn > 0 ? 3 : 1)) % 4); return O; }
		if (Told) { const int B = (A + (Told > 0 ? 3 : 1)) % 4; if (K.Arms[B].Is) O.push_back(B); }                                  // or straight on: the lamp may be for the next one
		if (K.Arms[(A + 2) % 4].Is) O.push_back((A + 2) % 4);
		else if (O.empty()) for (const int B : {(A + 1) % 4, (A + 3) % 4}) if (K.Arms[B].Is) O.push_back(B);
		return O;
	}

	void Notice(const Learner& Seen, double Dt)
	{
		Me = Seen;
		My.Rest = std::abs(Me.V) < 0.06 ? My.Rest + Dt : 0;
		My.On = -1;
		if (!Me.Is) { My.In = My.From = -1; return; }
		const double Fx = Me.X + std::cos(Me.Yaw) * Long / 2, Fy = Me.Y + std::sin(Me.Yaw) * Long / 2, Rx = 2 * Me.X - Fx, Ry = 2 * Me.Y - Fy;
		double Best = 0.78;
		for (size_t I = 0; I < Map->Streets.size(); ++I)
			for (const int W : {1, -1})
			{
				const Street& R = Map->Streets[I];
				const double A = R.Along(Fx, Fy, W), H = std::abs(Wrap(Me.Yaw - R.Heading(W)));
				if (A < -1 || A > R.L + Long || !R.Holds(Me.X, Me.Y, 0.3) || H >= Best) continue;
				Best = H; My.On = (int)I; My.Way = W; My.S = A; My.D = R.Left(Me.X, Me.Y, W); My.H = Wrap(Me.Yaw - R.Heading(W));
			}
		if (My.In >= 0) { const Junction& K = Map->Junctions[(size_t)My.In]; if (!K.Inside(Fx, Fy) && !K.Inside(Rx, Ry) && !K.Inside(Me.X, Me.Y)) My.In = -1; }
		if (My.In < 0)
			for (size_t J = 0; J < Crossings(); ++J)
			{
				const Junction& K = Map->Junctions[J];
				if (!K.Inside(Fx, Fy) && !K.Inside(Me.X, Me.Y)) continue;
				My.In = (int)J; My.From = (int)std::lround(Me.Yaw / 1.5707963267949 + 6) % 4;
				My.Slant = Wrap(Me.Yaw - (My.From + 2) * 1.5707963267949);
				break;
			}
	}

	// May the driver of this way (Who; -1: the learner) go through this gate now? Spare: seconds to be on the safe side.
	Block_ May(const Track::Gate& G, const Track& W, const Car_* C, double B, double V, const Signals& Clock, int Who, bool Judged, double Spare, bool* Mine_ = nullptr, bool Chain = true, double Space = 0) const      // Space: so much more room behind it is asked for
	{
		if (Mine_) *Mine_ = false;
		const bool Real = G.J < (int)Crossings();
		if (!Judged && !G.Phase.empty()) { const Lamp L = Clock.Car(G.Phase); if (L == Lamp::Red || (L == Lamp::Yellow && G.Line - B > V * V / 4)) return Block_::Lamp; }
		if (!Judged && G.Sign && !G.Stood) return Block_::Sign;
		if (Judged && !G.Phase.empty() && Clock.Car(G.Phase) == Lamp::Red) return Block_::None;      // its own affair
		const bool Turn = Real && Way(G.From, G.To) != 0;
		const double Leave = Takes(G.Out + (Real ? Long : 0) - B, V, Real && Who < 0 && Map->Junctions[(size_t)G.J].Tight ? 2.0 : Turn ? 3.0 : Real ? 4.8 : 3.4), Come = Takes(G.In - B, V, 5);
		// somebody is in there, or has been let in
		for (size_t I = 0; I < Cars.size(); ++I)
		{
			if ((int)I == Who) continue;
			const Car_& Y = Cars[I];
			for (const Track::Gate& Q : Y.T.Gates)
			{
				if (Q.J != G.J || Y.B - Long > Q.Out + 0.2) continue;
				const bool In = Y.B > Q.In - 0.3;
				if (!Q.Held && !In) continue;
				if (!Meet(G.J, G.From, G.To, Q.From, Q.To)) continue;
				if (Judged && !In && (Q.In - Y.B) / std::max(Y.V, 1.5) > Leave + Spare + 1) continue;
				if (Judged && Y.V > 1 && (Q.Out + Long - Y.B) / Y.V + (Real ? 1.2 : 3) < Come) continue;      // out of it before the learner is there
				return Block_::Taken;
			}
		}
		if (C && Real && C->Rest < 40)                                         // let somebody go who has been waiting for long to turn right
			for (const Car_& Y : Cars)
				if (Y.Rest > 40 && Y.Rest < 130)
					for (const Track::Gate& Q : Y.T.Gates)
					{
						if (Y.B > Q.In) continue;
						if (Q.J == G.J && Q.Line - Y.B < 2 && Meet(G.J, G.From, G.To, Q.From, Q.To) && (Q.Phase.empty() || Clock.Car(Q.Phase) == Lamp::Green)) return Block_::Priority;
						break;
					}
		if (Who >= 0 && Me.Is && Inside(G, W, C)) { if (Mine_) *Mine_ = true; return Block_::Taken; }
		// somebody who goes first is coming
		for (size_t I = 0; I < Cars.size(); ++I)
		{
			if ((int)I == Who) continue;
			const Car_& Y = Cars[I];
			for (const Track::Gate& Q : Y.T.Gates)
			{
				if (Q.J != G.J || Y.B > Q.In) continue;
				if (Y.Rest > 2.5 && !Judged) break;                            // it waits for something else
				if (Y.Rest > 6 && (Judged ? Y.Full : Q.Phase.empty() || Green(Q.Phase) > 4)) break;      // the learner can see that there is no room for it; else it may drive off at any moment
				if (!First(G.J, Q.From, Q.To, G.From, G.To) || !Meet(G.J, G.From, G.To, Q.From, Q.To)) break;
				if (!Q.Phase.empty()) { const Lamp L = Clock.Car(Q.Phase); if (L == Lamp::Red || (L == Lamp::Yellow && Q.Line - Y.B > Y.V * Y.V / 5)) break; }
				if (Takes(Q.In - Y.B, Y.V, 6) < Leave + Spare) return Block_::Priority;
				break;
			}
		}
		if (Who >= 0 && Me.Is && My.In != G.J && My.Rest < 2.5 && My.On >= 0)
		{
			double Far = 1e9; int From = 0;
			if (Real) { for (int A = 0; A < 4; ++A) { const Arm& Q = Map->Junctions[(size_t)G.J].Arms[A]; if (Q.Is && Q.On == My.On && Q.Way == My.Way && My.S < Q.Edge) { Far = Q.Edge - My.S; From = A; } } }
			else { const Block& Q = Map->Blocks[(size_t)G.J - Crossings()]; const Street& R = Map->Streets[(size_t)Q.On]; if (Q.On == My.On && My.Way != Q.Side) { Far = (My.Way > 0 ? Q.From : R.L - Q.To) - 12 - My.S; From = 1; if (Far < -30) Far = 1e9; } }
			if (Far < 40)
			{
				bool Goes = false;
				if (!Real) Goes = First(G.J, From, 0, G.From, G.To);
				else for (const int To : Turns(G.J, From)) Goes |= Meet(G.J, G.From, G.To, From, To) && (First(G.J, From, To, G.From, G.To) || (!First(G.J, G.From, G.To, From, To) && Takes(Far, std::abs(Me.V), 6) < Takes(G.In - B, V, 6)));      // neither goes first, both turn right: whoever is there first
				if (Real && C && C->Rest > 3 && Far < 9 && std::abs(Me.V) > 0.8) Goes = true;      // it stands, and the learner is already on its way
				bool Red = false;
				if (Real) for (const StopLine& L : Map->Lines) if (L.Is == StopLine::Kind::Signal && L.On == My.On && L.Way == My.Way && L.S > My.S - 1 && L.Place == Map->Junctions[(size_t)G.J].Id) Red = Clock.Car(L.Phase) != Lamp::Green;
				if (Goes && !Red && Takes(Far, std::abs(Me.V), 6) < Leave + Spare) { if (Mine_) *Mine_ = true; return Block_::Priority; }
			}
		}
		// room behind it
		if (Real)
		{
			double Last_ = G.Out;
			for (const Track::Cross& Z : G.Zebras) Last_ = std::max(Last_, Z.S + 1.6);
			if (Judged) for (const Car_& Y : Cars)                             // the learner sees that the car in front will have to stop there
				if (const double Stops = std::min(Y.Stops, Y.Line); (Y.V > 1.6 || Stops > 1) && Stops < 20) { const Point P = Spot(Y, Y.B + Stops - Long + 0.3); for (double S = G.In + 0.5; S < Last_ + Long + 2.2 + Space && S < W.End(); S += 1) if (std::hypot(P.first - W.At(S).first, P.second - W.At(S).second) < Wide / 2 + 0.4) return Block_::Room; }
			for (const Mover& M : Bodies(Who, C == nullptr))
			{
				if (M.Walks || M.V > 1.6 || std::hypot(M.X - W.At(Last_).first, M.Y - W.At(Last_).second) > 16) continue;
				for (double S = G.In + 0.5; S < Last_ + Long + 1.6 + Space && S < W.End(); S += 1) { const Point P = C ? Spot(*C, S) : W.At(S); if (Off(M, P.first, P.second) < Wide / 2 + 0.2) return M.Id == -1 && !M.Walks && Mine_ ? (*Mine_ = true, Block_::Room) : Block_::Room; }
			}
		}
		// people on the zebras under its way
		for (const Track::Cross& Z : G.Zebras)
			for (const Walker_& P : Walkers)
			{
				if (P.Zebra != Z.Zebra) continue;
				if (Z.S < B - 1) continue;
				if (P.Crosses) { if (Toward(P, Z) < 1.7) return Block_::People; }
				else if (P.Wants && Clock.Walk(Phase(Z.Zebra)) == 1) return Block_::People;
			}
		// the next crossing is so near that it would have to wait for it with its tail still in this one
		if (Real && Chain && !Judged)
			for (const Track::Gate& N : W.Gates)
				if (N.In > G.Out - 0.5 && N.J != G.J && N.J < (int)Crossings())
				{
					if (N.Line - Long - 0.5 < G.Out && !N.Held) { const Block_ Q = May(N, W, C, B, V, Clock, Who, false, Spare, nullptr, false); if (Q != Block_::None && Q != Block_::Sign) return Block_::Room; }
					break;
				}
		return Block_::None;
	}
	// Is the learner inside this gate in the way of that car?
	bool Inside(const Track::Gate& G, const Track& W, const Car_* C) const
	{
		if (G.J >= (int)Crossings())
		{
			const Block& Q = Map->Blocks[(size_t)G.J - Crossings()];
			if (My.On != Q.On) return false;
			const double S = My.Way > 0 ? My.S : Map->Streets[(size_t)Q.On].L - My.S, Low = My.Way > 0 ? S - Long : S;      // in the street's own direction
			if (Low + Long < Q.From - 9 || Low > Q.To + 9) return false;
			const int From = My.Way == Q.Side ? 0 : 1;
			return From != G.From && (From == 1 || My.D - Wide / 2 < 0.25);
		}
		if (My.In != G.J) return false;
		if (std::abs(Me.V) > 0.4) for (const int To : Turns(G.J, My.From)) if (Meet(G.J, G.From, G.To, My.From, To)) { if (!Past(G, W, C)) return true; }
		const Mover M = Mine();
		for (double S = std::max(G.In - 1, W.First); S < G.Out + 1; S += 0.7) { const Point P = C ? Spot(*C, S) : W.At(S); if (Off(M, P.first, P.second) < Wide / 2 + 0.3 || Bare(W, C, S, M) < 0.15) return true; }
		return false;
	}
	// It has already crossed that car's way: everything of it is on the other side and moves away.
	bool Past(const Track::Gate& G, const Track& W, const Car_* C) const
	{
		const Mover M = Mine();
		double Now_ = 1e9, Soon = 1e9;
		Mover N = M; N.X += Me.V * 0.6 * std::cos(Me.Yaw); N.Y += Me.V * 0.6 * std::sin(Me.Yaw);
		for (double S = std::max(G.In - 1, W.First); S < G.Out + 1; S += 0.7) { const Point P = C ? Spot(*C, S) : W.At(S); Now_ = std::min(Now_, Off(M, P.first, P.second)); Soon = std::min(Soon, Off(N, P.first, P.second)); }
		return Now_ > Wide / 2 + 0.5 && Soon > Now_ + (Now_ > Wide / 2 + 1.2 ? -0.05 : 0.05);
	}
	std::vector<Mover> Bodies(int But, bool Own) const { std::vector<Mover> O; for (size_t I = 0; I < Cars.size(); ++I) if ((int)I != But) O.push_back(Body(I)); if (Me.Is && !Own) O.push_back(Mine()); for (size_t I = 0; I < Walkers.size(); ++I) { O.push_back(Person(I)); O.back().Id += 1000; } return O; }

	// The nearest body on the way ahead.
	Front_ Ahead(const Track& W, const Car_* C, double B, double Far, int Who) const
	{
		Front_ F;
		const Point Here = C ? Spot(*C, B) : W.At(B);
		std::vector<Mover> Near;
		for (const Mover& M : Bodies(Who, C == nullptr)) if (std::hypot(M.X - Here.first, M.Y - Here.second) < Far + 6) Near.push_back(M);
		if (Near.empty()) return F;
		for (double S = B; S < std::min(B + Far, W.End()); S += 0.5)
		{
			const Point P = C ? Spot(*C, S) : W.At(S);
			for (const Mover& M : Near)
			{
				const double A = W.Heading(S);
				const bool Shy = M.Id == -1 && !M.Walks && C && std::cos(M.Yaw - A) > 0.7;      // nobody squeezes past a learner
				if (Off(M, P.first, P.second) > Wide / 2 + (M.Walks ? 0.75 : Shy ? 0.45 : 0.25))
				{
					if (M.Walks || M.V > 0.3 || std::abs(Wrap(A - W.Heading(S - Reach))) < 0.1) continue;
					if (Bare(W, C, S, M) > (Shy ? 0.4 : 0.12)) continue;
				}
				if (S < B + 0.6 && std::cos(M.Yaw - A) < -0.5 && !M.Walks) continue;      // it is just passing
				double At = S;
				if (M.Walks && S > B) { double Lo = S - 0.5; for (int I = 0; I < 4; ++I) { const double Q = (Lo + At) / 2; const Point K = C ? Spot(*C, Q) : W.At(Q); if (Off(M, K.first, K.second) > Wide / 2 + 0.75) Lo = Q; else At = Q; } }      // not in steps: it would brake in jerks
				return {At - B, M.Walks ? 0 : std::max(0.0, M.V * std::cos(M.Yaw - A)), M.Id, !M.Walks && M.V > 0.5 && std::cos(M.Yaw - A) < 0.6};      // Over: it only drives across
			}
		}
		return F;
	}
	// Somebody drives up from behind and will be next to the learner within so many seconds.
	bool Coming(double Seconds) const
	{
		const Mover M = Mine();
		for (const Car_& C : Cars)
		{
			if (C.Rest > 1.2) continue;
			if (std::hypot(Spot(C, C.B).first - Me.X, Spot(C, C.B).second - Me.Y) > 60) continue;
			for (double S = C.B - Long; S < C.B + std::max(C.V, 3.0) * Seconds + 4; S += 1) { const Point P = Spot(C, S); if (Off(M, P.first, P.second) < 2.4 && std::cos(C.T.Heading(S) - Me.Yaw) > 0.5) return true; }
		}
		return false;
	}
	// Is it right for the learner to wait here? For every way it could go.
	bool Waits(const Signals& Clock) const
	{
		if (My.On < 0) return false;
		const Street& R = Map->Streets[(size_t)My.On];
		for (size_t J = 0; J < Crossings(); ++J)
			for (int A = 0; A < 4; ++A)
			{
				const Arm& Q = Map->Junctions[J].Arms[A];
				if (!Q.Is || Q.On != My.On || Q.Way != My.Way || Q.Edge - My.S > 10 || Q.Edge - My.S < -7) continue;
				std::vector<int> To;
				if (const int Side = Me.Lamp ? Me.Lamp : Me.Next) { for (const int B : {(A + (Side > 0 ? 3 : 1)) % 4, (A + 2) % 4}) if (Map->Junctions[J].Arms[B].Is) To.push_back(B); }      // the lamp may also be for the next one
				if (To.empty()) for (int B = 0; B < 4; ++B) if (B != A && Map->Junctions[J].Arms[B].Is) To.push_back(B);
				for (const int B : To)
				{
					Track W; Car_ None;
					const Outline& O = Through((int)J, A, B);
					if (O.size() < 4) continue;
					// the usual way from the bumper on: straight to the crossing and through it
					const Point P = On({My.On, My.Way}, My.S, Lane(R.Side(My.Way)));
					Outline All_ = {P}; if (Q.Edge - My.S > 1.6) All_.insert(All_.end(), O.begin(), O.end()); else All_ = O;
					const Arm& Z = Map->Junctions[J].Arms[B];
					if (Z.On >= 0)                                                     // and on along its lane
					{
						const Node N = {Z.On, -Z.Way}; const Street& V = Map->Streets[(size_t)Z.On]; const double L = V.Along(All_.back().first, All_.back().second, N.Way);
						for (const double S : {6.0, 17.0}) All_.push_back(On(N, L + S, Lane(V.Side(N.Way))));
					}
					else { const Point E = All_.back(), D = All_[All_.size() - 2]; const double L = std::hypot(E.first - D.first, E.second - D.second); All_.push_back({E.first + (E.first - D.first) / L * 17, E.second + (E.second - D.second) / L * 17}); }
					Escort K; K.Take(*this, All_);
					for (Track::Gate& G : K.T.Gates) if (G.J == (int)J) { const Block_ S = May(G, K.T, nullptr, 0, std::abs(Me.V), Clock, -1, true, std::abs(Me.V) < 0.3 ? 5.2 : 2.5, nullptr, true, 3); if (S != Block_::None) return true; }      // in doubt it is right to wait
				}
			}
		for (size_t I = 0; I < Map->Blocks.size(); ++I)                       // something in its way, and somebody comes from the other side
		{
			const Block& Q = Map->Blocks[I];
			if (Q.On != My.On || Q.Side != My.Way || Edge_[I] - Wide + Lane(R.Side(-Q.Side)) > 1.0) continue;
			const double A = My.Way > 0 ? Q.From : R.L - Q.To;
			if (A - My.S > 26 || A - My.S < 1) continue;
			for (const Car_& C : Cars) for (const Track::Gate& G : C.T.Gates) if (G.J == (int)(Crossings() + I) && G.From == 1 && C.B - Long < G.Out && (G.In - C.B) / std::max(C.V, 3.0) < 9) return true;
		}
		return false;
	}

	// ---- driving
	void Drive(size_t I, const Signals& Clock, double Dt)
	{
		Car_& C = Cars[I];
		if (T < C.After) return;
		if (C.Holds) { C.V = C.A = 0; C.Rest = 1; return; }
		if (C.T.P.size() < 5) { Place(C, I); return; }
		if (C.T.End() - C.B < 100) { while (C.T.End() - C.B < 110) Extend(C); Scan(C.T); Quiet(C); }
		C.T.Drop(C.B - 30);
		// how fast the way allows
		double Top = 99;
		for (double S = std::max(C.B - Reach, C.T.First); S < C.B + C.V * C.V / 2.4 + 3; S += Track::Step)
		{
			const double Cap = C.T.Cap[std::min(C.T.Cap.size() - 1, (size_t)((S - C.T.First) / Track::Step))];
			Top = std::min(Top, std::sqrt(Cap * Cap + 2.2 * std::max(0.0, S - C.B)));
		}
		if (C.Dodges && C.Most <= 0 && C.B < C.To) Top = std::min(Top, std::sqrt(3.4 * 3.4 + 2.2 * std::max(0.0, C.From - 6 - C.B)));
		const double Open = std::max(1.3 * (1 - std::pow(C.V / Top, 4)), -2.4);      // with nobody in the way
		double A = Open;
		if (C.Lets) A = std::min(A, -2.4);
		// whoever is in front
		Front_ F = Ahead(C.T, &C, C.B, C.V * C.V / 2.6 + 13, (int)I);
		const auto Follow = [&](double Gap, double V, double Stand, double Time) { const double S = Stand + std::max(0.0, C.V * Time + C.V * (C.V - V) / 3.06), Q = S / std::max(Gap, 0.05); return Open - 1.3 * Q * Q; };
		C.Cause.clear();
		if (F.Gap < 1e8) C.Cause = "front " + std::to_string(F.Who) + " " + std::to_string(F.Gap).substr(0, 4);
		if (F.Gap < 1e8 && F.Who >= 1000) A = std::min(A, Follow(F.Gap + 0.25, F.V, 0.45, 0.5));      // like in front of a line: that is where it stands for them
		else if (F.Gap < 1e8) A = std::min(A, Follow(F.Gap, F.V, F.Who == -1 && Broken() ? 8.0 : F.Over ? 0.5 : 2.0, F.Over ? 0.5 : 1.1));
		C.Stops = F.Gap > 1e8 || F.Who < 0 || F.Who >= 1000 ? F.V < 1 && F.Gap < 1e8 ? F.Gap - 2 : 1e9 : std::max(0.0, F.Gap - 2 + Cars[(size_t)F.Who].Stops);
		Felt(C, I, F);
		// somebody else drives round something and needs this lane
		bool Yields = false;
		for (size_t J = 0; J < Cars.size(); ++J)
		{
			const Car_& Y = Cars[J];
			if (J == I || !Y.Dodges || Y.B < Y.From - 1 || Y.B - Long > Y.To) continue;
			if (C.Rest > 12 && Y.Rest > 6) C.Frees = T + 9;                   // both stand: whoever finds room goes
			if (T < C.Frees) { if (C.V > 1) C.Frees = std::max(C.Frees, T + 1); continue; }      // once under way it does not stop in the middle of it
			double At = 1e9;
			for (double S = std::ceil(C.B); S < C.B + 26 && At > 1e8; S += 1) if (Clash(C, S, Y, Y.B - Long, 2.15)) At = S;      // whole metres: the place must not move with the car
			if (At < 1e8) { A = std::min(A, Follow(At - C.B - 2.5, 0, 0.5, 0.6)); Yields = true; }
		}
		// crossings and narrow places
		int Seen_ = 0;
		C.Full = false; C.Line = 1e9;
		for (Track::Gate& G : C.T.Gates)
		{
			if (C.B - Long > G.Out + 0.3) { G.Held = false; continue; }
			if (G.Held && Yields && C.Rest > 1.5 && C.B < G.In - 0.1) G.Held = false;      // whoever it lets pass must also get through here
			if (C.B > G.Line + 0.5 && (G.Held || C.B > G.In)) { G.Held = true; continue; }
			const double Far = G.Line - C.B;
			if (Far > 32 || ++Seen_ > 2) break;
			if (Far > 0 && Far < 20 && G.J < (int)Crossings() && !Map->Junctions[(size_t)G.J].Tight && C.V < 4.5) C.Line = std::min(C.Line, Far);      // where it may have to stop
			if (G.Sign && C.V < 0.05 && Far < 1.6 && C.Rest > 0.9) G.Stood = true;
			if (!G.Phase.empty() && Far > 0 && Far < 20 && Left(Clock, G.Phase) < Takes(Far, C.V, 4)) C.Stops = std::min(C.Stops, Far);      // the lamp will change before it is there
			if (G.Held)                                                        // the lamp may still change, and somebody may have got in between
			{
				if (!G.Phase.empty() && Clock.Car(G.Phase) != Lamp::Green && Far > C.V * C.V / 4) G.Held = false;
				else if (C.Rest > 1.5 && (F.Gap < Far + 1 || Yields)) G.Held = false;
				else continue;
			}
			bool Learner_ = false;
			Block_ Why = (F.Gap < Far && F.V < 2.5) || Yields ? Block_::Room : May(G, C.T, &C, C.B, C.V, Clock, (int)I, false, 1.2, &Learner_);
			if (Far > 24 && Why == Block_::None && Seen_ > 1) Why = Block_::Room;      // not that early
			if (Why == Block_::None) { G.Held = true; continue; }
			C.Stops = std::min(C.Stops, Far); C.Full = Why == Block_::Room;
			const double Need = Pause(G, C.V, Far, C.V * C.V / (2 * std::max(Far, 0.1)));
			C.Cause += " gate " + std::to_string(G.J) + ":" + std::to_string(G.From) + std::to_string(G.To) + " in " + std::to_string(Far).substr(0, 4) + " why " + std::to_string((int)Why);
			if (Learner_ && Why == Block_::Taken && C.V > 1 && (G.J >= (int)Crossings() ? G.From == 1 : Mine_First(G)))      // it goes first and counts on it
			{
				if (Need > 0.9) { A = std::min(A, -Need * 1.08); if (C.V > 2.2 && Sure(G)) Bothers.push_back({(int)I, G.J < (int)Crossings() ? Bother::Why::Crossing : Bother::Why::Oncoming, Need}); }
			}
			else A = std::min(A, Follow(Far + 0.25, 0, 0.45, 0.5));
			break;
		}
		Dodge(C, I, F, Dt);
		if (C.V < 0.3 && Crosses(C)) A = std::min(A, -1.0);                   // it stands, and the learner is just driving across: after that
		// and off
		A = std::clamp(A, -7.0, 1.3);
		const double Jerk = (A < C.A ? 9 : 4) * Dt;
		C.A = A < -3 ? A : std::clamp(A, C.A - Jerk, C.A + Jerk);
		// too near to what it wants to go round: back a little, whoever is last begins
		C.Backs = C.V < 0.03 && C.Rest > (C.Backs ? 0 : 5) && ((F.Who == -1 && Broken() && F.Gap < 7.5) || (F.Who >= 0 && F.Who < 1000 && Cars[(size_t)F.Who].Backs && F.Gap < 3));
		if (C.Backs)
		{
			C.A = C.V = 0; C.Rest += Dt; C.Rest = std::min(C.Rest, 40.0);
			const Point P = Spot(C, C.B - Long - 1.6);
			bool Clear_ = C.B - Long - 2 > C.T.First + 4;
			for (const Mover& M : Bodies((int)I, false)) Clear_ &= Off(M, P.first, P.second) > Wide / 2 + 0.3;
			if (Clear_) { C.B -= 0.7 * Dt; C.Rolled -= 0.7 * Dt; }
			return;
		}
		const double V = std::max(0.0, C.V + C.A * Dt);
		C.B += (C.V + V) / 2 * Dt; C.Rolled += (C.V + V) / 2 * Dt; C.V = V < 0.02 && C.A <= 0 ? 0 : V;
		C.Rest = C.V < 0.03 ? C.Rest + Dt : 0;
		const double Bend = Wrap(C.T.Heading(C.B - Reach + 0.6) - C.T.Heading(C.B - Reach - 0.6)) / 1.2;
		C.Steer += (std::atan(2.6 * Bend) - C.Steer) * std::min(1.0, 5 * Dt);
		// lamps
		C.Lamp = 0;
		for (const Track::Gate& G : C.T.Gates) if (G.J < (int)Crossings() && Way(G.From, G.To) && C.B > G.In - 30 && C.B < G.Out + 1.5) { C.Lamp = Way(G.From, G.To) == 1 ? 1 : -1; break; }
		for (const Track::Gate& G : C.T.Gates) if (G.J >= (int)Crossings() && G.From == 0 && C.B > G.In - 18 && C.B < G.Out + 1) C.Lamp = C.B < G.Out - 14 ? -1 : 1;
		if (C.Dodges && C.B > C.From - 14 && C.B < C.To + 1) C.Lamp = C.B < C.To - 8 ? -1 : 1;
		// the last way out: somewhere else, when nobody looks
		if (C.Rest > Patience && (!Me.Is || std::hypot(C.T.At(C.B).first - Me.X, C.T.At(C.B).second - Me.Y) > 45)) { ++Moves; Place(C, I); }
	}
	// It goes first and the learner is in the crossing: for at least one of the ways the learner could be taking.
	bool Mine_First(const Track::Gate& G) const { if (My.From < 0) return false; for (const int To : Turns(G.J, My.From)) if (First(G.J, G.From, G.To, My.From, To)) return true; return false; }

	// The same for the way the learner really takes: while it still drives straight, only if that holds for every way. The lamp may be on for what comes behind the crossing.
	bool Sure(const Track::Gate& G) const
	{
		if (G.J >= (int)Crossings()) return true;
		if (My.From < 0 || My.In != G.J) return false;
		const double Off_ = Veers(My.From);
		for (int To = 0; To < 4; ++To)
		{
			if (To == My.From || !Map->Junctions[(size_t)G.J].Arms[To].Is) continue;
			const int W = Way(My.From, To);
			if (Off_ > 0.2 ? W != 1 : Off_ < -0.2 ? W != 3 : false) continue;
			if (!First(G.J, G.From, G.To, My.From, To) || !Meet(G.J, G.From, G.To, My.From, To)) return false;
		}
		return true;
	}

	// How hard it has to brake at least, so that the learner is out of the crossing when it comes there.
	double Pause(const Track::Gate& G, double V, double Far, double Stop) const
	{
		if (G.J >= (int)Crossings() || My.In != G.J || My.From < 0 || std::abs(Me.V) < 0.5) return Stop;
		double Left = 0;
		for (const int To : Turns(G.J, My.From))
		{
			const Outline& O = Through(G.J, My.From, To);
			size_t At = 0; double Best = 1e9, L = 0;
			for (size_t I = 0; I < O.size(); ++I) if (const double D = std::hypot(O[I].first - Me.X, O[I].second - Me.Y); D < Best) { Best = D; At = I; }
			for (size_t I = At + 1; I < O.size(); ++I) L += std::hypot(O[I].first - O[I - 1].first, O[I].second - O[I - 1].second);
			Left = std::max(Left, L);
		}
		const double Time = (Left + Long / 2 - 1) / std::max(std::abs(Me.V), 1.5);
		return std::min(Stop, std::max(0.0, 2 * (V * Time - Far) / (Time * Time)));
	}

	// The learner has come into its lane: how hard does it have to brake for that?
	void Felt(Car_& C, size_t I, const Front_& F)
	{
		if (F.Who != -1 || F.Gap > 40) { C.Ahead = false; return; }
		const double S = C.B + F.Gap, Diff = Wrap(Me.Yaw - C.T.Heading(S));
		if (!C.Ahead)                                                          // new in front of it: driven up to it, or has it moved in from the side?
		{
			C.Ahead = true; C.Known = T;
			const bool Side_ = F.Gap < C.V * C.V / 2.6 + 9 && std::abs(Me.V) > 0.3;
			C.Pushed = Side_ ? 1 : 0;
			C.Why = std::cos(Diff) < -0.3 && (My.In < 0 || Map->Junctions[(size_t)My.In].Tight) ? Bother::Why::Oncoming : My.In >= 0 || std::abs(Diff) > 0.5 ? Bother::Why::Crossing : Bother::Why::Behind;
			if (C.Why == Bother::Why::Oncoming) C.Pushed = My.D > 0.6 || Me.V < 0.3 ? 0 : 1;      // not when the learner is where it belongs
			if (C.Why == Bother::Why::Crossing && My.In >= 0) { C.Pushed = 0; for (const Track::Gate& G : C.T.Gates) if (G.J == My.In && Mine_First(G)) C.Pushed = Side_; }
		}
		if (C.Pushed <= 0 || T - C.Known > 3) return;
		const double V = F.V; double Need = C.V > V ? (C.V - V) * (C.V - V) / (2 * std::max(F.Gap - 1.5, 0.3)) : 0;
		if (C.Why == Bother::Why::Crossing && My.In >= 0) for (const Track::Gate& G : C.T.Gates) if (G.J == My.In) Need = !Sure(G) ? 0 : Pause(G, C.V, std::max(F.Gap - 1.5, 0.3), Need);
		if (Need > 0.3 && C.V > (C.Why == Bother::Why::Crossing ? 2.2 : 1.5)) Bothers.push_back({(int)I, C.Why, Need});
	}

	// The learner stands in the middle of a street, and not because of a line.
	bool Broken() const
	{
		if (!Me.Is || My.Rest < 1.5 || My.On < 0 || (My.In >= 0 && !Map->Junctions[(size_t)My.In].Tight)) return false;
		for (const StopLine& L : Map->Lines) if (L.On == My.On && L.Way == My.Way && L.S > My.S - 1 && L.S - My.S < 14) return false;
		if (My.Rest < 60) for (const Junction& K : Map->Junctions) if (!K.Tight) for (const Arm& Q : K.Arms) if (Q.Is && Q.On == My.On && Q.Way == My.Way && Q.Edge > My.S - 1 && Q.Edge - My.S < 14) return false;      // it waits at the crossing
		if (My.Rest < 60) for (size_t I = 0; I < Cars.size(); ++I)             // or in the queue behind somebody
		{
			const Mover M = Body(I); const double Dx = M.X - Me.X, Dy = M.Y - Me.Y, A = Dx * std::cos(Me.Yaw) + Dy * std::sin(Me.Yaw);
			if (A > 0 && A < Long + 11 && std::abs(Dy * std::cos(Me.Yaw) - Dx * std::sin(Me.Yaw)) < 1.6) return false;
		}
		return true;
	}
	// Does the learner, as it is steering now, drive over the next metres of this car's way?
	bool Crosses(const Car_& C) const
	{
		if (!Me.Is || Me.V < 0.4) return false;
		Mover M = Mine();
		const Point P = Spot(C, C.B);
		if (std::hypot(M.X - P.first, M.Y - P.second) > 14 || std::cos(M.Yaw - C.T.Heading(C.B)) > 0.7) return false;      // one behind the other
		for (double Time = 0; Time < 2.2; Time += 0.2)
		{
			for (double S = C.B + 0.3; S < C.B + 5; S += 0.6) { const Point Q = Spot(C, S); if (Off(M, Q.first, Q.second) < Wide / 2 + 0.3) return true; }
			M.Yaw += Me.V * std::tan(Me.Steer) / 2.64 * 0.2; M.X += Me.V * std::cos(M.Yaw) * 0.2; M.Y += Me.V * std::sin(M.Yaw) * 0.2;
		}
		return false;
	}
	// Where the middle of the bumper really is: the axle keeps to the way, and the front goes where the car points.
	static Point Nose(const Car_& C, double S)
	{
		const Point P = Spot(C, S - Reach), A = Spot(C, S - Reach - 0.4), B = Spot(C, S - Reach + 0.4); const double Dx = B.first - A.first, Dy = B.second - A.second, L = std::max(std::hypot(Dx, Dy), 0.01);
		return {P.first + Reach * Dx / L, P.second + Reach * Dy / L};
	}
	// Is there no room for this car, with its bumper at S, beside the other one, which goes round something, wherever that one is from From on?
	bool Clash(const Car_& C, double S, const Car_& Y, double From, double Least) const
	{
		const Point P = Nose(C, S); const double H = C.T.Heading(S);
		if (const Point M = Spot(Y, (From + Y.To) / 2); std::hypot(P.first - M.first, P.second - M.second) > (Y.To + Reach - From) / 2 + 6) return false;
		for (const bool Front : {true, false})                                 // the trace of its nose, and of its back axle
		{
			Point A = Front ? Nose(Y, From) : Spot(Y, From);
			for (double Q = From; Q < Y.To + (Front ? Reach : 0); Q += 1.5)
			{
				const Point B = Front ? Nose(Y, Q + 1.5) : Spot(Y, Q + 1.5); const double Dx = B.first - A.first, Dy = B.second - A.second, L = std::hypot(Dx, Dy);
				if (L > 0.1 && L < 4 && std::hypot(P.first - A.first, P.second - A.second) < 6)
				{
					const double Way_ = Y.T.Heading(Q), U = std::clamp(((P.first - A.first) * Dx + (P.second - A.second) * Dy) / (L * L), 0.0, 1.0);
					if (std::cos(Way_ - H) < -0.3 && std::hypot(P.first - A.first - U * Dx, P.second - A.second - U * Dy) < Least + (Front ? 0 : (Long - Reach) * std::abs(std::sin(std::atan2(Dy, Dx) - Way_)))) return true;
				}
				A = B;
			}
		}
		return false;
	}
	// Does nobody come towards it while it goes round, if it starts now?
	bool Room(const Car_& C, size_t I) const
	{
		const double For = Takes(C.To - C.B + Long, C.V, 3.4) + 2.5;
		for (size_t J = 0; J < Cars.size(); ++J)
		{
			const Car_& Y = Cars[J];
			if (J != I) for (double S = Y.B - Long; S < Y.B + std::max(Y.V, 3.5) * For + 3 && S < Y.T.End(); S += 1.5) if (Clash(Y, S, C, C.From, 2.3)) return false;
		}
		return true;
	}
	// Round the learner's car when it stands there for long, or stands at the side.
	void Dodge(Car_& C, size_t I, const Front_& F, double Dt)
	{
		if (C.Dodges)
		{
			if (C.B - Long > C.To) C.Dodges = false;
			else if (C.B < C.From - 1 && (C.Think += Dt) > 0.3) { C.Think = 0; if (!Room(C, I)) C.Dodges = false; }      // somebody has come since: later then
			else if (std::abs(Me.V) > 0.3 && C.B < C.From - 1) C.Dodges = false;      // it drives off, and nothing has been begun
			else
			{
				const Point P = Spot(C, C.B); const double H = C.T.Heading(C.B), Way_ = (Me.X - P.first) * std::cos(H) + (Me.Y - P.second) * std::sin(H);      // its middle, ahead of the bumper
				const bool Goes = Me.V > 0.4 && std::cos(H - Me.Yaw) > 0.7; const double Rear = C.B - Reach;
				if (Goes && Way_ > Long / 2 + 3) { if (Rear < C.From) C.Dodges = false; else C.To = std::min(C.To, C.B + 7.5); C.Lets = false; }      // in again behind it
				else if (C.Lets && My.Rest > 2) C.Lets = false;
				else if (Goes && Way_ > -1.5 * Long - 2 && C.To - Rear > 2.5)      // beside it: stays out as long as that, and lets it go first
				{
					if (C.To - Rear < 8) C.To += 2 * C.V * Dt;
					if (Way_ > -Long / 2 - 1 || Me.V > C.V + 0.2) C.Lets = true;
				}
			}
			return;
		}
		if ((C.Think += Dt) < 0.4) return;
		C.Think = 0;
		if (!Me.Is || My.Rest < 1.5 || My.On < 0) return;
		const Mover M = Mine();
		double A = 0, Z = 0; bool Any = false;
		for (double S = C.B; S < C.B + 40; S += 0.5) { const Point P = C.T.At(S); if (Off(M, P.first, P.second) < Wide / 2 + 0.5) { if (!Any) A = S; Any = true; Z = S; } else if (Any) break; }
		if (!Any || std::cos(C.T.Heading((A + Z) / 2) - Me.Yaw) < 0.8 || std::abs(Wrap(C.T.Heading(A) - C.T.Heading(Z))) > 0.1) return;
		const Street& R = Map->Streets[(size_t)My.On];
		double Now_ = -9; for (double S = A; S <= Z; S += 0.5) Now_ = std::max(Now_, R.Left(C.T.At(S).first, C.T.At(S).second, My.Way));
		const double Right = My.D - std::abs(std::sin(My.H)) * Long / 2 - std::abs(std::cos(My.H)) * Wide / 2, Swing = std::abs(Wrap(C.T.Heading(A - 4.5) - C.T.Heading(A))) > 0.1 ? 0.6 : 0, D = Right - 0.9 - Swing - Wide / 2, Need = D - Now_;      // more when it comes round a corner: its front swings out
		if (Need >= -0.05 || D < -(R.Side(-My.Way) - Wide / 2 - 0.4)) return;
		const bool AtSide = Now_ - D - Swing < 1.6;
		if (!AtSide && (!Broken() || C.Rest < 6)) return;
		if (F.Gap < 1e8 && F.Who != -1 && F.Who < 1000) return;                // one after the other
		Car_ Q = C;
		Q.Dodges = true; Q.Lets = false; Q.From = A - 9.5; Q.To = Z + Reach + Long + 5; Q.Shift = Need;
		if (Q.From < C.B - Reach - 0.5) { if (C.V > 0.3) return; Q.From = C.B - Reach - 0.2; if (A - C.B < 4.5) Q.From -= 1.5; }
		if (Room(Q, I)) C = Q;
	}

	// ---- people: about the four corners of the crossing with the signals
	// 0 north-east, 1 north-west, 2 south-west, 3 south-east.
	Point Nook(int K, double Out = 0) const
	{
		double X0 = 1e9, X1 = -1e9, Y0 = 1e9, Y1 = -1e9;
		for (const Solid& Z : Map->Zebras) { X0 = std::min(X0, Z.X); X1 = std::max(X1, Z.X); Y0 = std::min(Y0, Z.Y); Y1 = std::max(Y1, Z.Y); }
		return {(K == 0 || K == 3 ? X1 + Out : X0 - Out), (K < 2 ? Y1 + Out : Y0 - Out)};
	}
	void Walk(size_t I, const Signals& Clock, double Dt)
	{
		Walker_& W = Walkers[I];
		const auto Go = [&](const Point& To, double V)                         // true when it is there
		{
			const double Dx = To.first - W.X, Dy = To.second - W.Y, L = std::hypot(Dx, Dy);
			if (L < 0.05) { W.V = 0; return true; }
			const double Turn = Wrap(std::atan2(Dy, Dx) - W.Yaw);
			W.Yaw += std::clamp(Turn, -5 * Dt, 5 * Dt);
			W.V = std::abs(Turn) > 0.9 ? 0 : V;
			for (const Mover& M : Bodies(-9, false)) if (!M.Walks && Off(M, W.X + 0.7 * Dx / L, W.Y + 0.7 * Dy / L) < 0.4) W.V = 0;      // a car is in the way
			const double S = std::min(L, W.V * Dt);
			W.X += Dx / L * S; W.Y += Dy / L * S; W.Rolled += S;
			return false;
		};
		if (!W.Way.empty())
		{
			if (!Go(W.Way.front(), 1.25)) return;
			W.Way.erase(W.Way.begin());
			if (W.Crosses) { W.Crosses = false; W.Zebra = -1; W.Rest = -3 - 14 * Chance_(); }      // over; now to the corner, and a while there
			return;
		}
		W.V = 0;
		if ((W.Rest += Dt) < 0) return;
		if (W.Zebra < 0)                                                       // where to next?
		{
			const Point H = Nook(W.Corner);
			std::vector<int> Z;
			for (size_t K = 0; K < Map->Zebras.size(); ++K) { const Solid& Q = Map->Zebras[K]; const bool Flat = std::abs(std::cos(Q.Yaw)) > 0.7; if (Flat ? std::abs(Q.Y - H.second) < 1 : std::abs(Q.X - H.first) < 1) Z.push_back((int)K); }
			if (Z.empty()) return;
			W.Zebra = Z[(size_t)(Chance_() * (double)Z.size()) % Z.size()];
			const auto [A, B] = Ends(W.Zebra);
			W.Forth = std::hypot(A.first - H.first, A.second - H.second) < std::hypot(B.first - H.first, B.second - H.second);
			W.Way = {H, W.Forth ? A : B}; W.Wants = false;
			return;
		}
		// at its edge
		const auto [A, B] = Ends(W.Zebra);
		const Point To = W.Forth ? B : A;
		W.Yaw += std::clamp(Wrap(std::atan2(To.second - W.Y, To.first - W.X) - W.Yaw), -4 * Dt, 4 * Dt);
		W.Wants = true;
		if (Clock.Walk(Phase(W.Zebra)) != 1) { W.Rest = -0.4 - 0.9 * Chance_(); return; }
		// not in front of a car that is already on its way, nor of a learner who does not stop
		for (const Car_& C : Cars) for (const Track::Gate& G : C.T.Gates) if (G.Held || C.B > G.In) for (const Track::Cross& Z : G.Zebras) if (Z.Zebra == W.Zebra && C.B - Long < Z.S + 0.6) return;
		const Solid& Q = Map->Zebras[(size_t)W.Zebra];
		if (Me.Is)
		{
			const double Fx = Me.X + std::cos(Me.Yaw) * Long / 2, Fy = Me.Y + std::sin(Me.Yaw) * Long / 2;
			if (Q.Gap(Me.X, Me.Y, Me.Yaw, Long / 2, Wide / 2) < 0.4) return;
			const double Run = Me.V * (My.In >= 0 ? 1.9 : 1);                  // somebody who is in the crossing already comes for sure
			if (std::abs(Me.V) > 1.2 && Q.Gap(Fx + std::cos(Me.Yaw) * Run, Fy + std::sin(Me.Yaw) * Run, Me.Yaw, Run, Wide / 2) < 0.2) return;
		}
		W.Crosses = true; W.Wants = false; W.Corner = Other(W.Corner, W.Zebra); W.Way = {To, Nook(W.Corner, 0.6 * (double)I)};
	}
	int Other(int K, int Zebra) const { const bool Flat = std::abs(std::cos(Map->Zebras[(size_t)Zebra].Yaw)) > 0.7; return Flat ? (K == 0 ? 1 : K == 1 ? 0 : K == 2 ? 3 : 2) : (K == 0 ? 3 : K == 3 ? 0 : K == 1 ? 2 : 1); }
	std::pair<Point, Point> Ends(int Zebra) const { const Solid& Z = Map->Zebras[(size_t)Zebra]; const double H = Z.L / 2 + 1.05, C = std::cos(Z.Yaw), S = std::sin(Z.Yaw); return {{Z.X - H * C, Z.Y - H * S}, {Z.X + H * C, Z.Y + H * S}}; }
};
}
