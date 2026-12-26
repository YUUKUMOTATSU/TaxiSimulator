// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o score_test score_test.cpp && ./score_test
// The examiner against drives with one mistake each and the same drives without it. score_test <part of a name> drives only those and tells what happened.
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <thread>
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Examiner.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Lessons.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Record.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/School.h"
using namespace sim;

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static std::string Text(const char* Name)       // a file of Content/Exam
{
	std::string Path = __FILE__;
	Path = Path.substr(0, Path.find_last_of("/\\") + 1) + "../TokyoTaxi/Content/Exam/" + Name;
	std::ifstream File(Path, std::ios::binary);
	return std::string((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
}

static CarSpec School;
static Body Hull;
static double TyreHalf = 0;
static Course Yard_;
static std::string JudgeText, PointsText, CourseText;

static bool Load(std::string& Error)
{
	Json J;
	if (!Json::Parse(Text("school_car.json"), J, Error)) return false;
	const Json &S = J["size"], &D = J["drive"];
	CarNumbers N;
	N.WheelBase = S["wheelbase"].Num(); N.TrackFront = S["track_front"].Num(); N.TrackRear = S["track_rear"].Num(); N.Tyre = S["tyre_radius"].Num(); N.Mass = D["mass"].Num(); N.Nose = D["front_weight"].Num();
	N.Turning = D["turning_radius"].Num(); N.Turns = D["steering_turns"].Num(); N.Power = D["power"].Num(); N.Traction = D["traction"].Num(); N.Creep = D["creep"].Num();
	School = SpecOf(N);
	Hull = {S["front_overhang"].Num(), S["length"].Num(), S["width"].Num()};
	TyreHalf = S["tyre_width"].Num() / 2;
	JudgeText = Text("judge.json"); PointsText = Text("points.csv"); CourseText = Text("course.json");
	Yard_.Radius = School.Tyre; Yard_.Half = TyreHalf;
	return Yard_.Read(CourseText, Error);
}

// One drive, as the game would run it.
struct World
{
	Course Y = Yard_; Record Tape;
	Car C; Gauges G; Dash D; Examiner Ex;
	bool Hand = false;
	int Blinker = 0; double Turned = 0;
	const Lesson& L; Pupil P;
	std::string Error, Story;
	double Seconds = 0;

	explicit World(const Lesson& From) : L(From), P(From, From.Ways.empty() ? 3.44 : School.WheelBase + Hull.Nose)
	{
		C.S = School; C.Manual = true; C.Road = &Y; C.G = L.Cold ? Gear::P : Gear::D;
		if (L.Traction > 0) C.S.Traction = L.Traction;
		P.Pose(C.S, C.X, C.Y, C.Yaw);
		Hand = L.Cold;
		D.Belt = !L.Cold; if (L.Cold) { D.Key = Dash::Power::Off; D.Rpm = 0; }
		Y.Clock.T = L.Clock;
		Ex.Hull = Hull;
		Ex.Open(JudgeText, PointsText, CourseText, &Y, Error);
		Ex.Exam = L.Exam;
	}
	bool Step(double Dt)                        // false: over
	{
		Orders O = P.Step(C, G, Y.Clock, Dt);
		for (const Act& A : O.Touched)
			switch (A.What)
			{
			case Act::Do::Blink: Blinker = (int)A.A; Turned = 0; break;
			case Act::Do::Hand: Hand = A.A > 0; break;
			case Act::Do::Shift: C.G = (Gear)(int)A.A; break;
			case Act::Do::Door: D.Door = A.A > 0; break;
			case Act::Do::Window: D.Window = A.A > 0; break;
			case Act::Do::Belt: D.Belt = A.A > 0; break;
			case Act::Do::Key: D.Key = A.A > 0 ? Dash::Power::Run : Dash::Power::Off; if (A.A > 0) D.Rpm = 1300; break;
			default: break;
			}
		CarInput In = O.In;
		In.HandBrake = Hand;
		if (Ex.Helping) { In.Throttle = 0; In.Brake = 0.9; }
		C.Engine = D.Runs();
		const Car Was = C;
		C.Step(In, Dt);
		Moment M;
		for (const Solid& S : Y.Solids)
		{
			const double B = Hull.Nose + School.Front - Hull.Long / 2;
			if (std::abs(S.X - C.X) > 60 || std::abs(S.Y - C.Y) > 60 || S.Gap(C.X + B * std::cos(C.Yaw), C.Y + B * std::sin(C.Yaw), C.Yaw, Hull.Long / 2, Hull.Wide / 2) > 0) continue;
			const double V = std::abs(C.U);
			C = Was; C.U = -0.1 * Was.U; C.V = C.R = 0;
			M.Hits.push_back({S.Id, V * 3.6});
			break;
		}
		D.Step(C, In.Throttle, Dt); G.Step(C); Y.Clock.Step(Dt);
		const double A = std::abs(C.Steer);
		if (Blinker) { Turned = std::max(Turned, C.Steer * Blinker); if (!L.Sticky && Turned > 0.16 && A < 0.03) Blinker = 0; }
		M.C = &C; M.G = &G; M.D = &D; M.Throttle = In.Throttle; M.Brake = In.Brake; M.Hand = Hand; M.Alarm = L.Alarm; M.Blinker = Blinker; M.Look = O.Look; M.Nod = O.Nod;
		Ex.Step(M, Dt); Tape.Step(M, Ex, Y.Clock);
		Seconds += Dt;
		for (const int I : Ex.News)
		{
			const Fault& F = Ex.Paper.List[(size_t)I];
			char Q[300];
			std::snprintf(Q, sizeof Q, "      %6.2f s  %s %-18s %s · %s  (%.1f, %.1f) %.1f km/h  value %.2f limit %.2f\n", F.At.T, F.At.Place.c_str(), F.R->Key.c_str(), F.R->Zh.c_str(), Ex.Paper.Says((size_t)I).c_str(), F.At.X, F.At.Y, F.At.Kmh, F.Value, F.Limit);
			Story += Q;
		}
		if (Verbose && std::fmod(Seconds, 0.5) < Dt) { char Q[200]; std::snprintf(Q, sizeof Q, "      %6.2f s  (%.2f, %.2f) %.0f deg %.1f km/h  steer %.2f  thr %.2f brk %.2f  %s  look %s  lamp %d  off %.2f\n", Seconds, C.X, C.Y, C.Yaw * 57.3, C.Kmh(), C.Steer, In.Throttle, In.Brake, Ex.Place().c_str(), Eyes::Name(Ex.Sight.Now.At), Blinker, P.Eye.Off); Story += Q; }
		return !O.Over && !Ex.Paper.Ended() && Seconds < 150;
	}
	void Run(double Dt) { while (Step(Dt)) {} for (double Q = 0; Q < 0.5 && !Ex.Paper.Ended(); Q += Dt) Step(Dt); }
	static inline bool Verbose = false;
};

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
	CHECK(Of({"seat"}).List.empty() && !Of({"nonsense"}).Missing().empty(), "what cannot be judged yet and what is not in the table is refused");
	CHECK(Sheet::Fill("离标杆 {v.2} 米，标准 {l.1} 米以内 {", 0.424, 0.3) == "离标杆 0.42 米，标准 0.3 米以内 {", "numbers in the texts");
	Rules R; std::string E; CHECK(R.Read("key,points,kind,group,short,zh,says\r\na,5,plain,g,s,\"x, \"\"y\"\"\",z\r\n", E) && R.All.size() == 1 && R.All[0].Zh == "x, \"y\"" && R.All[0].Says == "z", "a table saved by a spreadsheet is read");
	CHECK(!R.Read("key,points,kind,group,short,zh,says\na,5,plan,g,s,x,z\n", E) && E.find("line 2") != std::string::npos, "and a wrong line is named:%s", E.c_str());
	int Whole = 0; for (const Rule& Q : Book.All) Whole += !Q.Zh.empty() && !Q.Group.empty() && (Q.Is == Rule::Kind::Plain || Q.Is == Rule::Kind::Special ? Q.Points > 0 && Q.Points % 5 == 0 : true); CHECK(Whole == (int)Book.All.size(), "all %d rules have a name, an item of the standard and points", Whole);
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
	if (Only.empty()) { Papers(Ex.Book); Sights(Ex); }
	World::Verbose = N > 2;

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
		for (const Rule& R : Ex.Book.All) if (R.Is != Rule::Kind::Later && !Shown.count(R.Key)) Left += " " + R.Key;
		CHECK(Left.empty(), "every rule that is judged was broken once on purpose%s", Left.empty() ? "" : (", but not:" + Left).c_str());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
