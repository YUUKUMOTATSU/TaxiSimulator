#pragma once
// The examiner: watches car, driver and course, and writes down every mistake by the national standard (Sheet.h). It judges what the car did, not a planned way, so that a wrong turn costs nothing and what happens on the way back counts. No engine types.
#include <cstring>
#include <deque>
#include <string>
#include <vector>
#include "Dash.h"
#include "Eyes.h"
#include "Gauges.h"
#include "Others.h"
#include "Places.h"
#include "Sheet.h"

namespace sim
{
struct Limits                                   // "limits" in Content/Exam/judge.json, where each one is explained
{
	double Glance = 0, Fresh = 0, Mirror = 0, BeforeTurn = 0, Away = 0, AwayKmh = 0, Still = 0, LineNear = 0, LineEarly = 0, AmberMinus = 0, React = 0, Dawdle = 0, Creep = 0, Roll1 = 0, Roll2 = 0, Roll3 = 0;
	double KerbFar = 0, SamePlace = 0, HitHard = 0, HitPress = 0, SwitchFree = 0, SwitchMax = 0, SwitchM = 0, TurnLeft = 0, TurnRight = 0, Blind = 0, Hill = 0, Steep = 0, Side1 = 0, Side2 = 0;
	double BendKmh = 0, BendS = 0, BendFoot = 0, StartG = 0, Rev = 0, BrakeG = 0, SharpKmh = 0, PumpKmh = 0, TurnSignal = 0, Short = 0, ChangeSignal = 0, OffS = 0, OffM = 0, NearLeft = 0, NearRight = 0, Swing = 0;
	double Wide = 0, WideTight = 0, Early = 0, Change = 0, Weave = 0, WeaveS = 0, RightSide = 0, Pole = 0, SideM = 0, Askew = 0, BerthM = 0, Under = 0, Over = 0, Feel = 0, Help = 0;
	double MadeSlow = 0, MadeStop = 0, MadeBehind = 0, FollowMinus = 0, FollowS = 0, StandGap = 0, Beside = 0, PersonM = 0, PersonKmh = 0, BoxS = 0, QueueM = 0;
	double BeforeTurnM = 0, StreetKmh = 0, NarrowKmh = 0, FastMore = 0, CrossKmh = 0, RushKmh = 0, CoastKmh = 0, CoastM = 0, IdleS = 0, StuckS = 0, SoonM = 0, SoonS = 0, HornM = 0, Once = 0, Pair = 0, Told = 0;

	bool Read(const Json& J, std::string& Error)
	{
		const struct { const char* Name; double* To; } All[] =
		{
			{"glance_s", &Glance}, {"fresh_s", &Fresh}, {"mirror_s", &Mirror}, {"before_turn_s", &BeforeTurn}, {"away_s", &Away}, {"away_kmh", &AwayKmh}, {"still_s", &Still}, {"line_near_m", &LineNear}, {"line_early_m", &LineEarly},
			{"amber_minus", &AmberMinus}, {"react_s", &React}, {"dawdle_s", &Dawdle}, {"creep_m", &Creep}, {"roll_1_m", &Roll1}, {"roll_2_m", &Roll2}, {"roll_3_m", &Roll3}, {"kerb_far_m", &KerbFar}, {"same_place_m", &SamePlace}, {"once_s", &Once}, {"pair_m", &Pair}, {"told_s", &Told}, {"hit_hard_kmh", &HitHard},
			{"hit_press_s", &HitPress}, {"switch_free", &SwitchFree}, {"switch_max", &SwitchMax}, {"switch_m", &SwitchM}, {"turn_left_kmh", &TurnLeft}, {"turn_right_kmh", &TurnRight}, {"blind_kmh", &Blind}, {"hill_kmh", &Hill}, {"steep", &Steep},
			{"side_1_g", &Side1}, {"side_2_g", &Side2}, {"bend_brake_kmh", &BendKmh}, {"bend_brake_s", &BendS}, {"bend_brake_pedal", &BendFoot}, {"start_g", &StartG}, {"rev_rpm", &Rev}, {"brake_g", &BrakeG}, {"brake_sharp_kmh", &SharpKmh}, {"pump_kmh", &PumpKmh},
			{"turn_signal_m", &TurnSignal}, {"short_m", &Short}, {"change_signal_s", &ChangeSignal}, {"signal_off_s", &OffS}, {"signal_off_m", &OffM}, {"near_left_m", &NearLeft}, {"near_right_m", &NearRight}, {"swing_m", &Swing}, {"wide_m", &Wide},
			{"wide_tight_m", &WideTight}, {"early_m", &Early}, {"change_m", &Change}, {"weave_m", &Weave}, {"weave_s", &WeaveS}, {"right_side_s", &RightSide}, {"pole_m", &Pole}, {"side_m", &SideM}, {"askew_m", &Askew}, {"berth_m", &BerthM},
			{"under_kmh", &Under}, {"over_kmh", &Over}, {"feel_share", &Feel}, {"help_kmh", &Help},
			{"made_slow_g", &MadeSlow}, {"made_stop_g", &MadeStop}, {"made_behind_g", &MadeBehind}, {"follow_minus", &FollowMinus}, {"follow_s", &FollowS}, {"stand_gap_m", &StandGap}, {"beside_m", &Beside}, {"person_m", &PersonM}, {"person_kmh", &PersonKmh}, {"box_s", &BoxS}, {"queue_m", &QueueM},
			{"before_turn_m", &BeforeTurnM}, {"street_kmh", &StreetKmh}, {"narrow_kmh", &NarrowKmh}, {"fast_more", &FastMore}, {"cross_kmh", &CrossKmh}, {"rush_kmh", &RushKmh}, {"coast_kmh", &CoastKmh}, {"coast_m", &CoastM}, {"idle_s", &IdleS}, {"stuck_s", &StuckS}, {"soon_m", &SoonM}, {"soon_s", &SoonS}, {"horn_m", &HornM},
		};
		for (const auto& A : All) { const Json& V = J[A.Name].At(0); if (V.Is != Json::Kind::Number) Error += std::string(" ") + A.Name + ";"; *A.To = V.Num(); }
		return Error.empty();
	}
	// Clearly more than the standard says: what is judged by feeling, and what is read off a needle.
	bool Felt(double V, double Standard) const { return V >= Standard * (1 + Feel); }
	bool Faster(double Kmh, double Standard) const { return Kmh > Standard + Over; }
};

struct Knock { std::string What; double Kmh = 0; };      // the body met something and lost this much speed
struct Body { double Nose = 0.84, Long = 4.40, Wide = 1.695; };      // front axle to bumper, length, width

struct Moment                                   // everything the examiner can see of the car now
{
	const Car* C = nullptr;
	const Gauges* G = nullptr;
	const Dash* D = nullptr;
	double Throttle = 0, Brake = 0;
	bool Hand = false, Alarm = false;           // handbrake; the level crossing rings
	bool Horn = false;
	int Blinker = 0;                            // lever: 1 left, -1 right
	double Look = 0, Nod = 0;                   // the driver's eyes, degrees, right and up positive
	bool Fits = true;                           // seat, backrest and steering wheel are where they should be
	std::vector<Knock> Hits;
	Others Them;                                // the other cars and the people
	bool Dark = false, Lights = false;          // it is night; the headlamps are on
};
struct Stand_ { int On = -1, Way = 1; double S = 0, D = 0, H = 0; const Passage* In = nullptr; bool Rest = false; };      // where the car is: street, bumper along it, middle to the left of its middle line, turned against it; narrow passage

struct Examiner
{
	Limits L;
	Rules Book;
	double Unlit = 0; bool Unlit_ = false;      // seconds driven in the dark without headlamps; it was said
	Eyes Sight;
	Places Map;
	Body Hull;
	Sheet Paper;
	bool Exam = false;                          // a whole test: falling below the pass mark ends it
	std::vector<int> News;                      // lines of the sheet that are new or got worse in the last step
	std::vector<std::string> Said;              // what the examiner said in the last step, keys of words.csv
	bool Helping = false;                       // the examiner stands on the second brake
	bool Out = false, Done = false;             // the driver has got out; and has closed the door
	double T = 0, Odo = 0;                      // seconds, metres since the start
	// Of a whole test, told by Guide (Tour.h):
	bool Muted = false;                         // on the way to the start nothing counts
	bool Led = false;                           // the examiner says where to go: a lane is changed for a reason, and a speed holds when it was asked for
	int Leg = 0, NextSide = 0, Goal = -1;       // part of the test, from 1; the side of the turn that comes next, 1 left, -1 right; the berth where it ends
	std::vector<bool> Asked;                    // the stretches whose speed was asked for

	// Texts of judge.json, points.csv and the course.
	bool Open(const std::string& Judge, const std::string& Points, const std::string& CourseText, const Course* C, std::string& Error)
	{
		Json J;
		std::string E;
		Error.clear();
		if (!Json::Parse(Judge, J, E)) { Error = "judge.json " + E; return false; }
		if (!L.Read(J["limits"], E)) Error += "judge.json lacks" + E;
		if (!Sight.Read(J["eyes"])) Error += " judge.json: eyes;";
		if (!Book.Read(Points, E)) Error += " points.csv:" + E;
		if (!Map.Read(CourseText, *C, E)) Error += " judge in the course:" + E;
		Yard = C; Sight.Long = L.Glance; Needed = (int)J["pass"].Num(70);
		Begin();
		return Error.empty();
	}
	// A new sheet.
	void Begin()
	{
		Paper = Sheet(); Paper.Book = &Book; Paper.Pass = Needed;
		T = Odo = 0; Out = Done = Checked = Tried = RoomSeen = Muted = Led = Unlit_ = false; Unlit = 0;
		Leg = NextSide = 0; Goal = -1; Asked.clear();
		News.clear(); Said.clear();
		Sight.Reset(0);
		Jump();
	}
	// The car was put somewhere else: nothing of what it was doing counts any more, the sheet stays.
	void Jump() { M = nullptr; Now = State(); Now.Rest = L.Still; Now.RestT = T; Now.Parked = true; Helping = false; Sight.Reset(T); }

	// Taken up again after it was stopped, from a place on the way: what was written down since then is gone.
	void Again(size_t Lines, const std::vector<bool>& Told, bool AtStart)
	{
		if (Lines < Paper.List.size()) Paper.List.erase(Paper.List.begin() + (long)Lines, Paper.List.end());
		++Paper.Again;
		Out = Done = false; Asked = Told; News.clear(); Said.clear();
		Jump();
		if (AtStart) Formal();
	}
	bool Starting() const { return Now.Formal; }
	void Hear(const std::string& Place, int Side) { if (Now.Asks.size() > 8) Now.Asks.pop_front(); Now.Asks.push_back({Place, Side, T}); }      // this turn has just been asked for
	double AskedT(const std::string& Place, int Side) const { double At = -1e9; for (const auto& Q : Now.Asks) if (Q.Place == Place && Q.Side == Side) At = Q.T; return At; }

