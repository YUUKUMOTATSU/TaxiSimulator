// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o score_test score_test.cpp && ./score_test
// The examiner against drives with one mistake each and the same drives without it. score_test <part of a name> drives only those and tells what happened.
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <thread>
#include "world.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static std::string Join(std::vector<std::string> V) { std::sort(V.begin(), V.end()); std::string S; for (const std::string& Q : V) S += (S.empty() ? "" : " ") + Q; return S.empty() ? "nothing" : S; }

struct Result { bool Ok = false; std::string Got, Story, Tape; int Score = 0; double Seconds = 0; };
static Result Drive(const Lesson& L, double Dt)
{
	World W(L);
	if (!W.Error.empty()) return {false, W.Error, "", "", 0, 0};
	W.Run(Dt);
	Result R;
	std::vector<std::string> Got;
	for (const Fault& F : W.Ex.Paper.List) Got.push_back(F.R->Key);
	R.Got = Join(Got); R.Score = W.Ex.Paper.Score(); R.Story = W.Story; R.Tape = W.Tape.Text(W.Ex, L.Id); R.Seconds = W.Seconds;
	R.Ok = R.Got == Join(L.Want) && (R.Score == L.Score || L.Ends) && (W.Ex.Paper.Ended() != nullptr) == L.Ends && W.Seconds < 149 && W.Ex.Paper.Missing().empty();
	return R;
}

static void Papers(const Rules& Book)
{
	const auto Of = [&](std::initializer_list<const char*> Keys) { Sheet S; S.Book = &Book; for (const char* K : Keys) S.Add(K, {}); return S; };
	CHECK(Of({"roll_small", "change_signal_none", "change_signal_none", "pole"}).Score() == 75, "the example of the plan: 100 - 10 - 5 x 2 - 5 = 75");
	CHECK(Of({"roll_small", "change_signal_none", "pole"}).Score() == 85, "and 85 when the signal was forgotten only once");
	CHECK(Of({"change_signal_none", "turn_signal_none"}).Score() == 100, "signals for lanes and for turns are counted apart");
	CHECK(Of({"change_signal_none", "change_signal_late"}).Score() == 90, "but every way to get one of them wrong together");
	CHECK(Of({"go_signal_none"}).Score() == 95, "the signal for starting costs its points the first time");
	CHECK(Of({"look_go", "look_change", "look_left"}).Passed() && !Of({"look_go", "look_change", "look_left", "pole"}).Passed(), "70 points pass, 65 do not");
	CHECK(!Of({"red"}).Passed() && Of({"red"}).Score() == 100 && Of({"hint_middle", "hint_middle"}).Score() == 100, "a red light ends it whatever the points; advice costs nothing");
	Sheet S = Of({"kerb_touch"}); const bool Up = S.Raise(0, "kerb_up"), Down = S.Raise(0, "kerb_touch"), Far = S.Raise(0, "kerb_far"); CHECK(Up && !Down && Far && S.List.size() == 1 && S.Ended(), "one event only ever gets worse and stays one line");
	CHECK(Of({"signalled_car"}).List.empty() && !Of({"nonsense"}).Missing().empty(), "what cannot be judged yet and what is not in the table is refused");
	CHECK(Sheet::Fill("离标杆 {v.2} 米，标准 {l.1} 米以内 {", 0.424, 0.3) == "离标杆 0.42 米，标准 0.3 米以内 {" && Sheet::Fill("{v.2}/{l.1}", 0.3014, 0.3) == "0.301/0.3" && Sheet::Fill("{v.0}/{l.0}", 30.4, 30) == "30.4/30" && Sheet::Fill("{v.0}/{l.0}", 4, 4) == "4/4", "numbers in the texts");
	Rules R; std::string E; CHECK(R.Read("key,points,kind,group,short,zh,says\r\na,5,plain,g,s,\"x, \"\"y\"\"\",z\r\n", E) && R.All.size() == 1 && R.All[0].Zh == "x, \"y\"" && R.All[0].Says == "z", "a table saved by a spreadsheet is read");
	CHECK(!R.Read("key,points,kind,group,short,zh,says\na,5,plan,g,s,x,z\n", E) && E.find("line 2") != std::string::npos, "and a wrong line is named:%s", E.c_str());
	int Whole = 0; for (const Rule& Q : Book.All) Whole += !Q.Zh.empty() && Q.Zh.find('{') == std::string::npos && !Q.Group.empty() && (Q.Is == Rule::Kind::Plain || Q.Is == Rule::Kind::Special ? Q.Points > 0 && Q.Points % 5 == 0 : true); CHECK(Whole == (int)Book.All.size(), "all %d rules have a name, an item of the standard and points", Whole);
}

