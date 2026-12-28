// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o practice_test practice_test.cpp && ./practice_test
// Learning the rules: the cards and steps of every item against drives that do them, the replay of every mistake the examiner knows, the book of mistakes, the questions. practice_test <item> tells how its steps went.
#include <atomic>
#include <map>
#include <set>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Buttons.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Practice.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Rules Book;
static Items All;
static Advice Right;
static Quiz Asks;
static Words Speech;
static Places Map_;
static Roads Net;
static Tour Way;

static size_t Letters(const std::string& S) { size_t N = 0; for (const char C : S) N += (C & 0xC0) != 0x80; return N; }

// One drive with a drill going on beside it.
struct Drilled { std::string Story; int Missed = 99; bool Over = false; };
static void Follow(World& W, Drill& D, Boarding& Board, std::string& Story)
{
	Moment M;
	M.C = &W.C; M.G = &W.G; M.D = &W.D; M.Hand = W.Hand; M.Blinker = W.Blinker; M.Brake = 0;
	const size_t Was = D.At;
	if (!D.Step(M, W.Ex, W.Y.Clock, Board)) return;
	for (size_t I = Was; I < D.At; ++I) { char Q[300]; std::snprintf(Q, sizeof Q, "      %6.2f s  (%.1f, %.1f) %s %s\n", W.Ex.T, W.C.X, W.C.Y, D.Marks[I] == Drill::Mark::Done ? "done  " : "MISSED", D.What->Steps[I].Say.c_str()); Story += Q; }
}

// The accelerator is down and nothing happens: what the player is told, one thing after the other.
static void Stuck_()
{
	const auto Has = [](const char* S, const char* What) { return S && std::string(S).find(What) != std::string::npos; };
	const auto Ride = [](Stuck& S, const Car& C, const Dash& D, bool Hand, double Gas, double Brake, double Seconds, bool Beginner = false, double Patience = 0.5) { for (double T = 0; T < Seconds; T += 0.02) S.Step(C, D, Hand, Gas, Brake, Patience, Beginner, 0.02); };
	Car C; C.S = School; C.G = Gear::P; Dash D; Stuck S;
	Ride(S, C, D, true, 0, 0, 20); CHECK(!S.Says, "standing in P is nothing to be told about");
	Ride(S, C, D, true, 0.4, 0, 0.3); const bool Early = S.Says; Ride(S, C, D, true, 0.4, 0, 0.4); CHECK(!Early && Has(S.Says, "P 挡") && Has(S.Says, "{brake}") && Has(S.Says, "{to_d}"), "the accelerator in P: %s", S.Says ? Buttons::Fill(S.Says, Buttons::Set::PlayStation).c_str() : "nothing");
	Ride(S, C, D, true, 0, 0.3, 1); CHECK(Has(S.Says, "P 挡") && !Has(S.Says, "{brake}"), "with the foot on the brake only what is left: %s", S.Says ? Buttons::Fill(S.Says, Buttons::Set::Keys).c_str() : "nothing");
	C.G = Gear::N; Ride(S, C, D, true, 0, 0.3, 0.1); const bool N = Has(S.Says, "N 挡"); C.G = Gear::D; Ride(S, C, D, true, 0, 0.3, 0.1); CHECK(N && Has(S.Says, "{hand}"), "then the next thing: N, and the handbrake");
	Ride(S, C, D, false, 0, 0.3, 0.1); CHECK(!S.Says, "and nothing more once it can go");
	Ride(S, C, D, true, 0.3, 0, 2.5); const bool Soon = S.Says; Ride(S, C, D, true, 0.3, 0, 1); CHECK(!Soon && Has(S.Says, "手刹"), "on a slope the accelerator may come before the handbrake");
	S.Reset(); C.G = Gear::P; Ride(S, C, D, true, 0.4, 0, 2, false, 3); const bool Test = S.Says; Ride(S, C, D, true, 0.4, 0, 1.2, false, 3); CHECK(!Test && S.Says, "in a test it takes three seconds");
	Ride(S, C, D, true, 0, 0, 9); CHECK(!S.Says, "and goes away when the foot is off");
	S.Reset(); Ride(S, C, D, true, 0, 0, 2, true); const bool Placed = S.Says; C.G = Gear::D; C.U = 2; Ride(S, C, D, false, 0.2, 0, 1, true); C.U = 0; C.G = Gear::P; Ride(S, C, D, true, 0, 0, 5, true); CHECK(Placed && !S.Says, "a beginner is told at once how to get going, but not again when parked after the drive");
	D.Key = Dash::Power::Off; Ride(S, C, D, true, 0.4, 0, 1); CHECK(Has(S.Says, "{start}"), "the engine is off: %s", S.Says ? Buttons::Fill(S.Says, Buttons::Set::Xbox).c_str() : "nothing");
	std::string Wrong; CHECK(Buttons::Fill("a {brake}{x} b {", Buttons::Set::Keys, &Wrong) == "a S{x} b {" && Wrong == " x", "an unknown button stays as it is");
}