	void Step(const Moment& Seen, double Dt)
	{
		News.clear(); Said.clear();
		if (!Yard || Done) return;
		M = &Seen;
		const Car& C = *Seen.C;
		const double Dx = C.X - Now.X, Dy = C.Y - Now.Y, Ahead = Now.Known ? Dx * std::cos(C.Yaw) + Dy * std::sin(C.Yaw) : 0;
		if (std::abs(Ahead) > 3) { Jump(); M = &Seen; }
		const bool First = !Now.Known;
		T += Dt;
		Now.Moved = First || std::abs(Ahead) > 3 ? 0 : Ahead;
		Now.X = C.X; Now.Y = C.Y; Now.Known = true; Now.Dt = Dt;
		Stood = Resting();
		if (First) { Now.Was = C.G; Now.Ran = Seen.D->Runs(); Now.Door = Seen.D->Door; }
		Odo += std::abs(Now.Moved);
		Kmh = std::abs(C.Kmh()); Climb = Seen.G->Slope;
		Cos = std::cos(C.Yaw); Sin = std::sin(C.Yaw);
		const double Rear = C.S.WheelBase - C.S.Front;
		Fx = C.X + (C.S.Front + Hull.Nose) * Cos; Fy = C.Y + (C.S.Front + Hull.Nose) * Sin;
		Mx = C.X + (C.S.Front - Rear) / 2 * Cos; My = C.Y + (C.S.Front - Rear) / 2 * Sin;
		Bx = Fx - Hull.Long / 2 * Cos; By = Fy - Hull.Long / 2 * Sin;
		Sight.Step(Seen.Look, Seen.Nod, T);
		RoomSeen |= Sight.Now.At == See::Room && !Sight.Past.empty() && Sight.Past.back().At == See::Room;

		Follow();
		Traffic();
		Levers();
		Going();
		Wheels();
		Knocks();
		Narrow();
		Slope_();
		Lines();
		Crossings();
		Shifts();
		Stretches();
		Hasty();
		Hill();
		Railway();
		Standing();
		Idling();
		Pedals();
		Looking();
		Door();
		if (Seen.Dark && !Seen.Lights && Kmh > 3) { if ((Unlit += Dt) > 3 && !Unlit_) { Unlit_ = true; Book_("hint_lights"); } }
		else Unlit = 0;
		Now.Was = C.G; Now.Ran = Seen.D->Runs(); Now.Door = Seen.D->Door;
		if (Exam && !Paper.Ended() && Paper.Score() < Paper.Pass) Book_("below_pass");
		M = nullptr;
	}

	// Where the car is, in words.
	std::string Place() const
	{
		if (Now.In) return Now.In->Id;
		if (Map.RailOn >= 0 && Map.Rail.Inside(Bx, By)) return Map.Rail.Id;
		if (!Now.Passing.empty()) return Map.Junctions[(size_t)Now.Passing.back().J].Id;
		for (const Box& B : Map.Bends) if (B.Inside(Bx, By)) return B.Id;
		if (Now.On < 0) return Yard ? Yard->Title : "";
		if (const Berth* B = Near()) return B->Id;
		return Map.Streets[(size_t)Now.On].Id;
	}
	Stand_ At() const { return {Now.On, Now.In ? Now.InWay : Now.Way, Now.In ? Now.InS : Now.S, Now.D, Now.In ? 0 : Now.H, Now.In, Resting()}; }
	bool Parking() const { return AtBerth() && Resting() && Now.Settled; }      // at a pole, handbrake or P
	Sensor& Light() const { return Yard->Clock.Slope; }                        // the lamp on the slope
	double Slope() const { return Climb; }
	// The start that is judged in full, from standing at the pole.
	void Formal() { Muted = false; Now.Formal = Now.Parked = Now.Settled = true; Now.Checked = false; Now.Open.clear(); Now.Side = false; Now.For = Why::None; }
	// Something that was judged elsewhere: getting in, or not following the examiner.
	int Note(const char* Key, double Value = 0, double Limit = 0) { const bool Was = Muted; Muted = false; const int I = Book_(Key, Value, Limit); Muted = Was; return I; }

private:
	enum class Why { None, Go, Change, Turn };
	struct Blink { int Side; double T0, T1, Odo0; bool Told = false, Used = false; };      // T1: 1e18 while it is on; found fault with; has done its work
	struct Sample { double S, D, T; };                                       // bumper along the street, middle of the car to the left of the middle line
	struct Mark { int Axle; double X, Y; int Case; bool Up, Far; };
	struct Move { int Side; double Way, T0, T1, RoomS; };                    // sideways, and how long it had been on this street
	struct Pass                                                              // through one crossing or past one mouth, from the bumper in until the middle of the car is out
	{
		int J, From; double T, Odo, Room;                                    // when it came in; how far it had driven on that street
		std::vector<Sample> Way;                                             // and how it came
		double Turned = 0, Top = 0, TurnTop = 0, TurnT = 0, HalfT = 0, RearGap = 1e9, Inner = 0, Cx = 0, Cy = 0;      // the corner on its left
		bool Outside = false, Looked = false;
		int Leg = 0;                                                         // the part of the test it belongs to, also when the next one has begun
		int Kept = 0; double KeptT = 0, KeptOdo = 0, KeptEnd = 0; Why KeptFor = Why::None;      // the lamp was still on from the last turn: it may be meant for this one
	};

	struct State
	{
		bool Known = false;
		double X = 0, Y = 0, Moved = 0, Dt = 0;
		sim::Gear Was = sim::Gear::P; bool Ran = true, Door = false;
		// street
		int On = -1, Way = 1; double S = 0, D = 0, H = 0, JoinS = 0, JoinT = 0; bool Bent = false;      // still in the bend or turn that led to this street
		std::deque<Sample> Past;
		// blinker
		int InWay = 1; double InS = 0, InOdo = -1e9; const Passage* InOf = nullptr;                                      // through the narrow passage: from which end, and how far
		struct Ask { std::string Place; int Side; double T; };
		std::deque<Ask> Asks;                                                // turns the examiner asked for
		std::deque<Blink> Blinks; int Lever = 0;
		Why For = Why::None; double ForT = 0, ForOdo = 0; int ForSide = 0;    // what the lamp that is on was good for, and when that was over
		// standing and starting
		double Rest = 0, RestT = 0, GoT = -1e9, GoWay = 0, HandWay = 0; bool Parked = false, Hand = false, HillHand = false, Checked = false, Jumped = false;
		bool Leaving = false; double LeaveD = 0, LeaveOdo = 0;                // away from the side of the street
		bool Settled = false, Formal = false;                                 // at this pole it has been measured; the next start is judged wherever it stands
		int PullSide = 0, PullOn = -1; double PullOdo = -1e9;                              // the last change of lane that was judged
		// kerbs and things
		int Roll = -1; double On4[4] = {}, KerbT = -1e9; int MarkOf[4] = {-1, -1, -1, -1}; std::vector<Mark> Marks; int Hit = -1; double HitT = -1e9, Press = 0;
		// narrow passage
		const Passage* In = nullptr; int Backs = 0, Paid = 0; double Back = 0, Fore = 0, BackT0 = 0, BackS = 0; bool Counted = false, Recover = false, BackSeen = true;
		// stop line
		int Line = -1; double LineStop = -1, LineStopT = 0, EarlyBy = 0, GreenT = -1, AmberBy = 0, AmberT = -9, AmberKmh = 0, WaitS = 0; int Dawdle = -1; bool Whole = false, CanStop = false, Loose = false, Crept = false, Pulls = false; Lamp Shone = Lamp::Red;
		double LastStopT = -1e9;                                              // when it stood before the last line it passed
		// crossing
		std::vector<Pass> Passing; std::vector<bool> WasIn;
		// sideways
		bool Side = false, Straight = false; double SideT = 0, SideD = 0, StraightT = 0, StraightD = 0, Peak = 0; std::vector<Move> Open;
		double RightT = 0; bool RightDone = false, Middle = false; double MiddleT = 0;
		// bend, stretch, obstacle, hill, level crossing
		int Bend = -1, BendCase = -1; double BendT = 0; double Sharp = 0; bool SharpOn = false;
		std::vector<double> Tops; std::vector<int> OverCase;                  // per stretch; -1: not on it from its beginning
		std::vector<double> Gaps;
		int Crest = -1, Steep = -1; bool OnRail = false, RailStood = false;
		double ZebraT = 0; bool ZebraDone = false;
		// pedals and eyes
		bool Reved = false, Braking = false, Rough = false; double BrakeKmh = 0, BrakePeak = 0, BrakeOff = 0; int Presses = 0; bool Pressed = false;
		double AwayT = 0; int AwayCase = -1;
		bool HillStop = false;
		double FastT = -1e9; int FastCase = -1; double RushKmh = -1, Coast = 0, IdleT = 0; bool Coasted = false, Honked = false, Idle = false, Stuck = false;
		// the others
		struct Fuss { int Car; Bother::Why Is; double T; int Case; };         // one of them had to slow down for it
		std::vector<Fuss> Fusses;
		double WaitT = -1e9, CloseT = 0, BoxT = 0, FreeT = -1; int SideCase = -1; bool Close = false, NearCar = false, Shy = false, OnFoot = false, Box = false, Full = false, Inside = false, Queue = false;
	};

	const Course* Yard = nullptr;
	const Moment* M = nullptr;
	State Now;
	int Needed = 70;                                                          // points to pass
	bool Checked = false, Tried = false, Stood = false;                       // the mirrors, before the first start; it has driven to the start; at rest when this step began
	double Climb = 0;                                                         // of the road, forwards
	double Kmh = 0, Cos = 1, Sin = 0, Fx = 0, Fy = 0, Mx = 0, My = 0, Bx = 0, By = 0;      // bumper; middle between the axles; middle of the body

	Where Here() const { return {T, Now.X, Now.Y, M ? M->C->Yaw : 0, Kmh, Place(), Leg}; }
	int Book_(const char* Key, double Value = 0, double Limit = 0)
	{
		if (Muted) return -1;
		// the lever pushed on by two places, the horn pressed twice: one mistake. Kerbs are counted by the axle.
		if (std::strncmp(Key, "kerb_", 5) != 0) for (size_t N = Paper.List.size(); N-- > 0 && T - Paper.List[N].At.T < L.Once;) if (Paper.List[N].R->Key == Key) return (int)N;
		const int I = Paper.Add(Key, Here(), Value, Limit);
		if (I >= 0) News.push_back(I);
		return I;
	}
	// When it should have been done, for the time line of the replay.
	void Want(int I, std::vector<Due> When) { if (I >= 0) Paper.List[(size_t)I].When = When; }
	void Raise(int& Case, const char* Key, double Value = 0, double Limit = 0)
	{
		if (Case < 0) Case = Book_(Key, Value, Limit);
		else if (Paper.Raise(Case, Key, Value, Limit)) News.push_back(Case);
	}
	bool Resting() const { return Now.Rest >= L.Still; }
	std::vector<Due> Both(double Since) const { return {{Since, T, Eyes::Bits(See::Left, See::BackLeft), 0}, {Since, T, Eyes::Bits(See::Right, See::BackRight), 0}}; }
	bool Turning(double Least = 0.35) const { for (const Pass& P : Now.Passing) if (std::abs(P.Turned) > Least) return true; return false; }
	bool OnStreet(double X, double Y) const { for (const Street& S : Map.Streets) { const double A = S.Along(X, Y, 1); if (A > 0 && A < S.L && S.Holds(X, Y)) return true; } return false; }
	double KerbGap(double X, double Y) const { double Best = 1e9, Ex, Ey; for (const Island& I : Yard->Islands) Best = std::min(Best, I.Edge(X, Y, Ex, Ey)); return Best - Yard->Half; }      // of a tyre, however far
	const Berth* Near() const                                                 // the pole it is at; where the test ends if it begins at the same one
	{
		const auto By_ = [this](const Berth& B) { return B.On == Now.On && B.Way == Now.Way && std::abs(B.Pole - Now.S) < L.BerthM; };
		if (Goal >= 0 && Odo > 60 && By_(Map.Berths[(size_t)Goal])) return &Map.Berths[(size_t)Goal];
		for (const Berth& B : Map.Berths) if (By_(B)) return &B;
		return nullptr;
	}
	const Berth* AtBerth() const { return Now.D > 0 ? Near() : nullptr; }
	bool NearBlock(double More = 30) const
	{
		if (Now.On < 0) return false;
		const double S = Now.Way > 0 ? Now.S : Map.Streets[(size_t)Now.On].L - Now.S;
		for (const Block& B : Map.Blocks) if (B.On == Now.On && B.Side == Now.Way && S > B.From - More && S < B.To + More) return true;
		return false;
	}
	double LeftGap() const { return Map.Streets[(size_t)Now.On].Side(Now.Way) - Now.D - Hull.Wide / 2; }

