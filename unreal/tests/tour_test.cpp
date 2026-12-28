// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o tour_test tour_test.cpp && ./tour_test
// Whole tests, from the parking place to getting out: without a mistake, with many on purpose, the wrong way and back, stopped and done again. tour_test <way> [test] drives only that one and tells what happened.
#include <atomic>
#include <functional>
#include <map>
#include <set>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Chart.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Trips.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Words Speech;
static Places Map_;
static Roads Net;
static Tour Way;
static Rules Book;

struct Outcome { std::string Got, Story, Heard, Stop; int Score = 0, Losses = 0; bool Over = false, Out = false; double Seconds = 0, Odo = 0, Nearest = 1e9; };

static Outcome Drive(const Trip& Q, unsigned Seed = 0)
{
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	Lesson Clean, L = Hand.Whole(Q.Id, Q.Slips, Q.Wrong, Q.Times);
	L.Clock = Q.Clock; L.Exam = !Q.Keep;
	World W(L);
	W.Longest = 1500; W.Speech = &Speech; W.Ring = Q.Rings;
	W.Lead.Begin(Way, Net, Map_);
	if (Seed) { W.Join(4 + Seed % 2, 2, Seed); W.Longest = 2600; }
	if (Seed % 3 == 2) W.C.Grip = 0.7;                                       // it rains
	for (const Slip& S : Q.Slips) if (S.What == "seat") W.Fits = false;
	W.Run(Q.Dt);
	Outcome R;
	if (Q.Again && W.Ex.Paper.Ended())
	{
		R.Stop = W.Ex.Paper.Ended()->R->Key;
		const Bookmark* B = W.Marks.Last(W.Ex.Odo);
		Clean = Hand.Whole(Q.Id, {}, Q.Wrong, B ? B->Lead.Losses : 0);        // the same way up to there
		if (W.Again(Clean)) { W.Longest += W.Seconds; W.Run(Q.Dt); }
	}
	std::vector<std::string> Got;
	for (const Fault& F : W.Ex.Paper.List) Got.push_back(std::to_string(F.At.Leg) + " " + F.R->Key);
	R.Got = Trips::Sorted(Got);
	for (const std::string& K : W.Heard) R.Heard += (R.Heard.empty() ? "" : " ") + K;
	R.Story = W.Error + W.Story; R.Score = W.Ex.Paper.Score(); R.Losses = W.Lead.Losses; R.Over = W.Ex.Paper.Ended() != nullptr; R.Out = W.Ex.Done; R.Seconds = W.Seconds; R.Odo = W.Ex.Odo; R.Nearest = W.Nearest;
	return R;
}

