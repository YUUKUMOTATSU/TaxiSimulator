#pragma once
// Getting in and out: once round the car, the door with its stop at ten centimetres, lock, seat, steering wheel and mirrors. The learner stands in the car's own frame: metres from the middle of its body, x forwards, y left. No engine types.
#include <algorithm>
#include <cmath>
#include <vector>
#include "Examiner.h"

namespace sim
{
struct Boarding
{
	enum class Phase { Walk, Enter, Ride, Leave, Away } Is = Phase::Ride;      // on foot before; in the seat until the car has moved; driving; in the seat with the door opened to get out; on foot afterwards
	enum class Item { Seat, Back, Wheel, Room, Left, Right, Lock, Belt, Door, Lights, Count };      // of the menu
	struct Slide { double At = 0.5, From = 0.42, To = 0.58; bool Fits() const { return At >= From && At <= To; } };      // 0..1; right inside the green part

	struct Input                                // of this frame
	{
		double Ahead = 0, Side = 0;             // on foot: forwards and to the right, -1..1
		double TurnX = 0, TurnY = 0;            // degrees the head turns, right and up
		bool Act = false, Key = false;          // the button for doors and seats is down; the key was pressed
		bool Lift = false; double MenuX = 0;    // the menu's own button is down; its stick to the side
		See Look = See::Ahead;                  // where the driver's eyes have come to rest
		double Odo = 0, Kmh = 0, Brake = 0;     // of the car
		bool Belt = true, Runs = true, Hand = true, Park = true;
	};
	struct Hint { const char* Key; double Value; };
	enum class Noise { Latch, Shut, Lock, Slide, Sit };

	Body Hull;
	bool Free = false;                          // practice: one may get in again after getting out
	double X = 0, Y = 0, Yaw = 0, Pitch = 0;    // where the learner stands and looks, degrees from the car's own direction, right and up positive
	double Door = 0;                            // metres its edge is open
	bool Locked = false;
	Slide Seat, Rest, Wheel;                    // Seat: 1 = all the way back; Rest: 1 = lies back
	double Off[3] = {};                         // how far each mirror is from where it should be, degrees: room, left, right
	bool Menu = false; Item Chosen = Item::Seat;
	std::vector<Hint> Hints;                    // advice of this step, keys of points.csv
	std::vector<Noise> Noises;
	std::vector<int> Round;                     // the sides that were looked at, in order: 0 front, 1 left, 2 rear, 3 right
	double T = 0;

	static constexpr double Wide = 0.72, Most = 0.95, Ajar = 0.005, Stop0 = 0.05, Stop1 = 0.17;      // wide enough to get through; as far as it goes; the stop at ten centimetres
	bool OnFoot() const { return Is == Phase::Walk || Is == Phase::Away; }
	bool Fits() const { return Seat.Fits() && Rest.Fits() && Wheel.Fits(); }
	bool Aligned() const { return std::abs(Off[0]) < 0.5 && std::abs(Off[1]) < 0.5 && std::abs(Off[2]) < 0.5; }
	bool Aligned(int Mirror) const { return std::abs(Off[Mirror]) < 0.5; }
	bool AtDoor() const { return X > -0.95 && X < 1.4 && Y < -Hull.Wide / 2 && Y > -Hull.Wide / 2 - 1.3; }
	bool IsGone() const { return Is == Phase::Away && Door <= Ajar && ((Locked && T - LockT > 1.5) || Away() > 3 || T - ShutT > 12); }
	static constexpr double Eye = 1.6;          // metres above the ground