	// The other cars and the people: who had to slow down for it, how near it came to them, and what it cannot help because of them.
	void Traffic()
	{
		const Others& O = M->Them;
		if (!O.Any) return;
		if (O.Wait) Now.WaitT = T;
		for (const Bother& B : O.Bothers)
		{
			State::Fuss* F = nullptr;
			for (State::Fuss& Q : Now.Fusses) if (Q.Car == B.Car && Q.Is == B.Is) F = &Q;
			if (!F) { Now.Fusses.push_back({B.Car, B.Is, T, -1}); F = &Now.Fusses.back(); }
			if (T - F->T > 4) F->Case = -1;                                   // another time
			F->T = T;
			const double G = B.Brake / 9.81;
			if (B.Is == Bother::Why::Behind) { if (G >= L.MadeBehind) Raise(F->Case, "rear_obstruct", G, L.MadeBehind); }
			else if (B.Is == Bother::Why::Oncoming) { if (G >= L.MadeStop) Raise(F->Case, "right_oncoming", G, L.MadeStop); else if (G >= L.MadeSlow && F->Case < 0) F->Case = Book_("hint_oncoming"); }
			else if (G >= L.MadeStop) Raise(F->Case, "obstruct", G, L.MadeStop);
			else if (G >= L.MadeSlow) Raise(F->Case, "priority", G, L.MadeSlow);
		}
		// behind a car
		const double Least = Kmh - L.FollowMinus;
		if (O.Ahead < Least) { if ((Now.CloseT += Now.Dt) > L.FollowS && !Now.Close) { Now.Close = true; Book_("follow_gap", O.Ahead, Least); } }
		else { Now.CloseT = 0; if (O.Ahead > Least + 3) Now.Close = false; }
		if (Kmh > 3) Now.NearCar = false;
		else if (Resting() && O.Ahead < L.StandGap && O.AheadKmh < 1 && !Now.NearCar && Now.GoWay > 0.5) { Now.NearCar = true; Book_("side_gap", O.Ahead, L.StandGap); }
		// beside one
		if (O.Beside > L.Beside + 0.5) Now.SideCase = -1;
		else if (O.Beside < L.Beside && Kmh > 2 && Now.On >= 0 && Now.D < Hull.Wide / 2 + 0.3 && std::abs(Now.H) < 0.12 && !Turning(0.09)) {      // and not when the other one came out of its lane
		 if (Now.SideCase < 0) Now.SideCase = Book_("side_gap", O.Beside, 1.0); else { double& V = Paper.List[(size_t)Now.SideCase].Value; V = std::min(V, O.Beside); } }
		// people
		if (O.Person > L.PersonM + 1) Now.Shy = false;
		else if (O.Person < L.PersonM && L.Faster(Kmh, L.PersonKmh) && !Now.Shy) { Now.Shy = true; Book_("walker_gap", O.Person, L.PersonM); }
		if (!O.Zebra) Now.OnFoot = false;
		else if (Kmh > 2 && !Now.OnFoot) { Now.OnFoot = true; Book_("walker_stop"); }
		// in the middle of a crossing behind a car that stands
		bool In = false;
		for (const Junction& K : Map.Junctions) In |= !K.Tight && K.Inside(Bx, By);
		if (In && !Now.Inside) Now.Full = O.Ahead < 7 + Hull.Long + 2 && O.AheadKmh < 15;      // it could be seen that there would be no room
		Now.Inside = In;
		if (!In) { Now.Box = false; Now.BoxT = 0; }
		else if (Now.Full && Resting() && O.Ahead < 5 && O.AheadKmh < 1) { if ((Now.BoxT += Now.Dt) > L.BoxS && !Now.Box) { Now.Box = true; Book_("block_cross"); } }
		// the car in front has long gone
		if (!Resting()) Now.Queue = false;
		else if (O.Ahead < 7) { Now.Queue = true; Now.FreeT = -1; }
		else if (O.Wait) Now.FreeT = -1;                                        // it has to wait again: the time runs anew
		else if (Now.Queue && O.Ahead > L.QueueM && Now.On >= 0 && !Now.In)
		{
			const bool Line_ = Now.Line >= 0 && Map.Lines[(size_t)Now.Line].S - Now.S < L.LineEarly + 2;
			if (Now.FreeT < 0) Now.FreeT = T;
			if (Line_ || AtBerth()) Now.Queue = false;
			else if (T - Now.FreeT > L.Dawdle) { Now.Queue = false; Book_("dawdle", 0, L.Dawdle); }
		}
	}

	// Is there one of the others so near in front that the foot belongs on the brake?
	bool InFront(double Far) const
	{
		for (const Mover& S : M->Them.Near) { const double U = (S.X - Fx) * Cos + (S.Y - Fy) * Sin, V = -(S.X - Fx) * Sin + (S.Y - Fy) * Cos; if (U > -1 && U < Far && std::abs(V) < 8) return true; }
		return false;
	}

	// The street it drives along, and where on it.
	void Follow()
	{
		const double Yaw = M->C->Yaw;
		int On = -1, Way = 1; double Best = 0.78;                             // 45 degrees
		for (size_t I = 0; I < Map.Streets.size(); ++I)
			for (const int W : {1, -1})
			{
				const Street& R = Map.Streets[I];
				const double A = R.Along(Fx, Fy, W), H = std::abs(Wrap(Yaw - R.Heading(W)));
				if (A < -1 || A > R.L + Hull.Long || !R.Holds(Bx, By, 0.3)) continue;
				const double Q = H - ((int)I == Now.On && W == Now.Way ? 0.2 : 0);      // stays with the one it was on
				if (H < 0.78 && Q < Best) { Best = Q; On = (int)I; Way = W; }
			}
		const bool New = On != Now.On || Way != Now.Way;
		Now.On = On; Now.Way = Way;
		if (New) { Now.Past.clear(); Now.Side = Now.Straight = false; Now.StraightT = T; Now.RightT = Now.MiddleT = 0; Now.RightDone = Now.Middle = false; }
		if (On < 0) return;
		const Street& R = Map.Streets[(size_t)On];
		Now.S = R.Along(Fx, Fy, Way); Now.D = R.Left(Bx, By, Way); Now.H = Wrap(Yaw - R.Heading(Way));
		if (New) { Now.JoinT = T; Now.StraightD = Now.D; Now.Bent = true; }
		if (Now.Bent) { Now.JoinS = Now.S; Now.Bent = std::abs(Now.H) > 0.06; }      // a lamp that was on before has sprung back only now
		if (Now.Past.empty() || std::abs(Now.S - Now.Past.back().S) > 0.05) Now.Past.push_back({Now.S, Now.D, T});
		if (Now.Past.size() > 3000) Now.Past.pop_front();
	}

	// Which lamp is on since when; and one that stays on for nothing.
	void Levers()
	{
		const int Lever = M->D->Live() ? M->Blinker : 0;
		if (Lever != Now.Lever)
		{
			if (Now.Lever) { Now.Blinks.back().T1 = T; if (Now.For != Why::None) Kept(true); for (Pass& P : Now.Passing) if (P.KeptEnd == 0) P.KeptEnd = T; }
			if (Lever) Now.Blinks.push_back({Lever, T, 1e18, Odo});
			if (Now.Blinks.size() > 60) Now.Blinks.pop_front();
			Now.Lever = Lever;
			Now.For = Why::None;
		}
		else
		{
			if (Now.For != Why::None) Kept(false);
			for (Pass& P : Now.Passing) if (P.Kept && P.KeptEnd == 0 && (Kmh < 0.5 || M->C->Steer * P.Kept > 0.06)) { P.KeptT += Now.Dt; P.KeptOdo += std::abs(Now.Moved); }      // the same in the next crossing
		}
	}
	void Kept(bool Over)
	{
		if (!Over && (Kmh < 0.5 || M->C->Steer * Now.ForSide > 0.06)) { Now.ForT += Now.Dt; Now.ForOdo += std::abs(Now.Moved); return; }      // neither waiting nor still turning is forgetting
		if (AtBerth() && Resting()) { Now.For = Why::None; return; }          // stopped at the side: that is what it was for
		const double Late = T - Now.ForT;
		if (!(Over ? Late > L.OffS : Odo - Now.ForOdo > L.OffM)) return;
		Forgot(Now.For, Late);
		Now.For = Why::None;
	}
	void Forgot(Why For, double Late) { if (!Now.Blinks.empty()) Now.Blinks.back().Told = true; Want(Book_(For == Why::Go ? "go_signal_kept" : For == Why::Change ? "change_signal_kept" : "turn_signal_kept", Late, L.OffS), {{T - Late, T, 0, 2}}); }
	const Blink* Lit(int Side, double From, double To) const { const Blink* B = nullptr; for (const Blink& Q : Now.Blinks) if (Q.Side == Side && Q.T0 <= To && Q.T1 >= From) { if (!B) B = &Q; } return B; }
	void Served(Why For, int Side) { if (Now.Lever == Side) { Now.Blinks.back().Used = true; Now.For = For; Now.ForSide = Side; Now.ForT = T; Now.ForOdo = Odo; } else if (Now.Lever == 0) Now.For = Why::None; }