// One way: what the plan asks of it, and all the tests along it.
// The words for a turn end while there is still time to signal 30 m before it, also for somebody who does not know the way.
// After a wrong turn the next one can be so near that nobody could tell it in time: who then signals soon after the words is not late, who does not is.
static void ToldLate(int Number)
{
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	std::string Torn;                                                         // the scripts themselves, wrong in each part
	for (int Leg = 0; Leg <= (int)Way.Legs.size(); ++Leg)
	{
		const Lesson L = Hand.Whole("", {}, Leg, 1);
		double Long = 0; for (const Outline& O : L.Ways) for (size_t I = 1; I < O.size(); ++I) Long += std::hypot(O[I].first - O[I - 1].first, O[I].second - O[I - 1].second);
		for (const Outline& O : L.Ways) for (size_t I = 1; I + 1 < O.size(); ++I)      // a bend and a shift that did not find room side by side go back a little
			if (const double A = std::abs(Wrap(std::atan2(O[I + 1].second - O[I].second, O[I + 1].first - O[I].first) - std::atan2(O[I].second - O[I - 1].second, O[I].first - O[I - 1].first))); A > 0.6)
			{ char Q[90]; std::snprintf(Q, sizeof Q, "\n      %d: %.0f deg at (%.1f, %.1f)", Leg, A * 57.3, O[I].first, O[I].second); Torn += Q; }
		if (L.Ways.empty() || !(Long > 1500 && Long < 5000)) Torn += " " + std::to_string(Leg) + ": " + std::to_string(Long) + " m";
	}
	CHECK(Torn.empty(), "way %d: a wrong turn in each part has a way back that stays on the course%s", Number, Torn.c_str());
	std::string Silent;                                                       // past the S or the crank, or the wrong way out of it, where the street ends after a few metres: nobody is blamed for what was not said
	int Outs = 0;
	for (int Leg = 1; Leg <= (int)Way.Legs.size(); ++Leg)
	{
		const Leg_& Q = Way.Legs[(size_t)Leg - 1];
		if (Q.Is != Leg_::Go::Move || (Q.M.From.On < (int)Map_.Streets.size() && Q.M.To.On < (int)Map_.Streets.size())) continue;
		const Lesson L = Hand.Whole("", {}, Leg, 1);
		World W(L);
		W.Longest = 2600; W.Speech = &Speech; W.Lead.Begin(Way, Net, Map_);
		while (W.Step(0.02) && W.Ex.Leg <= Leg && !W.Lead.Lost) {}
		++Outs;
		if (const Fault* F = W.Ex.Paper.Ended(); F && F->R->Key == "order") Silent += " part " + std::to_string(Leg);
	}
	CHECK(Outs == 4 && Silent.empty(), "way %d: %d times past a narrow passage or the wrong way out, not held against anybody before a new instruction%s", Number, Outs, Silent.c_str());
	int Found = 0, Late = 0; std::string Unfair;
	for (int Leg = 1; Leg < (int)Way.Legs.size() && Found < 2; ++Leg)
	{
		const Leg_& Q = Way.Legs[(size_t)Leg - 1];
		if (Q.Is != Leg_::Go::Move || Q.M.Bend || Q.M.From.On >= (int)Map_.Streets.size()) continue;
		const Lesson L = Hand.Whole("lost", {}, Leg, 1);
		if (L.Ways.empty()) continue;
		for (const double Wait : {3.5, 15.0})
		{
			World W(L);
			W.Longest = 2600; W.Speech = &Speech; W.Lead.Begin(Way, Net, Map_);
			double Told = -1; int Side = 0; size_t Left = 0, Lines = 0; bool Near = false;
			W.Meddle = [&](Orders&, double) { if (Told >= 0) W.Blinker = W.Seconds > Told + Wait ? Side : 0; };
			while (W.Step(0.02))
			{
				if (Told < 0 && W.Lead.Lost)
				{
					const Stand_ C = W.Ex.At(); const Move& M = W.Lead.Back.front();
					Near = !M.Bend && M.Side && !M.Narrow && C.On == M.From.On && M.S - C.S < 34 && M.S - C.S > 10;      // nearer than that the lamp of the script itself is on already
					if (!Near) break;
					Told = W.Seconds; Side = M.Side; Left = W.Lead.Back.size(); Lines = W.Ex.Paper.List.size();
				}
				if (Told >= 0 && (W.Lead.Back.size() != Left || W.Seconds > Told + 60)) { W.Meddle = nullptr; W.Blinker = 0; for (int I = 0; I < 100; ++I) W.Step(0.02); break; }
			}
			if (!Near) break;
			std::string Got;                                                      // the lamp of the turn before is put out here: not its business
			for (size_t I = Lines; I < W.Ex.Paper.List.size(); ++I) { const std::string& K = W.Ex.Paper.List[I].R->Key; if ((K.rfind("turn_signal", 0) == 0 && K != "turn_signal_kept") || K.rfind("cross_", 0) == 0 || K == "left_open") Got += " " + K; }
			if (Wait < 5) { ++Found; if (!Got.empty()) Unfair += "\n      after part " + std::to_string(Leg) + ":" + Got; }
			else Late += Got.find("turn_signal") != std::string::npos;
		}
	}
	CHECK(Found >= 1 && Unfair.empty() && Late >= 1, "way %d: a turn told late is not judged as late, %d of them, and a lamp that comes much later is, %d%s", Number, Found, Late, Unfair.c_str());
}
static void InTime(int Number)
{
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	const Lesson L = Hand.Whole("", {});
	World W(L);
	W.Longest = 2600; W.Speech = &Speech; W.Lead.Begin(Way, Net, Map_);
	const std::vector<Leg_>& All = Way.Legs;
	size_t Seen = 0, To = 0; std::string Key, Late; double Least = 1e9; int Turns = 0, Pairs = 0; bool Open = false, Next = false;
	const auto Left = [&]
	{
		const Stand_ C = W.Ex.At(); const Leg_& Q = All[W.Lead.At];
		double Far = !C.In && C.On == Q.M.From.On && C.Way == Q.M.From.Way ? Q.M.S - C.S : Q.Length();
		for (size_t I = W.Lead.At + 1; I <= To; ++I) Far += (All[I - 1].Is == Leg_::Go::Move ? All[I - 1].M.Wide : 0) + All[I].Length();
		return Far;
	};
	const auto Close = [&]
	{
		if (!Open) return;
		Open = false; ++Turns;
		if (All[To].M.From.On >= (int)Map_.Streets.size() || W.C.U < 0.1) return;        // out of the S and the crank at walking pace; or still waiting before the turn
		const double S = W.Lead.At > To ? -9 : (Left() - (All[To].Is == Leg_::Go::Pole ? 20 : std::min(30.0, All[To].Length()))) / std::max(W.C.U, 2.5);      // not before the turn in front of it is over
		Least = std::min(Least, S);
		if (S < 1.5) Late += "\n      part " + std::to_string(To + 1) + " " + All[To].At + ": " + Key + " " + std::to_string(S) + " s";
	};
	const auto Turn = [&] { while (To < All.size() && All[To].Is == Leg_::Go::Move && (All[To].M.Bend || All[To].M.Side == 0)) ++To; };
	while (W.Step(0.02))
	{
		if (W.Talk <= 0) Close();
		for (; Seen < W.Heard.size(); ++Seen)
		{
			const std::string& K = W.Heard[Seen];
			if (W.Lead.Is != Guide::Stage::Drive || K == "begin" || K.rfind("hill_", 0) == 0 || K.rfind("speed", 0) == 0) continue;
			Close();
			if (K.rfind("after_", 0) == 0) { Next = true; ++Pairs; continue; }
			To = W.Lead.At; Turn(); if (Next) { ++To; Turn(); }
			Next = false; Open = To < All.size(); Key = K;
		}
	}
	CHECK(Late.empty() && Turns > 10, "way %d: %d turns asked for, %d of them together with the one before, at the latest %.1f s before the lamp is due%s", Number, Turns, Pairs, Least, Late.c_str());
}

