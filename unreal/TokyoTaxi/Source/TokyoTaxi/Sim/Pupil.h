#pragma once
// A learner who drives by a script, with or without a mistake: for the checks of the examiner, in the tests and in the game. No engine types.
#include <deque>
#include <string>
#include <vector>
#include "Course.h"
#include "Dash.h"
#include "Eyes.h"
#include "Gauges.h"
#include "Others.h"

namespace sim
{
struct Act
{
	enum class Do { Look, Blink, Stop, Wait, Green, Quiet, Go, Hold, Foot, Hand, Shift, Door, Window, Belt, Key, Back, Roll, Raw, Kerb, Way, Light, Clear, Horn, Seen } What;      // Quiet: until the level crossing is open; Clear: until the others leave room to go on (A = 1: just before going; if not, looks once more from the last Clear on; A = 2: until nobody comes from behind); Light: up to this line of the signal (A = 2, 1 or 0, its phase S, A or B), and on when it is green; Seen: until the eyes have looked everywhere they were sent
	static const char* Phase(double A) { return A > 1 ? "S" : A > 0 ? "A" : "B"; }      // of Light and Green
	double At = -1;                             // when the bumper has come this far along the way, metres; below 0: right after the one before
	double A = 0, B = 0, C = 0;                 // Look: C = only if it has not looked there for so long, s
};
struct Cap { double From, To, Kmh; };           // no faster than this there

struct Lesson
{
	std::string Id;                             // what it shows
	std::vector<std::string> Want;              // what the examiner has to write down, in any order, and nothing else
	int Score = 100;
	bool Ends = false;                          // the test is over
	std::vector<Outline> Ways;                  // for the middle of the rear axle
	double Kmh = 12, Side = 1.6;                // speed; push in the bends, m/s2
	std::vector<Cap> Caps;
	std::vector<Act> Acts;
	std::vector<Guest> Others;                  // who else is there
	bool Minds = false;                         // and it takes notice of them
	double Clock = 0, Traction = 0;             // signals at the start, seconds; a stronger engine
	bool Cold = false, Exam = false;            // engine off and belt open at the start; falling below the pass mark ends it
	bool Dark = false, Lights = true;           // at night, with the headlamps on
	bool Alarm = false, Sticky = false, Hard = false, Jerky = false;      // the crossing rings; the blinker does not spring back; brakes in one go; hands and feet that jump
};

struct Orders                                   // what hands, feet and eyes do now; the switches only when they are touched
{
	CarInput In;
	double Look = 0, Nod = 0;
	std::vector<Act> Touched;                   // Blink, Hand, Shift, Door, Window, Belt, Key
	int Gaze = -1, Halt = -1; double To = -1;   // for whoever explains it: the act it looks for, the act it is stopping for, and the speed it slows down to, km/h; -1: none
	bool Over = false;
};

// A hand on the wheel or a foot on a pedal: follows what it wants to do smoothly and no faster than a person can. Quick: 1/s; Most: of the whole way in a second.
struct Limb
{
	double At = 0, V = 0;
	double Step(double Want, double Quick, double Most, double Dt)
	{
		for (int N = std::max(1, (int)std::ceil(Dt / 0.01)), I = 0; I < N; ++I) { const double H = Dt / N; V = Clamp(V + (Quick * Quick * (Want - At) - 2 * Quick * V) * H, -Most, Most); At += V * H; }
		return At;
	}
};

struct Pupil
{
	const Lesson* L = nullptr;
	Route Now_;
	Pilot Eye;
	double Front = 3.44;                        // rear axle to bumper
	bool Rings = false;                         // it hears and sees the level crossing
	double Far = 1e9, Speed = 0; bool Free = true, Behind = false;            // the others (Fleet::Escort): it may go on so far and be so fast there; there is room at the next crossing; somebody comes from behind

