#pragma once
// Writes down how a learner drives a whole test from the parking place to getting out, without a mistake or with the ones asked for: for the checks, in the tests and in the game. No engine types.
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Lessons.h"
#include "Tour.h"

namespace sim
{
struct Slip { int Leg; std::string What; };     // a mistake in this part of the test, from 1; 0: at the start

struct Chauffeur
{
	const Course& C;
	const Places& Map;
	const Roads& Net;
	const Tour& T;
	double Wide = 1.695;

	// Which mistakes can be made in this part.
	std::vector<std::string> Can(size_t Leg) const
	{
		const Leg_& Q = T.Legs[Leg];
		std::vector<std::string> O;
		const auto Add = [&O](std::initializer_list<const char*> K) { for (const char* S : K) O.push_back(S); };
		const bool Street_ = Q.M.From.On < (int)Map.Streets.size();
		double First = 1e9;
		for (const StopLine& L : Map.Lines) if (L.On == Q.M.From.On && L.Way == Q.M.From.Way && L.S > Q.Begin && L.S < Q.M.S + 1) First = std::min(First, L.S);
		if (Q.Is == Leg_::Go::Halt) Add({"hint_hill_hand", "hint_hill_look", "roll_small"});
		else if (Q.At == "坡道北口") Add({"slow_crest", "slow_steep"});
		else if (Q.Is == Leg_::Go::Pole) Add({"pole", "park_far", "park_hand", "park_engine", "park_gear", "look_out", "change_signal_none", "look_change"});
		else if (!Street_) Add({"switch_back"});
		else
		{
			if (!Q.M.Bend && Q.M.Side) { Add({"turn_signal_none"}); if (Q.M.Side > 0) Add({"look_left"}); else if (First > 1e8 && Q.Length() < 34) Add({"hint_right_look"}); }
			for (const StopLine& L : Map.Lines) if (L.On == Q.M.From.On && L.Way == Q.M.From.Way && L.S > Q.Begin && L.S < Q.M.S + 1) { if (L.Is == StopLine::Kind::Sign) Add({"line_far", "look_cross", "no_stop"}); else if (L.Is == StopLine::Kind::Rail) Add({"look_rail", "rail_no_stop"}); else Add({"red"}); }
			for (const Block& B : Map.Blocks) if (B.On == Q.M.From.On && B.Side == Q.M.From.Way && From(B, Q.M.From) > Q.Begin && From(B, Q.M.From) < Q.M.S) { Add({"side_gap"}); if (From(B, Q.M.From) > Q.Begin + 25) Add({"change_signal_none", "look_change"}); }
			for (const Junction& K : Map.Junctions) for (const Arm& A : K.Arms) if (A.Is && A.Blind && A.On == Q.M.From.On && A.Way == Q.M.From.Way && A.Edge > Q.Begin && A.Edge < Q.M.S - 1) Add({"slow_blind", "look_blind"});
			if (Q.Speed >= 0) Add({"task_speed", "over_speed", "look_away"});
			if (Q.M.Bend && Map.Streets[(size_t)Q.M.From.On].Id == "外周路南侧" && Q.Length() > 38) Add({"needless_change"});
		}
		return O;
	}

	// Does a wrong turn in this part lead back into the same part?
	bool Again(size_t I) const { std::vector<Part> P; return Detour(I, T.Legs[I].Begin, P).first == I; }

	// The whole test. Wrong: at this part it turns to the other side (or misses it), and comes back the way the guide leads it.
	Lesson Whole(const std::string& Id, const std::vector<Slip>& Slips, int Wrong = 0, int Times = 1) const
	{
		Lesson L;
		L.Id = Id; L.Kmh = 30; L.Side = 1.5; L.Cold = true; L.Exam = true; L.Clock = 3;
		std::vector<Part> Parts;
		for (const Leg_& Q : T.Trial) Parts.push_back({Q, 0, true, {}, {}, 0, 0, {}});
		double Begin = -1; int Turns = 0;
		for (size_t I = 0; I < T.Legs.size();)
		{
			if ((int)I + 1 == Wrong && Turns < Times) { ++Turns; const auto [Next, At] = Detour(I, Begin < 0 ? T.Legs[I].Begin : Begin, Parts); I = Next; Begin = At; continue; }
			Parts.push_back({T.Legs[I], (int)I + 1, false, {}, {}, 0, 0, {}});
			if (Begin >= 0) { Parts.back().Q.Begin = Begin; Begin = -1; }
			++I;
		}
		for (size_t I = 0; I + 1 < Parts.size();)                             // straight over a crossing is still the same street
		{
			const Leg_& Q = Parts[I].Q;
			if (Q.Is != Leg_::Go::Move || Q.M.Side || Q.M.Bend || Q.M.To.On != Q.M.From.On) { ++I; continue; }
			Parts[I + 1].Also = Parts[I].Also; Parts[I + 1].Also.push_back(Parts[I].Number);
			Parts[I + 1].Q.Begin = Q.Begin;
			Parts.erase(Parts.begin() + (long)I);
		}
		const auto Has = [&](const Part& P, const char* What) { for (const Slip& S : Slips) if (!P.Trial && S.What == What) { if (S.Leg == P.Number) return true; for (const int K : P.Also) if (S.Leg == K) return true; } return false; };
		const auto At0 = [&](const char* What) { for (const Slip& S : Slips) if (S.Leg == 0 && S.What == What) return true; return false; };

		// where in the lane each part is driven
		double D = Map.Streets[(size_t)T.First].Left(T.X, T.Y, T.FirstWay);
		for (size_t I = 0; I < Parts.size(); ++I) Lanes(Parts, I, D, Has);

		// the line through the course
		std::vector<Corner> W;
		{ const double B = 1.4; W.push_back({T.X - B * std::cos(T.Yaw), T.Y - B * std::sin(T.Yaw), 0}); }
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			const Part& P = Parts[I];
			for (const Corner& Q : P.Bends) { const Point A = Spot(P.Q.M.From, Q.X, Q.Y); W.push_back({A.first, A.second, Q.R}); }
			if (I + 1 < Parts.size() && P.Q.Is == Leg_::Go::Move && !(P.Q.M.Side == 0 && !P.Q.M.Bend)) Join(P, Parts[I + 1], W);
		}
		{ const Part& P = Parts.back(); const Point A = Spot(P.Q.M.From, P.Q.M.S + 30, P.Out); W.push_back({A.first, A.second, 0}); }
		for (size_t I = 1; I + 2 < W.size(); ++I)                             // two that follow each other closely share the room between them
		{
			const auto Tan = [&W](size_t K) { const double A = std::atan2(W[K].Y - W[K - 1].Y, W[K].X - W[K - 1].X), B = std::atan2(W[K + 1].Y - W[K].Y, W[K + 1].X - W[K].X); return std::tan(std::abs(Wrap(B - A)) / 2); };
			const double Room = std::hypot(W[I + 1].X - W[I].X, W[I + 1].Y - W[I].Y), A = Tan(I), B = Tan(I + 1), Over = W[I].R * A + W[I + 1].R * B - Room;
			if (Over <= 0 || A < 1e-6 || B < 1e-6) continue;
			// a shift in the lane gives way first, then a bend of the outer road, then the turn into the S or out of it
			const bool First = (A < 0.3) != (B < 0.3) ? A < 0.3 : std::max(W[I].R, W[I + 1].R) >= 10 ? W[I].R > W[I + 1].R : W[I].R < W[I + 1].R;
			Corner& K = First ? W[I] : W[I + 1];
			K.R = std::max(K.R - (Over + 0.02) / (First ? A : B), 3.4);
		}
		Plan P("", W, L.Kmh);
		L.Ways = P.L.Ways;
		P.L = L;

