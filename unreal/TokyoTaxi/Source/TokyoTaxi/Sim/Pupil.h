#pragma once
// A learner who drives by a script, with or without a mistake: for the checks of the examiner, in the tests and in the game. No engine types.
#include <deque>
#include <string>
#include <vector>
#include "Course.h"
#include "Dash.h"
#include "Eyes.h"
#include "Gauges.h"

namespace sim
{
struct Act
{
	enum class Do { Look, Blink, Stop, Wait, Green, Quiet, Go, Hold, Foot, Hand, Shift, Door, Window, Belt, Key, Back, Roll, Raw, Kerb, Way, Light } What;      // Quiet: until the level crossing is open; Light: up to this line of the signal (A = 1 or 0, its phase A or B), and on when it is green
	double At = -1;                             // when the bumper has come this far along the way, metres; below 0: right after the one before
	double A = 0, B = 0, C = 0;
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
	double Clock = 0, Traction = 0;             // signals at the start, seconds; a stronger engine
	bool Cold = false, Exam = false;            // engine off and belt open at the start; falling below the pass mark ends it
	bool Alarm = false, Sticky = false, Hard = false;      // the crossing rings; the blinker does not spring back; brakes in one go
};

struct Orders                                   // what hands, feet and eyes do now; the switches only when they are touched
{
	CarInput In;
	double Look = 0, Nod = 0;
	std::vector<Act> Touched;                   // Blink, Hand, Shift, Door, Window, Belt, Key
	bool Over = false;
};

struct Pupil
{
	const Lesson* L = nullptr;
	Route Now_;
	Pilot Eye;
	double Front = 3.44;                        // rear axle to bumper
	bool Rings = false;                         // it hears and sees the level crossing

	explicit Pupil(const Lesson& From, double Reach = 3.44) : L(&From), Front(Reach) { Take(0); }
	void Pose(const CarSpec& S, double& X, double& Y, double& Yaw) const { Eye.Pose(S, 0, X, Y, Yaw); }
	void Place(double Along) { Eye.At = Along; }                              // rear axle along the way

