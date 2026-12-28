// g++ -std=c++20 -O2 -Wall -Wextra -pthread -o coach_test coach_test.cpp && ./coach_test
// The coach shows every item: from where it begins, with every step done, nothing written down against him, and every sentence said before the thing it is about. coach_test <item> tells how it went.
#include <atomic>
#include <map>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Buttons.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Coach.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Items All;
static Demos Shows;
static size_t Letters(const std::string& S) { size_t N = 0; for (const char C : S) N += (C & 0xC0) != 0x80; return N; }

struct Shown
{
	std::string Story, Which; bool Over = false; int Missed = 99, Lines = 0, Told = 0, Rows = 0; double T = 0, Held = 0, Slow = 0, Longest = 0, Late = 0, X = 0, Y = 0;
	std::map<std::string, int> Feet, Rim;
};

// One item, shown as the game would: parked at its beginning, the voice as fast as this (seconds a letter; 0: no voice).
static Shown Show(const Item& I, double Voice, const double Real)
{
	Shown R; double Pace = 1;
	Course Yard = Yard_;
	Car C; C.S = School; C.Manual = true; C.Road = &Yard; C.G = Gear::P; C.X = I.X; C.Y = I.Y; C.Yaw = I.Yaw;
	Gauges G; Dash H; Examiner Ex; Drill D; Boarding B; Coach Me; std::string Error;
	B.Hull = Hull; B.Ready();
	bool Hand = true; int Blinker = 0; double Turned = 0;
	if (I.Foot || I.Cold) { H.Key = Dash::Power::Off; H.Belt = false; H.Rpm = 0; }
	if (I.Foot) { B.Begin(7); B.Free = true; }
	Ex.Hull = Hull; Ex.Open(JudgeText, PointsText, CourseText, &Yard, Error); Ex.Exam = false;
	D.Begin(&I);
	const Demo* W = Shows.Find(I.Id);
	Me.Long = [Voice](const std::string& S) { return Voice * (double)Letters(S); };
	Me.Begin(Shows, *W, School.WheelBase + Hull.Nose);
	Yard.Clock.T = Me.Lesson_().Clock;
	See Was = See::Ahead; double Same = 0, Look = 0, Nod = 0, Gone = 0; bool Locked = false;
	const auto Tell = [&](const std::string& S) { char Q[400]; std::snprintf(Q, sizeof Q, "      %6.2f s  (%.1f, %.1f) %4.1f km/h  %s\n", R.T, C.X + (School.Front + Hull.Nose) * std::cos(C.Yaw), C.Y + (School.Front + Hull.Nose) * std::sin(C.Yaw), C.Kmh(), S.c_str()); R.Story += Q; };
	std::string Feet, Rim;
	for (; R.T < 400 && !Me.Over(); R.T += Real)
	{
		const double Dt = Real * Pace;
		const Coach::Out O = Me.Step(C, G, Yard.Clock, B, H, Hand, Dt, Real);
		Pace = O.Pace; if (Pace < 0.97) R.Slow += Real;
		if (O.Spoke) { ++R.Told; Tell("「" + Me.Now.Say + "」"); }
		if (O.Held) { R.Held += Real; Gone += Real; R.Longest = std::max(R.Longest, Gone); continue; }
		Gone = 0;
		if (Me.Feet.Key != Feet) { Feet = Me.Feet.Key; ++R.Feet[Feet]; Tell("   feet " + Feet); }
		if (Me.Wheel.Key != Rim) { Rim = Me.Wheel.Key; ++R.Rim[Rim]; Tell("   wheel " + Rim); }
		for (const Act& A : O.O.Touched)
		{
			Tell("   " + Demos::KeyOf(A));
			switch (A.What)
			{
			case Act::Do::Blink: Blinker = (int)A.A; Turned = 0; break;
			case Act::Do::Hand: Hand = A.A > 0; break;
			case Act::Do::Shift: C.G = (Gear)(int)A.A; break;
			case Act::Do::Window: H.Window = A.A > 0; break;
			case Act::Do::Belt: H.Belt = A.A > 0; break;
			case Act::Do::Key: H.Key = A.A > 0 ? Dash::Power::Run : Dash::Power::Off; if (A.A > 0) H.Rpm = 1300; break;
			default: break;
			}
		}
		if (O.Toggle) B.Toggle(std::abs(C.Kmh()) < 0.4);
		if (O.Move) B.Move(O.Move);
		if (O.Lock) B.SetLock(!B.Locked);
		if (O.Belt) H.Belt = !H.Belt;
		if (O.Start) (void)H.Button(C, O.O.In.Brake);
		if (B.OnFoot()) Look = Nod = 0; else { Look = O.O.Look; Nod = O.O.Nod; }
		const See At = Ex.Sight.Find(Look, Nod);
		Same = At == Was ? Same + Dt : 0; Was = At;
		Boarding::Input In = O.B;
		In.Look = Same > 0.25 ? At : See::Ahead; In.Odo = Ex.Odo; In.Kmh = std::abs(C.Kmh()); In.Brake = O.O.In.Brake; In.Belt = H.Belt; In.Runs = H.Runs(); In.Hand = Hand; In.Park = C.G == Gear::P;
		B.Step(In, Dt);
		for (const Boarding::Hint& N : B.Hints) { Tell(std::string("   HINT ") + N.Key); ++R.Lines; }
		if (B.IsGone() && !Locked) { Locked = true; B.Hints.clear(); B.Over(); for (const Boarding::Hint& N : B.Hints) { Tell(std::string("   HINT ") + N.Key); ++R.Lines; } }
		H.Door = B.Door > Boarding::Ajar;
		CarInput Go = O.O.In; Go.HandBrake = Hand;
		C.Engine = H.Runs();
		C.Step(Go, Dt);
		Moment M;
		const double Mid = Hull.Nose + School.Front - Hull.Long / 2;
		for (const Solid& S : Yard.Solids) if (std::abs(S.X - C.X) < 40 && std::abs(S.Y - C.Y) < 40 && S.Gap(C.X + Mid * std::cos(C.Yaw), C.Y + Mid * std::sin(C.Yaw), C.Yaw, Hull.Long / 2, Hull.Wide / 2) <= 0) { M.Hits.push_back({S.Id, std::abs(C.Kmh())}); C.U = 0; }
		H.Step(C, Go.Throttle, Dt); G.Step(C); Yard.Clock.Step(Dt);
		const double A = std::abs(C.Steer);
		if (Blinker) { Turned = std::max(Turned, C.Steer * Blinker); if (Turned > 0.16 && A < 0.03) Blinker = 0; }
		M.C = &C; M.G = &G; M.D = &H; M.Throttle = Go.Throttle; M.Brake = Go.Brake; M.Hand = Hand; M.Blinker = Blinker; M.Look = Look; M.Nod = Nod; M.Fits = B.Fits();
		Ex.Step(M, Dt);
		for (const int K : Ex.News) { const Fault& F = Ex.Paper.List[(size_t)K]; R.Which += " " + F.R->Key; Tell("   AGAINST HIM " + F.R->Key + " " + F.R->Zh + " " + Ex.Paper.Says((size_t)K)); ++R.Lines; }
		const size_t Before = D.At;
		D.Step(M, Ex, Yard.Clock, B);
		for (size_t K = Before; K < D.At; ++K) Tell(std::string(D.Marks[K] == Drill::Mark::Done ? "   ✓ " : "   MISSED ") + I.Steps[K].Say);
	}
	R.Over = Me.Over(); R.Missed = D.Over() ? D.Missed() : 99; R.Rows = (int)D.At; R.X = C.X; R.Y = C.Y;
	if (!D.Over() && D.Now()) Tell("   waits for: " + D.Now()->Say);
	return R;
}