	// From standing to driving.
	void Going()
	{
		const Car& C = *M->C;
		const bool Still = std::abs(C.U) < 0.01;
		if (Still)
		{
			if (Now.Rest == 0) { Now.RestT = T; Now.HandWay = 0; Now.Hand = false; Now.Checked = false; Now.Jumped = false; Now.GoWay = 0; }
			Now.Rest += Now.Dt;
			if (C.G == Gear::P || M->Hand) Now.Parked = true;
			if (Resting() && M->G->Slope > 0.03 && Now.On >= 0) { if (!Now.HillStop) { Now.HillStop = true; Now.HillHand = false; } Now.HillHand |= M->Hand; }
			return;
		}
		if (Now.Rest > 0) { Now.GoT = T; Now.GoWay = 0; if (Now.Rest < L.Still) Now.Checked = true; }      // it did not really stand
		Now.Rest = 0;
		if (M->Hand && !Now.Hand && (Now.HandWay += std::abs(Now.Moved)) > 0.3) { Now.Hand = true; Book_("hand", Now.HandWay); }
		if (Now.Moved > 0) Now.GoWay += Now.Moved;
		if (!Now.Checked && (Now.GoWay > 0.1 || (C.G == Gear::R && Now.Moved < -0.001))) { Now.Checked = true; Start(); }
	}
	void Start()
	{
		const auto Mirrors = [this](double Since) { return Sight.Seen(Eyes::Bit(See::Room), Since) && Sight.Seen(Eyes::Bit(See::LeftMirror), Since) && Sight.Seen(Eyes::Bit(See::RightMirror), Since); };
		if (Muted) { if (!Tried) Checked = Mirrors(0); Tried = true; Now.Parked = false; return; }
		if (M->D->Door) Book_("door");
		if (!M->D->Belt && M->C->G != Gear::R) Book_("belt");                 // it may be open for going back
		const bool WasParked = Now.Parked;
		Now.Parked = false;
		if (Now.HillStop && Drives(M->C->G))
		{
			if (!Now.HillHand) Book_("hint_hill_hand");
			if (!Sight.Seen(Eyes::Bits(See::BackRight), Now.GoT - L.Fresh, Now.GoT + 0.2)) Want(Book_("hint_hill_look"), {{Now.GoT - L.Fresh, Now.GoT + 0.2, Eyes::Bit(See::BackRight), 0}});
			Now.HillStop = false;
		}
		if (!WasParked || !Drives(M->C->G) || (!Now.Formal && (!AtBerth() || LeftGap() > 1.2))) return;
		if (Now.Formal && !M->Fits) Book_("seat");
		Now.Formal = false;
		if (const double From = Tried ? Now.RestT : 0; !Checked && !Mirrors(From)) Want(Book_("mirrors"), {{From, Now.GoT, Eyes::Bit(See::Room), 0}, {From, Now.GoT, Eyes::Bit(See::LeftMirror), 0}, {From, Now.GoT, Eyes::Bit(See::RightMirror), 0}});      // on the way to the start they were looked at for other reasons
		Checked = true;
		if (!Sight.Seen(Eyes::Bit(See::BackRight), Now.GoT - L.Fresh, Now.GoT + 0.2)) Want(Book_("look_go", 0, L.Fresh), {{Now.GoT - L.Fresh, Now.GoT + 0.2, Eyes::Bit(See::BackRight), 0}});
		else if (Sight.Last(Eyes::Bits(See::BackRight, See::BackLeft, See::LeftMirror, See::Room), Now.GoT + 0.2) != See::BackRight) Want(Book_("hint_go_order"), {{Now.GoT - L.Fresh, Now.GoT + 0.2, Eyes::Bit(See::BackRight), 0}});
		if (!Lit(-1, Now.GoT - 0.1, Now.GoT + 0.5)) Want(Book_("go_signal_none"), {{Now.GoT - 3, Now.GoT + 0.5, 0, -1}});
		Now.Leaving = true; Now.LeaveD = Now.D; Now.LeaveOdo = Odo; Now.Settled = false;
	}

	// Rolling back, and each axle against the kerbs.
	void Wheels()
	{
		const double Back = M->G->RolledBack;
		if (Back <= 0) Now.Roll = -1;
		else if (Back >= L.Roll3) Raise(Now.Roll, "roll_far", Back, L.Roll3);
		else if (Back >= L.Roll2) Raise(Now.Roll, "roll_mid", Back, L.Roll2);
		else if (Back >= L.Roll1) Raise(Now.Roll, "roll_small", Back, L.Roll1);
		for (const WheelState& W : M->G->Wheel) if (W.Is != Contact::Clear) Now.KerbT = T;
		for (const KerbEvent& E : M->G->News)
		{
			if (E.Is == Contact::Clear || (E.Is == Contact::Touch && E.Was == Contact::Up)) continue;
			if (E.Is == Contact::Touch && E.Wheel == 0 && AtBerth()) continue;      // the standard lets the left front wheel touch when stopping at the side
			const int Axle = E.Wheel / 2;
			const double A = Axle ? M->C->S.Front - M->C->S.WheelBase : M->C->S.Front, Wx = Now.X + A * Cos, Wy = Now.Y + A * Sin;
			const bool Up = E.Is == Contact::Up;
			Mark* K = nullptr;
			for (Mark& Q : Now.Marks) if (Q.Axle == Axle && std::hypot(Q.X - Wx, Q.Y - Wy) < L.SamePlace) K = &Q;
			Now.Recover = true;
			if (K && (K->Up || !Up)) { if (Up) Now.MarkOf[E.Wheel] = (int)(K - Now.Marks.data()); continue; }      // the same place again
			if (K) { K->Up = true; Raise(K->Case, "kerb_up"); }
			else { Now.Marks.push_back({Axle, Wx, Wy, Book_(Up ? "kerb_up" : "kerb_touch"), Up, false}); K = &Now.Marks.back(); }
			if (Up) { Now.MarkOf[E.Wheel] = (int)(K - Now.Marks.data()); Said.push_back("kerb_back"); }
		}
		for (int I = 0; I < 4; ++I)                                           // from where it went up; the way back does not count
		{
			Now.On4[I] = M->G->Wheel[I].Is == Contact::Up ? Now.On4[I] + Now.Moved : 0;
			const double Way = std::abs(Now.On4[I]);
			if (M->G->Wheel[I].Is != Contact::Up) Now.MarkOf[I] = -1;
			if (Way < L.KerbFar || Now.MarkOf[I] < 0) continue;
			Mark& K = Now.Marks[(size_t)Now.MarkOf[I]];                       // this wheel's own: the other one of the axle may have been up for long
			if (!K.Far) { K.Far = true; Raise(K.Case, "kerb_far", Way, L.KerbFar); }
		}
	}

	void Knocks()
	{
		for (const Knock& K : M->Hits)
		{
			const bool New = T - Now.HitT > L.Once;
			Now.HitT = T;
			Now.Recover = true;
			if (New) { Now.Hit = -1; Now.Press = 0; }
			for (double& Gap : Now.Gaps) if (Gap < 1e8) Gap = -1;             // too near is then no mistake of its own
			if (K.Kmh >= L.HitHard || K.What == "行人") Raise(Now.Hit, "body_hard", K.Kmh);
			else if (Now.Hit < 0) Now.Hit = Book_("body_light", K.Kmh);
		}
		if (Now.Hit < 0 || T - Now.HitT > 0.4) return;
		if (M->Brake < 0.02 && (Drives(M->C->G) || M->C->G == Gear::R)) Now.Press += Now.Dt;
		if (Now.Press > L.HitPress) Raise(Now.Hit, "body_hard");
	}

	// Backing up in the S and in the crank; and looking back whenever the car goes backwards.
	void Narrow()
	{
		const Passage* In = nullptr;
		for (const Passage* P : Map.Narrows)
			for (int I = 0; I < 4 && !In; ++I) { double X, Y, A; M->C->WheelAt(I, 0, X, Y, A); if (Within(P->Edge, X, Y) && !OnStreet(X, Y)) In = P; }
		if (In)
		{
			const std::vector<Corner>& V = In->Middle;
			const double B = M->C->S.Front, X = M->C->X + B * std::cos(M->C->Yaw), Y = M->C->Y + B * std::sin(M->C->Yaw), A = std::hypot(V.front().X - X, V.front().Y - Y), Z = std::hypot(V.back().X - X, V.back().Y - Y);
			if (In != Now.In && (In != Now.InOf || Odo - Now.InOdo > 8)) Now.InWay = A <= Z ? 1 : -1;      // it came in at this end; the last wheel on the way out is no new visit
			Now.InOf = In; Now.InOdo = Odo;
			double L_ = 0, Best = 1e9, S = 0, Dot = 0;                            // how far the front axle has come along the middle line
			for (size_t I = 1; I < V.size(); ++I)
			{
				const double Dx = V[I].X - V[I - 1].X, Dy = V[I].Y - V[I - 1].Y, L1 = std::hypot(Dx, Dy), Q = std::clamp(((X - V[I - 1].X) * Dx + (Y - V[I - 1].Y) * Dy) / (L1 * L1), 0.0, 1.0), Off = std::hypot(V[I - 1].X + Q * Dx - X, V[I - 1].Y + Q * Dy - Y);
				if (Off < Best) { Best = Off; S = L_ + Q * L1; Dot = (Dx * std::cos(M->C->Yaw) + Dy * std::sin(M->C->Yaw)) / L1; }
				L_ += L1;
			}
			if (std::abs(Dot) > 0.6) Now.InWay = Dot > 0 ? 1 : -1;             // and it looks that way
			Now.InS = Now.InWay > 0 ? S : L_ - S;
		}
		if (In != Now.In) { if (In) { Now.Backs = Now.Paid = 0; Now.Recover = false; } Now.In = In; }
		if (Now.Moved < 0 && M->C->G == Gear::R)
		{
			if (Now.Back == 0) { Now.BackT0 = T; Now.BackSeen = false; }
			Now.Back -= Now.Moved; Now.Fore = 0;
			if (!Now.BackSeen && Now.Back > L.SwitchM) { Now.BackSeen = true; if (!Sight.Seen(Eyes::Bits(See::BackLeft, See::BackRight), Now.BackT0 - L.Fresh, Now.BackT0 + 0.2)) Want(Book_("look_back"), {{Now.BackT0 - L.Fresh, Now.BackT0 + 0.2, Eyes::Bits(See::BackLeft, See::BackRight), 0}}); }
			if (Now.In && !Now.Counted && Now.Back > L.SwitchM)
			{
				Now.Counted = true;
				if (!Now.Recover && ++Now.Paid > (int)L.SwitchFree && Now.Backs + 1 < (int)L.SwitchMax) Book_("switch_back", Now.Paid);
				Now.Recover = false;
				if (++Now.Backs == (int)L.SwitchMax) Book_("cannot_pass");
			}
			Now.BackS = T;
			return;
		}
		if (Now.Back > 0 && (Now.Moved > 0 || Resting()))
		{
			if (Now.Back > 0.8 && Now.BackS - Now.BackT0 > 1.5 && !Sight.Seen(Eyes::Bits(See::BackLeft, See::BackRight, See::Left, See::Right), Now.BackT0 + 0.3, Now.BackS)) Want(Book_("look_backing"), {{Now.BackT0 + 0.3, Now.BackS, Eyes::Bits(See::BackLeft, See::BackRight, See::Left, See::Right), 0}});
			Now.Back = 0;
		}
		if (Now.Moved > 0 && (Now.Fore += Now.Moved) > L.SwitchM) Now.Counted = false;
	}