static void Sights(const Examiner& Ex)
{
	Eyes E = Ex.Sight; E.Reset(0);
	double T = 0; const auto Look = [&](See S, double Seconds) { double Y, P; Eyes::Middle(S, Y, P); for (double Q = 0; Q < Seconds - 1e-9; Q += 0.02) E.Step(Y, P, T += 0.02); };
	bool All = true; for (int I = 0; I < 10; ++I) { double Y, P; Eyes::Middle((See)I, Y, P); All &= E.Find(Y, P) == (See)I; } CHECK(All, "every mirror, window and dial has its own direction");
	Look(See::Ahead, 1); Look(See::BackRight, 0.2); Look(See::Ahead, 1); CHECK(!E.Seen(Eyes::Bit(See::BackRight), 0), "a glance of 0.2 s does not count");
	Look(See::BackRight, 0.4); const double Till = T; Look(See::Ahead, 2); CHECK(E.Seen(Eyes::Bit(See::BackRight), T - 3) && !E.Seen(Eyes::Bit(See::BackRight), T - 1.5) && E.Last(Eyes::Bits(See::BackRight, See::Room), T) == See::BackRight, "0.4 s does, for as long as it is fresh (it ended at %.1f s)", Till);
	// the stick stops at the mirror, at the window and over the shoulder, and each is seen as such
	struct { double X; See At; } const Ways[] = {{0.3, See::RightMirror}, {0.7, See::Right}, {1, See::BackRight}, {0.86, See::BackRight}, {0.3, See::RightMirror}, {0, See::Ahead}, {-0.2, See::LeftMirror}, {-0.6, See::Left}, {-1, See::BackLeft}, {0, See::Ahead}};
	Neck H; std::string Wrong; for (const auto& W : Ways) { for (int I = 0; I < 25; ++I) H.Step(W.X, 0, See::Ahead, 0, 0, 0.02); if (E.Find(H.Yaw, H.Pitch) != W.At) Wrong += std::string(" ") + Eyes::Name(W.At); }
	CHECK(Wrong.empty(), "the stick finds every mirror and window within half a second%s", Wrong.c_str());
	int Late = 0; for (H = Neck(); E.Find(H.Yaw, H.Pitch) != See::BackRight && Late < 99; ++Late) H.Step(1, 0, See::Ahead, 0, 0, 0.02); CHECK(Late < 12, "over the shoulder in %.2f s", Late * 0.02);
	for (H = Neck(), Late = 0; Late < 25; ++Late) H.Step(0, 0, See::Room, 0, 0, 0.02); CHECK(E.Find(H.Yaw, H.Pitch) == See::Room, "the button finds the room mirror"); for (Late = 0; Late < 25; ++Late) H.Step(0, -1, See::Ahead, 0, 0, 0.02); CHECK(E.Find(H.Yaw, H.Pitch) == See::Dials, "the stick pulled down finds the dials");
}

// Made-up moments of a drive at X, Y: what the examiner writes down when Set has done something to each of them.
using Lines = std::vector<std::pair<std::string, double>>;
static Lines Shown(double X, double Y, double Yaw, double Kmh, double Seconds, const std::function<void(Moment&, Car&, Gauges&, Dash&, double)>& Set)
{
	std::string E; Examiner Ex; Ex.Hull = Hull; Ex.Open(JudgeText, PointsText, CourseText, &Yard_, E);
	Car C; C.S = School; C.Road = &Yard_; C.G = Gear::D; C.X = X; C.Y = Y; C.Yaw = Yaw; C.U = Kmh / 3.6;
	Gauges G; Dash D; D.Belt = true;
	for (double T = 0; T < Seconds; T += 0.02)
	{
		C.X += C.U * std::cos(Yaw) * 0.02; C.Y += C.U * std::sin(Yaw) * 0.02; C.Ax = C.Ay = 0;
		G.News.clear();
		Moment M; M.C = &C; M.G = &G; M.D = &D; M.Brake = 0;
		Set(M, C, G, D, T); Ex.Step(M, 0.02);
	}
	Lines Got; for (const Fault& F : Ex.Paper.List) Got.push_back({F.R->Key, F.Value});      // the rules go with the examiner
	return Got;
}
static double Of(const Lines& List, const char* Key) { double V = 0; for (const auto& [K, Value] : List) if (K == Key) V = std::max(V, Value); return V; }