// Whoever does everything right with a person's unsteady hands, among cars and people, passes: a few centimetres and a late lamp may cost points, but nothing ends it.
static void ByHand(int Number)
{
	const int Many = 8;
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	std::vector<std::pair<int, std::string>> Got((size_t)Many);
	std::atomic<int> Turn{0};
	std::vector<std::thread> Crew;
	for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency()); ++I) Crew.emplace_back([&] { for (int K; (K = Turn++) < Many;)
	{
		Person Who((unsigned)(Number * 100 + K) * 7919 + 13, 0.6);
		Lesson L = Hand.Whole("", {}, K % 2 ? 2 + K * 4 : 0, 1);             // every other one takes a wrong turn as well
		Who.Script(L); L.Clock = K * 6;
		World W(L);
		W.Longest = 2600; W.Speech = &Speech; W.Who = &Who; W.Lead.Begin(Way, Net, Map_);
		if (K % 2) W.Join(4, 2, (unsigned)K + 1);
		W.Run(0.02);
		std::string Text_; for (const Fault& F : W.Ex.Paper.List) Text_ += " " + F.R->Key;
		if (!W.Ex.Done) { char Q[120]; std::snprintf(Q, sizeof Q, " at (%.1f, %.1f) %.0f deg", W.C.X, W.C.Y, W.C.Yaw * 57.3); Text_ += Q; }
		if (!W.Ex.Done) Text_ += " (not finished)";
		Got[(size_t)K] = {W.Ex.Paper.Passed() && W.Ex.Done ? W.Ex.Paper.Score() : 0, Text_};
	} });
	for (std::thread& T : Crew) T.join();
	int Passed = 0, Least = 100; std::string All;
	for (const auto& [S, T] : Got) { Passed += S >= 80; Least = std::min(Least, S); if (!T.empty()) All += "\n      " + std::to_string(S) + ":" + T; }
	CHECK(Passed >= Many - 1, "way %d by unsteady hands: %d of %d pass with 80 or more, the worst has %d%s", Number, Passed, Many, Least, All.c_str());
}