	// Stop signs, signals, the level crossing: the next line on this street.
	void Lines()
	{
		if (Now.Line >= 0)
		{
			const StopLine& Q = Map.Lines[(size_t)Now.Line];
			if (Q.On != Now.On || Q.Way != Now.Way) Now.Line = -1;
			else if (Now.S > Q.S) { Passed(Q); Now.Line = -1; }
		}
		int Next = -1;
		for (size_t I = 0; I < Map.Lines.size(); ++I)
		{
			const StopLine& Q = Map.Lines[I];
			if (Now.On >= 0 && Q.On == Now.On && Q.Way == Now.Way && Q.S >= Now.S && (Next < 0 || Q.S < Map.Lines[(size_t)Next].S)) Next = (int)I;
		}
		if (Next < 0) { Now.Line = -1; return; }
		const StopLine& Q = Map.Lines[(size_t)Next];
		const Lamp Lit_ = Q.Is == StopLine::Kind::Signal ? Yard->Clock.Car(Q.Phase) : Lamp::Red;
		if (Next != Now.Line) { Now.Line = Next; Now.LineStop = -1; Now.EarlyBy = 0; Now.GreenT = -1; Now.Dawdle = -1; Now.Whole = Now.CanStop = Now.Loose = Now.Crept = false; Now.Shone = Lit_; if (Lit_ == Lamp::Yellow) Amber(Q); }
		const double Far = Q.S - Now.S;
		const bool Signal = Q.Is == StopLine::Kind::Signal, Rest = Resting();
		if (Signal && Lit_ != Now.Shone)
		{
			if (Lit_ == Lamp::Yellow) { Amber(Q); if (Now.Whole && Rest && Far < L.LineEarly && Now.WaitT < Now.GreenT) Raise(Now.Dawdle, "stuck"); }
			if (Lit_ == Lamp::Green) { Now.GreenT = T; Now.Dawdle = -1; Now.Whole = Rest; }
			Now.Shone = Lit_;
		}
		if (!Rest) Now.Whole = false;
		if (Rest && Far < L.LineEarly)
		{
			if (Far < L.LineNear) { if (Now.LineStop < 0) Now.LineStopT = Now.RestT; Now.LineStop = Far; if (Now.EarlyBy > 0 && Signal) Now.EarlyBy = 0; }
			else if (Now.LineStop < 0) Now.EarlyBy = M->Them.Any && (M->Them.Ahead < Far + 2.5 || T - Now.WaitT < L.Dawdle) ? 0 : Far;      // unless a car stands in front, or somebody is let through there
			if (Signal && Lit_ == Lamp::Green && Now.Dawdle < 0 && T - std::max({Now.GreenT, Now.RestT, Now.WaitT}) > L.Dawdle + (Now.HillStop ? 4 : 0)) Now.Dawdle = Book_("dawdle", 0, L.Dawdle);
			if (Signal && Lit_ != Lamp::Green && M->C->G != Gear::P && !M->Hand && M->Brake < 0.01 && Now.Rest > 1 && !Now.Loose) { Now.Loose = true; Book_("brake_wait"); }
		}
		else if (Now.EarlyBy > 0 && Kmh > 1 && (!Signal || Lit_ == Lamp::Green) && !((Far > 3 || std::abs(Now.H) > 0.1) && Leaves(Q)))
		{
			Book_("line_far", Now.EarlyBy, L.LineNear);
			if (!Signal) Said.push_back("line_again");
			Now.EarlyBy = 0;
		}
		// off with a spurt before the lamps change: the walkers' lamp has said so
		if (Signal)
		{
			if (Lit_ != Lamp::Green || Yard->Clock.Walk(Q.Phase) > 0 || Far > 60) { if (Lit_ == Lamp::Green) Now.RushKmh = -1; }
			else if (Now.RushKmh < 0 || Kmh < Now.RushKmh) Now.RushKmh = Kmh;
		}
		// waiting at the red lamp the car must not creep on
		if (Signal && Now.LineStop >= 0 && Lit_ != Lamp::Green)
		{
			if (Rest) Now.Pulls = false; else if (M->Throttle > 0.02) Now.Pulls = true;      // it moves up on purpose, until it stands again
			if (Rest || Now.Pulls) { Now.WaitS = Now.S; Now.Crept = false; }
			else if (!Now.Crept && Now.S - Now.WaitS > L.Creep) { Now.Crept = true; Book_("creep", Now.S - Now.WaitS, L.Creep); }
		}
	}
	// Who comes up the slope is seen by its lamp.
	void Slope_() const
	{
		for (const StopLine& Q : Map.Lines)
		{
			if (Q.Phase != "S") continue;
			const Street& R = Map.Streets[(size_t)Q.On];
			const double A = R.Along(Fx, Fy, Q.Way) - Q.S;
			Yard->Clock.Slope.Step(A > -23 && A < 4 && std::abs(R.Left(Fx, Fy, Q.Way)) < 9.5 && std::cos(M->C->Yaw - R.Heading(Q.Way)) > 0.3, Resting() && A > -8, Now.Dt);
		}
	}
	// Is there a side road before this line, on the side of its lamp? Then the line may be none of its business.
	bool Leaves(const StopLine& Q) const
	{
		if (!Now.Lever) return false;
		const Street& R = Map.Streets[(size_t)Q.On];
		const int Side = ((int)std::lround(R.Heading(Q.Way) / 1.5707963) + Now.Lever + 4) % 4;
		for (const Junction& K : Map.Junctions)
		{
			const double X = K.Mx, Y = K.My, S = R.Along(X, Y, Q.Way);
			if (K.Arms[Side].Is && R.Holds(X, Y) && S > Now.S - 5 && S < Q.S) return true;
		}
		return false;
	}
	void Amber(const StopLine& Q) { Now.AmberT = T; Now.AmberBy = Q.S - Now.S; Now.AmberKmh = Kmh; const double V = Kmh / 3.6; Now.CanStop = Now.AmberBy > std::max({0.0, Kmh - L.AmberMinus, L.React * V + V * V / (2 * 0.9 * L.BrakeG * 9.81)}); }      // nor when only a hard brake would do
	void Passed(const StopLine& Q)
	{
		if (Q.Is == StopLine::Kind::Signal)
		{
			const Lamp Lit_ = Yard->Clock.Car(Q.Phase);
			if (Lit_ == Lamp::Red) Book_("red");
			else if (Lit_ == Lamp::Yellow && Now.CanStop && T - Now.AmberT > L.React) Book_("amber", Now.AmberBy, Now.AmberKmh);
			else if (Now.RushKmh > 15 && Kmh > Now.RushKmh + L.RushKmh) Book_("cross_rush", Kmh - Now.RushKmh);      // slower than that it is only getting going
			Now.RushKmh = -1;
			return;
		}
		if (Now.LineStop < 0) Book_(Q.Is == StopLine::Kind::Rail ? "rail_no_stop" : "no_stop");
		Now.LastStopT = Now.LineStop < 0 ? T - 3 : Now.LineStopT;
		if (const double Since = Now.LastStopT - 1.5; Q.Alone && (!Sight.Seen(Eyes::Bits(See::Left, See::BackLeft), Since) || !Sight.Seen(Eyes::Bits(See::Right, See::BackRight), Since))) Want(Book_("look_cross"), Both(Since));
	}

