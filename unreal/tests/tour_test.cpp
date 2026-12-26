// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o tour_test tour_test.cpp && ./tour_test
// Whole tests, from the parking place to getting out: without a mistake, with many on purpose, the wrong way and back, stopped and done again. tour_test <number> drives only that one and tells what happened.
#include <atomic>
#include <functional>
#include <map>
#include <set>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Chauffeur.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Words Speech;
static Places Map_;
static Roads Net;
static Tour Way;
static Rules Book;

struct Trip                                     // one whole test and what has to be on its sheet
{
	std::string Id;
	std::vector<Slip> Slips;
	std::vector<std::string> Want;              // "part key"
	int Wrong = 0, Times = 1;                   // here it turns off the way, so often
	bool Ends = false, Keep = false;            // a mistake ends it; it goes on below 70 points
	bool Again = false;                         // stopped, it is taken up again from the last good place, now without a mistake
	double Dt = 1 / 50., Clock = 3;             // frame time; the signals at the start
	bool Any = false;                           // looked at by itself
};
struct Outcome { std::string Got, Story, Heard, Stop; int Score = 0, Losses = 0; bool Over = false, Out = false; double Seconds = 0, Odo = 0; };

static std::string Sorted(std::vector<std::string> V)      // by part, then by name
{
	std::sort(V.begin(), V.end(), [](const std::string& A, const std::string& B) { const int X = std::atoi(A.c_str()), Y = std::atoi(B.c_str()); return X != Y ? X < Y : A < B; });
	std::string S; for (const std::string& Q : V) S += (S.empty() ? "" : ", ") + Q; return S;
}