static void Route_(int Number, const std::string& Page, size_t Only, std::set<std::string>& Kinds)
{
	std::string Error;
	const bool Laid = Way.Read(Page, Map_, Net, Speech, Error);
	CHECK(Laid, "%s: %d parts, %.0f m %s", Way.Title.c_str(), (int)Way.Legs.size(), Way.Length(), Error.c_str());
	if (!Laid) return;
	if (!Only) { InTime(Number); ToldLate(Number); ByHand(Number); }
	{
		// what the plan asks of a way
		int Bends = 0, Signs = 0, Lefts = 0, Rights = 0, WideL = 0, WideR = 0, Signals = 0, Rails = 0, S = 0, Cranks = 0, Hills = 0, Halts = 0, Things = 0, Told = 0, Zebras = 0;
		for (const Leg_& L : Way.Legs)
		{
			const Node N = L.M.From;
			if (N.On >= (int)Map_.Streets.size()) { (Map_.Narrows[(size_t)N.On - Map_.Streets.size()]->Middle[1].R > 0 ? S : Cranks) += 1; continue; }
			const Street& R = Map_.Streets[(size_t)N.On];
			const bool Move_ = L.Is == Leg_::Go::Move, Turn = Move_ && !L.M.Bend && L.M.Side;
			Bends += Move_ && L.M.Bend && L.M.Id.find("弯道") != std::string::npos; Halts += L.Is == Leg_::Go::Halt; Hills += L.At == "坡道北口"; Told += L.Speed >= 0;
			if (Turn) { (L.M.Side > 0 ? Lefts : Rights) += 1; if (L.Length() > 45) (L.M.Side > 0 ? WideL : WideR) += 1; }
			for (const StopLine& Q : Map_.Lines) if (Q.On == N.On && Q.Way == N.Way && Q.S > L.Begin && Q.S < L.M.S + 1) (Q.Is == StopLine::Kind::Sign ? Signs : Q.Is == StopLine::Kind::Rail ? Rails : Signals) += 1;
			for (const Block& B : Map_.Blocks) { const double At = N.Way > 0 ? B.From : R.L - B.To; if (B.On == N.On && B.Side == N.Way && At > L.Begin && At < L.M.S) ++Things; }
			for (const Solid& Z : Map_.Zebras) { const double At = R.Along(Z.X, Z.Y, N.Way); if (std::abs(R.Left(Z.X, Z.Y, 1)) < 1.5 && At > L.Begin && At < L.M.S + (Move_ && !L.M.Bend && !L.M.Side ? L.M.Wide : 0)) ++Zebras; }
		}
		CHECK(Bends >= 4 && Signs >= 2 && Lefts >= 3 && Rights >= 3 && WideL >= 2 && WideR >= 2 && Signals >= 1 && Zebras >= 2 && Rails >= 1 && S == 1 && Cranks == 1 && Hills >= 1 && Halts >= 1 && Things >= 2 && Told >= 1 && Told <= 3 && Way.Length() >= 2000,
			"the way has all it needs: %d outer bends, %d stop signs, %d left and %d right turns (%d and %d with room to change lanes), %d signals, %d zebras, %d level crossing, %d S, %d crank, %d slope with %d stop, %d obstacles, %d told speeds", Bends, Signs, Lefts, Rights, WideL, WideR, Signals, Zebras, Rails, S, Cranks, Hills, Halts, Things, Told);
	}

	{
		Chart C; C.Draw(Way, Map_);                                           // the line on the map stays on the road and is as long as the way
		std::string Off;
		double Turn = 0; size_t At = 0;
		for (double Q = 0; Q < C.Long(); Q += 0.5) { const Point P = C.Spot(Q, At); for (const Island& I : Yard_.Islands) if (I.Inside(P.first, P.second) && Off.size() < 90) Off += " " + I.Id + " at " + std::to_string((int)P.first) + "," + std::to_string((int)P.second); }
		for (size_t I = 2; I < C.Line.size(); ++I)
		{
			const Point &P = C.Line[I - 2], &Q = C.Line[I - 1], &Z = C.Line[I];
			if (std::hypot(Q.first - P.first, Q.second - P.second) < 0.3 || std::hypot(Z.first - Q.first, Z.second - Q.second) < 0.3) continue;
			Turn = std::max(Turn, std::abs(Wrap(std::atan2(Z.second - Q.second, Z.first - Q.first) - std::atan2(Q.second - P.second, Q.first - P.first))));
		}
		int Turns = 0; for (const Leg_& L : Way.Legs) Turns += L.Is != Leg_::Go::Move || (!L.M.Bend && L.M.Side);
		CHECK(Off.empty() && std::abs(C.Long() / Way.Length() - 1) < 0.05 && Turn < 1.65 && (int)C.Pins.size() >= Turns + 1 && C.Pins.back().At + 1 == C.Line.size(), "on the map: %.0f m, %d things to do, sharpest corner %.0f deg%s", C.Long(), (int)C.Pins.size(), Turn * 57.3, Off.c_str());
	}

	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	const Trips All(Hand, Book);
	CHECK(All.Error.empty(), "%d whole tests, %d in the game%s", (int)All.List.size(), All.Games(), All.Error.c_str());
	// The examiner is the same on every way: all the mistakes are made on the first one. On the others the drive without a mistake and what the guide does count; a learner who has just been led back may turn in badly.
	const auto Skip = [&](const Trip& Q) { return Number > 1 && (Q.Any || Q.Id.find("many mistakes") != std::string::npos); };
	std::vector<Outcome> Done(All.List.size());
	std::atomic<size_t> Next{0};
	std::vector<std::thread> Crew;
	for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency() / 2); ++I) Crew.emplace_back([&] { for (size_t K; (K = Next++) < All.List.size();) if (Only ? Only == K + 1 : !Skip(All.List[K])) Done[K] = Drive(All.List[K]); });
	for (std::thread& T : Crew) T.join();
	for (size_t I = 0; I < All.List.size(); ++I)
	{
		if (Only ? Only != I + 1 : Skip(All.List[I])) continue;
		const Trip& Q = All.List[I]; const Outcome& R = Done[I];
		const std::string Want = Trips::Sorted(Q.Want), Last = Q.Want.empty() ? "" : Q.Want.back();
		const bool Same = Number == 1 || (!Q.Wrong && !Q.Ends && !Q.Again) ? R.Got == Want : Q.Again || R.Got.find(Last) != std::string::npos;
		const bool Right = Same && R.Out == !Q.Ends && R.Over == Q.Ends && (Q.Again ? R.Losses < std::max(Q.Times, 1) : R.Losses == (Q.Wrong ? Q.Times : 0)) && R.Heard.find('?') == std::string::npos && R.Stop.empty() == !Q.Again;
		if (Q.Any) { if (Only) std::printf("%s", R.Story.c_str()); continue; }
		CHECK(Right, "way %d, %2d %s: %d points, %.0f m in %.0f s, lost %d times: %s", Number, (int)I + 1, Q.Id.c_str(), R.Score, R.Odo, R.Seconds, R.Losses, R.Got.empty() ? "nothing" : R.Got.c_str());
		if (!Right) std::printf("      wanted: %s\n", Want.c_str());
		if (Only || !Right) std::printf("%s", R.Story.c_str());
	}
	{                                                                         // the same without a mistake, with other cars and people about: they cost time and nothing else
		const size_t Several = Only ? 0 : 6;
		std::vector<Outcome> R(Only > 1000 ? 1 : Several);
		std::atomic<size_t> Now{0};
		std::vector<std::thread> Band;
		Trip Q = All.List[0]; Q.Rings = true;
		for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency() / 2); ++I) Band.emplace_back([&] { for (size_t K; (K = Now++) < R.size();) R[K] = Drive(Q, Only > 1000 ? (unsigned)(Only - 1000) : (unsigned)(K + 1)); });
		for (std::thread& T : Band) T.join();
		for (size_t K = 0; K < R.size(); ++K)
		{
			const bool Right = R[K].Got.empty() && R[K].Out && !R[K].Over && R[K].Losses == 0 && R[K].Nearest > 0.1;
			CHECK(Right, "way %d among others, %d: %d points, %.0f m in %.0f s, never nearer than %.2f m: %s", Number, (int)K + 1, R[K].Score, R[K].Odo, R[K].Seconds, R[K].Nearest, R[K].Got.empty() ? "nothing" : R[K].Got.c_str());
			if (Only || !Right) std::printf("%s", R[K].Story.c_str());
		}
	}
	if (!Only && Number == 1)
	{
		int Reds = 0; bool Odd = false;
		for (size_t I = All.Red0; I < All.Red1; ++I) { const std::string Leg = std::to_string(All.RedAt); if (Done[I].Got == Leg + " red" && Done[I].Over) ++Reds; else Odd |= !((Done[I].Got.empty() && !Done[I].Over) || (Done[I].Got == Leg + " amber" && Done[I].Over)); }      // or it had just turned yellow, which ends it as well
		if (Reds < 1 || Odd) for (size_t I = All.Red0; I < All.Red1; ++I) std::printf("      %s%s\n", Done[I].Got.empty() ? "nothing" : Done[I].Got.c_str(), Done[I].Over ? ", ended" : "");
		CHECK(Reds > 0 && !Odd, "past the signal in part %d without a look: %d of %d times it was red, and that ended the test", All.RedAt, Reds, (int)(All.Red1 - All.Red0));
	}
	for (const Outcome& R : Done) for (const std::string& K : OnlyInTour()) if (R.Got.find(" " + K) != std::string::npos) Kinds.insert(K);
}