	// Crossings and the mouths of the narrow passages: judged when the car leaves them.
	void Crossings()
	{
		const double Quarter = 1.5707963267949;
		if (Now.WasIn.size() != Map.Junctions.size()) { Now.WasIn.assign(Map.Junctions.size(), false); for (size_t I = 0; I < Map.Junctions.size(); ++I) Now.WasIn[I] = Map.Junctions[I].Inside(Fx, Fy); }
		for (size_t I = 0; I < Map.Junctions.size(); ++I)
		{
			const Junction& K = Map.Junctions[I];
			const bool In = K.Inside(Fx, Fy), New = In && !Now.WasIn[I];
			Now.WasIn[I] = In;
			if (!New) continue;
			bool Known = false;
			for (const Pass& P : Now.Passing) Known |= P.J == (int)I;
			const double Edge[4] = {K.X1 - Fx, K.Y1 - Fy, Fx - K.X0, Fy - K.Y0};
			for (int A = 0; A < 4 && !Known; ++A)
			{
				if (!K.Arms[A].Is || std::abs(Wrap(M->C->Yaw - (A + 2) * Quarter)) > 0.87 || Edge[A] > 0.8) continue;
				const bool Same = K.Arms[A].On >= 0 && K.Arms[A].On == Now.On;
				Now.Passing.push_back({(int)I, A, T, Odo, Same ? Now.S - Now.JoinS : 0, Same ? std::vector<Sample>(Now.Past.begin(), Now.Past.end()) : std::vector<Sample>()});
				Pass& P = Now.Passing.back();
				P.Leg = Leg;
				if (Now.For != Why::None && Now.Lever == Now.ForSide) { P.Kept = Now.ForSide; P.KeptT = Now.ForT; P.KeptOdo = Now.ForOdo; P.KeptFor = Now.For; Now.For = Why::None; }
				break;
			}
		}
		for (size_t I = 0; I < Now.Passing.size();) if (Through(Now.Passing[I])) Now.Passing.erase(Now.Passing.begin() + (long)I); else ++I;
	}
	bool Through(Pass& P)                                                     // true when it is over
	{
		const Junction& K = Map.Junctions[(size_t)P.J];
		const Arm& A = K.Arms[P.From];
		P.Turned = Wrap(M->C->Yaw - (P.From + 2) * 1.5707963267949);
		const double Turn = std::abs(P.Turned);
		if (P.TurnT == 0) { const int Q = (P.From + 3) % 4; P.Cx = P.From == 0 || Q == 0 ? K.X1 : K.X0; P.Cy = P.From == 1 || Q == 1 ? K.Y1 : K.Y0; }
		if (A.On >= 0 && A.On == Now.On && !P.Way.empty() && Now.S > P.Way.back().S + 0.02) P.Way.push_back({Now.S, Now.D, T});
		if (Turn > 0.09 && P.TurnT == 0) P.TurnT = T;
		if (Turn > 0.79 && P.HalfT == 0) P.HalfT = T;
		P.Top = std::max(P.Top, Kmh);
		if (Turn > 0.09 && Turn < 1.3) P.TurnTop = std::max(P.TurnTop, Kmh);
		if (P.Turned > 0.5 && P.Turned < 1.1) { double X, Y, W; M->C->WheelAt(2, 0, X, Y, W); P.RearGap = std::min(P.RearGap, KerbGap(X, Y)); if (KerbGap(P.Cx, P.Cy) > 1.5) P.RearGap = std::min(P.RearGap, std::hypot(X - P.Cx, Y - P.Cy) - Yard->Half); }      // only a painted line at this corner
		if (!K.Tight)                                          // where the front wheels pass the middle of the crossing
		{
			double X, Y, W;
			const double Cx = K.Mx, Cy = K.My;
			M->C->WheelAt(0, 0, X, Y, W);
			if (std::abs((Cx - X) * Cos + (Cy - Y) * Sin) < 0.3) P.Inner = std::max(P.Inner, (Cy - Y) * Cos - (Cx - X) * Sin);
			M->C->WheelAt(1, 0, X, Y, W);
			if (std::abs((Cx - X) * Cos + (Cy - Y) * Sin) < 0.3 && (Cy - Y) * Cos - (Cx - X) * Sin < -0.05) P.Outside = true;
		}
		// left and right before the bumper is far in
		if (!P.Looked && (Odo - P.Odo > 1.5 || Turn > 0.35))
		{
			P.Looked = true;
			if (A.Stop || A.Blind || A.Narrow)
			{
				const double Since = A.Stop ? std::max(Now.LastStopT, T - 25) - 1.5 : T - 8;
				if (!Sight.Seen(Eyes::Bits(See::Left, See::BackLeft), Since) || !Sight.Seen(Eyes::Bits(See::Right, See::BackRight), Since)) Want(Book_("look_cross"), Both(Since));
			}
		}
		const bool Gone[4] = {Mx > K.X1, My > K.Y1, Mx < K.X0, My < K.Y0};
		for (int Side = 0; Side < 4; ++Side)
		{
			if (!Gone[Side]) continue;
			if (Side == P.From) { const bool Back[4] = {Fx > K.X1, Fy > K.Y1, Fx < K.X0, Fy < K.Y0}; if (Back[Side]) return true; continue; }      // not in yet, or backed out again
			const int Way = (Side - (P.From + 2) + 8) % 4;
			const double Clear[4] = {Mx - K.X1, My - K.Y1, K.X0 - Mx, K.Y0 - My};
			if (Way != 0 && Turn < 1.25 && Clear[Side] < 4) return false;       // still turning
			if (Way == 0 && A.Blind && L.Faster(P.Top, L.Blind)) Book_("slow_blind", P.Top, L.Blind);
			else if (Way == 0 && !K.Tight && L.Faster(P.Top, L.CrossKmh) && Lamps(A)) Book_("cross_fast", P.Top, L.CrossKmh);
			const int Next = Leg;
			Leg = P.Leg;
			if (Way == 1 || Way == 3) Turned(P, K, A, K.Arms[Side], Way == 1 ? 1 : -1);
			else if (P.Kept && P.KeptEnd == 0) { Now.For = P.KeptFor; Now.ForSide = P.Kept; Now.ForT = P.KeptT; Now.ForOdo = P.KeptOdo; }      // it was not
			else if (P.Kept && P.KeptEnd - P.KeptT > L.OffS) Forgot(P.KeptFor, P.KeptEnd - P.KeptT);
			Leg = Next;
			return true;
		}
		return false;
	}
	void Turned(const Pass& P, const Junction& K, const Arm& A, const Arm& To, int Side)
	{
		const bool ToLeft = Side > 0;
		const double Limit = ToLeft ? L.TurnLeft : L.TurnRight, Begun = P.TurnT > 0 ? P.TurnT : T;
		// lamp
		const Blink* B = Lit(Side, P.T, Begun + 0.3);
		double From = P.T - 3;                                                // the lamp belongs on from 30 m before the crossing
		if (A.On >= 0) for (const Sample& Q : P.Way) if (Q.S >= A.Edge - L.TurnSignal) { From = Q.T; break; }
		const double Heard = (Led ? AskedT(K.Id, Side) : -1e9) + L.Told;        // before this nobody could have begun
		const bool Hurry = Heard > From;                                      // it was asked for too late to do everything in time
		const Due On{std::max(From, std::min(Heard, P.T)), P.HalfT > 0 ? P.HalfT : T, 0, Side};
		const Blink* Yet = B ? B : Hurry ? Lit(Side, Begun, T) : nullptr;
		if (Hurry && Yet && Yet->T0 <= Heard) { if (Yet->T1 < P.HalfT) Want(Book_("turn_signal_early"), {On}); }
		else if (!B) Want(Book_(Lit(Side, Begun, T) ? "turn_signal_late" : Lit(Side, P.T - 4, P.T) ? "turn_signal_early" : "turn_signal_none"), {On});
		else
		{
			const double Before = P.Odo - B->Odo0;
			if ((Before < -0.3 && !A.Narrow) || (P.Room > L.TurnSignal + 8 && Before < L.TurnSignal * 0.8)) Want(Book_("turn_signal_late", std::max(0.0, Before)), {On});
			else if (B->T1 < P.HalfT) Want(Book_("turn_signal_early"), {On});
			else if (Before > L.SoonM && !P.Kept && !B->Told) Want(Book_("turn_signal_soon", Before), {On});
		}
		Served(Why::Turn, Side);
		// eyes
		const double Went = std::max(Begun, Now.RestT < T ? Now.RestT : Begun) + 0.3;      // it may have had to stop once more, on the slant already
		double Since = Begun - L.BeforeTurn, Till = 1e9;                      // who creeps up to the corner has looked just before it as well
		for (size_t I = P.Way.size(); I-- > 0;)
		{
			const Sample& Q = P.Way[I];
			if (Q.T > Begun) continue;
			if (Till > 1e8) Till = Q.S;
			if (Till - Q.S > L.BeforeTurnM || Begun - Q.T > 2.5 * L.BeforeTurn || Q.T < Now.RestT) break;
			Since = std::min(Since, Q.T);
		}
		if (ToLeft && !Sight.Seen(Eyes::Bits(See::LeftMirror, See::Left, See::BackLeft), Since, Went)) Want(Book_("look_left"), {{Since, Went, Eyes::Bits(See::LeftMirror, See::Left, See::BackLeft), 0}});
		if (!ToLeft && !Sight.Seen(Eyes::Bits(See::RightMirror, See::Right, See::BackRight), Begun - 2 * L.BeforeTurn)) Want(Book_("hint_right_look"), {{Begun - 2 * L.BeforeTurn, T, Eyes::Bits(See::RightMirror, See::Right, See::BackRight), 0}});
		if (L.Faster(P.TurnTop, Limit)) Book_("slow_turn", P.TurnTop, Limit);
		// to the side in time
		if (A.On >= 0 && !P.Way.empty())
		{
			const double Half = Map.Streets[(size_t)A.On].Side(A.Way) - Hull.Wide / 2, Want = ToLeft ? L.NearLeft : L.NearRight;
			const auto At = [&P](double S) { double D = P.Way.front().D; for (const Sample& Q : P.Way) if (Q.S <= S) D = Q.D; return D; };
			const auto Gap = [&](double D) { return ToLeft ? Half - D : D - Hull.Wide / 2; };
			const double End = At(A.Edge), Early = At(A.Edge - L.Short), Far = At(A.Edge - L.TurnSignal), Room = A.Edge - P.Way.front().S;
			double From10 = A.Edge - 10;                                        // and not in the bend or turn before it
			const auto Curved = [&](double S) { const Street& R = Map.Streets[(size_t)A.On]; const double H = R.Heading(A.Way), X = (A.Way > 0 ? R.X0 : R.X1) + S * std::cos(H), Y = (A.Way > 0 ? R.Y0 : R.Y1) + S * std::sin(H); for (const Box& B : Map.Bends) if (B.Inside(X, Y)) return true; for (const Junction& B : Map.Junctions) if (&B != &K && X > B.X0 - 6 && X < B.X1 + 6 && Y > B.Y0 - 6 && Y < B.Y1 + 6) return true; return false; };
			while (From10 < A.Edge - 1 && Curved(From10)) From10 += 0.5;
			const double Base = At(From10);
			double Swing = 0;
			for (const Sample& Q : P.Way) if (Q.S > From10 && Q.S < A.Edge + 3 && Q.T <= Begun + 0.2) Swing = std::max(Swing, (Base - Q.D) * Side);
			const bool None = (End - Far) * Side < 0.15;
			if (Swing > L.Swing) Book_(ToLeft ? (To.Narrow ? "narrow_swing" : "cross_left_swing") : "cross_right_swing", Swing);
			else if (Hurry) {}                                                 // no time to move over
			else if (Gap(End) > Want) Book_(!ToLeft ? (None ? "cross_right_none" : "cross_right_open") : To.Narrow ? (None ? "narrow_none" : "narrow_open") : None ? "cross_left_none" : "left_open", Gap(End), Want);
			else if (Room > L.Short + 10 && Gap(Early) > Want + 0.15) Book_(!ToLeft ? "cross_right_late" : To.Narrow ? "narrow_late" : "cross_left_late", Gap(Early), Want);
		}
		// round the corner
		const double Wide = K.Tight ? L.WideTight : L.Wide;
		if (ToLeft && P.RearGap > Wide) Book_("left_wide", std::min(P.RearGap, 9.0), Wide);
		if (!ToLeft && !K.Tight && P.Outside) Book_("right_outside");
		else if (!ToLeft && !K.Tight && P.Inner > L.Early) Book_("right_early", P.Inner, L.Early);
	}

	bool Lamps(const Arm& A) const { for (const StopLine& Q : Map.Lines) if (Q.On == A.On && Q.Way == A.Way && Q.Is == StopLine::Kind::Signal && std::abs(Q.S - A.Edge) < 15) return true; return false; }