	// In the seat with everything as it should be: practice.
	void Ready() { const Body H = Hull; *this = Boarding(); Hull = H; Is = Phase::Ride; Driven = Free = true; }
	// In front of the car, which someone else has driven last.
	void Begin(unsigned Seed)
	{
		const Body H = Hull; *this = Boarding(); Hull = H;
		Is = Phase::Walk;
		X = Hull.Long / 2 + 2.2; Y = -0.5; Yaw = 180; Pitch = -12;
		const auto Next = [&Seed] { Seed = Seed * 1103515245u + 12345u; return (Seed >> 16 & 1023) / 1023.0; };
		const auto Wrong = [&](Slide& S) { S.At = Next() < 0.5 ? 0.05 + 0.2 * Next() : 0.75 + 0.2 * Next(); };
		Wrong(Seat); Wrong(Rest); Wrong(Wheel);
		for (double& A : Off) A = (Next() < 0.5 ? -1 : 1) * (6 + 5 * Next());
	}
	// The same person drives on: only the place changes.
	void Again() { Is = Phase::Ride; Driven = true; Door = 0; Menu = false; }

	void Step(const Input& In, double Dt)
	{
		Hints.clear(); Noises.clear();
		T += Dt;
		if (OnFoot()) Foot(In, Dt); else Sit(In);
		Doors(In, Dt);
		if (Menu) Choose(In, Dt);
		Was = In.Act;
	}
	// The menu: open or shut, up and down, and its button.
	void Toggle(bool Still) { Menu = !Menu && !OnFoot() && Still; if (Menu && Is == Phase::Leave) Chosen = Item::Seat; }
	void Move(int By) { if (Menu) Chosen = (Item)(((int)Chosen + By + (int)Item::Count) % (int)Item::Count); }
	void SetLock(bool On) { if (On == Locked || Door > Ajar) return; Locked = On; LockT = T; Noises.push_back(Noise::Lock); }
	// Pulled shut in one go, from the menu.
	void Slam() { if (Door > Ajar && !OnFoot()) Pull = true; }
	// The eyes go to the mirror that is being set.
	See Wants() const { return !Menu ? See::Ahead : Chosen == Item::Room ? See::Room : Chosen == Item::Left ? See::LeftMirror : Chosen == Item::Right ? See::RightMirror : See::Ahead; }

	// What the button does here, with the buttons as in Buttons.h; nullptr: nothing.
	const char* Prompt(const Input& In) const
	{
		if (Is == Phase::Walk) return !AtDoor() ? nullptr : Door >= Wide ? "按 {door} 上车" : Locked ? "按 {lock} 开锁" : "按住 {door} 开门";
		if (Is == Phase::Away) return Door > Ajar ? (AtDoor() ? "按住 {door} 关门" : "回到车门旁边关门") : Locked ? (Free && AtDoor() ? "按 {lock} 开锁" : nullptr) : Free && AtDoor() ? "按 {lock} 锁门，按住 {door} 再开门" : "按 {lock} 锁门";
		if (In.Kmh > 0.3) return nullptr;
		if (Is == Phase::Enter) return Door > Ajar ? "按住 {door} 关门" : nullptr;
		if (Door > Ajar && Is == Phase::Leave) return Door < Wide ? "按住 {door} 继续开门" : In.Belt ? "先解开安全带（{belt}）" : "按 {door} 下车";
		return nullptr;
	}

private:
	bool Was = false, Driven = false, Pull = false;
	double Gaze[4] = {}, RearT = -99, LockT = -99, ShutT = -99, MoveOdo = -1;
	double HeldT = 0, StopT = -1;               // how long the button is down; since when the door stands at the stop
	int Way = 0;                                // of the door: 1 opens, -1 shuts
	bool Paused = false, Through = false, Asked = false;      // stopped at ten centimetres and looked back; that place was passed without it; the look before opening was judged
	bool Started = false; double StartT = 0; bool DialsSeen = false, FootDone = false;

	void Tell(const char* Key, double Value = 0) { Hints.push_back({Key, Value}); }
	double Away() const { const double A = std::max(0.0, std::abs(X) - Hull.Long / 2), B = std::max(0.0, std::abs(Y) - Hull.Wide / 2); return std::hypot(A, B); }
	bool SeesRear() const { return T - RearT < 0.4; }