int main(int N, char** V)
{
	std::string Error;
	bool Read = Load(Error);
	Json J;
	Read = Read && Json::Parse(CourseText, J, Error) && Map_.Read(CourseText, Yard_, Error) && Book.Read(PointsText, Error) && Speech.Read(Text("words.csv"), Error);
	Net.Hills = Yard_.Ramps;
	Read = Read && Net.Read(J["judge"]["links"], Map_, Error) && Way.Read(Text("routes/route_1.json"), Map_, Net, Speech, Error);
	CHECK(Read, "car, course, points and route are read %s", Error.c_str());
	const bool Listed = All.Read(Text("practice.json"), Error);
	CHECK(Listed, "%d items to practise%s", (int)All.All.size(), Error.c_str());
	const bool Advised = Right.Read(Text("right.csv"), Book, All, Error);
	CHECK(Advised, "the right way for %d rules, for every one that is judged%s", (int)Right.All.size(), Error.c_str());
	const bool Asked = Asks.Read(Text("quiz.csv"), Book, Error);
	CHECK(Asked, "%d questions%s", (int)Asks.All.size(), Error.c_str());
	if (!Read || !Listed || !Advised || !Asked) return 1;
	const std::string Only = N > 1 ? V[1] : "";

	if (Only.empty())
	{
		Stuck_();
		size_t Long = 0; std::string Unknown, Raw;
		for (const Item& I : All.All)
		{
			for (const std::string& C : I.Card) Long = std::max(Long, Letters(C));
			for (const Step_& S : I.Steps) for (const Buttons::Set Is : {Buttons::Set::PlayStation, Buttons::Set::Xbox, Buttons::Set::Keys})
			{
				Long = std::max(Long, Letters(Buttons::Fill(S.Say, Is, &Unknown)));
				for (const char* Name : {"LT", "RT", "LB", "RB", "L1", "R1", "L2", "R2", "十字键", "摇杆", "菜单键"}) if (S.Say.find(Name) != std::string::npos) Raw += " " + I.Id + ": " + S.Say + ";";
			}
		}
		CHECK(Unknown.empty() && Raw.empty(), "the steps name every button by what it does, so that keyboard and pads get their own names%s%s", Unknown.c_str(), Raw.c_str());
		CHECK(Long <= 40, "no line of a card or step is longer than %d letters", (int)Long);
		std::string Off;
		for (const Item& I : All.All) { double Best = 1e9; for (const Street& R : Map_.Streets) for (const int W : {1, -1}) if (std::abs(Wrap(I.Yaw - R.Heading(W))) < 0.1 && R.Along(I.X, I.Y, W) > 0 && R.Along(I.X, I.Y, W) < R.L) Best = std::min(Best, std::abs(R.Left(I.X, I.Y, W) - (R.Side(W) - 1.695 / 2 - (I.Foot || I.Cold ? 0.3 : 0.9)))); if (Best > 1.4 && I.Id != "reverse") Off += " " + I.Id; }      // that one is practised between the bays
		CHECK(Off.empty(), "every item begins on the left side of a street%s", Off.c_str());
		std::string Plain;
		for (const Rule& R : Book.All) if (R.Is != Rule::Kind::Later) { bool Known = false; for (const Quiz::Question& Q : Asks.All) Known |= std::find(Q.Keys.begin(), Q.Keys.end(), R.Key) != Q.Keys.end(); if (!Known) Plain += " " + R.Key; }
		CHECK(Plain.empty(), "a question about every rule that is judged%s", Plain.c_str());
	}

	// ---- what to do next: a drive that does everything right finishes the steps, one after the other
	{
		const Examiner Ex;
		const Lessons Drives(Yard_, Book);
		const std::map<std::string, std::string> Of = {{"起步", "start"}, {"绕过停着的车", "obstacle"}, {"指示速度的直线", "speed"}, {"弯道", "bend"}, {"一时停止后左转", "left"}, {"信号路口右转", "right"}, {"S 路", "s"}, {"坡道", "hill"}, {"看不清左右的路口", "blind"}, {"终点", "goal"}};
		std::map<std::string, Drilled> Best;
		const auto Keep = [&](const Drill& D, const std::string& Story) { Drilled& B = Best[D.What->Id]; if (D.Over() && D.Missed() < B.Missed) B = {Story, D.Missed(), true}; else if (!B.Over) B.Story = Story; };
		std::vector<std::pair<std::string, Lesson>> List;
		for (const Lesson& L : Drives.All) if (const size_t P = L.Id.find("：全部做对"); P != std::string::npos && Of.count(L.Id.substr(0, P))) List.push_back({Of.at(L.Id.substr(0, P)), L});
		{                                                                     // and some that no lesson drives like this
			Plan P("", {{22.65, 9, 0}, {22.65, 76, 0}}, 18); P.L.Clock = 23;
			P.Go().Y(40.35).Stop().Put(Act::Do::Green, 1).Go().Both().Y(68).Stop();
			List.push_back({"signal", P.L});
			Plan R("", {{47.85, 14, 0}, {47.85, 37.9, 4.6}, {80, 37.9, 0}}, 12);
			R.Go().Y(17.5).Signal(-1).Y(26).Look(See::Right).Behind(-1).X(53).Put(Act::Do::Window, 1).X(59.6).Stop().Wait(0.5).Both().Wait(1).Go().X(68.9).Stop().Put(Act::Do::Window, 0);
			List.push_back({"rail", R.L});
			Plan S("", {{77.25, 80, 0}, {77.25, -0.5, 16.4}, {30, -0.5, 0}}, 29); S.L.Caps = {{61, 100, 17}};
			S.Go().X(56).Stop();
			List.push_back({"speed", S.L});
			Plan G("", {{2.45, 84, 0}, {2.45, 112.3, 16.4}, {27, 112.3, 16}, {34.5, 114.22, 16}, {60, 114.22, 0}}, 11);
			G.Go().X(17).Signal(1).X(23.5).Behind(1).X(41.97).Stop().Wait(0.5).Put(Act::Do::Hand, 1).Put(Act::Do::Shift, (int)Gear::P).Wait(0.3).Blink(0).Put(Act::Do::Key, 0).Wait(0.3).Put(Act::Do::Belt, 0).Wait(0.5).Look(See::RightMirror).Look(See::BackRight).Wait(1.1).Put(Act::Do::Door, 1).Wait(1).Put(Act::Do::Door, 0).Wait(0.3);
			List.push_back({"goal", G.L});
			Plan B("", {{58.3, 62.8, 0}, {58.3, 100, 0}}, 9);
			B.Go().Y(78).Stop().Wait(0.5).Put(Act::Do::Shift, (int)Gear::N).Put(Act::Do::Hand, 1).Put(Act::Do::Belt, 0).Put(Act::Do::Window, 1).Wait(0.5).Put(Act::Do::Shift, (int)Gear::R).Look(See::Dials).Look(See::BackLeft).Look(See::BackRight).Put(Act::Do::Seen);
			B.Put(Act::Do::Hand, 0).Look(See::BackRight, 3).Look(See::BackLeft).Look(See::BackRight, 3).Put(Act::Do::Back, 8, 1).Stop().Wait(0.5).Put(Act::Do::Belt, 1).Put(Act::Do::Window, 0).Wait(0.5).Put(Act::Do::Shift, (int)Gear::D).Wait(1);
			List.push_back({"reverse", B.L});
		}
		std::vector<bool> Clean;
		for (const auto& [Id, L] : List)
		{
			World W(L);
			Drill D; Boarding Board; Board.Ready(); std::string Story;
			D.Begin(All.Find(Id));
			do { Board.Is = W.Ex.Out ? Boarding::Phase::Away : Boarding::Phase::Ride; Board.Locked = W.Ex.Done; Board.Door = W.D.Door ? 0.5 : 0; Follow(W, D, Board, Story); } while (W.Step(0.02));
			for (int I = 0; I < 50; ++I) { Board.Is = W.Ex.Out ? Boarding::Phase::Away : Boarding::Phase::Ride; Board.Locked = W.Ex.Done; Board.Door = W.D.Door ? 0.5 : 0; W.Step(0.02); Follow(W, D, Board, Story); }
			Keep(D, Story);
			Clean.push_back(D.Over() && D.Missed() == 0);
		}
		// with a person's hands: who does it right is hardly ever told that a step was missed
		{
			const int Many = 12;
			std::map<std::string, int> Missed; int Steps = 0, Gone = 0;
			for (size_t K = 0; K < List.size() * (size_t)Many; ++K)
			{
				const auto& [Id, Plain] = List[K / (size_t)Many];
				if (!Clean[K / (size_t)Many]) continue;
				Person Who((unsigned)K * 7919 + 13, 0.7);
				Lesson L = Plain; Who.Script(L);
				World W(L); W.Who = &Who;
				Drill D; Boarding Board; Board.Ready(); std::string Story;
				D.Begin(All.Find(Id));
				const auto Next = [&] { Board.Is = W.Ex.Out ? Boarding::Phase::Away : Boarding::Phase::Ride; Board.Locked = W.Ex.Done; Board.Door = W.D.Door ? 0.5 : 0; Follow(W, D, Board, Story); };
				do Next(); while (W.Step(0.02));
				for (int I = 0; I < 50; ++I) { W.Step(0.02); Next(); }
				for (size_t I = 0; I < D.At; ++I) { ++Steps; if (D.Marks[I] != Drill::Mark::Done) { ++Gone; ++Missed[Id + " " + std::to_string(I + 1) + " " + D.What->Steps[I].Say]; } }
				if (Only == "hands") std::printf("%s %d\n%s", Id.c_str(), (int)(K % (size_t)Many), Story.c_str());
			}
			std::string Often; for (const auto& [K, Q] : Missed) if (Q > 2 || Only == "hands") Often += "\n      " + K + ": " + std::to_string(Q) + " of " + std::to_string(Many);
			CHECK(Often.empty(), "%d steps with a person's hands, %d of them missed%s", Steps, Gone, Often.c_str());
		}
		// the others as they come by in a whole test
		const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
		const Lesson L = Hand.Whole("", {});
		World W(L);
		W.Longest = 1500; W.Speech = &Speech; W.Lead.Begin(Way, Net, Map_);
		std::vector<std::pair<Drill, std::string>> Going;
		Boarding Board; Board.Ready();
		std::string Cards; std::string Last = "?"; std::set<std::string> Shown;
		do
		{
			for (const Item& I : All.All)
			{
				if (I.Foot || I.Cold || std::hypot(W.C.X - I.X, W.C.Y - I.Y) > 2 || std::abs(Wrap(W.C.Yaw - I.Yaw)) > 0.2 || std::any_of(Going.begin(), Going.end(), [&](const auto& G) { return G.first.What == &I && !G.first.Over() && W.Ex.T - 8 < 1e9 && G.first.At == 0; })) continue;
				Going.push_back({}); Going.back().first.Begin(&I);
			}
			for (auto& G : Going) if (!G.first.Over()) { Follow(W, G.first, Board, G.second); if (G.first.Over()) Keep(G.first, G.second); }
			const std::string Card = CardFor(W.Lead, W.Ex);
			if (Card != Last) { Last = Card; if (!Card.empty()) { Cards += " " + Card; Shown.insert(Card); } }
		} while (W.Step(0.02));
		for (const Item& I : All.All)
		{
			if (I.Foot || (!Only.empty() && Only != I.Id)) continue;
			const Drilled& B = Best[I.Id];
			CHECK(B.Over && B.Missed == 0, "%s: %d steps, all of them done by a drive without a mistake (%d missed)", I.Id.c_str(), (int)I.Steps.size(), B.Over ? B.Missed : -1);
			if (!B.Over || B.Missed || !Only.empty()) std::printf("%s", B.Story.c_str());
		}
		if (Only.empty())
		{
			std::string None; for (const Item& I : All.All) if (!I.Foot && I.Id != "reverse" && !Shown.count(I.Id)) None += " " + I.Id;
			CHECK(None.empty() && Cards.find("?") == std::string::npos, "along the route the cards come in this order:%s%s%s", Cards.c_str(), None.empty() ? "" : "; missing:", None.c_str());
		}
	}
	// ---- on foot: round the car, in, and ready
	if (Only.empty() || Only == "board")
	{
		const Item* I = All.Find("board");
		Drill D; D.Begin(I);
		Boarding B; B.Hull = Hull; B.Begin(1); B.Free = true;
		const Lesson None{"", {}, 100, false, {Bent({{40, 114.15, 0}, {80, 114.15, 0}})}, 12, 1.6, {}, {}, {}, false, 0, 0, true, false, false, false, false};
		World W(None); W.D.Key = Dash::Power::Off; W.D.Belt = false;
		std::string Story;
		const auto Now = [&] { const size_t At = D.At; Follow(W, D, B, Story); W.Ex.T += 0.02; return D.At - At; };
		size_t Steps = 0; Steps += Now(); const bool Waits = Steps == 0;
		B.Round = {0, 1, 2, 3}; Steps += Now(); const bool One = Steps == 1;
		B.Is = Boarding::Phase::Enter; B.Door = 0.8; Steps += Now(); const bool Two = Steps == 2;
		B.Door = 0; B.Locked = true; B.Seat.At = B.Rest.At = B.Wheel.At = 0.5; B.Off[0] = B.Off[1] = B.Off[2] = 0; Steps += Now(); const bool Six = Steps == 6;
		W.D.Belt = true; W.D.Key = Dash::Power::Run; Steps += Now();
		double Y, P; Eyes::Middle(See::Dials, Y, P); for (int K = 0; K < 30; ++K) { W.Ex.Sight.Step(Y, P, W.Ex.T); Steps += Now(); }
		CHECK(Waits && One && Two && Six && D.Over() && D.Missed() == 0, "board: %d steps, round the car, door, lock, seat, mirrors, belt, engine, dials", (int)Steps);
		if (!D.Over() || !Only.empty()) std::printf("%s", Story.c_str());
	}
	// ---- steps that were left out are counted and do not hold up the rest
	if (Only.empty())
	{
		const Lessons Drives(Yard_, Book);
		const Lesson* L = nullptr; for (const Lesson& Q : Drives.All) if (Q.Id.find("绕过停着的车") == 0 && Q.Want == std::vector<std::string>{"change_signal_none"}) L = &Q;
		int Missed = -1; bool Over = false; std::string Story;
		if (L) { World W(*L); Drill D; Boarding B; B.Ready(); D.Begin(All.Find("obstacle")); do Follow(W, D, B, Story); while (W.Step(0.02)); Missed = D.Missed(); Over = D.Over() || D.At + 1 >= D.What->Steps.size(); }
		CHECK(Missed >= 1 && Over, "a signal that was forgotten is marked as missed, and the steps go on (%d missed)", Missed);
		if (Missed < 1 || !Over) std::printf("%s", Story.c_str());
	}

	// ---- the replay: every mistake the examiner knows, read back from the record
	if (Only.empty())
	{
		const Lessons Drives(Yard_, Book);
		struct Found { std::string Wrong; std::set<std::string> Keys; int Dues = 0, Lines = 0; double Short = 1e9; Replay Film; };
		std::vector<Found> Got(Drives.All.size());
		std::atomic<size_t> Next{0};
		std::vector<std::thread> Crew;
		for (unsigned Q = 0; Q < std::max(1u, std::thread::hardware_concurrency() / 2); ++Q) Crew.emplace_back([&]
		{
			for (size_t K; (K = Next++) < Drives.All.size();)
			{
				World W(Drives.All[K]);
				W.Run(0.02);
				Found& F = Got[K];
				const Sheet& S = W.Ex.Paper;
				Replay R;
				if (!R.Read(W.Tape.Text(W.Ex, "练习\t场地\t入口\t2026-01-02 03:04:05\t夜间 雨"), Book)) { F.Wrong = " not read"; continue; }
				if (!R.Night || !R.Rain) F.Wrong += " weather";
				if (R.Kind != "练习" || R.When.empty() || R.Score != S.Score() || R.Misses.size() != S.List.size()) F.Wrong += " head";
				std::vector<const Fault*> In;
				for (const bool Hint : {false, true}) for (const Fault& Q2 : S.List) if ((Q2.R->Is == Rule::Kind::Hint) == Hint) In.push_back(&Q2);
				for (size_t I = 0; I < std::min(In.size(), R.Misses.size()); ++I)
				{
					const Miss& M = R.Misses[I]; const Fault& A = *In[I];
					++F.Lines; F.Keys.insert(M.Key);
					if (M.Key != A.R->Key || std::abs(M.T - A.At.T) > 0.051 || M.When.size() != A.When.size() || M.Name != A.R->Zh) F.Wrong += " line " + A.R->Key;
					const Sample P = R.At(M.T);
					if (std::hypot(P.X - A.At.X, P.Y - A.At.Y) > (M.T > R.End() ? 1 : 0.3) || std::abs(std::abs(P.Kmh) - A.At.Kmh) > (M.Key == "body_hard" ? 8 : 4)) F.Wrong += " place of " + A.R->Key;
					const double From = R.From(M), To = R.To(M);
					if (From > std::max(R.Start(), M.T - 5) + 0.11 || To < std::min(R.End(), M.T + 5) - 0.11 || To - From < 0.5) F.Wrong += " time of " + A.R->Key;
					for (double T = From; T < To; T += 0.05) if (const size_t B = R.Before(T); std::abs(R.Way[B].T - T) > 0.16) { F.Wrong += " a gap in " + A.R->Key; break; }
					F.Short = std::min(F.Short, To - From);
					// what was forgotten was really not done then
					int Not = 0;
					for (const Due& D : M.When) { ++F.Dues; Not += !R.Done(D, 0.35); if (D.To < D.From) F.Wrong += " due backwards " + A.R->Key; }
					const bool Late = M.Key == "hint_go_order" || M.Key == "turn_signal_soon" || M.Key == "change_signal_soon";      // it was looked at, but not last; it was on, but long before
					if (!M.When.empty() && !Not && !Late) F.Wrong += " done after all: " + A.R->Key;
				}
				F.Film = R;
			}
		});
		for (std::thread& T : Crew) T.join();
		std::string Wrong; std::set<std::string> Keys; int Lines = 0, Dues = 0; double Short = 1e9;
		for (size_t K = 0; K < Got.size(); ++K) { if (!Got[K].Wrong.empty()) Wrong += "\n      " + Drives.All[K].Id + ":" + Got[K].Wrong; Keys.insert(Got[K].Keys.begin(), Got[K].Keys.end()); Lines += Got[K].Lines; Dues += Got[K].Dues; Short = std::min(Short, Got[K].Short); }
		CHECK(Wrong.empty(), "%d drives read back from their records: %d mistakes of %d kinds, each with its seconds and place (the shortest %.1f s), %d times something was due%s", (int)Got.size(), Lines, (int)Keys.size(), Short, Dues, Wrong.c_str());
		std::string Left;
		for (const Rule& R : Book.All) if ((R.Key.compare(0, 5, "look_") == 0 || R.Key.find("_signal_") != std::string::npos) && R.Is != Rule::Kind::Later && R.Key != "look_away" && R.Key != "look_mirror") { bool Has = false; for (const Found& F : Got) for (const Miss& M : F.Film.Misses) Has |= M.Key == R.Key && !M.When.empty(); if (!Has) Left += " " + R.Key; }
		CHECK(Left.empty(), "for every look and every signal it is known when it was due%s", Left.c_str());

		// ---- the book of mistakes
		Tally T;
		for (const Found& F : Got) T.Add(F.Film, Right);
		std::string Order; for (const Item* I : T.Order(All)) Order += " " + I->Id;
		int Sum = 0; for (const Tally::One& O : T.All) Sum += O.Cost;
		CHECK(T.Drives == (int)Got.size() && Sum > 500 && T.All.size() >= 12 && T.Order(All).size() == All.All.size() && T.Order(All)[0]->Id == T.All[0].Id && T.All[0].Cost >= T.All[1].Cost, "the book: %d drives, %d items with mistakes, first %s with %d points; offered:%s", T.Drives, (int)T.All.size(), T.All[0].Id.c_str(), T.All[0].Cost, Order.c_str());
		CHECK(Right.ItemOf("kerb_touch", "直角弯 1") == "crank" && Right.ItemOf("kerb_touch", "外周路西侧") == "s" && Right.ItemOf("no_stop", "干道") == "left" && Right.ItemOf("below_pass", "干道").empty() && Tally().Order(All)[0]->Id == "board", "a mistake belongs to the item where it was made");
		// the others in the film: where they were, and as many
		{
			double Worst = 0; int Seen = 0, Odd = 0, Drives2 = 0; std::string Where;
			for (const Lesson& L : Drives.All)
			{
				if (L.Others.empty()) continue;
				World W(L);
				std::vector<std::pair<double, std::vector<Mover>>> True;
				while (W.Step(0.02)) True.push_back({W.Ex.T, W.Rest_.Look(W.Y.Clock).Near});
				Replay R;
				if (!R.Read(W.Tape.Text(W.Ex, "练习\t场地\t入口\t2026-01-02 03:04:05"), Book) || R.Night || R.Rain) { ++Odd; continue; }
				++Drives2;
				for (size_t I = 0; I < True.size(); I += 7)
				{
					if (True[I].first < R.Start() + 0.4 || True[I].first > R.End() - 0.4) continue;
					for (const Mover& N : R.Others(True[I].first))
					{
						const Mover* Same = nullptr;
						for (const Mover& M : True[I].second) if (M.Id == N.Id && M.Walks == N.Walks) Same = &M;
						if (!Same) continue;                                  // just out of sight
						++Seen;
						if (const double Q = std::hypot(Same->X - N.X, Same->Y - N.Y); Q > Worst) { Worst = Q; char Z[200]; std::snprintf(Z, sizeof Z, " (%s, %d after %.1f of %.1f s, %.1f km/h)", L.Id.c_str(), N.Id, True[I].first, R.End(), Same->V * 3.6); Where = Z; }
						if (std::abs(Wrap(Same->Yaw - N.Yaw)) > 0.12) { ++Odd; std::printf("      %s, %d after %.1f s turned %.2f off at (%.1f, %.1f), %.1f km/h%s\n", L.Id.c_str(), N.Id, True[I].first, Wrap(Same->Yaw - N.Yaw), N.X, N.Y, Same->V * 3.6, N.Walks ? " walks" : ""); }
					}
				}
			}
			CHECK(Drives2 >= 6 && Seen > 300 && !Odd && Worst < 0.45, "the others in the film of %d drives: %d times where they were, at most %.2f m off%s, %d odd", Drives2, Seen, Worst, Where.c_str(), Odd);
		}
		// a record from before the rules had a column
		const std::string Old = "\xEF\xBB\xBF模拟考试\t驾校场地\t路线 1\t2026-12-26 10:00:00\n得分\t95\t合格线\t70\t结果\t合格\n\n[扣分]\n时间\t分数\n10.0\t-5\t终点没有对准标杆\t离标杆 0.42 米\t停止位置不適［前・後］\t终点\t1.00\t2.00\t90.0\t0.0\t0.420\t0.300\t5.0\t15.0\n\n[提醒]\n\n[行驶]\n时间\tx\n9.9\t1\t2\t90\t0\t0\t0\t0\tD\t0\t0\tahead\t0\t0\trun\t1\t0\t0\t3\n10.0\t1\t2\t90\t0\t0\t0\t0\tD\t0\t0\tahead\t0\t0\trun\t1\t0\t0\t3\n";
		Replay R; CHECK(R.Read(Old, Book) && R.Misses.size() == 1 && R.Misses[0].Key == "pole" && R.Misses[0].Cost == 5 && R.Way.size() == 2 && !Replay().Read("nonsense", Book), "older records are read as well");
	}

	// ---- the questions
	if (Only.empty())
	{
		bool Good = true; std::set<const Quiz::Question*> Seen; int First[3] = {};
		for (unsigned Seed = 0; Seed < 600; ++Seed)
		{
			const auto Q = Asks.Draw({"look_left", "red", "pole", "door"}, Seed);
			Good &= Q.size() == 3 && Q[0].Q != Q[1].Q && Q[1].Q != Q[2].Q && Q[0].Q != Q[2].Q;
			const char* const Keys[3] = {"look_left", "red", "pole"};
			for (size_t I = 0; I < 3 && Good; ++I) { Good &= std::find(Q[I].Q->Keys.begin(), Q[I].Q->Keys.end(), Keys[I]) != Q[I].Q->Keys.end(); for (int K = 0; K < 3; ++K) if (Q[I].Order[K] == 0) ++First[K]; }
			for (const auto& A : Asks.Draw({}, Seed)) Seen.insert(A.Q);
		}
		CHECK(Good, "three questions about what went wrong, never the same twice");
		CHECK(Seen.size() == Asks.All.size() && First[0] > 450 && First[1] > 450 && First[2] > 450, "without mistakes any of them comes up; the right answer stands first, second or last (%d, %d, %d)", First[0], First[1], First[2]);
	}

	// ---- along the route with cards: no mistake stops it
	if (Only.empty())
	{
		const Chauffeur Hand{Yard_, Map_, Net, Way, Hull.Wide};
		int LegS = 0; for (size_t I = 0; I < Way.Legs.size(); ++I) if (!LegS && Way.Legs[I].M.From.On < (int)Map_.Streets.size()) for (const std::string& K : Hand.Can(I)) if (K == "no_stop") LegS = (int)I + 1;
		Lesson L = Hand.Whole("", {{LegS, "no_stop"}}); L.Exam = false;
		World W(L);
		W.Longest = 1500; W.Speech = &Speech; W.Lead.Begin(Way, Net, Map_); W.Lead.Goes = true;
		bool Ended = false;
		do Ended |= W.Ex.Paper.Ended() != nullptr; while ((W.Step(0.02) || W.Ex.Paper.Ended()) && W.Seconds < W.Longest && !W.Ex.Done);
		CHECK(Ended && W.Ex.Done && W.Ex.Paper.Count("no_stop") == 1, "with cards the drive goes on after what would have ended the test, to getting out (%.0f s, %d lines)", W.Seconds, (int)W.Ex.Paper.List.size());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