int main(int N, char** V)
{
	std::string Error;
	bool Read = Load(Error);
	CHECK(Read, "car and course are read %s", Error.c_str());
	Json J;
	Read = Read && Json::Parse(CourseText, J, Error) && Map_.Read(CourseText, Yard_, Error) && Book.Read(PointsText, Error);
	CHECK(Read, "places and points %s", Error.c_str());
	Net.Hills = Yard_.Ramps;
	const bool Linked = Net.Read(J["judge"]["links"], Map_, Error);
	CHECK(Linked, "%d ways from one street into another %s", (int)Net.All.size(), Error.c_str());
	const bool Spoken = Speech.Read(Text("words.csv"), Error);
	CHECK(Spoken, "the examiner knows %d sentences %s", (int)Speech.All.size(), Error.c_str());
	if (!Read || !Linked || !Spoken) return 1;
	std::string Mute;
	for (const Rule& R : Book.All) if (R.Is == Rule::Kind::Stop && !Speech.Find("stop_" + R.Key)) Mute += " " + R.Key;
	CHECK(Mute.empty(), "the examiner says why, whatever ends the test%s", Mute.c_str());
	const int OnlyWay = N > 1 ? std::atoi(V[1]) : 0;
	const size_t Only = N > 2 ? (size_t)std::atoi(V[2]) : 0;
	World::Verbose = N > 3;
	if (N > 5) { World::CarsFrom = std::atof(V[4]); World::CarsTo = std::atof(V[5]); }

	{
		Crossing R; R.Quiet = 3;
		double Quiet = 0, Loud = 0, Shut = 0, Late = -1, Low = 1; int Times = 0; bool Was = false, Both[3] = {};
		for (double T = 0; T < 3600; T += 0.02)
		{
			R.Step(0.02, false);
			if (R.Rings() && !Was) { ++Times; Late = 0; }
			if (R.Rings() && !R.Closed()) Late += 0.02;
			Was = R.Rings(); (Was ? Loud : Quiet) += 0.02; if (R.Arm <= 0) Shut += 0.02; Low = std::min(Low, R.Arm); Both[R.Lamp()] = true;
		}
		CHECK(Times > 40 && Times < 75 && Loud / 3600 > 0.15 && Loud / 3600 < 0.35 && Shut > Times * 5 && Low == 0 && Late > 1 && Late < 2 && Both[0] && Both[1] && Both[2], "the level crossing rings %d times an hour, %.0f s each, its arms are down for %.0f s", Times, Loud / Times, Shut / Times);
		R.Quiet = 0.1; R.Rang = 0; for (int I = 0; I < 500; ++I) R.Step(0.02, true);
		const bool Held = !R.Rings(); R.Step(0.02, false);
		CHECK(Held && R.Rings(), "it does not begin right in front of a car");
		R.Set(Crossing::Mode::Off); for (int I = 0; I < 9000; ++I) R.Step(0.02, false);
		const bool Off = !R.Rings() && !R.Closed(); R.Set(Crossing::Mode::On); for (int I = 0; I < 9000; ++I) R.Step(0.02, false);
		CHECK(Off && R.Closed() && R.Arm == 0, "off it stays open, on it stays shut");
	}
	int Ways = 0;
	std::set<std::string> Kinds;
	for (int R = 1; R < 100; ++R) { const std::string Page = Text(("routes/route_" + std::to_string(R) + ".json").c_str()); if (Page.empty()) break; ++Ways; if (!OnlyWay || OnlyWay == R) Route_(R, Page, Only, Kinds); }
	CHECK(Ways >= 3, "%d ways to draw from", Ways);
	if (!Only && OnlyWay < 2)                                                  // every mistake is made on the first way
	{
		std::string Left;
		for (const std::string& K : OnlyInTour()) if (!Kinds.count(K)) Left += " " + K;
		CHECK(Left.empty(), "what only a whole test can show was shown%s", Left.empty() ? "" : (", but not:" + Left).c_str());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