		// what hands, feet and eyes do on the way
		Board(P, At0);
		double S = 0;
		std::vector<double> Starts;
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			Part& Q = Parts[I];
			P.S = std::max(P.S, S);
			S = Find(P, Q, Q.Q.Begin, S);
			Starts.push_back(S);
			S = Acts(P, Q, I ? &Parts[I - 1] : nullptr, S, Has, At0);
		}
		return P.L;
	}

	// The rest of a test from where the bumper is S metres along its way, standing in P; the next turn is so near that the lamp has to be on: Side.
	static Lesson Rest(const Lesson& All, double S, int Side)
	{
		Lesson L = All;
		Plan P("", {{0, 0, 0}, {1, 0, 0}});
		P.Put(Act::Do::Foot, 0.3).Wait(0.6).Look(See::Room).Look(Side > 0 ? See::LeftMirror : See::RightMirror).Put(Act::Do::Seen);
		if (Side) P.Blink(Side);
		P.Put(Act::Do::Shift, (int)Gear::D).Put(Act::Do::Hand, 0).Look(See::BackRight).Look(Side > 0 ? See::BackLeft : See::BackRight).Put(Act::Do::Seen).Go();
		size_t I = 0;
		while (I < All.Acts.size() && !(All.Acts[I].At > S)) ++I;
		L.Acts = P.L.Acts;
		L.Acts.insert(L.Acts.end(), All.Acts.begin() + (long)I, All.Acts.end());
		return L;
	}