	void Foot(const Input& In, double Dt)
	{
		Yaw = Wrap((Yaw + In.TurnX) / 57.29577951308232) * 57.29577951308232;
		Pitch = Clamp(Pitch + In.TurnY, -80, 45);
		const double A = -Yaw / 57.29577951308232, L = std::max(1.0, std::hypot(In.Ahead, In.Side)), V = 1.6 * Dt / L;
		const double Bx = X, By = Y;
		X += (In.Ahead * std::cos(A) + In.Side * std::sin(A)) * V; Y += (In.Ahead * std::sin(A) - In.Side * std::cos(A)) * V;
		const double Hx = Hull.Long / 2 + 0.32, Hy = Hull.Wide / 2 + 0.32;    // not through the car
		if (std::abs(X) < Hx && std::abs(Y) < Hy) { if (std::abs(By) >= Hy) Y = By > 0 ? Hy : -Hy; else if (std::abs(Bx) >= Hx) X = Bx > 0 ? Hx : -Hx; else Y = Y > 0 ? Hy : -Hy; }
		if (Away() > 7) { X = Bx; Y = By; }
		// where do the eyes rest?
		const double C = Pitch / 57.29577951308232, Dx = std::cos(A) * std::cos(C), Dy = std::sin(A) * std::cos(C), Dz = std::sin(C);
		if (std::abs(std::abs(Yaw) - 180) < 50 && Pitch > -35 && Y < -Hull.Wide / 2 + 0.2 && X > -Hull.Long / 2) RearT = T;
		if (Is != Phase::Walk) return;
		for (int I = 0; I < 4; ++I)
		{
			const double Lx = Hull.Long / 2, Ly = Hull.Wide / 2;
			const bool Beside = I == 0 ? X > Lx && std::abs(Y) < 1.7 : I == 2 ? X < -Lx && std::abs(Y) < 1.7 : (I == 1 ? Y : -Y) > Ly && std::abs(X) < Lx + 0.4;
			const double Px = I == 0 ? Lx : I == 2 ? -Lx : Clamp(X, -Lx, Lx), Py = I == 1 ? Ly : I == 3 ? -Ly : Clamp(Y, -Ly, Ly);      // the foot of the car on that side
			const double Qx = Px - X, Qy = Py - Y, Qz = 0.3 - Eye, Q = std::sqrt(Qx * Qx + Qy * Qy + Qz * Qz);
			const bool Sees = Beside && Away() < 2.6 && (Qx * Dx + Qy * Dy + Qz * Dz) / Q > 0.83;
			Gaze[I] = Sees ? Gaze[I] + Dt : 0;
			if (Gaze[I] > 0.3 && std::find(Round.begin(), Round.end(), I) == Round.end()) Round.push_back(I);
		}
	}

	void Sit(const Input& In)
	{
		if (In.Look == See::BackRight || (Is == Phase::Enter && In.Look == See::RightMirror)) RearT = T;
		if (MoveOdo < 0) MoveOdo = In.Odo;
		if (!Driven)
		{
			if (In.Runs && !Started) { Started = true; StartT = T; if (!In.Belt || !Fits() || !Aligned(0)) Tell("hint_engine_order"); }
			if (Started && In.Look == See::Dials && T - StartT < 6) DialsSeen = true;
			if (In.Odo - MoveOdo > 0.3)
			{
				Driven = true; Is = Phase::Ride;
				if (!DialsSeen) Tell("hint_lamps");
				if (!Locked) Tell("hint_lock");
				if (!Aligned()) Tell("hint_mirror_set");
			}
		}
		if (In.Kmh > 0.5 && Is == Phase::Leave && Door <= Ajar) Is = Phase::Ride;
		if (Menu && In.Kmh > 0.5) Menu = false;
	}

