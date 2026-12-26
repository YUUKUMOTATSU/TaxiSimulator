#pragma once
// One drive as the game would run it, without the game: car, course, examiner and a learner who drives by a script. For score_test.cpp and tour_test.cpp.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Chauffeur.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Crossing.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Examiner.h"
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
	double Talk = 0;                            // seconds the examiner is still speaking
	std::vector<std::string> Heard;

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
	}
	bool Step(double Dt)                        // false: over
	{
		if (Ring && Lead.Leg() && Lead.Leg()->M.From.On == Ex.Map.RailOn) { Rail.Begin(); Ring = false; }
		P.Rings = Rail.Closed();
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
		D.Step(C, In.Throttle, Dt); G.Step(C); Y.Clock.Step(Dt); Rail.Step(Dt, false);
		const double A = std::abs(C.Steer);
		if (Blinker) { Turned = std::max(Turned, C.Steer * Blinker); if (!L.Sticky && Turned > 0.16 && A < 0.03) Blinker = 0; }
		M.C = &C; M.G = &G; M.D = &D; M.Throttle = In.Throttle; M.Brake = In.Brake; M.Hand = Hand; M.Alarm = Rail.Closed(); M.Blinker = Blinker; M.Look = O.Look; M.Nod = O.Nod; M.Fits = Fits;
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
		return !O.Over && !Ex.Paper.Ended() && Seconds < Longest && Idle < 60;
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
};
