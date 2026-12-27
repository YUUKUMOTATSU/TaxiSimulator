// The others on the course, for hours: nobody gets stuck, nobody touches anybody, the rules are kept. Build and run: g++ -std=c++20 -O2 -o fleet_test fleet_test.cpp && ./fleet_test
#include <chrono>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Fleet.h"

static int Failed = 0;
static void Check(bool Ok, const std::string& What) { std::printf("%s %s\n", Ok ? "ok  " : "FAIL", What.c_str()); Failed += !Ok; }
template <class... A> static std::string Say(const char* F, A... V) { char Q[500]; std::snprintf(Q, sizeof Q, F, V...); return Q; }

struct Yard2                                    // the course with everybody on it
{
	Course Y = Yard_; Places Map; Roads Net; Fleet F; std::string Error;
	Yard2(int Cars, int People, unsigned Seed)
	{
		Json All;
		Map.Read(CourseText, Y, Error);
		Json::Parse(CourseText, All, Error);
		Net.Hills = Y.Ramps;
		Net.Read(All["judge"]["links"], Map, Error);
		F.Open(Map, Net, Y, Cars, People, Seed);
	}
};

struct Tally_ { double Metres = 0, Longest = 0, Least = 1e9, Kerb = 1e9, Hard = 0, Bent = 0; std::string Where, Kink; int Touches = 0, Reds = 0, Signs = 0, Crossed = 0, Passed = 0; std::string First; };