private:
	using Do = Act::Do;
	struct Group { double S; std::vector<Act> List; };
	struct Part
	{
		Leg_ Q; int Number; bool Trial;
		std::vector<Corner> Bends;                                            // X = metres along the street, Y = to the left of its middle line, R
		std::vector<Group> Todo;                                              // At = metres along the street
		double In, Out;
		std::vector<int> Also;                                                // parts that are driven in one go with it
	};

	bool OnStreet(const Node& N) const { return N.On < (int)Map.Streets.size(); }
	double Half(const Node& N) const { return OnStreet(N) ? Map.Streets[(size_t)N.On].Side(N.Way) : 1.75; }
	// Is the kerb round this corner to the left a sharp one?
	bool Sharp(const Move& M) const
	{
		if (M.Bend || M.Side <= 0 || !OnStreet(M.From) || !OnStreet(M.To)) return false;
		const Point A = Spot(M.From, 0, Half(M.From)), B = Spot(M.To, 0, Half(M.To));
		const bool Flat = std::abs(Map.Streets[(size_t)M.From.On].Cx) > 0.5;
		const double X = Flat ? B.first : A.first, Y = Flat ? A.second : B.second;
		double Gap = 1e9, U, V; for (const Island& I : C.Islands) Gap = std::min(Gap, I.Edge(X, Y, U, V));
		return Gap < 0.9;                                                     // 3 m round leaves 1.24 m
	}
	double Cruise(const Node& N) const { return !OnStreet(N) ? 0 : Half(N) > 4.2 ? 2.2 : Half(N) / 2; }
	Point Spot(const Node& N, double S, double D) const
	{
		const Street& R = Map.Streets[(size_t)N.On];
		const double A = R.Heading(N.Way), X = N.Way > 0 ? R.X0 : R.X1, Y = N.Way > 0 ? R.Y0 : R.Y1;
		return {X + S * std::cos(A) - D * std::sin(A), Y + S * std::sin(A) + D * std::cos(A)};
	}
	double From(const Block& B, const Node& N) const { return N.Way > 0 ? B.From : Map.Streets[(size_t)N.On].L - B.To; }

	// The way the guide leads back after a turn to the wrong side, and that turn itself. Returns the part it comes back to and where on its street.
	std::pair<size_t, double> Detour(size_t I, double Begin, std::vector<Part>& Parts) const
	{
		const Leg_& Q = T.Legs[I];
		const Move* M = nullptr;
		for (const Move& K : Net.All) if (K.Id == Q.M.Id && K.From == Q.M.From && K.Side == -Q.M.Side && !K.Bend) M = &K;
		if (!M) for (const Move& K : Net.All) if (K.Id == Q.M.Id && K.From == Q.M.From && K.Side != Q.M.Side) M = &K;
		if (!M) return {I, Begin};
		const auto Add = [&](const Move& K, double Begin) { Leg_ L; L.At = K.Id; L.M = K; L.Begin = Begin; Parts.push_back({L, -1, false, {}, {}, 0, 0, {}}); };
		Add(*M, Begin);
		std::vector<Move> Way; size_t Which = 0;
		const std::vector<Roads::Place> Goals = Tour::Goals(T.Legs, I, Map);
		if (!Net.Home({M->To, M->ToS + 6}, Goals, Way, Which)) Net.Home({M->To, M->ToS}, Goals, Way, Which);      // the street may end at once
		double At = M->ToS;
		for (const Move& K : Way) { Add(K, At); At = K.ToS; }
		return {I + (Which == 1 || !OnStreet(Q.M.From) ? 1 : 0), At};         // as the guide does: nobody has to go through a narrow passage again
	}

	template <class F> void Lanes(std::vector<Part>& Parts, size_t I, double& D, const F& Has) const
	{
		Part& P = Parts[I];
		const Node N = P.Q.M.From;
		if (!OnStreet(N)) { D = 0; return; }
		const double E = P.Q.M.S, B = P.Q.Begin, H = Half(N), Room = E - B;
		const Leg_* Was = I ? &Parts[I - 1].Q : nullptr;
		const bool Turn = P.Q.Is == Leg_::Go::Move && !P.Q.M.Bend && P.Q.M.Side != 0;
		double Out = P.Q.Is == Leg_::Go::Pole ? H - Wide / 2 - (Has(P, "park_far") ? 0.42 : 0.17) : !Turn ? Cruise(N) : P.Q.M.Side < 0 ? 1.22 : P.Q.M.Narrow ? H - Wide / 2 - 0.88 : H - Wide / 2 - (H > 4.2 ? 0.85 : Sharp(P.Q.M) ? 0.7 : 0.55);
		std::vector<Block const*> Things;
		for (const Block& K : Map.Blocks) if (K.On == N.On && K.Side == N.Way && From(K, N) > B && From(K, N) < E) Things.push_back(&K);
		const auto Beside = [&](const Block& K)                               // its place in the lane to pass what stands there
		{
			double Edge = 9;                                                  // of the thing, towards the middle of the street
			for (const size_t J : K.Things) { const Solid& S = C.Solids[J]; const double T_ = S.Yaw - Map.Streets[(size_t)N.On].Heading(1); Edge = std::min(Edge, Map.Streets[(size_t)N.On].Left(S.X, S.Y, N.Way) - std::abs(std::sin(T_)) * S.L / 2 - std::abs(std::cos(T_)) * S.W / 2); }
			return Edge - Wide / 2 - (Has(P, "side_gap") ? K.Gap * 0.6 : K.Gap + 0.13);
		};
		// how it comes into the street
		double In = D;
		if (Was && Was->Is == Leg_::Go::Move && !(Was->M.Side == 0 && !Was->M.Bend))
		{
			if (!OnStreet(Was->M.From)) In = H > 4.2 ? 2.25 : Was->M.Side < 0 ? 1.75 : 1.75;
			else if (Was->M.Bend) In = Cruise(N);
			else In = Was->M.Side > 0 ? H - Wide / 2 - (Sharp(Was->M) ? 0.9 : 0.55) : H > 4.2 ? 2.0 : 1.6;
			if (!Things.empty() && From(*Things[0], N) < B + 25) In = Beside(*Things[0]);      // at once where it has to be
			if (P.Q.Is == Leg_::Go::Pole && Room < 12) In = H - 1.8;
			if (Room < 34 && P.Q.Is == Leg_::Go::Move) In = Was->M.Bend || Room < 10 || (std::abs(In - Out) < 0.3 && !P.Q.M.Bend) ? Out : In;
		}
		P.In = In; P.Out = Out;
		double Now = In, Free = B + 4;
		const auto Shift = [&](double To, double S0, double S1) { P.Bends.push_back({S0, Now, 25}); P.Bends.push_back({S1, To, 25}); Now = To; Free = S1; };
		const auto Act_ = [&](double S) -> Group& { P.Todo.push_back({S, {}}); return P.Todo.back(); };
		const auto Look = [](Group& G, std::initializer_list<See> L) { for (const See Q : L) G.List.push_back({Do::Look, -1, (double)(int)Q, Q == See::Ahead ? 0.25 : 0.4, 0}); };
		// the same every time: the mirrors, then the lamp; later over the shoulder, to the front again, and only then the wheel
		const auto Signal = [&](double S, int Side, bool Eyes_ = true, bool Lever = true, double On = -1e9)      // On: where the lamp is due, if that is later
		{
			if (Eyes_) Look(Act_(S), {See::Room, Side > 0 ? See::LeftMirror : See::RightMirror});
			Group& G = Act_(std::max(S, On));
			if (Eyes_) G.List.push_back({Do::Seen, -1, 0, 0, 0});
			if (Lever) G.List.push_back({Do::Blink, -1, (double)Side, 0, 0});
		};
		if (Was && Was->Is == Leg_::Go::Pole) { Shift(2.2, B + 2, B + 14); P.Bends[0].R = P.Bends[1].R = 25; }
		else if (I == 0) Shift(2.1, B + 6, B + 20);
		else if (std::abs(Now - Cruise(N)) > 0.05 && Things.empty() && std::abs(Now - Out) > 0.05 && Room > 50) Shift(Cruise(N), B + 5, B + 17);

		for (const Block* K : Things)
		{
			const double A = From(*K, N), Z = A + K->To - K->From, Past = Beside(*K);
			if (std::abs(Past - Now) > 0.05 && A < B + 25) Shift(Past, std::max(B + 0.5, A - 8), A - 0.5);
			else if (A >= B + 25)
			{
				P.Q.Far = A;
				const bool Mute = Has(P, "change_signal_none"), Blindly = Has(P, "look_change");
				Signal(A - 28.5, -1, !Blindly, !Mute);
				Act_(A - 17).List.push_back({Do::Clear, -1, 0, 0, 0});
				if (!Blindly) Look(P.Todo.back(), {See::BackRight, See::Ahead});
				Shift(Past, A - 12, A - 3);
				if (!Mute) Act_(A + 1.2).List.push_back({Do::Blink, -1, 0, 0, 0});
			}
			if (Turn && P.Q.M.Side < 0 && E - Z < 60) { Shift(Out, Z + 5, Z + 14); continue; }      // the turn comes soon: stays near the middle
			Signal(std::max(A + 1.4, Z - 7), 1);
			Look(Act_(Z + 6.5), {See::BackLeft, See::Ahead});
			Shift(Cruise(N), Z + 11, Z + 20);
			Act_(Z + 25).List.push_back({Do::Blink, -1, 0, 0, 0});
		}
		if (Has(P, "needless_change"))
		{
			const double A = B + 24;                                           // the street is 42 m from bend to bend: slowly, or there is no room to signal first
			Act_(A - 22.5).List.push_back({Do::Blink, -1, -1, 0, 0}); Look(Act_(A - 17), {See::Room, See::RightMirror, See::BackRight});
			Shift(Cruise(N) - 1.05, A, A + 10); Act_(A + 15).List.push_back({Do::Blink, -1, 0, 0, 0});
		}
		const bool Quiet = Has(P, "turn_signal_none") || Has(P, "change_signal_none");
		if (P.Q.Is == Leg_::Go::Pole)                                         // to the side: a change of lane as well
		{
			const bool Near = Room < 12, Soon = !Near && Room < 30;           // round the bend and to the side in one go; or shortly after it
			Signal(Near ? B - 20 : Soon ? B - 10 : std::max(B + 0.5, E - 37.5), 1, !Has(P, "look_change"), !Quiet);
			if (!Has(P, "look_change")) Look(Act_(Near ? B - 13.5 : Soon ? B - 2.5 : std::max(B + 5, E - 28)), {See::BackLeft, See::Ahead});
			if (Near) { P.Bends.push_back({E - 9.5, Now, 12}); P.Bends.push_back({E - 4.5, Out, 12}); Now = Out; }
			else
			{
				const double S0 = E - (Soon ? 16.5 : 18);
				if (!Has(P, "look_change")) for (const See G : {See::LeftMirror, See::BackLeft}) Act_(S0 - 3.5).List.push_back({Do::Look, -1, (double)(int)G, 0.5, G == See::BackLeft ? 1.5 : 5});      // again if it was too long ago
				Shift(Out, S0, E - 8);
			}
		}
		else if (Turn)
		{
			const bool Slow = Room < 34;
			const double Least = B + 3.5, Last = Slow ? std::min(B + 16, E - 6) : E - 16.5, S0 = std::max(Last - 10.5, B + (Slow && Was && !Was->M.Bend && Was->M.Side > 0 ? 5.5 : 4)), S1 = Last - S0 < 6 ? std::max(Last, std::min(E - (P.Q.M.Side > 0 ? 4.5 : 2), S0 + 6)) : Last, On = std::min(std::max(Least, std::min(S0 - 17, E - 32)), std::max(E - 9, B - 9));
			if (!Quiet) { Signal(On < B + 3 ? On - 3 : std::max(On - 6, B + 0.5), P.Q.M.Side, !Has(P, "look_left") && !Has(P, "hint_right_look"), true, On); if (Room < 60) for (const double S : {B + 7.0, B + 12.0, E - 1.5}) if (S < E - 1) Act_(S).List.push_back({Do::Blink, -1, (double)P.Q.M.Side, 0, 0}); }      // again: it springs back after the bend
			if (std::abs(Out - Now) > 0.05)
			{
				const See Glass = P.Q.M.Side > 0 ? See::LeftMirror : See::RightMirror, Behind = P.Q.M.Side > 0 ? See::BackLeft : See::BackRight;
				if (!Quiet) { Look(Act_(S0 - 5), {Behind, See::Ahead}); for (const See G : {Glass, Behind}) { Act_(S0 - 0.8).List.push_back({Do::Look, -1, (double)(int)G, 0.5, G == Behind ? 1.9 : 6}); Act_(S0 - 0.3).List.push_back({Do::Clear, -1, 0, 0, 0}); P.Todo.back().List.push_back({Do::Look, -1, (double)(int)G, 0.4, G == Behind ? 1.9 : 6}); } }      // again if it was too long ago, or it had to wait there
				const double Long = std::max(S1 - S0, 0.5), Round = 0.45 * Long / std::tan(std::atan(std::abs(Out - Now) / Long) / 2);
				Shift(Out, S0, S0 + Long);
				for (size_t K = P.Bends.size() - 2; K < P.Bends.size(); ++K) P.Bends[K].R = std::min(S0 < B + 6 ? 18.0 : 25.0, Round);
			}
		}
		D = Now;
	}

	// From one street into the next: the corner where their lines meet.
	void Join(const Part& P, const Part& Q, std::vector<Corner>& W) const
	{
		const Move& M = P.Q.M;
		const auto Line = [this](const Part& K, bool Leaving) -> std::pair<Point, Point>      // two points of the way it is driven
		{
			if (OnStreet(K.Q.M.From)) { const double D = Leaving ? K.Bends.empty() ? K.In : K.Bends.back().Y : K.In; return {Spot(K.Q.M.From, 0, D), Spot(K.Q.M.From, 10, D)}; }
			const std::vector<Corner>& V = Map.Narrows[(size_t)K.Q.M.From.On - Map.Streets.size()]->Middle;
			const bool First = Leaving != (K.Q.M.From.Way > 0);
			const size_t A = First ? 0 : V.size() - 2;
			return {{V[A].X, V[A].Y}, {V[A + 1].X, V[A + 1].Y}};
		};
		const auto [A, B] = Line(P, true);
		const auto [E, F] = Line(Q, false);
		const auto Put = [&](const Point& U, const Point& V, double R)        // where the line U V meets E F, or A B when it is the first
		{
			const double Px = B.first - A.first, Py = B.second - A.second, Rx = V.first - U.first, Ry = V.second - U.second, K = Px * Ry - Py * Rx;
			const double S = ((U.first - A.first) * Ry - (U.second - A.second) * Rx) / K;
			W.push_back({A.first + Px * S, A.second + Py * S, R});
		};
		if (!M.Via.empty()) W.insert(W.end(), M.Via.begin(), M.Via.end());
		else if (M.Bend) Put(E, F, BendRadius(Map, M));
		else Put(E, F, !OnStreet(M.To) ? Map.Narrows[(size_t)M.To.On - Map.Streets.size()]->Middle[1].R > 0 ? 3.85 : 4.7 : !OnStreet(M.From) ? 4.8 : M.Side > 0 ? Sharp(M) ? 4.0 : 4.4 : 5.9);
		if (!OnStreet(M.To))                                                  // through the narrow passage
		{
			const std::vector<Corner>& V = Map.Narrows[(size_t)M.To.On - Map.Streets.size()]->Middle;
			for (size_t I = 1; I + 1 < V.size(); ++I) { Corner K = V[M.To.Way > 0 ? I : V.size() - 1 - I]; if (K.R <= 0) K.R = 4.6; W.push_back(K); }
		}
	}

	// Metres of the bumper along the whole way where it is S metres along this street, from Least on.
	double Find(const Plan& P, const Part& Q, double S, double Least) const
	{
		Plan K("", {{0, 0, 0}, {1, 0, 0}});
		K.L.Ways = P.L.Ways; K.S = Least;
		if (OnStreet(Q.Q.M.From)) { const Street& R = Map.Streets[(size_t)Q.Q.M.From.On]; const Point A = Spot(Q.Q.M.From, S, 0); return std::abs(R.Cx) > 0.5 ? K.Along(false, A.first) : K.Along(true, A.second); }
		const std::vector<Corner>& V = Map.Narrows[(size_t)Q.Q.M.From.On - Map.Streets.size()]->Middle;
		const Corner &A = Q.Q.M.From.Way > 0 ? V.front() : V.back(), &B = Q.Q.M.From.Way > 0 ? V[1] : V[V.size() - 2];
		return S + (std::abs(B.X - A.X) > std::abs(B.Y - A.Y) ? K.Along(false, A.X) : K.Along(true, A.Y));
	}

	template <class F> void Board(Plan& P, const F& At0) const
	{
		P.Wait(1.2).Put(Do::Foot, 0.3).Wait(0.3);
		if (!At0("belt")) P.Put(Do::Belt, 1);
		P.Put(Do::Key, 1).Wait(0.6);
		if (!At0("mirrors")) P.Look(See::Room).Look(See::LeftMirror).Look(See::RightMirror).Put(Do::Seen);
		P.Blink(-1).Wait(0.6);
		P.Put(Do::Shift, (int)Gear::D).Wait(0.3).Put(Do::Hand, 0).Wait(1.7).Put(Do::Clear, 2).Look(See::BackLeft).Look(See::BackRight).Put(Do::Seen).Go();
	}

	// Returns where the next part begins at the earliest.
	template <class F, class G> double Acts(Plan& P, Part& Q, const Part* Was, double S0, const F& Has, const G& At0) const
	{
		const Leg_& L = Q.Q;
		const Node N = L.M.From;
		const double B = L.Begin, E = L.M.S;
		const auto Along = [&](double S) { return S0 + S - B; };              // on a street the way is as long as the street, but for the shifts
		const auto Cap_ = [&](double A, double Z, double Kmh) { P.L.Caps.push_back({A, Z, Kmh}); };
		const auto Group_ = [&](double S) -> Group& { Q.Todo.push_back({S, {}}); return Q.Todo.back(); };
		const auto Put = [](Group& K, Do What, double A = 0, double U = 0, double V = 0) { K.List.push_back({What, -1, A, U, V}); };
		const auto Look = [](Group& K, See A, double Seconds = 0.45) { K.List.push_back({Do::Look, -1, (double)(int)A, Seconds, 0}); };
		if (!OnStreet(N))                                                     // through the S or the crank
		{
			const std::vector<Corner>& V = Map.Narrows[(size_t)N.On - Map.Streets.size()]->Middle;
			const Corner &Y = N.Way > 0 ? V.back() : V.front(), &X = N.Way > 0 ? V[V.size() - 2] : V[1];
			Plan K("", {{0, 0, 0}, {1, 0, 0}});
			K.L.Ways = P.L.Ways; K.S = S0 + 9;
			const double End = std::abs(Y.X - X.X) > std::abs(Y.Y - X.Y) ? K.Along(false, Y.X) : K.Along(true, Y.Y);
			Cap_(S0 - 9, End + 4, Map.Narrows[(size_t)N.On - Map.Streets.size()]->Middle[1].R > 0 ? 7 : 5.5);
			if (Has(Q, "switch_back"))
				for (int I = 0; I < 2; ++I) P.At(S0 + 9 + I * 0.9).Stop().Look(See::BackLeft, 0.6).Wait(0.8).Look(See::BackLeft, 2).Put(Do::Back, 0.6).Go();
			if (L.M.Side) P.At(End - 6).Signal(L.M.Side);
			P.At(End - 3).Put(Do::Clear).Both();
			if (L.M.Side) P.Look(L.M.Side > 0 ? See::BackLeft : See::BackRight, 0.4);
			if (L.M.Side) { if (Map.Narrows[(size_t)N.On - Map.Streets.size()]->Middle[1].R > 0) P.At(End - 1.2).Blink(L.M.Side); P.At(End + 0.3).Blink(L.M.Side).At(End + 1.8).Blink(L.M.Side); }
			return End;
		}
		if (Was && Was->Q.Is == Leg_::Go::Pole) Leave(P, Q, S0, At0);
		else if (!Was) P.At(S0 + 19).Blink(0);
		const auto Slope_ = [this](const Node& K) { return OnStreet(K) && Map.Streets[(size_t)K.On].Id == "坡道"; };
		if (L.Is == Leg_::Go::Move && Slope_(L.M.To) && L.M.Side == 0)        // up to the slope it is a turn to the left like any other
		{
			Group& U = Group_(std::max(E - 27, B + 3)); Look(U, See::Room); Look(U, See::LeftMirror); Put(U, Do::Seen); Put(U, Do::Blink, 1);
			for (const double S : {13.0, 2.0}) if (E - S > B + 4) { Group& V = Group_(E - S); Look(V, See::BackLeft); Look(V, See::Ahead, 0.25); }
		}
		if (Was && Was->Q.Is == Leg_::Go::Move && (Slope_(N) || Slope_(Was->Q.M.From))) Put(Group_(B + (Slope_(N) ? 2 : 5)), Do::Blink, 0);
		// how fast
		const double Usual = L.Speed >= 0 ? 0 : 21;
		if (Usual > 0) Cap_(S0 - 1, Along(E) + 1, Usual);
		else
		{
			const Stretch& R = Map.Speeds[(size_t)L.Speed];
			Cap_(S0 - 1, Along(R.From) - 9, 21);
			Cap_(Along(R.From) - 9, Along(R.To) + 1, Has(Q, "task_speed") ? 21 : Has(Q, "over_speed") ? 36 : Has(Q, "needless_change") ? 23.5 : 28.6);
			if (Has(Q, "over_speed")) P.L.Kmh = 36;
			Cap_(Along(R.To) + 1, Along(E) + 1, 21);
			if (Has(Q, "look_away")) Look(Group_(R.From + 16), See::Left, 3.2);
		}
		if (L.Is == Leg_::Go::Move && L.M.Bend) Cap_(Along(E) - 1, Along(E) + std::max(14.0, L.M.Wide - 2), L.M.Id.find("坡道") != std::string::npos ? 11 : 15);
		for (const Block& K : Map.Blocks) if (K.On == N.On && K.Side == N.Way && From(K, N) > B && From(K, N) < E) Cap_(Along(From(K, N)) - (Was && Was->Q.M.Bend && From(K, N) - B < 26 ? From(K, N) - B + 38 : 26), Along(From(K, N)) + 26, 13);
		// blind crossings on the way
		for (const Junction& K : Map.Junctions)
			for (const Arm& A : K.Arms)
			{
				if (!A.Is || !A.Blind || A.On != N.On || A.Way != N.Way || A.Edge < B || A.Edge > E - 1) continue;
				Cap_(Along(A.Edge) - 9, Along(A.Edge) + ((&A - &K.Arms[0]) % 2 ? K.Y1 - K.Y0 : K.X1 - K.X0) + 2.5, Has(Q, "slow_blind") ? 18 : 10);
				if (!Has(Q, "look_blind")) { Group& U = Group_(A.Edge - (Has(Q, "slow_blind") ? 8.5 : 5)); for (const See K2 : {See::Left, See::Right}) U.List.push_back({Do::Look, -1, (double)(int)K2, 0.6, -1}); Put(U, Do::Clear); for (const See K2 : {See::Left, See::Right}) U.List.push_back({Do::Look, -1, (double)(int)K2, 0.6, 2.5});      // and again if it had to wait, there or right before the edge
					Group& V = Group_(A.Edge - 1.3); Put(V, Do::Clear); for (const See K2 : {See::Left, See::Right}) V.List.push_back({Do::Look, -1, (double)(int)K2, 0.5, 4.5}); Put(V, Do::Clear, 1); }
			}
		// lines
		bool Stopped = false;
		double Rail = -1e9;                                                   // where it stops for the railway
		for (const StopLine& K : Map.Lines)
		{
			if (K.On != N.On || K.Way != N.Way || K.S < B || K.S > E + 1) continue;
			if (K.Phase == "S" && L.Is == Leg_::Go::Halt) continue;           // see there
			if (K.Is == StopLine::Kind::Signal)
			{
				Cap_(Along(K.S) - 14, Along(K.S) + 4, 16);
				if (!Has(Q, "red")) Group_(K.S - 0.5).List.push_back({Do::Light, 0, K.Phase == "S" ? 2.0 : K.Phase == "A" ? 1.0 : 0.0, 0, 0});      // otherwise it does not even look at the lamp
				continue;
			}
			Stopped |= K.Is == StopLine::Kind::Sign;
			if (K.Is == StopLine::Kind::Rail)
			{
				Cap_(Along(K.S) - 6, Along(K.S) + 12, 11);
				if (K.S - B < 14 && !Has(Q, "rail_no_stop")) Cap_(Along(K.S) - 5, Along(K.S) - 0.3, 5);      // right behind a turn: it rolls up to the line
				Group& U = Group_(K.S - 5);
				if (!Has(Q, "look_rail")) Put(U, Do::Window, 1);
				if (Has(Q, "rail_no_stop")) { Look(U, See::Left, 0.6); Look(U, See::Right, 0.6); }
				else { Rail = K.S - (K.S - B < 14 ? 1 : 0.5); Group& V = Group_(Rail); V.List.push_back({Do::Stop, 0, 0, 0, 0}); if (!Has(Q, "rail_alarm")) Put(V, Do::Quiet); Put(V, Do::Wait, 0.5); Look(V, See::Left, 0.6); Look(V, See::Right, 0.6); Put(V, Do::Wait, 1.3); Put(V, Do::Go); }
				Put(Group_(K.S + 9), Do::Window, 0);
				continue;
			}
			if (Has(Q, "line_far")) { Group& V = Group_(K.S - 2.8); V.List.push_back({Do::Stop, 0, 0, 0, 0}); Put(V, Do::Wait, 0.5); Put(V, Do::Go); }
			Group& V = Group_(K.S - 0.5);
			if (Has(Q, "no_stop")) { Look(V, See::Left, 0.6); Look(V, See::Right, 0.6); continue; }
			V.List.push_back({Do::Stop, 0, 0, 0, 0}); Put(V, Do::Wait, 0.5);
			if (K.Alone)                                                      // at the foot of the slope: back from B, and round to the left, with a mirror opposite
			{
				Put(V, Do::Shift, (int)Gear::D); Look(V, See::Room); Look(V, See::LeftMirror); Put(V, Do::Seen); Put(V, Do::Blink, 1);
				Put(V, Do::Clear); for (const See A : {See::Left, See::Right, See::Ahead, See::Right, See::BackRight, See::BackLeft}) Look(V, A, 0.5);
				Put(V, Do::Seen); Put(V, Do::Clear, 1); Put(V, Do::Go);
				continue;
			}
			Put(V, Do::Clear); Look(V, See::Left, 0.6);
			if (Has(Q, "look_cross") && L.M.Side < 0) V.List.pop_back();      // the other one is the side it turns to
			if (!Has(Q, "look_cross") || L.M.Side < 0) Look(V, See::Right, 0.6);
			Put(V, Do::Wait, 1.3);
			if (L.M.Side > 0 && !Has(Q, "look_left")) Look(V, See::BackLeft);
			if (L.M.Side < 0) { if (!Has(Q, "hint_right_look")) Look(V, See::Right, 0.4); }
			if (Has(Q, "look_left")) Put(V, Do::Wait, 5.5);
			Put(V, Do::Clear, 1); Put(V, Do::Go);
		}
		if (L.Is == Leg_::Go::Move && !L.M.Bend && L.M.Side)
		{
			Cap_(Along(E) - (Was && Was->Q.M.Bend && E - B < 12 ? E - B + 24 : 3), Along(E) + 9, L.M.Side > 0 ? 9.5 : 11.5);      // slow before the bend if it comes right behind one
			Cap_(E - B < 45 && Was && !Was->Q.M.Bend ? S0 : Along(E) - 42, Along(E), E - B >= 45 || !Was ? 17 : Was->Q.M.Bend ? 15 : 14);
			if (!Stopped)
			{
				double At = E - 6.5;                                          // who has waited at the lamp looks again
				for (const StopLine& K : Map.Lines) if (K.On == N.On && K.Way == N.Way && K.Is == StopLine::Kind::Signal && K.S > B && K.S < E) At = std::max(At, K.S - 0.3);
				Group& U = Group_(At);
				Put(U, Do::Clear);
				if (L.M.Side > 0) { if (!Has(Q, "look_left")) { Look(U, See::Right, 0.4); Look(U, See::BackLeft); } }
				else if (!Has(Q, "hint_right_look")) { Look(U, See::Right); Look(U, See::BackRight); }
				Put(U, Do::Clear, 1);
			}
		}
		if (L.Is == Leg_::Go::Halt)
		{
			double High = L.M.S - 7.6;
			for (const StopLine& K : Map.Lines) if (K.Phase == "S" && K.On == N.On && K.Way == N.Way) High = K.S - 0.6;
			Cap_(S0 - 1, Along(High), 10);
			Group& U = Group_(High);
			U.List.push_back({Do::Stop, 0, 0, 0, 0}); Put(U, Do::Wait, 0.5);
			if (Has(Q, "roll_small")) { Look(U, See::BackRight); Put(U, Do::Roll, 0.4); Put(U, Do::Wait, 0.6); }
			if (!Has(Q, "hint_hill_hand")) { Put(U, Do::Hand, 1); Put(U, Do::Wait, 0.5); }
			Put(U, Do::Green, 2); Look(U, See::Room); Look(U, See::RightMirror);
			if (!Has(Q, "hint_hill_look")) Look(U, See::BackRight);
			Put(U, Do::Seen); Put(U, Do::Raw, Has(Q, "hint_hill_hand") ? 0.8 : 0.5, 0, 0.7);
			if (!Has(Q, "hint_hill_hand")) Put(U, Do::Hand, 0);
			Put(U, Do::Go);
		}
		if (L.Is == Leg_::Go::Pole)
		{
			Cap_(Along(E) - (E - B < 30 ? E - B + 24 : 22), Along(E) + 5, 11);
			Group& U = Group_(E - (Has(Q, "pole") ? 0.42 : 0.04));
			U.List.push_back({Do::Stop, 0, 0, 0, 0}); Put(U, Do::Wait, 0.5);
			if (Q.Trial) { Put(U, Do::Hand, 1); Put(U, Do::Wait, 0.3); Put(U, Do::Blink, 0); Put(U, Do::Wait, 3.2); }
			else
			{
				if (!Has(Q, "park_hand")) Put(U, Do::Hand, 1);
				Put(U, Do::Shift, (int)(Has(Q, "park_gear") ? Gear::N : Gear::P)); Put(U, Do::Wait, 0.6);
				if (!Has(Q, "park_engine")) Put(U, Do::Key, Has(Q, "park_gear") ? -1 : 0);
				Put(U, Do::Blink, 0); Put(U, Do::Belt, 0); Put(U, Do::Wait, 0.6);
				if (!Has(Q, "look_out")) { Look(U, See::BackRight); Put(U, Do::Wait, 0.6); }
				Put(U, Do::Door, 1); Put(U, Do::Wait, 1); Put(U, Do::Door, 0); Put(U, Do::Wait, 0.5);
			}
		}
		if (Map.Streets[(size_t)N.On].Id == "坡道" && L.Is == Leg_::Go::Move)     // over the top and down
		{
			const double Top = N.Way > 0 ? 25 : 16;
			const bool Crest = Has(Q, "slow_crest"), Steep = Has(Q, "slow_steep");
			if (N.Way > 0) Put(Group_(std::max(B + 0.1, Top - 2.5)), Do::Shift, (int)Gear::B);
			if (!Crest) Cap_(Along(B) - 12, Along(Top) + 2, 10);
			else Cap_(Along(B) - 12, Along(Top), 15.5);
			if (!Steep) Cap_(Along(Top) + (Crest ? 1.8 : 0), Along(E) + 14, 10);
			else { Cap_(Along(Top) + 2, Along(E), 15.5); Cap_(Along(E), Along(E) + 14, 10); }
		}
		// in the order they come along the street
		std::stable_sort(Q.Todo.begin(), Q.Todo.end(), [](const Group& U, const Group& V) { return U.S < V.S; });
		// first things first: right in front of the railway it stops, and only then thinks of the turn that comes after it
		for (Group& V : Q.Todo) if (V.S == Rail && V.List[0].What == Do::Stop) for (Group& U : Q.Todo)
		{
			if (U.S >= Rail || U.S < Rail - 9 || !std::all_of(U.List.begin(), U.List.end(), [](const Act& K) { return K.What == Do::Look || K.What == Do::Blink; })) continue;
			for (const Act& K : U.List) { const bool Lamp_ = K.What == Do::Blink; const size_t I = Lamp_ ? 1 : V.List.size() - 1; V.List.insert(V.List.begin() + (long)I, K); V.List[I].At = -1; }      // the lamp as soon as it stands
			if (std::any_of(U.List.begin(), U.List.end(), [](const Act& K) { return K.What == Do::Look; })) V.List.insert(V.List.end() - 1, {Do::Wait, -1, 1.1, 0, 0});      // it looks first and moves off then
			U.List.clear();
		}
		for (Group& U : Q.Todo)
		{
			double At = Find(P, Q, U.S, std::max(S0 - 8, 0.0));
			if (U.S < B) At = S0 + U.S - B;
			if (U.S == Rail && !U.List.empty() && U.List[0].What == Do::Stop)  // the lamp of the turn just before it goes off when it stands
				for (; !P.L.Acts.empty() && P.L.Acts.back().What == Do::Blink && P.L.Acts.back().At > At - 4; P.L.Acts.pop_back()) { U.List.insert(U.List.begin() + 1, P.L.Acts.back()); U.List[1].At = -1; }
			for (size_t I = 0; I < U.List.size(); ++I) { Act K = U.List[I]; if (I == 0 || K.At == 0) K.At = At; P.L.Acts.push_back(K); }
		}
		return S0;
	}

	// From the pole at the start, with everything the examiner looks for.
	template <class G> void Leave(Plan& P, Part& Q, double S0, const G& At0) const
	{
		if (!At0("mirrors")) P.Look(See::Room).Look(See::LeftMirror).Look(See::RightMirror).Put(Do::Seen);
		if (!At0("go_signal_none")) P.Blink(-1);
		P.Wait(0.6).Put(Do::Shift, (int)Gear::D).Wait(0.3).Put(Do::Hand, 0).Wait(1.7).Put(Do::Clear, 2);
		if (!At0("look_go")) P.Look(See::BackLeft).Look(See::BackRight).Put(Do::Seen);
		P.Go();
		if (At0("belt")) P.At(S0 + 4).Put(Do::Belt, 1);
		if (!At0("go_signal_none")) P.At(S0 + 19).Blink(0);
		(void)Q;
	}
};
}