static void Hairs()
{
	// a hair over the standard is nothing an examiner could feel or read off a needle; clearly over is written down with its value
	const struct { const char* Key; double X, Y, Yaw, Kmh, Hair, Clear; std::function<void(Moment&, Car&, Dash&, double)> Set; } All[] =
	{
		{"rev", 25.75, 60, 1.5708, 0, 3048, 3400, [](Moment&, Car& C, Dash& D, double V) { C.G = Gear::P; D.Rpm = V; }},
		{"jump", 25.75, 60, 1.5708, 6, 0.42, 0.47, [](Moment& M, Car& C, Dash&, double V) { M.Throttle = 0.5; C.Ax = V * 9.81; }},
		{"brake_rough", 25.75, 60, 1.5708, 8, 0.402, 0.46, [](Moment& M, Car& C, Dash&, double V) { M.Brake = 0.5; C.Ax = -V * 9.81; }},
		{"brake_sharp", 25.75, 60, 1.5708, 25, 0.43, 0.46, [](Moment& M, Car& C, Dash&, double V) { M.Brake = 0.5; C.Ax = -V * 9.81; }},
		{"sharp_wheel", 25.75, 60, 1.5708, 25, 0.301, 0.36, [](Moment&, Car& C, Dash&, double V) { C.Ay = V * 9.81; }},
		{"slow_crest", 83.25, 0, 1.5708, 0, 12.9, 13.2, [](Moment&, Car& C, Dash&, double V) { C.U = V / 3.6; }},
	};
	for (const auto& Q : All)
	{
		double Y = Q.Y;
		if (!Y) { double High = 0; for (double A = 20; A < 80; A += 0.5) { const double Z = Yard_.Height(Q.X, A); if (Z > High + 1e-6) { High = Z; Y = A; } } }
		const auto Run = [&](double V) { return Of(Shown(Q.X, Y, Q.Yaw, Q.Kmh, 0.5, [&](Moment& M, Car& C, Gauges&, Dash& D, double) { Q.Set(M, C, D, V); }), Q.Key); };
		const double Hair = Run(Q.Hair), Clear = Run(Q.Clear);
		CHECK(Hair == 0 && std::abs(Clear - Q.Clear) < 0.02 * Q.Clear, "%s: %.2f is let pass, %.2f is written down (%.2f)", Q.Key, Q.Hair, Q.Clear, Clear);
	}
	// one wheel has been up for long when the other one of its axle goes up as well: that one begins at nought
	for (const bool On : {false, true})
	{
		const Lines L = Shown(25.75, 30, 1.5708, 6, On ? 8.5 : 7.4, [](Moment&, Car&, Gauges& G, Dash&, double T)
		{
			for (const int W : {0, 1}) { const double From = W ? 7.0 : 1.0; if (T >= From) { if (T < From + 0.02) G.News.push_back({W, Contact::Up, 0, 6, Contact::Clear}); G.Wheel[W].Is = Contact::Up; } }
		});
		std::string Is; for (const auto& [K, Value] : L) if (K.rfind("kerb", 0) == 0) { char B[60]; std::snprintf(B, sizeof B, " %s %.1f", K.c_str(), Value); Is += B; }
		CHECK(Is == (On ? " kerb_far 1.5 kerb_far 1.5" : " kerb_far 1.5 kerb_up 0.0"), "%s:%s", On ? "and is far only after its own metre and a half" : "the second wheel of an axle on the kerb begins at nought", Is.c_str());
	}
}