// So many seconds with a learner who stands somewhere, or nobody.
static double TraceFrom = 1e9, TraceTo = 0;
static Tally_ Run(Yard2& W, const Learner& Me, double Seconds, bool Kerbs)
{
	Tally_ R;
	const double Dt = 0.05;
	std::vector<double> Was(W.F.Cars.size(), 0), Before(W.F.Cars.size(), 0);
	std::vector<bool> On(W.F.Walkers.size(), false);
	std::vector<char> Behind(W.F.Cars.size(), 0);
	std::vector<Mover> Then;                                                  // a metre ago
	int N = 0;
	for (double T = 0; T < Seconds; T += Dt, ++N)
	{
		std::vector<Fleet::Car_> Old = N % 1 ? std::vector<Fleet::Car_>() : W.F.Cars;
		W.F.Step(Me, W.Y.Clock, Dt); W.Y.Clock.Step(Dt);
		const std::vector<Mover> All = W.F.All();
		if (T > TraceFrom && T < TraceTo && N % 5 == 0) for (size_t I = 0; I < All.size(); ++I) std::printf("%6.2f %s%d (%.1f, %.1f) %.0f deg %.1f m/s  %s  a %.1f rest %.0f%s%s\n", T, All[I].Walks ? "p" : "c", (int)I, All[I].X, All[I].Y, All[I].Yaw * 57.3, All[I].V, All[I].Walks ? "" : W.F.Cars[I].Cause.c_str(), All[I].Walks ? 0 : W.F.Cars[I].A, All[I].Walks ? 0 : W.F.Cars[I].Rest, !All[I].Walks && W.F.Cars[I].Dodges ? " dodges" : "", !All[I].Walks && W.F.Cars[I].Backs ? " backs" : "");
		for (size_t I = 0; I < W.F.Cars.size(); ++I)
		{
			const Fleet::Car_& C = W.F.Cars[I];
			R.Metres += C.V * Dt; R.Longest = std::max(R.Longest, C.Rest);
			if (C.V > 0.3 && -C.A > R.Hard) { R.Hard = -C.A; if (R.Hard > 3) R.Where = Say("hard %.1f at %.1f s: car %d (%.1f, %.1f) %.0f deg", R.Hard, T, (int)I, All[I].X, All[I].Y, All[I].Yaw * 57.3); }
			if (!Old.empty() && std::abs(C.B - Old[I].B) < 2)
				for (const Track::Gate& G : C.T.Gates)
					if (Old[I].B <= G.Line + 0.6 && C.B > G.Line + 0.6)
					{
						if (!G.Phase.empty() && W.Y.Clock.Car(G.Phase) == Lamp::Red) { ++R.Reds; if (R.First.empty()) R.First = Say("red at %.1f s, car %d (%.1f, %.1f)", T, (int)I, All[I].X, All[I].Y); }
						if (G.Sign && !G.Stood) ++R.Signs;
					}
		}
		if (Then.empty()) Then = All;
		for (size_t I = 0; I < W.F.Cars.size(); ++I)                          // nobody jumps to the side: a turn has a radius
		{
			const double D = std::hypot(All[I].X - Then[I].X, All[I].Y - Then[I].Y);
			if (D < 1) continue;
			if (const double K = std::abs(Wrap(All[I].Yaw - Then[I].Yaw)) / D; D < 2 && K > R.Bent) { R.Bent = K; if (K > 0.35) R.Kink = Say("kink of %.2f at %.1f s: car %d (%.1f, %.1f) %.0f deg", K, T, (int)I, All[I].X, All[I].Y, All[I].Yaw * 57.3); }
			Then[I] = All[I];
		}
		for (size_t I = 0; I < W.F.Walkers.size(); ++I) { if (W.F.Walkers[I].Crosses && !On[I]) ++R.Crossed; On[I] = W.F.Walkers[I].Crosses; }
		if (N % 2) continue;
		for (size_t I = 0; I < All.size(); ++I)
		{
			if (All[I].Walks) continue;
			const Solid Mine = Fleet::Shape(All[I]);
			for (size_t J = 0; J < All.size() + 1; ++J)
			{
				if (J == I || (J < I && !All[J].Walks)) continue;
				Mover M; if (J < All.size()) M = All[J]; else { if (!Me.Is) continue; M.X = Me.X; M.Y = Me.Y; M.Yaw = Me.Yaw; }
				if (std::hypot(M.X - Mine.X, M.Y - Mine.Y) > 9) continue;
				const double Gap = Mine.Gap(M.X, M.Y, M.Yaw, M.L / 2, M.W / 2);
				if (Gap < R.Least) { R.Least = Gap; if (Gap < 0.6) R.First = Say("gap %.2f at %.1f s: car %d (%.1f, %.1f) %.0f deg %.1f m/s and %s%d (%.1f, %.1f) %.0f deg %.1f m/s", Gap, T, (int)I, Mine.X, Mine.Y, Mine.Yaw * 57.3, All[I].V, M.Walks ? "person " : "", J < All.size() ? (int)J : -1, M.X, M.Y, M.Yaw * 57.3, M.V); }
				if (Gap < 0.1) { ++R.Touches; if (R.First.empty()) R.First = Say("gap %.2f at %.1f s: car %d (%.1f, %.1f) %.0f deg %.1f m/s and %s%d (%.1f, %.1f) %.0f deg %.1f m/s", Gap, T, (int)I, Mine.X, Mine.Y, Mine.Yaw * 57.3, All[I].V, M.Walks ? "person " : "", J < All.size() ? (int)J : -1, M.X, M.Y, M.Yaw * 57.3, M.V); }
			}
			if (Kerbs && N % 6 == 0)
				for (const double U : {-Fleet::Mid, -Fleet::Mid + 2.6}) for (const double V : {0.75, -0.75})
				{
					const double X = Mine.X + U * std::cos(Mine.Yaw) - V * std::sin(Mine.Yaw), Y = Mine.Y + U * std::sin(Mine.Yaw) + V * std::cos(Mine.Yaw);
					double Ex, Ey;
					for (const Island& K : W.Y.Islands) { const double D = K.Edge(X, Y, Ex, Ey) - 0.1; if (D < R.Kerb) { R.Kerb = D; if (D < 0.1) R.First = Say("kerb %.2f at %.1f s: car %d (%.1f, %.1f) %.0f deg", D, T, (int)I, Mine.X, Mine.Y, Mine.Yaw * 57.3); } }
				}
			if (Me.Is)                                                        // has it come past?
			{
				const double S = (Mine.X - Me.X) * std::cos(Me.Yaw) + (Mine.Y - Me.Y) * std::sin(Me.Yaw), D = std::abs(-(Mine.X - Me.X) * std::sin(Me.Yaw) + (Mine.Y - Me.Y) * std::cos(Me.Yaw));
				if (D < 4 && std::cos(Mine.Yaw - Me.Yaw) > 0.7) { if (S < -5 && S > -14) Behind[I] = 1; else if (S > 5 && S < 14 && Behind[I]) { Behind[I] = 0; ++R.Passed; } } else Behind[I] = 0;
			}
		}
	}
	return R;
}