static Outcome Drive(const Trip& Q)
{
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	Lesson Clean, L = Hand.Whole(Q.Id, Q.Slips, Q.Wrong, Q.Times);
	L.Clock = Q.Clock; L.Exam = !Q.Keep;
	World W(L);
	W.Longest = 1500; W.Speech = &Speech;
	W.Lead.Begin(Way, Net, Map_);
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
	R.Got = Sorted(Got);
	for (const std::string& K : W.Heard) R.Heard += (R.Heard.empty() ? "" : " ") + K;
	R.Story = W.Error + W.Story; R.Score = W.Ex.Paper.Score(); R.Losses = W.Lead.Losses; R.Over = W.Ex.Paper.Ended() != nullptr; R.Out = W.Ex.Done; R.Seconds = W.Seconds; R.Odo = W.Ex.Odo;
	return R;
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
	const bool Laid = Way.Read(Text("routes/route_1.json"), Map_, Net, Speech, Error);
	CHECK(Laid, "%s: %d parts, %.0f m %s", Way.Title.c_str(), (int)Way.Legs.size(), Way.Length(), Error.c_str());
	if (!Read || !Linked || !Spoken || !Laid) return 1;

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

	// every mistake that can be made in some part, spread over a few tests; each of them has to be on the sheet, under its part, and nothing else
	const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
	const auto Named = [](const std::string& What) { return What == "look_blind" ? std::string("look_cross") : What; };
	std::vector<Trip> Trips = {{"nothing wrong", {}, {}}};
	std::vector<Slip> Ends;
	std::map<size_t, std::vector<std::string>> Left;
	std::set<std::string> Kinds;
	for (size_t I = 0; I < Way.Legs.size(); ++I)
		for (const std::string& K : Hand.Can(I)) { Kinds.insert(Named(K)); const Rule* R = Book.Find(Named(K)); if (!R) CHECK(false, "no rule %s", K.c_str()); else if (R->Is == Rule::Kind::Stop) Ends.push_back({(int)I + 1, K}); else Left[I].push_back(K); }
	const std::vector<std::vector<std::string>> Starts = {{"mirrors"}, {"look_go"}, {"go_signal_none"}, {"belt"}, {"seat"}, {"go_signal_kept"}};
	for (size_t Round = 0; !Left.empty() || Round < Starts.size(); ++Round)
	{
		Trip Q; Q.Id = "many mistakes " + std::to_string(Round + 1); Q.Keep = true; Q.Clock = 3 + 7.0 * (double)Round;
		if (Round < Starts.size()) for (const std::string& K : Starts[Round]) { Q.Slips.push_back({0, K}); Q.Want.push_back("1 " + K); Kinds.insert(K); }
		for (auto E = Left.begin(); E != Left.end();)
		{
			const std::string K = E->second.back(); E->second.pop_back();
			Q.Slips.push_back({(int)E->first + 1, K}); Q.Want.push_back(std::to_string(E->first + 1) + " " + Named(K));
			if (E->second.empty()) E = Left.erase(E); else ++E;
		}
		Trips.push_back(Q);
	}
	{ std::set<std::string> Had; for (const Slip& E : Ends) if (E.What != "red" && Had.insert(E.What).second) Trips.push_back({"ended by " + E.What, {E}, {std::to_string(E.Leg) + " " + E.What}, 0, 1, true}); }
	for (size_t I = 0; I < Way.Legs.size(); ++I) if (Way.Legs[I].Is == Leg_::Go::Move && Way.Legs[I].M.Side && !Way.Legs[I].M.Bend && !Way.Legs[I].M.Narrow) Trips.push_back({"the wrong way in part " + std::to_string(I + 1), {}, {}, (int)I + 1});
	int Again3 = 0;
	for (size_t I = 0; I < Way.Legs.size(); ++I)
	{
		const Move& M = Way.Legs[I].M;
		if (Way.Legs[I].Is != Leg_::Go::Move || !M.Side || M.Bend || M.Narrow || !Hand.Again(I)) continue;
		Again3 = (int)I + 1;
		Trips.push_back({"three times the wrong way in part " + std::to_string(I + 1), {}, {std::to_string(I + 1) + " order"}, (int)I + 1, 3, true});
		break;
	}
	Trips.push_back({"too many mistakes", {{0, "belt"}, {5, "turn_signal_none"}, {6, "look_cross"}, {11, "look_left"}, {13, "look_cross"}}, {"1 belt", "5 turn_signal_none", "6 look_cross", "11 look_left", "13 look_cross", "13 below_pass"}, 0, 1, true});
	// stopped and taken up again: what came before stays on the sheet, what came after the place is gone
	{ std::set<std::string> Had; for (const Slip& E : Ends) if (E.What != "red" && Had.insert(E.What).second) { Trip Q; Q.Id = "again after " + E.What; Q.Slips = {{5, "turn_signal_none"}, E}; Q.Want = {"5 turn_signal_none"}; Q.Again = true; Trips.push_back(Q); } }
	{ Trip Q; Q.Id = "again after the points were gone"; Q.Slips = {{0, "belt"}, {5, "turn_signal_none"}, {6, "look_cross"}, {11, "look_left"}, {13, "look_cross"}}; Q.Want = {"1 belt", "5 turn_signal_none", "6 look_cross", "11 look_left"}; Q.Again = true; Trips.push_back(Q); }
	{ Trip Q; Q.Id = "again after three wrong turns"; Q.Wrong = Again3; Q.Times = 3; Q.Again = true; Trips.push_back(Q); }
	// a red lamp: when it comes there depends on when it set out
	const size_t Red0 = Trips.size();
	int RedAt = 0; for (const Slip& E : Ends) if (E.What == "red" && !RedAt) RedAt = E.Leg;
	for (int K = 0; K < 6; ++K) { Trip Q; Q.Id = "past the signal without a look, " + std::to_string(K * 8) + " s"; Q.Slips = {{RedAt, "red"}}; Q.Clock = K * 8; Q.Any = true; Trips.push_back(Q); }
	const size_t Red1 = Trips.size();
	for (const double Fps : {30.0, 144.0}) { Trip Q = Trips[0]; Q.Id += " at " + std::to_string((int)Fps) + " fps"; Q.Dt = 1 / Fps; Trips.push_back(Q); Q = Trips[2]; Q.Id += " at " + std::to_string((int)Fps) + " fps"; Q.Dt = 1 / Fps; Trips.push_back(Q); }
	for (const double Clock : {11.0, 19.0, 27.0, 35.0, 43.0}) { Trip Q = Trips[0]; Q.Id += ", signals " + std::to_string((int)Clock) + " s on"; Q.Clock = Clock; Trips.push_back(Q); }

	const size_t Only = N > 1 ? (size_t)std::atoi(V[1]) : 0;
	World::Verbose = N > 2;
	std::vector<Outcome> Done(Trips.size());
	std::atomic<size_t> Next{0};
	std::vector<std::thread> Crew;
	for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency() / 2); ++I) Crew.emplace_back([&] { for (size_t K; (K = Next++) < Trips.size();) if (!Only || Only == K + 1) Done[K] = Drive(Trips[K]); });
	for (std::thread& T : Crew) T.join();
	for (size_t I = 0; I < Trips.size(); ++I)
	{
		if (Only && Only != I + 1) continue;
		const Trip& Q = Trips[I]; const Outcome& R = Done[I];
		const std::string Want = Sorted(Q.Want);
		const bool Right = R.Got == Want && R.Out == !Q.Ends && R.Over == Q.Ends && (Q.Again ? R.Losses < std::max(Q.Times, 1) : R.Losses == (Q.Wrong ? Q.Times : 0)) && R.Heard.find('?') == std::string::npos && R.Stop.empty() == !Q.Again;
		if (Q.Any) { if (Only) std::printf("%s", R.Story.c_str()); continue; }
		CHECK(Right, "%2d %s: %d points, %.0f m in %.0f s, lost %d times: %s", (int)I + 1, Q.Id.c_str(), R.Score, R.Odo, R.Seconds, R.Losses, R.Got.empty() ? "nothing" : R.Got.c_str());
		if (!Right) std::printf("      wanted: %s\n", Want.c_str());
		if (Only || !Right) std::printf("%s", R.Story.c_str());
	}
	if (!Only)
	{
		int Reds = 0; bool Odd = false;
		for (size_t I = Red0; I < Red1; ++I) { const std::string Leg = std::to_string(RedAt); if (Done[I].Got == Leg + " red" && Done[I].Over) ++Reds; else Odd |= !(Done[I].Got.empty() || Done[I].Got == Leg + " amber") || Done[I].Over; }
		CHECK(Reds > 0 && !Odd, "past the signal in part %d without a look: %d of %d times it was red, and that ended the test", RedAt, Reds, (int)(Red1 - Red0));
		std::string Left;
		for (const std::string& K : OnlyInTour()) { bool Shown = false; for (const Outcome& R : Done) Shown |= R.Got.find(" " + K) != std::string::npos; if (!Shown) Left += " " + K; }
		CHECK(Left.empty(), "what only a whole test can show was shown%s", Left.empty() ? "" : (", but not:" + Left).c_str());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