	explicit Pupil(const Lesson& From, double Reach = 3.44) : L(&From), Front(Reach) { Take(0); }
	void Pose(const CarSpec& S, double& X, double& Y, double& Yaw) const { Eye.Pose(S, 0, X, Y, Yaw); }
	void Place(double Along) { Eye.At = Along; }                              // rear axle along the way
	size_t Due() const { return Next; }                                       // the act that comes next, or is going on
	double Bumper() const { return Eye.At + Front; }                          // metres along the way
	bool Quiet() const { return Glances.empty(); }                            // looks nowhere in particular
	bool Stands() const { return Held; }                                      // with the foot on the brake, until an act lets it go
	size_t Gate = (size_t)-1;                                                 // does not begin this act yet, nor what comes after it

	Orders Step(const Car& C, const Gauges& G, const Signals& Clock, double Dt)
	{
		Orders O;
		Eye.R = &Now_;                                                        // also after a copy
		const CarInput Wheel = Eye.Step(C, L->Jerky ? 0 : 2 / Grasp);
		const double S = Eye.At + Front;
		const bool Rest = std::abs(C.U) < 0.01;
		Slope = G.Slope;
		CarInput& In = O.In;
		In.Steer = Wheel.Steer;
		bool Busy = false;
		size_t First = 0;                                                     // looks that go before the others, in this step
		Run += std::abs(C.U) * Dt; Time += Dt;
		// it has stood for some time because of the others: the looks before that no longer count
		if (C.U < 1.5 && !Held && (!Free || Far < 1)) Stood += Dt;
		else if (Free && Far > 1)
		{
			if (Stood > 1)
			{
				std::deque<Gaze> Again;
				for (size_t I = Looked.size(); I-- > 0 && Run - Looked[I].Where < 14;)
					if (std::none_of(Again.begin(), Again.end(), [&](const Gaze& Q) { return Q.At == Looked[I].What.At; })) Again.push_front(Looked[I].What);
				Glances = Again;
				Checks = !Again.empty();
			}
			Stood = 0;
		}
		while (Next < L->Acts.size() && Next < Gate && !Busy)
		{
			const Act& A = L->Acts[Next];
			if (A.At >= 0 && A.At > S && A.What != Act::Do::Stop && A.What != Act::Do::Light) break;
			switch (A.What)
			{
			case Act::Do::Look: if (A.C > 0 && std::any_of(Looked.begin(), Looked.end(), [&](const Seen_& Q) { return Q.What.At == (See)(int)A.A && Time - Q.When < A.C; })) break; { const Gaze Q{(See)(int)A.A, A.B, (int)Next}; if (A.C < 0) Glances.insert(Glances.begin() + std::min(First++, Glances.size()), Q); else Glances.push_back(Q); Looked.push_back({Q, Run, Time}); } break;      // C: only if the last look there is longer ago; below 0: before all that still waits to be looked at
			case Act::Do::Go: Held = false; break;
			case Act::Do::Hold: Held = true; break;
			case Act::Do::Foot: Foot = A.A; break;
			case Act::Do::Way: Take((size_t)A.A); Eye.Step(C); break;
			case Act::Do::Stop: if (!Held) { if (Rest && A.At - S < 0.3) { Held = true; Foot = 0.25; } else Busy = true; } break;
			case Act::Do::Light:
				if (Held && Stage == 1) { Busy = !Free || Clock.Car(Act::Phase(A.A)) != Lamp::Green; if (!Busy) Held = false; }
				else if (S < A.At + 0.8) { Busy = true; if (Rest && A.At - S < 0.3) { Held = true; Foot = 0.25; Stage = 1; } }
				break;
			case Act::Do::Wait: if ((Passed += Dt) < A.A) Busy = true; break;
			case Act::Do::Green: Busy = Clock.Car(Act::Phase(A.A)) != Lamp::Green; break;
			case Act::Do::Quiet: Busy = Rings; break;
			case Act::Do::Seen: Busy = !Glances.empty(); break;               // until the eyes have been everywhere
			case Act::Do::Clear:
				Busy = A.A == 2 ? Behind : !Free;
				if (Busy && A.A == 1) for (size_t I = Next; I-- > 0;) if (L->Acts[I].What == Act::Do::Clear) { Next = I; Passed = 0; Stage = 0; break; }
				break;
			case Act::Do::Raw: Busy = (Passed += Dt) <= A.C; if (Busy) { In.Throttle = A.A; In.Brake = A.B; } else { Hold = L->Jerky ? A.A : std::min(A.A, 0.12 + std::max(0.0, Slope) * 3); Held = false; } break;
			case Act::Do::Kerb:                                               // on until a wheel touches (A = 0) or has gone up and this far
			{
				double Way = -1;
				for (const WheelState& W : G.Wheel) if (W.Is != Contact::Clear) Way = std::max(Way, W.Is == Contact::Up ? W.Rolled + 0.001 : 0);
				if (Stage == 0 && (A.A <= 0 ? Way >= 0 : Way > A.A)) Stage = 1;
				Busy = !(Stage == 1 && Rest);
				if (Stage == 1) { In.Brake = 0.45; Held = true; Foot = 0.3; }
				break;
			}
			case Act::Do::Back: case Act::Do::Roll: Busy = !Backwards(A, C, G, Rest, Dt, O); break;
			default: O.Touched.push_back(A); break;
			}
			if (Busy) break;
			++Next; Passed = 0; Stage = 0;
		}
		const bool Own = Busy && Next < L->Acts.size() && (L->Acts[Next].What == Act::Do::Raw || L->Acts[Next].What == Act::Do::Back || L->Acts[Next].What == Act::Do::Roll || (L->Acts[Next].What == Act::Do::Kerb && Stage == 1));
		if (Glances.empty()) Checks = false;
		if (Checks && !Held && !Own && C.U < 0.3) { In.Brake = 0.3; Tap = 0; Hold = 0; }      // looks first, then goes
		else if (Held && !Own) { In.Brake = Foot; Tap = 0; Hold = 0; }
		else if (!Own) Drive(C, S, In, Clock, Dt, O);
		// eyes
		if (!Glances.empty())
		{
			if (Ahead > 0) Ahead -= Dt;                                       // back to the road for a moment, or it would be away from it for too long
			else
			{
				Eyes::Middle(Glances.front().At, O.Look, O.Nod); O.Gaze = Glances.front().Of; Away += Dt;
				if ((Glances.front().Left -= Dt) <= 0) { Glances.pop_front(); if (!Glances.empty() && C.U > 0.5 && Away + Glances.front().Left > 2.2) { Ahead = 0.3; Away = 0; } }
			}
		}
		else Away = Ahead = 0;
		Limbs(C, In, Own, Dt);
		O.Over = Next >= L->Acts.size() && Glances.empty();
		return O;
	}

private:
	struct Gaze { See At; double Left; int Of; };
	std::deque<Gaze> Glances;
	struct Seen_ { Gaze What; double Where, When; };
	std::vector<Seen_> Looked;
	size_t Next = 0;
	bool Held = true;                           // stands, the foot on the brake
	bool Checks = false;                        // looks again after waiting
	double Slope = 0, Foot = 0.25, Passed = 0, Hold = 0, From = 0, Pump = 0, Stood = 0, Run = 0, Time = 0, Away = 0, Ahead = 0;
	int Stage = 0, Tap = 0;                     // of the act; of slowing down: 1 a light touch, 2 off again, 3 properly