	// Sideways on a street: pulling out from the side, changing lanes, wobbling, driving on the right.
	void Shifts()
	{
		for (size_t I = 0; I < Now.Open.size();)
			if (T - Now.Open[I].T1 > L.WeaveS) { const Move Q = Now.Open[I]; Now.Open.erase(Now.Open.begin() + (long)I); if (std::abs(Q.Way) >= L.Change) Changed(Q); }
			else ++I;
		if (Now.Leaving && Odo - Now.LeaveOdo > 30) Left();
		if (Now.On < 0 || Turning()) { Now.Side = Now.Straight = false; Now.StraightT = T; Now.StraightD = Now.D; if (Now.Leaving && Turning()) Left(); return; }
		const double Deg = Now.H * 57.29577951308232;
		if (!Now.Side)
		{
			if (std::abs(Deg) < 0.7 || (Resting() && std::abs(Deg) < 2)) { Now.Straight = true; Now.StraightT = T; Now.StraightD = Now.D; }
			else if (std::abs(Deg) > 2 && Now.Straight) { Now.Side = true; Now.SideT = Now.StraightT; Now.SideD = Now.StraightD; Now.Peak = Deg; }
		}
		else if (Deg * Now.Peak < 0 || std::abs(Deg) < 0.7)
		{
			Now.Side = false;
			const double Way = Now.D - Now.SideD;
			Now.StraightT = T; Now.StraightD = Now.D;
			if (std::abs(Way) >= L.Weave) Moved({Way > 0 ? 1 : -1, Way, Now.SideT, T, Now.SideT - Now.JoinT});
		}
		// the wrong half of the street
		const bool Free = Now.Passing.empty() && std::abs(Deg) < 15 && !NearBlock(20) && !Now.In;
		Now.RightT = Free && Now.D < -0.2 ? Now.RightT + Now.Dt : 0;
		if (Now.RightT > L.RightSide && Kmh > 1 && !Now.RightDone) { Now.RightDone = true; Book_("right_side"); }
		if (Now.D > 0.2) Now.RightDone = false;
		Now.MiddleT = Free && Now.D >= -0.2 && Now.D < Hull.Wide / 2 - 0.1 ? Now.MiddleT + Now.Dt : 0;
		if (Now.MiddleT > L.RightSide && Kmh > 1 && !Now.Middle) { Now.Middle = true; Book_("hint_middle"); }
		if (Now.D > Hull.Wide / 2) Now.Middle = false;
	}
	void Left()                                                               // away from the side and in the lane
	{
		Now.Leaving = false;
		Served(Why::Go, -1);
	}
	void Moved(const Move& Q)
	{
		if (Now.Leaving && Q.Side < 0)
		{
			const Blink* B = Lit(-1, Now.GoT - 0.1, Now.GoT + 0.5);
			if (B && B->T1 < Q.T1 - 0.7) Want(Book_("go_signal_early"), {{Now.GoT - 3, Q.T1, 0, -1}});
			Left();
			return;
		}
		if (NearBlock() || Lit(Q.Side, Q.T0 - 1, Q.T1) || (Led && Pulling(Q.Side))) { if (std::abs(Q.Way) >= L.Change) Changed(Q); return; }
		// without a lamp and without a reason: there and back again is a wobble
		for (size_t I = 0; I < Now.Open.size(); ++I)
			if (Now.Open[I].Side != Q.Side)
			{
				const double Way = std::max(std::abs(Q.Way), std::abs(Now.Open[I].Way)), Half = Hull.Wide / 2;
				Now.Open.erase(Now.Open.begin() + (long)I);
				Book_(Way >= Half ? "weave_big" : "weave_small", Way, Half);
				return;
			}
		Now.Open.push_back(Q);
	}
	// To the pole at the end.
	bool Pulling(int Side) const { return Side > 0 && Goal >= 0 && Map.Berths[(size_t)Goal].On == Now.On && Map.Berths[(size_t)Goal].Way == Now.Way && Map.Berths[(size_t)Goal].Pole - Now.S < 60 && Map.Berths[(size_t)Goal].Pole - Now.S > -L.BerthM; }
	void Changed(const Move& Q)
	{
		const double Since = Odo - Now.PullOdo;
		const int Back = Now.PullSide;
		Now.PullSide = Q.Side; Now.PullOdo = Odo; Now.PullOn = Now.On;
		const Blink* B = Lit(Q.Side, Q.T0 - 0.2, Q.T1);
		const Due On{Q.T0 - 3, Q.T1, 0, Q.Side};
		if (!B) Want(Book_("change_signal_none"), {On});
		else
		{
			const double Lead = Q.T0 - B->T0, Need = std::min(L.ChangeSignal, Q.RoomS - 1);
			if (Lead < std::max(0.0, Need)) Want(Book_("change_signal_late", std::max(0.0, Lead)), {On});
			else if (B->T1 < Q.T1 - 0.7 && !Lit(Q.Side, Q.T1 - 0.7, Q.T1)) Want(Book_("change_signal_early"), {On});
			else if (Lead > L.SoonS && !B->Used && !B->Told && Odo - B->Odo0 - (T - Q.T0) * Kmh / 3.6 > L.SoonM * 2 / 3) Want(Book_("change_signal_soon", Lead), {On});
			if (B->T1 > 1e17) Served(Why::Change, Q.Side);
			else if (B->T1 - Q.T1 > L.OffS) Want(Book_("change_signal_kept", B->T1 - Q.T1, L.OffS), {{Q.T1, B->T1, 0, 2}});
		}
		const unsigned Mirrors = Eyes::Bits(See::Room, Q.Side > 0 ? See::LeftMirror : See::RightMirror), Direct = Q.Side > 0 ? Eyes::Bits(See::Left, See::BackLeft) : Eyes::Bits(See::Right, See::BackRight);
		if (!Sight.Seen(Mirrors, Q.T0 - L.Mirror, Q.T0 + 0.3) || !Sight.Seen(Direct, Q.T0 - L.Fresh, Q.T0 + 0.3)) Want(Book_("look_change", 0, L.Fresh), {{Q.T0 - L.Mirror, Q.T0 + 0.3, Mirrors, 0}, {Q.T0 - L.Fresh, Q.T0 + 0.3, Direct, 0}});
		// a reason: something in the way, the turn that comes, the pole, back to where it was before
		if (Led && B && Q.Side != NextSide && !NearBlock(45) && !Pulling(Q.Side) && !(Back == -Q.Side && Since < 80) && Q.RoomS > 6) Book_("needless_change", std::abs(Q.Way));
	}

	// Bends, stretches with a speed, things beside the way, the car's own sideways push.
	void Stretches()
	{
		const double Push = std::abs(M->C->Ay) / 9.81;
		int In = -1;
		for (size_t I = 0; I < Map.Bends.size(); ++I) if (Map.Bends[I].Inside(Bx, By) || Map.Bends[I].Inside(Fx, Fy) || Map.Bends[I].Inside(2 * Bx - Fx, 2 * By - Fy)) In = (int)I;
		if (In != Now.Bend) { Now.Bend = In; Now.BendCase = -1; Now.BendT = 0; }
		if (In >= 0)
		{
			if (L.Felt(Push, L.Side2)) Raise(Now.BendCase, "bend_big", Push, L.Side1);
			else if (L.Felt(Push, L.Side1)) Raise(Now.BendCase, "bend_small", Push, L.Side1);
			if (std::abs(M->C->Steer) > 0.05 && Kmh > L.BendKmh && M->Brake > L.BendFoot && !InFront(18) && !M->Them.First) Now.BendT += Now.Dt;
			if (Now.BendT > L.BendS) { Raise(Now.BendCase, "bend_brake", Kmh); Now.BendT = -1e9; }
		}
		else if (!Turning(0.09) && !Helping)
		{
			if (L.Felt(Push, L.Side1) && !Now.SharpOn) { Now.SharpOn = true; Book_("sharp_wheel", Push, L.Side1); }
			Now.Sharp = Push > 0.2 ? 0 : Now.Sharp + Now.Dt;
			if (Now.Sharp > 1) Now.SharpOn = false;
		}
		// speed
		Now.Tops.resize(Map.Speeds.size(), -1); Now.OverCase.resize(Map.Speeds.size(), -1);
		for (size_t I = 0; I < Map.Speeds.size(); ++I)
		{
			const Stretch& Q = Map.Speeds[I];
			const bool On = Q.On == Now.On && Q.Way == Now.Way && Now.S >= Q.From && Now.S <= Q.To;
			double& Top = Now.Tops[I];
			if (Led && Q.Told && (I >= Asked.size() || !Asked[I])) { Top = -1; continue; }
			if (On && Top < 0) { if (Now.S - Q.From < 1.5) { Top = 0; Now.OverCase[I] = -1; } else continue; }
			if (Top < 0) continue;
			if (!On)
			{
				if (Q.On == Now.On && Q.Way == Now.Way && Now.S > Q.To && Top < Q.Kmh - L.Under && (Q.Told || !M->Blinker)) Book_(Q.Told ? "task_speed" : "flow_speed", Top, Q.Kmh);
				Top = -1;
				continue;
			}
			Top = std::max(Top, Kmh);
			if (M->Them.Any && (M->Them.Wait || (M->Them.Ahead < Q.Kmh && M->Them.AheadKmh < Q.Kmh - L.Under + 1))) Top = 1e3;      // somebody slower is in front
			if (Q.Told && Kmh > Q.Kmh + L.Over) { if (Now.OverCase[I] < 0) Now.OverCase[I] = Book_("over_speed", Kmh, Q.Kmh); else Paper.List[(size_t)Now.OverCase[I]].Value = std::max(Paper.List[(size_t)Now.OverCase[I]].Value, Kmh); }
		}
		// obstacles
		Now.Gaps.resize(Map.Blocks.size(), 1e9);
		for (size_t I = 0; I < Map.Blocks.size(); ++I)
		{
			const Block& Q = Map.Blocks[I];
			double& Least = Now.Gaps[I];
			const bool On = Q.On == Now.On;
			const double S = On ? (Now.Way > 0 ? Now.S : Map.Streets[(size_t)Q.On].L - Now.S) : 0, Low = Now.Way > 0 ? S - Hull.Long : S, High = Low + Hull.Long;
			if (On && High > Q.From && Low < Q.To)
			{
				if (Now.Moved != 0) for (const size_t N : Q.Things) Least = std::min(Least, Yard->Solids[N].Gap(Bx, By, M->C->Yaw, Hull.Long / 2, Hull.Wide / 2));
			}
			else { if (Least < Q.Gap && Least > 0) Book_("side_gap", Least, Q.Gap); Least = 1e9; }
		}
		Rescue();
	}
	// The examiner brakes when the car is about to run into something at speed.
	void Rescue()
	{
		if (Helping) { if (Kmh < 0.1) Helping = false; return; }
		if (Kmh < L.Help || M->C->U < 0 || Now.In || AtBerth()) return;
		const double V = M->C->U, Way = V * V / 13 + 0.12 * V, Bend = std::tan(M->C->Steer) / M->C->S.WheelBase, Turn = Bend * Way, Mid = std::abs(Bend) < 1e-6 ? Way : 2 * std::sin(Turn / 2) / Bend;
		const double Ox = Mx + Mid * std::cos(M->C->Yaw + Turn / 2), Oy = My + Mid * std::sin(M->C->Yaw + Turn / 2), Yaw = M->C->Yaw + Turn, Off = std::hypot(Bx - Mx, By - My);
		for (const Solid& S : Yard->Solids)
		{
			if (std::abs(S.X - Bx) > 12 + S.L || std::abs(S.Y - By) > 12 + S.L) continue;
			if (S.Gap(Ox + Off * std::cos(Yaw), Oy + Off * std::sin(Yaw), Yaw, Hull.Long / 2, Hull.Wide / 2) > 0) continue;
			Helping = true;
			Book_("helped", Kmh);
			return;
		}
		for (const Mover& S : M->Them.Near)                                   // where it and they will be until it stands
			for (int I = 1; I <= 4; ++I)
			{
				const double Q = Way * I / 4, Time = Q / std::max(V * (1 - 0.5 * I / 4), 0.5), Half = Bend * Q / 2, Go = std::abs(Bend) < 1e-6 ? Q : 2 * std::sin(Half) / Bend, H = M->C->Yaw + 2 * Half;
				const Solid At{"", S.X + (S.X1 - S.X) * Time, S.Y + (S.Y1 - S.Y) * Time, S.Yaw + Wrap(S.Yaw1 - S.Yaw) * std::min(Time, 1.0), S.L, S.W, 1, 0};
				if (At.Gap(Mx + Go * std::cos(M->C->Yaw + Half) + Off * std::cos(H), My + Go * std::sin(M->C->Yaw + Half) + Off * std::sin(H), H, Hull.Long / 2, Hull.Wide / 2) > 0) continue;
				if (std::abs(Bend) > 0.08 && I > 2) continue;                      // it is turning: the wheel is still moving, so not that far ahead
				Helping = true;
				Book_("helped", Kmh);
				return;
			}
	}