int main(int N, char** V)
{
	std::string Error;
	const bool Read = Load(Error) && All.Read(Text("practice.json"), Error);
	CHECK(Read, "car, course and items are read %s", Error.c_str());
	const bool Shown_ = Read && Shows.Read(Text("coach.json"), All, Yard_, School.WheelBase - School.Front, Error);
	CHECK(Shown_, "the coach shows %d items%s", (int)Shows.All.size(), Error.c_str());
	if (!Shown_) return 1;
	const std::string Only = N > 1 ? V[1] : "";
	size_t Long = 0, Why = 0, Count = 0; std::string Unknown, Named;
	const auto See_ = [&](const Tip& T) { Long = std::max(Long, Letters(T.Say)); Why = std::max(Why, Letters(T.Why)); Count += !T.Say.empty(); if ((T.Say + T.Why).find('{') != std::string::npos) Named += " " + T.Say; };
	for (const Demo& D : Shows.All) { for (const Tip& T : D.Tips) See_(T); for (const Deed& K : D.Before) See_(K.Said); for (const Deed& K : D.After) See_(K.Said); }
	for (const auto& [K, W] : Shows.Words) for (const Buttons::Set Is : {Buttons::Set::PlayStation, Buttons::Set::Xbox, Buttons::Set::Keys}) if (W != "轻踩刹车，减到 {} 以下") Buttons::Fill(W, Is, &Unknown);
	CHECK(Long <= 24 && Why <= 34 && Named.empty(), "%d sentences, none longer than %d letters, no reason longer than %d%s", (int)Count, (int)Long, (int)Why, Named.c_str());
	CHECK(Unknown.empty(), "the lines for hands and feet name buttons that exist%s", Unknown.c_str());

	struct Job { const Item* I; double Voice, Dt; };
	std::vector<Job> Jobs;
	for (const Item& I : All.All) if (Only.empty() || Only == I.Id) for (const auto& [Voice, Dt] : std::vector<std::pair<double, double>>{{0.21, 1 / 60.0}, {0, 0.02}, {0.21, 1 / 25.0}}) Jobs.push_back({&I, Voice, Dt});
	std::vector<Shown> Got(Jobs.size());
	std::atomic<size_t> Next{0}; std::vector<std::thread> Crew;
	for (unsigned Q = 0; Q < std::max(1u, std::thread::hardware_concurrency() / 2); ++Q) Crew.emplace_back([&] { for (size_t K; (K = Next++) < Jobs.size();) Got[K] = Show(*Jobs[K].I, Jobs[K].Voice, Jobs[K].Dt); });
	for (std::thread& T : Crew) T.join();
	for (size_t K = 0; K < Jobs.size(); ++K)
	{
		const Shown& R = Got[K]; const Item& I = *Jobs[K].I; const Demo& D = *Shows.Find(I.Id);
		int Tips = 0; for (const Tip& T : D.Tips) Tips += !T.Say.empty(); for (const auto* L : {&D.Before, &D.After}) for (const Deed& Q : *L) Tips += !Q.Said.Say.empty();
		const bool Good = R.Over && R.Missed == 0 && R.Lines == 0 && R.Told == Tips && R.T < 150 && R.Longest < 1.5 && R.Slow < R.T * 0.4;
		CHECK(Good, "%s, %s, %.0f frames a second: %d of %d steps done, %d against him%s, %d of %d sentences, %.0f s, %.1f s of them slower, %.1f s everything waited (at most %.1f s at once)", I.Id.c_str(), Jobs[K].Voice > 0 ? "with a voice" : "to read", 1 / Jobs[K].Dt, R.Missed == 99 ? R.Rows : (int)I.Steps.size() - R.Missed, (int)I.Steps.size(), R.Lines, R.Which.c_str(), R.Told, Tips, R.T, R.Slow, R.Held, R.Longest);
		if ((!Good && K % 3 == 0) || (!Only.empty() && K == 0)) std::printf("%s", R.Story.c_str());
	}
	std::printf("%d failed\n", Bad);
	return Bad != 0;
}