int main(int N, char** V)
{
	std::string Error;
	const bool Read = Load(Error);
	CHECK(Read, "car and course are read %s", Error.c_str());
	Examiner Ex;
	const bool Open = Ex.Open(JudgeText, PointsText, CourseText, &Yard_, Error);
	CHECK(Open, "judge.json, points.csv and the examiner's part of course.json are read%s", Error.c_str());
	if (!Read || !Open) return 1;
	const Lessons All(Yard_, Ex.Book);
	const std::string Only = N > 1 ? V[1] : "";
	if (Only.empty()) { Papers(Ex.Book); Sights(Ex); Hairs(); }
	World::Verbose = N > 2; if (N > 5) { World::CarsFrom = std::atof(V[4]); World::CarsTo = std::atof(V[5]); }      // and where the others are, from and to these seconds

	std::vector<double> Rates = {1 / 50.};
	if (Only.empty()) Rates = {1 / 50., 1 / 30., 1 / 144.};
	struct Job { const Lesson* L; double Dt; Result R; };
	std::vector<Job> Jobs;
	for (const double Dt : Rates) for (const Lesson& L : All.All) { bool Named = L.Id.find(Only) != std::string::npos; for (const std::string& K : L.Want) Named |= K == Only; if (Named) Jobs.push_back({&L, Dt, {}}); }
	std::atomic<size_t> Next{0};
	std::vector<std::thread> Crew;
	for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency() / 2); ++I) Crew.emplace_back([&] { for (size_t K; (K = Next++) < Jobs.size();) Jobs[K].R = Drive(*Jobs[K].L, Jobs[K].Dt); });
	for (std::thread& T : Crew) T.join();
	std::set<std::string> Shown;
	for (const Job& J : Jobs)
	{
		CHECK(J.R.Ok, "%3.0f fps  %s: %s, %d points, %.0f s%s%s", 1 / J.Dt, J.L->Id.c_str(), J.R.Got.c_str(), J.R.Score, J.R.Seconds, J.R.Ok ? "" : ", wanted ", J.R.Ok ? "" : (Join(J.L->Want) + ", " + std::to_string(J.L->Score)).c_str());
		if (!J.R.Ok || N > 1) std::printf("%s", J.R.Story.c_str());
		if (J.R.Ok) for (const std::string& K : J.L->Want) Shown.insert(K);
	}
	if (N > 3) { std::ofstream Out(V[3], std::ios::binary); if (!Jobs.empty()) Out << Jobs[0].R.Tape; }      // the record of the first of them
	if (Only.empty())
	{
		const auto Lines = [](const std::string& S) { return (int)std::count(S.begin(), S.end(), '\n'); };
		const Result* Pole = nullptr; for (const Job& J : Jobs) if (J.L->Id == "清单：终点离标杆 0.4 米" && !Pole) Pole = &J.R;
		CHECK(Pole && std::abs(Lines(Pole->Tape) - Pole->Seconds * 10 - 12) < 12 && Pole->Tape.find("-5\t终点没有对准标杆\t离标杆 0.4") != std::string::npos && Pole->Tape.find("停止位置不適［前・後］") != std::string::npos, "the record holds ten lines a second and the mistake with its article (%d lines)", Pole ? Lines(Pole->Tape) : 0);
		std::string Left;
		for (const Rule& R : Ex.Book.All) if (R.Is != Rule::Kind::Later && !Shown.count(R.Key) && !OnlyInTour().count(R.Key) && !OnlyOnBoard().count(R.Key)) Left += " " + R.Key;
		CHECK(Left.empty(), "every rule that is judged was broken once on purpose%s", Left.empty() ? "" : (", but not:" + Left).c_str());
	}
	if (Only.empty())
	{
		// nobody drives like a machine: who does everything right with a person's hands gets nothing but what is a matter of centimetres and of one or two km/h
		std::vector<const Lesson*> Good;
		for (const Lesson& L : All.All) if (L.Want.empty() && L.Id.find("：全部做对") != std::string::npos) Good.push_back(&L);
		const int Many = 12;
		std::vector<std::vector<std::string>> Got(Good.size() * (size_t)Many);
		std::atomic<size_t> Turn{0};
		std::vector<std::thread> Hands;
		for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency()); ++I) Hands.emplace_back([&] { for (size_t K; (K = Turn++) < Got.size();)
		{
			Person Who((unsigned)K * 7919 + 13, 0.7);
			Lesson L = *Good[K / (size_t)Many]; Who.Script(L);
			World W(L); W.Who = &Who; W.Run(0.02);
			for (const Fault& F : W.Ex.Paper.List) Got[K].push_back(F.R->Key);
		} });
		for (std::thread& T : Hands) T.join();
		const std::set<std::string> Fine = {"pole", "over_speed", "fast_small", "cross_fast", "slow_crest", "slow_steep", "slow_turn", "slow_blind"};
		std::map<std::string, int> Odd; int Wrong = 0, Close = 0;
		for (size_t K = 0; K < Got.size(); ++K) for (const std::string& S : Got[K]) if (Fine.count(S)) ++Close; else { ++Wrong; ++Odd[S + " (" + Good[K / (size_t)Many]->Id.substr(0, Good[K / (size_t)Many]->Id.find("：")) + ")"]; }
		std::string List; for (const auto& [K, C] : Odd) List += " " + std::to_string(C) + " " + K;
		CHECK(Good.size() > 20 && Wrong * 100 <= (int)Got.size() && Close * 10 <= (int)Got.size(), "%d faultless drives by a person's hands: %d times a little too fast or far, %d other remarks%s", (int)Got.size(), Close, Wrong, List.c_str());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
