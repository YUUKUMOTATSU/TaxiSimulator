#pragma once
// One drive as the game would run it, without the game: car, course, examiner and a learner who drives by a script. For score_test.cpp and tour_test.cpp.
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Chauffeur.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Crossing.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Examiner.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Fleet.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Lessons.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Record.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/School.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Tour.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Trips.h"
using namespace sim;

static std::string Text(const char* Name)       // a file of Content/Exam
{
	std::string Path = __FILE__;
	Path = Path.substr(0, Path.find_last_of("/\\") + 1) + "../TokyoTaxi/Content/Exam/" + Name;
	std::ifstream File(Path, std::ios::binary);
	return std::string((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
}

// Rules that only a whole test can show: tour_test.cpp breaks them.
inline const std::set<std::string>& OnlyInTour() { static const std::set<std::string> K = {"seat", "needless_change", "order"}; return K; }
// And those about getting in and out, with nobody driving: board_test.cpp.
inline const std::set<std::string>& OnlyOnBoard() { static const std::set<std::string> K = {"hint_walk", "hint_in_look", "hint_door_close", "hint_lock", "hint_mirror_set", "hint_engine_order", "hint_lamps", "hint_foot", "hint_out_ready", "hint_door_stop", "hint_out_close", "hint_out_lock"}; return K; }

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
	N.Turning = D["turning_radius"].Num(); N.Turns = D["steering_turns"].Num(); N.Power = D["power"].Num(); N.Traction = D["traction"].Num(); N.Creep = D["creep"].Num(); N.CreepTo = D["creep_to"].Num();
	School = SpecOf(N);
	Hull = {S["front_overhang"].Num(), S["length"].Num(), S["width"].Num()};
	TyreHalf = S["tyre_width"].Num() / 2;
	JudgeText = Text("judge.json"); PointsText = Text("points.csv"); CourseText = Text("course.json");
	Yard_.Radius = School.Tyre; Yard_.Half = TyreHalf;
	return Yard_.Read(CourseText, Error);
}

// Somebody who drives properly, but like a person with a pad: late, never quite straight, now slower and now faster, looks a little sooner or later.
struct Person
{
	std::mt19937 Dice; double Shaky;            // 1: very
	double S = 0, F = 0, Gather = 0;
	std::deque<CarInput> Late;
	Person(unsigned Seed, double K) : Dice(Seed), Shaky(K) {}
	double Between(double A, double B) { return A + (B - A) * (Dice() / 4294967296.0); }      // the same everywhere, unlike the distributions of the library
	double Bell() { double Q = -6; for (int I = 0; I < 12; ++I) Q += Between(0, 1); return Q; }
	void Script(Lesson& L)
	{
		L.Kmh *= Between(0.88, 1.03); L.Side *= Between(0.8, 1.1);
		for (Cap& Q : L.Caps) Q.Kmh *= Between(0.85, 1);
		for (Act& A : L.Acts)
		{
			if (A.What == Act::Do::Look) A.B = std::max(0.36, A.B * Between(0.6, 1.6));
			if (A.What == Act::Do::Wait && A.At < 0) A.A *= Between(0.85, 1.6);
			if (A.At < 0) continue;
			if (A.What == Act::Do::Look) A.At = std::max(0.0, A.At + Shaky * Between(-2, 1.2));
			if (A.What == Act::Do::Blink && A.A == 0) A.At += Shaky * Between(0, 3);
			if (A.What == Act::Do::Stop || A.What == Act::Do::Light) A.At = std::max(0.0, A.At - Shaky * Between(0, 0.5));
		}
	}
	void Hands(CarInput& In, double Dt)
	{
		S += -S * Dt / 0.7 + std::sqrt(2 * Dt / 0.7) * 0.022 * Shaky * Bell();
		F += -F * Dt / 1.5 + std::sqrt(2 * Dt / 1.5) * 0.14 * Shaky * Bell();
		Late.push_back(In);
		if ((Gather += Dt) > 0.12) { In = Late.front(); Late.pop_front(); }
		In.Steer = Clamp(In.Steer + S, -1, 1); In.Throttle = Clamp(In.Throttle * (1 + F), 0, 1);
		if (In.Brake <= 0.2 || In.Brake > 0.3) In.Brake = Clamp(In.Brake * (1 + F), 0, 0.36);
	}
};

// One drive, as the game would run it.
struct World
{
	Course Y = Yard_; Record Tape;
	Car C; Gauges G; Dash D; Examiner Ex;
	bool Hand = false, Fits = true;
	int Blinker = 0; double Turned = 0;
	Crossing Rail; bool Ring = false;           // Ring: it begins once, when the learner is almost there
	const Lesson& L; Pupil P;
	Lesson Rest;                                // how it goes on after it was stopped
	Bookmarks Marks; std::vector<double> Along; // and how far along its way the learner was at each of them
	std::string Error, Story;
	double Seconds = 0, Longest = 150;
	const Words* Speech = nullptr; Guide Lead;  // of a whole test
	double Idle = 0;                            // standing about: the script has lost its way
	double Honk = 0;                            // the horn, seconds to go
	double Talk = 0;                            // seconds the examiner is still speaking
	std::vector<std::string> Heard;
	Roads Net; Fleet Rest_; Fleet::Escort Eyes_; bool Minds = false; int Round = 0;      // the others; it minds them
	double Nearest = 1e9;
	Person* Who = nullptr;                      // whose hands they are
	std::function<void(Orders&, double)> Meddle; // whatever else is done to the controls

	explicit World(const Lesson& From) : L(From), P(From, From.Ways.empty() ? 3.44 : School.WheelBase + Hull.Nose)
	{
		C.S = School; C.Manual = true; C.Road = &Y; C.G = L.Cold ? Gear::P : Gear::D;
		if (L.Traction > 0) C.S.Traction = L.Traction;
		P.Pose(C.S, C.X, C.Y, C.Yaw);
		Hand = L.Cold;
		D.Belt = !L.Cold; if (L.Cold) { D.Key = Dash::Power::Off; D.Rpm = 0; }
		Y.Clock.T = L.Clock;
		Rail.Set(L.Alarm ? Crossing::Mode::On : Crossing::Mode::Off);
		Ex.Hull = Hull;
		Ex.Open(JudgeText, PointsText, CourseText, &Y, Error);
		Ex.Exam = L.Exam;
		if (!L.Others.empty()) { Streets(); Rest_.Invite(Ex.Map, Net, Y, L.Others); if (L.Minds) { Minds = true; Eyes_.Take(Rest_, P.Now_.Way); } }
	}
	void Streets() { Json All; Json::Parse(CourseText, All, Error); Net.Hills = Y.Ramps; Net.Read(All["judge"]["links"], Ex.Map, Error); }
	// Among so many others, and it minds them.
	void Join(int Cars, int People, unsigned Seed)
	{
		Streets(); Rest_.Open(Ex.Map, Net, Y, Cars, People, Seed); Rest_.Clear(C.X, C.Y);
		Minds = true; Eyes_.Take(Rest_, P.Now_.Way);
	}
	Learner Me() const { const double B = Hull.Nose + School.Front - Hull.Long / 2; return {C.X + B * std::cos(C.Yaw), C.Y + B * std::sin(C.Yaw), C.Yaw, C.U, C.Steer, D.Live() ? Blinker : 0, Ex.NextSide, true}; }
	bool Step(double Dt)                        // false: over
	{
		if (Ring && Lead.Leg() && Lead.Leg()->M.From.On == Ex.Map.RailOn) { Rail.Begin(); Ring = false; }
		P.Rings = Rail.Closed();
		if (Minds) { Eyes_.Step(Rest_, Y.Clock, P.Eye.At + P.Front, C.U); P.Far = Eyes_.Far; P.Speed = Eyes_.Speed; P.Free = Eyes_.Free; P.Behind = Eyes_.Behind; }
		Orders O = P.Step(C, G, Y.Clock, Dt);
		if (Who) Who->Hands(O.In, Dt);
		if (Meddle) Meddle(O, Dt);
		for (const Act& A : O.Touched)
			switch (A.What)
			{
			case Act::Do::Blink: Blinker = (int)A.A; Turned = 0; break;
			case Act::Do::Hand: Hand = A.A > 0; break;
			case Act::Do::Horn: Honk = 0.3; break;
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
		if (Rest_.Is()) { Rest_.Step(Me(), Y.Clock, Dt); M.Them = Rest_.Look(Y.Clock); }
		if (Verbose && Seconds > CarsFrom && Seconds < CarsTo && std::fmod(Seconds, 0.5) < Dt) for (const Mover& K : M.Them.Near) if (!K.Walks) { char Q[200]; std::snprintf(Q, sizeof Q, "             car %d (%.1f, %.1f) %.0f deg %.1f m/s rest %.1f  %s\n", K.Id, K.X, K.Y, K.Yaw * 57.3, K.V, Rest_.Cars[(size_t)K.Id].Rest, Rest_.Cars[(size_t)K.Id].Cause.c_str()); Story += Q; }
		if (Verbose) for (const Bother& B : M.Them.Bothers) if (B.Brake > 0.4) { const Mover K = Rest_.Body((size_t)B.Car); char Q[200]; std::snprintf(Q, sizeof Q, "      %6.2f s  car %d (%.1f, %.1f) %.0f deg %.1f m/s brakes %.2f, %s  %s\n", Seconds, B.Car, K.X, K.Y, K.Yaw * 57.3, K.V, B.Brake, B.Is == Bother::Why::Behind ? "behind" : B.Is == Bother::Why::Oncoming ? "oncoming" : "crossing", Rest_.Cars[(size_t)B.Car].Cause.c_str()); Story += Q; }
		const bool Was_ = Ex.Helping;
		std::vector<Solid> Moves;                                             // no copy of all that stands there: that took longer than the rest of the step
		for (const Mover& K : M.Them.Near) { Moves.push_back(Fleet::Shape(K)); const double Q = Moves.back().Gap(Me().X, Me().Y, C.Yaw, Hull.Long / 2, Hull.Wide / 2); if (Q < Nearest) { Nearest = Q; if (Q < 0.6) { char Z[200]; std::snprintf(Z, sizeof Z, "      %6.2f s  nearer %.2f m: %s%d (%.1f, %.1f) %.0f deg %.1f m/s, I (%.1f, %.1f) %.0f deg %.1f km/h\n", Seconds, Q, K.Walks ? "person " : "car ", K.Id, K.X, K.Y, K.Yaw * 57.3, K.V, Me().X, Me().Y, C.Yaw * 57.3, C.Kmh()); Story += Z; } } }
		for (size_t I = 0; I < Y.Solids.size() + Moves.size(); ++I)
		{
			const Solid& S = I < Y.Solids.size() ? Y.Solids[I] : Moves[I - Y.Solids.size()];
			const double B = Hull.Nose + School.Front - Hull.Long / 2;
			if (std::abs(S.X - C.X) > 60 || std::abs(S.Y - C.Y) > 60 || S.Gap(C.X + B * std::cos(C.Yaw), C.Y + B * std::sin(C.Yaw), C.Yaw, Hull.Long / 2, Hull.Wide / 2) > 0) continue;
			const double V = std::abs(C.U);
			C = Was; C.U = -0.1 * Was.U; C.V = C.R = 0;
			M.Hits.push_back({S.Id, V * 3.6});
			break;
		}
		D.Step(C, In.Throttle, Dt); G.Step(C); Y.Clock.Step(Dt); Rail.Step(Dt, false);
		const double A = std::abs(C.Steer);
		if (Blinker) { Turned = std::max(Turned, C.Steer * Blinker); if (!L.Sticky && Turned > 0.16 && A < 0.03) Blinker = 0; }
		M.C = &C; M.G = &G; M.D = &D; M.Throttle = In.Throttle; M.Brake = In.Brake; M.Hand = Hand; M.Alarm = Rail.Closed(); M.Horn = Honk > 0; Honk -= Dt; M.Blinker = Blinker; M.Dark = L.Dark; M.Lights = L.Lights; M.Look = O.Look; M.Nod = O.Nod; M.Fits = Fits;
		Ex.Step(M, Dt);
		if (Ex.Helping && !Was_) for (const Mover& K : M.Them.Near) if (std::hypot(K.X - C.X, K.Y - C.Y) < 12) { char Q[200]; std::snprintf(Q, sizeof Q, "      %6.2f s  near: %s%d (%.1f, %.1f) %.0f deg %.1f m/s  %s\n", Seconds, K.Walks ? "person " : "car ", K.Id, K.X, K.Y, K.Yaw * 57.3, K.V, K.Walks ? "" : Rest_.Cars[(size_t)K.Id].Cause.c_str()); Story += Q; }
		Tape.Step(M, Ex, Y.Clock);
		Seconds += Dt;
		for (const int I : Ex.News)
		{
			const Fault& F = Ex.Paper.List[(size_t)I];
			char Q[300];
			std::snprintf(Q, sizeof Q, "      %6.2f s  %s %-18s %s · %s  (%.1f, %.1f) %.1f km/h  value %.2f limit %.2f\n", F.At.T, F.At.Place.c_str(), F.R->Key.c_str(), F.R->Zh.c_str(), Ex.Paper.Says((size_t)I).c_str(), F.At.X, F.At.Y, F.At.Kmh, F.Value, F.Limit);
			Story += Q;
		}
		if (Verbose && std::fmod(Seconds, 0.5) < Dt) { char Q[200]; std::snprintf(Q, sizeof Q, "      %6.2f s  (%.2f, %.2f) %.0f deg %.1f km/h  steer %.2f  thr %.2f brk %.2f  %s  look %s  lamp %d  off %.2f  far %.1f free %d ahead %.1f wait %d\n", Seconds, C.X, C.Y, C.Yaw * 57.3, C.Kmh(), C.Steer, In.Throttle, In.Brake, Ex.Place().c_str(), Eyes::Name(Ex.Sight.Now.At), Blinker, P.Eye.Off, std::min(P.Far, 999.0), P.Free, std::min(M.Them.Ahead, 999.0), M.Them.Wait); Story += Q; }
		if (Speech)
		{
			Talk -= Dt;
			Lead.Step(Ex, Ex.Done ? Guide::Driver::Gone : Seconds < 1 ? Guide::Driver::Outside : D.Runs() ? Guide::Driver::Ready : Guide::Driver::Seated, Talk > 0, Dt);
			for (const std::string& K : Lead.Say)
			{
				const Words::Phrase* W = Speech->Find(K);
				Heard.push_back(W ? K : "?" + K);
				if (W) Talk = std::max(Talk, 0.0) + 0.6 + 0.045 * (double)W->Ja.size();      // three bytes a letter, about seven letters a second
				char Q[300];
				std::snprintf(Q, sizeof Q, "      %6.2f s  「%s」 part %d, %.0f m left  (%.1f, %.1f)\n", Seconds, W ? W->Zh.c_str() : K.c_str(), Ex.Leg, Lead.Left(Ex), C.X, C.Y);
				Story += Q;
			}
			if (Marks.Step(Ex, C, G, D, Lead)) Along.push_back(P.Eye.At);
		}
		Idle = std::abs(C.U) > 0.01 ? 0 : Idle + Dt;
		return !O.Over && !Ex.Paper.Ended() && Seconds < Longest && Idle < (Minds ? 150 : 80);
	}
	// Stopped: once more from the last good place, driven as in this lesson.
	bool Again(const Lesson& From)
	{
		const Bookmark* B = Marks.Back(Ex, C, G, D, Lead);
		if (!B) return false;
		Rest = Trips::Rest(From, Lead, C, Along[B->Number], P.Front);
		P = Pupil(Rest, P.Front); P.Place(Along[B->Number]);
		Hand = true; Blinker = 0; Turned = 0; Idle = 0; Talk = 0;
		return true;
	}
	void Run(double Dt) { while (Step(Dt)) {} for (double Q = 0; Q < 0.5 && !Ex.Paper.Ended(); Q += Dt) Step(Dt); }
	static inline bool Verbose = false;
	static inline double CarsFrom = 1e9, CarsTo = 1e9;      // also tells the others, from and to these seconds
};