	static constexpr double Grasp = 10;         // how quickly the hands follow, 1/s
	Limb Hands, Gas, Pedal;
	// A person turns the wheel in one go, not while the car stands, and does not hop about on the pedals.
	void Limbs(const Car& C, CarInput& In, bool Own, double Dt)
	{
		if (L->Jerky) Hands = {In.Steer, 0};
		In.Steer = Hands.Step(std::abs(C.U) < 0.03 ? Hands.At : In.Steer, Grasp, 0.9, Dt);
		if (Own || L->Jerky) { Gas = {In.Throttle, 0}; Pedal = {In.Brake, 0}; return; }      // exactly so
		In.Throttle = In.Brake > 0.02 ? (Gas = Limb()).At : std::max(0.0, Gas.Step(In.Throttle, 9, 2, Dt));
		In.Brake = std::max(0.0, Pedal.Step(In.Brake, 18, 4, Dt));
	}

	void Take(size_t I) { Now_.Way = L->Ways[I]; Now_.Kmh = L->Kmh; Eye = Pilot(&Now_); }

	// Up to the speed that everything ahead allows, and down again in good time; from 20 km/h with a first light touch.
	void Drive(const Car& C, double S, CarInput& In, const Signals& Clock, double Dt, Orders& O)
	{
		const double V = std::max(0.0, C.U), Reach = Clamp(0.9 + 0.55 * V, 1.3, 7);
		double Want = L->Kmh / 3.6, Need = 0;
		const auto Limit = [&](double Gap, double Speed) { if (Gap <= 0) Want = std::min(Want, Speed); if (V > Speed + (Gap <= 0 && Speed > 1 && !L->Jerky ? 0.5 : 0)) { const double A = (V * V - Speed * Speed) / (2 * std::max(Gap, Speed > 1 && V < Speed + 0.2 ? 1 : 0.05)); if (A > Need) { Need = A; O.To = Speed * 3.6; } } Want = std::min(Want, std::sqrt(Speed * Speed + 2 * 1.3 * std::max(Gap, 0.0))); };
		for (const Cap& Q : L->Caps) if (S < Q.To) Limit(Q.From - S, Q.Kmh / 3.6);
		double First = 1e9;                                                   // the next bend
		for (double D = 0; D < 4 + V * V / 2; D += 0.7)
		{
			const double Bend = std::abs(Wrap(Eye.Heading(Eye.At + D + 1) - Eye.Heading(Eye.At + D - 1))) / 2;
			if (Bend > 2e-3) Limit(D - Reach, std::max(1.5, std::sqrt(L->Side / Bend)));
			if (Bend > 0.02 && First > 1e8) First = D - Reach;
		}
		const double Here = std::abs(Wrap(Eye.Heading(Eye.At + 1) - Eye.Heading(Eye.At - 1))) / 2;
		if (!Free && Here < 0.02 && First < 1e8 && V * V - 6.3 < 3.2 * First) Limit(First, 2.5);      // slower into it when it will have to stop
		bool Halt = false; double Until = 0;
		const auto Red = [&](const Act& A) { if (A.What != Act::Do::Light) return false; const Lamp Lit = Clock.Car(Act::Phase(A.A)); return Lit == Lamp::Red || (Lit == Lamp::Yellow && A.At - S > V * V / 5.8); };
		for (size_t I = Next; I < L->Acts.size(); ++I) if ((L->Acts[I].What == Act::Do::Stop || Red(L->Acts[I])) && L->Acts[I].At >= 0) { Until = L->Acts[I].At - S; Halt = true; const double Was = Need; Limit(Until - 0.02, 0); if (Need > Was) O.Halt = (int)I; break; } else if (L->Acts[I].What == Act::Do::Way) break;
		if (Halt && Until < 0.03) { In.Brake = 0.3; return; }
		if (this->Far < 1e8) { const double Goes = this->Far > 0.6 ? Speed : 0; Limit(this->Far - 0.05, Goes); if (this->Far < 0.3 + 0.4 * V && Goes < 0.5) { In.Brake = V > 0.6 ? 0.2 : 0.3; Hold = 0; Tap = 0; return; } }
		if (Tap == 0 && Need > 1.2) Tap = !L->Hard && V * 3.6 > 19 ? 1 : 3;
		if (Tap == 1) { In.Brake = 0.08; if ((Pump += Dt) > 0.5) { Tap = 2; Pump = 0; } return; }
		if (Tap == 2) { if ((Pump += Dt) > 0.4) { Tap = 3; Pump = 0; } return; }
		if (Tap == 3)
		{
			if (Need > (L->Hard ? 0.05 : 0.5)) { In.Brake = Clamp((Need - 0.12) / 9.1 + (V < 1.7 ? 0.075 * (1.7 - V) / 1.7 : 0), 0.0, 0.395); Hold = 0; return; }
			Tap = 0;
		}
		const double E = Want - V, Falls = -Slope * 9.81 - 0.3;                // what the slope gives, less what the car loses by itself, m/s2
		if (Falls > 0.05 && !Halt && !L->Jerky) { Hold = 0; In.Brake = Clamp((Falls - E * 1.2) / 9.1, 0, 0.3); if (E > 0.4) { In.Brake = 0; In.Throttle = Clamp(E * 0.1, 0, 0.1); } return; }
		if (std::abs(E) < 1.2 || L->Jerky) Hold = Clamp(Hold + E * (E < 0 && Here >= 0.02 ? 0.4 : 0.2) * Dt, 0, 0.5);
		In.Throttle = Clamp(E * 0.25 + Hold, 0, 0.8);
		const double Ease = Slope < -0.02 ? 0.2 : 0.5;                        // downhill the car does not slow down by itself
		if (this->Far < 1e8 && !Free && Here >= 0.02 && V > 2.75) { In.Throttle = 0; Hold = 0; }      // it will have to stop behind the bend: rolls through it
		if (E < -Ease) { In.Throttle = 0; if (Need > 0.8 || (Here < 0.02 && std::abs(C.Steer) < 0.04) || V < 2.75 || E < -1.2) In.Brake = Clamp((-E - Ease) * 0.6, 0, 0.3); }
	}