	Orders Step(const Car& C, const Gauges& G, const Signals& Clock, double Dt)
	{
		Orders O;
		Eye.R = &Now_;                                                        // also after a copy
		const CarInput Wheel = Eye.Step(C);
		const double S = Eye.At + Front;
		const bool Rest = std::abs(C.U) < 0.01;
		Slope = G.Slope;
		CarInput& In = O.In;
		In.Steer = Wheel.Steer;
		bool Busy = false;
		while (Next < L->Acts.size() && !Busy)
		{
			const Act& A = L->Acts[Next];
			if (A.At >= 0 && A.At > S && A.What != Act::Do::Stop && A.What != Act::Do::Light) break;
			switch (A.What)
			{
			case Act::Do::Look: Glances.push_back({(See)(int)A.A, A.B}); break;
			case Act::Do::Go: Held = false; break;
			case Act::Do::Hold: Held = true; break;
			case Act::Do::Foot: Foot = A.A; break;
			case Act::Do::Way: Take((size_t)A.A); Eye.Step(C); break;
			case Act::Do::Stop: if (!Held) { if (Rest && A.At - S < 0.3) { Held = true; Foot = 0.25; } else Busy = true; } break;
			case Act::Do::Light:
				if (Held && Stage == 1) { Busy = Clock.Car(A.A > 0 ? "A" : "B") != Lamp::Green; if (!Busy) Held = false; }
				else if (S < A.At + 0.8) { Busy = true; if (Rest && A.At - S < 0.3) { Held = true; Foot = 0.25; Stage = 1; } }
				break;
			case Act::Do::Wait: if ((Passed += Dt) < A.A) Busy = true; break;
			case Act::Do::Green: Busy = Clock.Car(A.A > 0 ? "A" : "B") != Lamp::Green; break;
			case Act::Do::Quiet: Busy = Rings; break;
			case Act::Do::Raw: Busy = (Passed += Dt) <= A.C; if (Busy) { In.Throttle = A.A; In.Brake = A.B; } else { Hold = A.A; Held = false; } break;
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
		if (Held && !Own) { In.Brake = Foot; Tap = 0; Hold = 0; }
		else if (!Own) Drive(C, S, In, Clock, Dt);
		// eyes
		if (!Glances.empty())
		{
			Eyes::Middle(Glances.front().At, O.Look, O.Nod);
			if ((Glances.front().Left -= Dt) <= 0) Glances.pop_front();
		}
		O.Over = Next >= L->Acts.size() && Glances.empty();
		return O;
	}

private:
	struct Gaze { See At; double Left; };
	std::deque<Gaze> Glances;
	size_t Next = 0;
	bool Held = true;                           // stands, the foot on the brake
	double Slope = 0, Foot = 0.25, Passed = 0, Hold = 0, From = 0, Pump = 0;
	int Stage = 0, Tap = 0;                     // of the act; of slowing down: 1 a light touch, 2 off again, 3 properly

	void Take(size_t I) { Now_.Way = L->Ways[I]; Now_.Kmh = L->Kmh; Eye = Pilot(&Now_); }

	// Up to the speed that everything ahead allows, and down again in good time; from 20 km/h with a first light touch.
	void Drive(const Car& C, double S, CarInput& In, const Signals& Clock, double Dt)
	{
		const double V = std::max(0.0, C.U), Reach = Clamp(0.9 + 0.55 * V, 1.3, 7);
		double Want = L->Kmh / 3.6, Need = 0;
		const auto Limit = [&](double Far, double Speed) { if (Far <= 0) Want = std::min(Want, Speed); if (V > Speed) { const double A = (V * V - Speed * Speed) / (2 * std::max(Far, 0.05)); Need = std::max(Need, A); } Want = std::min(Want, std::sqrt(Speed * Speed + 2 * 1.3 * std::max(Far, 0.0))); };
		for (const Cap& Q : L->Caps) if (S < Q.To) Limit(Q.From - S, Q.Kmh / 3.6);
		for (double D = 0; D < 4 + V * V / 2; D += 0.7)
		{
			const double Bend = std::abs(Wrap(Eye.Heading(Eye.At + D + 1) - Eye.Heading(Eye.At + D - 1))) / 2;
			if (Bend > 2e-3) Limit(D - Reach, std::max(1.5, std::sqrt(L->Side / Bend)));
		}
		bool Halt = false; double Far = 0;
		const auto Red = [&](const Act& A) { if (A.What != Act::Do::Light) return false; const Lamp Lit = Clock.Car(A.A > 0 ? "A" : "B"); return Lit == Lamp::Red || (Lit == Lamp::Yellow && A.At - S > V * V / 5.8); };
		for (size_t I = Next; I < L->Acts.size(); ++I) if ((L->Acts[I].What == Act::Do::Stop || Red(L->Acts[I])) && L->Acts[I].At >= 0) { Far = L->Acts[I].At - S; Halt = true; Limit(Far - 0.02, 0); break; } else if (L->Acts[I].What == Act::Do::Way) break;
		if (Halt && Far < 0.03) { In.Brake = 0.3; return; }
		if (Tap == 0 && Need > 1.2) Tap = !L->Hard && V * 3.6 > 19 ? 1 : 3;
		if (Tap == 1) { In.Brake = 0.08; if ((Pump += Dt) > 0.5) { Tap = 2; Pump = 0; } return; }
		if (Tap == 2) { if ((Pump += Dt) > 0.4) { Tap = 3; Pump = 0; } return; }
		if (Tap == 3)
		{
			if (Need > (L->Hard ? 0.05 : 0.5)) { In.Brake = Clamp((Need - 0.12) / 9.1 + (V < 1.7 ? 0.075 * (1.7 - V) / 1.7 : 0), 0.0, 0.42); Hold = 0; return; }
			Tap = 0;
		}
		const double E = Want - V;
		Hold = Clamp(Hold + E * 0.2 * Dt, 0, 0.5);
		In.Throttle = Clamp(E * 0.25 + Hold, 0, 0.8);
		const double Free = Slope < -0.02 ? 0.2 : 0.5;                        // downhill the car does not slow down by itself
		if (E < -Free) { In.Throttle = 0; In.Brake = Clamp((-E - Free) * 0.6, 0, 0.3); }
	}

	// Back: into R and this far back the way it came. Roll: the foot off the brake on a slope.
	bool Backwards(const Act& A, const Car& C, const Gauges& G, bool Rest, double Dt, Orders& O)
	{
		const bool Roll = A.What == Act::Do::Roll;
		CarInput& In = O.In;
		const double Bend = Wrap(Eye.Heading(Eye.At + 0.2) - Eye.Heading(Eye.At - 0.2)) / 0.4;
		if (!Roll) In.Steer = Clamp(std::atan(C.S.WheelBase * Bend) / C.S.MaxSteer, -1, 1);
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