int main(int Argc, char** Argv)
{
	std::string Error;
	if (!Load(Error)) { std::printf("FAIL cannot read: %s\n", Error.c_str()); return 1; }
	const double Hours = Argc > 1 ? std::atof(Argv[1]) : 0.5;
	const int Only = Argc > 2 ? std::atoi(Argv[2]) : -1;                       // one case, with everything that happens from second Argv[3] to Argv[4]
	if (Argc > 4) { TraceFrom = std::atof(Argv[3]); TraceTo = std::atof(Argv[4]); }
	int Case = 0;
	const auto Begun = std::chrono::steady_clock::now();
	for (const int Cars : {3, 5, 7})
		for (const unsigned Seed : {1u, 2u})
		{
			if (Only >= 0 && Case++ != Only) continue;
			Yard2 W(Cars, 3, Seed);
			Learner None; None.Is = false;
			const Tally_ R = Run(W, None, Hours * 3600, true);
			const double Mean = R.Metres / Cars / (Hours * 3600) * 3.6;
			Check(W.Error.empty() && !R.Touches && !R.Reds && !R.Signs && W.F.Moves == 0 && R.Longest < Fleet::Patience && R.Kerb > 0.1 && Mean > 9 && R.Hard < 4 && R.Bent < 0.35 && R.Crossed > 20 * Hours,
				Say("%d cars and 3 people for %.1f h: %.1f km/h on average, stood %.0f s at most, nearest %.2f m, kerb %.2f m, %.1f m/s2, %d touches, %d reds, %d signs missed, %d put elsewhere, %d walks over a zebra, radius %.1f m at least  %s  %s  %s", Cars, Hours, Mean, R.Longest, R.Least, R.Kerb, R.Hard, R.Touches, R.Reds, R.Signs, W.F.Moves, R.Crossed, 1 / std::max(R.Bent, 1e-3), R.First.c_str(), R.Where.c_str(), R.Kink.c_str()));
		}
	const struct { const char* What; double X, Y, Yaw; bool Pass; } Stands[] = {
		{"at the pole of the start", 42 - 2.2, 114.22, 0, true}, {"in the lane of the west street", 2.45, 40, 90, true}, {"in the lane of the main street", 22.65, 78, 90, true}, {"on the far side of the parked car", 4.9, 58, 90, false}, {"in the middle of the crossing with the signals", 24.7, 48.6, 60, false},
	};
	for (const auto& S : Stands)
	{
		if (Only >= 0 && Case++ != Only) continue;
		Yard2 W(5, 2, 7);
		Learner Me; Me.X = S.X; Me.Y = S.Y; Me.Yaw = S.Yaw / 57.29577951308232;
		W.F.Clear(Me.X, Me.Y);
		const Tally_ R = Run(W, Me, Hours * 1800, false);
		Check(!R.Touches && (!S.Pass || (R.Passed > 2 && R.Longest < Fleet::Patience)), Say("the learner stands %s: %d cars came past, stood %.0f s at most, nearest %.2f m, %d touches, %d put elsewhere  %s", S.What, R.Passed, R.Longest, R.Least, R.Touches, W.F.Moves, R.First.c_str()));
	}
	// it stands like a car that broke down, and drives off just when somebody goes round it: they let it go and come in behind it
	for (auto S : {Stands[1], Stands[2]})
	{
		if (Only >= 0 && Case++ != Only) continue;
		if (S.X < 10) S.Y = 22;                     // it must not stop in the crossing
		Yard2 W(5, 0, 7);
		double Least = 1e9, Hard = 0; int Times = 0;
		for (double Start = 0; Start < Hours * 7200;)
		{
			Learner Me; Me.X = S.X; Me.Y = S.Y; Me.Yaw = S.Yaw / 57.29577951308232;
			W.F.Clear(Me.X, Me.Y);
			double Off = -1, Gone = 0, Ahead = 1e9; const double Dt = 0.05, When = -4 + 1.5 * (Times % 5);
			for (double T = 0; T < 600 && (Off < 0 || T < Off + 20); T += Dt, Start += Dt)
			{
				if (Off >= 0) { Me.V = Gone > 11 || Ahead < 3 + Me.V ? std::max(0.0, Me.V - 3 * Dt) : std::min(4.0, Me.V + 1.2 * Dt); Gone += Me.V * Dt; Me.X += Me.V * std::cos(Me.Yaw) * Dt; Me.Y += Me.V * std::sin(Me.Yaw) * Dt; }
				W.F.Step(Me, W.Y.Clock, Dt); W.Y.Clock.Step(Dt);
				for (const Mover& M : W.F.All())
				{
					const double A = (M.X - Me.X) * std::cos(Me.Yaw) + (M.Y - Me.Y) * std::sin(Me.Yaw), D = -(M.X - Me.X) * std::sin(Me.Yaw) + (M.Y - Me.Y) * std::cos(Me.Yaw);
					if (std::hypot(A, D) > 9) continue;
					if (Off < 0 && T > 20 && std::abs(D) < 3.5 && std::cos(M.Yaw - Me.Yaw) > 0.9 && M.V > 0.5 && A > When && A < When + 0.6) { Off = T; ++Times; }
					if (Off >= 0) { const double G = Fleet::Shape(M).Gap(Me.X, Me.Y, Me.Yaw, M.L / 2, M.W / 2); if (Only >= 0 && G < 0.4) std::printf("%d at %.1f s: %.2f m, %.1f m ahead %.1f aside, %.1f m/s, learner %.1f m/s, gone %.1f\n", Times, T - Off, G, A, D, M.V, Me.V, Gone); Least = std::min(Least, G); }
				}
				if (Off < 0) continue;
				const Others O = W.F.Look(W.Y.Clock);
				Ahead = O.Ahead;
				for (const Bother& B : O.Bothers) Hard = std::max(Hard, B.Brake);
			}
		}
		Check(Times > 10 && Least > 0.3, Say("the learner drives off %s %d times while a car goes round it: nearest %.2f m, %.1f m/s2 for its sake", S.What, Times, Least, Hard));
	}
	// it stands anywhere on the streets, in its lane or near the kerb: whoever goes round it neither touches anybody nor makes the others brake hard
	if (Only < 0 || Case++ == Only)
	{
		int Places = 0, Touches = 0, Hard = 0; double Least = 1e9; std::string First; unsigned N = 0;
		const Yard2 Plan_(1, 0, 1);
		for (size_t K = 0; K < Plan_.Map.Streets.size(); ++K) for (const int Way : {1, -1}) for (double S = 6; S < Plan_.Map.Streets[K].L - 4; S += 7) for (const double Left : {0.0, 0.55})
		{
			if (N++ % 9) continue;
			Yard2 W(5, 1, 3 + N % 5);
			const Street& R = W.Map.Streets[K]; const double A = R.Heading(Way), D = (R.Side(Way) > 4.2 ? 2.2 : R.Side(Way) / 2) + Left; const Point P{(Way > 0 ? R.X0 : R.X1) + S * std::cos(A) - D * std::sin(A), (Way > 0 ? R.Y0 : R.Y1) + S * std::sin(A) + D * std::cos(A)};
			Learner Me; Me.X = P.first; Me.Y = P.second; Me.Yaw = R.Heading(Way);
			W.F.Clear(Me.X, Me.Y);
			const Tally_ T = Run(W, Me, Hours * 800, false);
			++Places; Touches += T.Touches + T.Reds + T.Signs; Hard += T.Hard > 4.5;
			if (T.Least < Least) { Least = T.Least; First = Say("(%.1f, %.1f) ", P.first, P.second) + T.First; }
			if (Argc > 3) std::printf("(%.1f, %.1f) %.0f deg: %d cars came past, nearest %.2f m, %.1f m/s2  %s\n", P.first, P.second, Me.Yaw * 57.3, T.Passed, T.Least, T.Hard, T.Where.c_str());
		}
		Check(Places > 30 && !Touches && Least > 0.15 && Hard <= 3, Say("the learner stands at %d places all over the streets: nearest %.2f m, %d touches, at %d somebody braked hard  %s", Places, Least, Touches, Hard, First.c_str()));
	}
	std::printf("%.0f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - Begun).count());
	return Failed != 0;
}