	// Faster than this kind of road allows, where nobody has named a speed.
	void Hasty()
	{
		bool Told = Now.In == nullptr && Now.On < 0;
		for (size_t I = 0; I < Map.Speeds.size() && !Told; ++I) { const Stretch& Q = Map.Speeds[I]; Told = Q.Told && Q.On == Now.On && Q.Way == Now.Way && Now.S >= Q.From && Now.S <= Q.To && (!Led || (I < Asked.size() && Asked[I])); }
		const double Safe = Now.In ? L.NarrowKmh : L.StreetKmh;
		if (Now.FastCase >= 0 && Kmh > Safe) Now.FastT = T;
		if (Told || Helping || Kmh < Safe - 2) { if (T - Now.FastT > L.Once) Now.FastCase = -1; }
		else if (Kmh >= Safe + L.FastMore) Raise(Now.FastCase, "fast_big", std::max(Kmh, Now.FastCase < 0 ? 0 : Paper.List[(size_t)Now.FastCase].Value), Safe);
		else if (Kmh > Safe + L.Over && (Now.FastCase < 0 || Paper.List[(size_t)Now.FastCase].Value < Kmh)) Raise(Now.FastCase, "fast_small", Kmh, Safe);
	}
	// Free to go and yet it stands, somewhere on the way. At the signals and behind a car that left it is judged there.
	void Idling()
	{
		if (!Resting()) { Now.IdleT = 0; Now.Idle = Now.Stuck = false; return; }
		const StopLine* Q = Now.Line >= 0 ? &Map.Lines[(size_t)Now.Line] : nullptr;
		bool Waits = M->Them.Any && (T - Now.WaitT < 1 || M->Them.Ahead < 12);
		for (const Mover& S : M->Them.Near) Waits |= std::hypot(S.X - Fx, S.Y - Fy) < (S.Walks ? 15 : 35) && (S.Walks || S.V > 0.5);      // somebody comes: rather too careful than not
		const bool Lit_ = Q && Q->S - Now.S < 12 && (Q->Is == StopLine::Kind::Signal || (Q->Is == StopLine::Kind::Rail && M->Alarm));
		if (Waits || Lit_ || Helping || Muted || Out || M->D->Door || !M->D->Belt || M->C->G == Gear::R || Now.Parked || Now.HillStop || (AtBerth() && LeftGap() < 1.2) || T - std::max(Now.KerbT, Now.HitT) < 20) { Now.IdleT = 0; return; }
		Now.IdleT += Now.Dt;
		if (Now.IdleT > L.IdleS + (Q && Q->Alone ? 5 : 0) && !Now.Idle && !Now.In) { Now.Idle = true; Book_("dawdle", 0, L.Dawdle); }
		if (Now.IdleT > L.StuckS && !Now.Stuck) { Now.Stuck = true; Book_("stuck_long"); }
	}

	void Hill()
	{
		double High = 0, Top = 0;
		for (const Ramp& R : Yard->Ramps) { const double Z = R.Height(Now.X, Now.Y); if (Z > High) { High = Z; Top = 0; for (const auto& P : R.Profile) Top = std::max(Top, P.second); } }
		if (High <= 0) { Now.Crest = Now.Steep = -1; Now.HillStop = false; return; }
		const auto Over = [this](int& Case, const char* Key) { if (L.Faster(Kmh, L.Hill)) { if (Case < 0) Case = Book_(Key, Kmh, L.Hill); else Paper.List[(size_t)Case].Value = std::max(Paper.List[(size_t)Case].Value, Kmh); } };
		if (High > Top * 0.98) Over(Now.Crest, "slow_crest");
		else if (M->G->Slope < -L.Steep) Over(Now.Steep, "slow_steep");
	}

	void Railway()
	{
		if (Map.RailOn < 0) return;
		const bool Front = Map.Rail.Inside(Fx, Fy); bool In = Front;
		for (int I = 1; I <= 8; ++I) In |= Map.Rail.Inside(Fx - Hull.Long * Cos * I / 8, Fy - Hull.Long * Sin * I / 8);      // the track is narrower than the car is long
		if (Front && !Now.OnRail)
		{
			if (M->Alarm) Book_("rail_alarm");
			const double Since = std::max(Now.LastStopT, T - 25) - 1.5;
			if (!M->D->Window || !Sight.Seen(Eyes::Bits(See::Left, See::BackLeft), Since) || !Sight.Seen(Eyes::Bits(See::Right, See::BackRight), Since)) { std::vector<Due> D = Both(Since); if (!M->D->Window) D.push_back({Since, T, 0, 3}); Want(Book_("look_rail"), D); }
			Now.RailStood = false;
		}
		Now.OnRail = In && (Front || Now.OnRail);
		if (Now.OnRail && Resting() && !Now.RailStood) { Now.RailStood = true; Book_("rail_inside"); }
	}

	// Standing: on a zebra, at the pole.
	void Standing()
	{
		if (!Resting()) { Now.ZebraT = 0; if (Kmh > 1) Now.ZebraDone = false; if (Now.Settled && !AtBerth()) Now.Settled = false; return; }
		Now.ZebraT += Now.Dt;
		if (Now.ZebraT > 1 && !Now.ZebraDone && !(!Now.Passing.empty() && T - Now.WaitT < L.Dawdle))      // in the crossing already, waiting for somebody on foot or for a chance to turn right: then as long as it may take to drive off
			for (const Solid& Z : Map.Zebras) if (!Now.ZebraDone && Z.Gap(Bx, By, M->C->Yaw, Hull.Long / 2, Hull.Wide / 2) < -0.05) { Now.ZebraDone = true; Book_("on_zebra"); }
		const Berth* B = AtBerth();
		if (B && !Now.Settled && Odo > 5 && (M->Hand || M->C->G == Gear::P))
		{
			Now.Settled = true;
			const double Off = std::abs(B->Pole - Now.S);
			if (Off >= L.Pole) Book_("pole", Off, L.Pole);
			const Street& R = Map.Streets[(size_t)B->On];
			double Gap[2];
			for (int I = 0; I < 2; ++I) { const double A = I ? M->C->S.Front - M->C->S.WheelBase : M->C->S.Front; Gap[I] = R.Side(B->Way) - R.Left(Now.X + A * Cos - Hull.Wide / 2 * Sin, Now.Y + A * Sin + Hull.Wide / 2 * Cos, B->Way); }
			if (std::abs(Gap[0] - Gap[1]) >= L.Askew) Book_("park_askew", std::abs(Gap[0] - Gap[1]), L.Askew);      // one of its ends is then too far away as well: the same mistake
			else if (std::max(Gap[0], Gap[1]) >= L.SideM) Book_("park_far", std::max(Gap[0], Gap[1]), L.SideM);
			if (Led && &Map.Berths[(size_t)std::max(Goal, 0)] == B && Goal >= 0 && !(Now.PullSide > 0 && Now.PullOn == Now.On && Odo - Now.PullOdo < 60))      // round the bend and to the side in one go: a change of lane as well
			{
				bool On = false;
				for (const Blink& Q : Now.Blinks) On |= Q.Side == 1 && Odo - Q.Odo0 < 90 && Q.T1 > T - 12;
				const double From = Now.JoinT - 9;
				if (!On) Want(Book_("change_signal_none"), {{From, Now.RestT, 0, 1}});
				if (!Sight.Seen(Eyes::Bits(See::Room, See::LeftMirror), From) || !Sight.Seen(Eyes::Bits(See::Left, See::BackLeft), From)) Want(Book_("look_change", 0, L.Fresh), {{From, Now.RestT, Eyes::Bits(See::Room, See::LeftMirror), 0}, {From, Now.RestT, Eyes::Bits(See::Left, See::BackLeft), 0}});
			}
		}
	}

	void Pedals()
	{
		const Car& C = *M->C;
		const bool Foot = M->Brake > 0.02;
		if (C.G != Now.Was && Stood && !Foot && !M->Hand) Book_("shift");
		if (M->D->Runs() && !Now.Ran && !Foot && !M->Hand) Book_("engine");
		if (L.Felt(C.Ax / 9.81, L.StartG) && M->Throttle > 0.02 && Kmh < 15 && !Now.Jumped) { Now.Jumped = true; Book_("jump", C.Ax / 9.81, L.StartG); }
		if (L.Felt(M->D->Rpm, L.Rev) && (C.G == Gear::P || C.G == Gear::N || Resting())) { if (!Now.Reved) { Now.Reved = true; Book_("rev", M->D->Rpm, L.Rev); } }
		else if (M->D->Rpm < L.Rev / 2) Now.Reved = false;
		// rolling along in neutral
		if (C.G != Gear::N || Now.Moved <= 0) { if (C.G != Gear::N || Resting()) { Now.Coast = 0; Now.Coasted = false; } }
		else if ((Now.Coast += Now.Moved) > L.CoastM && !Now.Coasted)
		{
			if (Climb < -0.03) { Now.Coasted = true; Book_("coast_hill"); }
			else if (Kmh >= L.CoastKmh) { Now.Coasted = true; Book_("coast", Kmh, L.CoastKmh); }
		}
		if (M->Horn && !Now.Honked && !InFront(L.HornM) && M->Them.Person > L.HornM) Book_("horn");      // unless it keeps somebody from harm
		Now.Honked = M->Horn;
		if (Helping) { Now.Braking = false; return; }
		if (Foot && !Now.Braking) { Now.Braking = true; Now.Rough = false; Now.BrakeKmh = Kmh; Now.Presses = 0; Now.Pressed = false; Now.BrakePeak = 0; Now.BrakeOff = 0; }
		if (!Now.Braking) return;
		if (L.Felt(-C.Ax / 9.81, L.BrakeG) && !Now.Rough && !Now.In && T - std::max(Now.KerbT, Now.HitT) > 1)      // to save the car from a kerb it may be rough
		{
			Now.Rough = true;
			Book_(Now.BrakeKmh >= L.SharpKmh ? "brake_sharp" : "brake_rough", -C.Ax / 9.81, L.BrakeG);
		}
		// each time the foot comes down again counts
		Now.BrakePeak = std::max(Now.BrakePeak, M->Brake);
		if (!Now.Pressed && M->Brake > 0.4 * Now.BrakePeak) { Now.Pressed = true; ++Now.Presses; }
		else if (Now.Pressed && M->Brake < 0.3 * Now.BrakePeak) Now.Pressed = false;
		Now.BrakeOff = Foot ? 0 : Now.BrakeOff + Now.Dt;
		if (Now.BrakeOff < 1.5 && !Resting()) return;
		if (Now.BrakeKmh >= L.PumpKmh && Now.BrakeKmh - Kmh > 10 && Now.Presses < 2 && !Now.Rough) Book_("brake_once", Now.BrakeKmh);
		Now.Braking = Foot && !Resting();
		if (Now.Braking) { Now.BrakeKmh = Kmh; Now.Presses = 0; Now.Pressed = false; }
		else if (Resting()) Now.Braking = Foot, Now.BrakeKmh = 0;
	}

	void Looking()
	{
		const See At = Sight.Now.At;
		const bool Off = At != See::Ahead && Kmh > L.AwayKmh && !Now.In && !Turning() && M->C->G != Gear::R;
		if (!Off) { Now.AwayT = 0; Now.AwayCase = -1; return; }
		if ((Now.AwayT += Now.Dt) < L.Away) return;
		if (Now.AwayCase < 0) Now.AwayCase = Book_("look_away", Now.AwayT); else Paper.List[(size_t)Now.AwayCase].Value = Now.AwayT;
	}

	// Getting out ends the test.
	void Door()
	{
		if (M->D->Door == Now.Door) return;
		if (!M->D->Door) { if (Out) { Done = true; if (!RoomSeen) Book_("look_mirror"); } return; }
		if (!Resting() || Odo < 5 || Muted) return;
		if (Goal >= 0 && !Now.Settled) { const Berth& B = Map.Berths[(size_t)Goal]; Book_("pole", B.On == Now.On && B.Way == Now.Way ? std::min(std::abs(B.Pole - Now.S), 99.0) : 99, L.Pole); }
		if (!Sight.Seen(Eyes::Bit(See::BackRight), T - L.Fresh)) Want(Book_("look_out"), {{T - L.Fresh, T, Eyes::Bit(See::BackRight), 0}});
		if (!M->Hand) Book_("park_hand");
		if (M->D->Runs()) Book_("park_engine");
		if (M->C->G != Gear::P) Book_("park_gear");
		Out = true;
	}
	bool RoomSeen = false;
};
}