	void Doors(const Input& In, double Dt)
	{
		const bool Down = In.Act && !Was;
		if (Down) { HeldT = 0; Pull = false; }
		if (Down && Free && Is == Phase::Away && Door <= Ajar && AtDoor()) { Is = Phase::Walk; Asked = true; }
		// through the open door
		if (Down && Door >= Wide)
		{
			if (Is == Phase::Walk && AtDoor()) { Is = Phase::Enter; MoveOdo = -1; Paused = Through = false; Way = 0; Noises.push_back(Noise::Sit); return; }
			if (Is == Phase::Leave && !In.Belt)
			{
				if (Driven && (Seat.At < 0.9 || Rest.At < 0.7)) Tell("hint_out_ready");
				if (Driven && !Paused) Tell("hint_door_stop");
				Is = Driven ? Phase::Away : Phase::Walk;
				X = 0.1; Y = -Hull.Wide / 2 - 0.65; Yaw = 60; Pitch = -8; Menu = false;
				Paused = Through = false; Way = 0; Noises.push_back(Noise::Sit);
				return;
			}
		}
		if (Down)
		{
			const bool Near = !OnFoot() || AtDoor(), Still = In.Kmh < 0.3;
			Way = !Near || !Still ? 0 : Is == Phase::Walk ? 1 : Is == Phase::Enter || Is == Phase::Away ? (Door > Ajar ? -1 : Is == Phase::Enter ? 1 : 0) : 1;
			if (Way > 0 && Door <= Ajar && Locked) { Way = 0; Noises.push_back(Noise::Lock); return; }
			if (Way > 0 && Door <= Ajar)
			{
				if (Is == Phase::Walk && !Asked) { Asked = true; if (T - RearT > 3) Tell("hint_in_look"); Walked(); }
				if (!OnFoot()) Is = Phase::Leave;
				Paused = false;
			}
			if (Way < 0 && Door > Stop1) Paused = false;
		}
		const double Before = Door;
		if (Pull) Door = std::max(0.0, Door - 1.6 * Dt);
		else if (In.Act && Way && (HeldT += Dt) > 0.12)
		{
			const bool Slow = Door > 0.07 && Door < 0.13 && !Paused;          // near the stop it goes slowly, so that a thumb can meet it
			Door = Clamp(Door + Way * (Slow ? 0.075 : Way < 0 && Paused ? 0.9 : Door < Stop1 ? 0.28 : 0.75) * Dt, 0, Most);
		}
		if (Door > Ajar && Before <= Ajar) Noises.push_back(Noise::Latch);
		if (Door <= Ajar && Before > Ajar)
		{
			Door = 0; Pull = false; ShutT = T; Noises.push_back(Noise::Shut);
			if (!Paused && Is == Phase::Enter) Tell("hint_door_close");
			if (!Paused && Is == Phase::Away) Tell("hint_out_close");
			if (Is == Phase::Leave) Is = Driven ? Phase::Ride : Phase::Enter;
			Way = 0;
		}
		// stands at about ten centimetres, and the learner looks back
		const bool Stops = !In.Act && Door > Stop0 && Door < Stop1;
		if (!Stops) StopT = -1; else if (StopT < 0) StopT = T;
		if (Stops && T - StopT > 0.2 && SeesRear()) Paused = true;
	}
	void Walked()
	{
		const bool Right = Round.size() == 4 && Round[0] == 0 && Round[1] == 1 && Round[2] == 2 && Round[3] == 3;
		if (!Right) Tell("hint_walk", (double)Round.size());
	}

	void Choose(const Input& In, double Dt)
	{
		Slide* S = Chosen == Item::Seat ? &Seat : Chosen == Item::Back ? &Rest : Chosen == Item::Wheel ? &Wheel : nullptr;
		if (S && std::abs(In.MenuX) > 0.1) { S->At = Clamp(S->At + In.MenuX * 0.45 * Dt, 0, 1); if (std::fmod(S->At + 1, 0.06) < 0.01) Noises.push_back(Noise::Slide); }
		const int M = (int)Chosen - (int)Item::Room;
		if (M >= 0 && M < 3 && In.Lift && In.Look == Wants()) Off[M] -= Clamp(Off[M], -7 * Dt, 7 * Dt);      // the hand on the mirror, the eyes in it
	}

public:
	// The engine is still running, and the foot has left the brake: at the goal.
	void AtGoal(const Input& In) { if (!FootDone && In.Runs && In.Kmh < 0.1 && In.Brake < 0.01) { FootDone = true; Hints.push_back({"hint_foot", 0}); } if (!In.Runs) FootDone = true; }
	// Away for good.
	void Over() { if (!Locked) Hints.push_back({"hint_out_lock", 0}); }
};
}