	// Back: into R and this far back the way it came (B = 1: at leisure, the selector is moved by other acts). Roll: the foot off the brake on a slope.
	bool Backwards(const Act& A, const Car& C, const Gauges& G, bool Rest, double Dt, Orders& O)
	{
		const bool Roll = A.What == Act::Do::Roll;
		CarInput& In = O.In;
		const double Bend = Wrap(Eye.Heading(Eye.At + 0.2) - Eye.Heading(Eye.At - 0.2)) / 0.4;
		if (!Roll) In.Steer = Clamp(std::atan(C.S.WheelBase * Bend) / C.S.MaxSteer, -1, 1);
		if (A.B > 0)                                                          // for its own sake, already in R: at a walking pace, off the brake and on again
		{
			if (Stage == 0) { From = 0; Stage = 1; }
			if (Stage == 1) { From += std::abs(C.U) * Dt; if (From + C.U * C.U / 3.4 < A.A) { In.Brake = Clamp(0.045 + (std::abs(C.U) - 0.9) * 0.12, 0, 0.2); return false; } Stage = 2; }
			In.Brake = 0.2;
			if (Rest) { Held = true; Foot = 0.3; }
			return Rest;
		}
		if (Stage == 0) { In.Brake = 0.3; if (Rest && (Passed += Dt) > 0.4) { O.Touched.push_back({Act::Do::Shift, -1, (double)(int)(Roll ? Gear::N : Gear::R)}); From = 0; Stage = 1; Passed = 0; } return false; }
		if (Stage == 1)
		{
			if (Roll) From = std::max(From, G.RolledBack); else From += std::abs(C.U) * Dt;
			if (From + C.U * C.U / 7 < A.A - 0.01) return false;
			Stage = 2;
		}
		In.Brake = 0.5;
		if (Stage == 2) { if (Rest) { O.Touched.push_back({Act::Do::Shift, -1, (double)(int)Gear::D}); Stage = 3; Passed = 0; Held = true; Foot = 0.3; } return false; }
		return (Passed += Dt) > 0.2;
	}
};
}
