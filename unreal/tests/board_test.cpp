// g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -o board_test board_test.cpp && ./board_test
// Once round the car, in, everything set, and out again at the end: without a mistake, and with each one that gets a line of advice.
#include <functional>
#include <map>
#include <set>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Boarding.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

struct Someone                                  // does what the test tells them, and notes what they are told
{
	Boarding B; Boarding::Input In;
	double Dt = 1 / 50.;
	std::multiset<std::string> Told;
	static inline std::set<std::string> All;    // by anyone
	int Shut = 0;

	explicit Someone(unsigned Seed = 7) { B.Hull = Hull; B.Begin(Seed); In.Belt = In.Runs = false; }
	void Wait(double Seconds) { for (double S = 0; S < Seconds; S += Dt) { B.Step(In, Dt); for (const Boarding::Hint& H : B.Hints) { Told.insert(H.Key); All.insert(H.Key); } for (Boarding::Noise N : B.Noises) Shut += N == Boarding::Noise::Shut; } }
	void Head(double Yaw, double Pitch)         // on foot, not faster than a neck
	{
		for (int I = 0; I < 200; ++I)
		{
			const double A = Wrap((Yaw - B.Yaw) / 57.29577951308232) * 57.29577951308232, C = Pitch - B.Pitch;
			if (std::abs(A) < 0.5 && std::abs(C) < 0.5) break;
			In.TurnX = Clamp(A, -260 * Dt, 260 * Dt); In.TurnY = Clamp(C, -260 * Dt, 260 * Dt); Wait(Dt * 0.5);
		}
		In.TurnX = In.TurnY = 0;
	}
	bool Go(double X, double Y)                 // walks there, straight
	{
		for (int I = 0; I < 1500; ++I)
		{
			const double Dx = X - B.X, Dy = Y - B.Y, Far = std::hypot(Dx, Dy);
			if (Far < 0.05) { In.Ahead = In.Side = 0; return true; }
			const double A = -B.Yaw / 57.29577951308232, K = std::min(1.0, Far * 4);      // the head may look elsewhere
			In.Ahead = (Dx * std::cos(A) + Dy * std::sin(A)) / Far * K; In.Side = (Dx * std::sin(A) - Dy * std::cos(A)) / Far * K;
			Wait(Dt * 0.5);
		}
		In.Ahead = In.Side = 0;
		return false;
	}
	void Look(See S, double Seconds = 0.4) { In.Look = S; Wait(Seconds); In.Look = See::Ahead; }
	bool Hold(const std::function<bool()>& Until) { In.Act = true; for (int I = 0; I < 400 && !Until(); ++I) Wait(Dt * 0.5); const bool Did = Until(); In.Act = false; Wait(Dt * 0.5); return Did; }
	void Tap() { In.Act = true; Wait(0.06); In.Act = false; Wait(0.06); }
	bool Set(Boarding::Item What, double To = 0.5)
	{
		if (!B.Menu) B.Toggle(true);
		while (B.Chosen != What) B.Move(1);
		Boarding::Slide* S = What == Boarding::Item::Seat ? &B.Seat : What == Boarding::Item::Back ? &B.Rest : What == Boarding::Item::Wheel ? &B.Wheel : nullptr;
		if (S) for (int I = 0; I < 400 && std::abs(S->At - To) > 0.02; ++I) { In.MenuX = S->At < To ? 0.6 : -0.6; Wait(Dt * 0.5); }
		else { In.Lift = true; In.Look = B.Wants(); Wait(2.5); In.Lift = false; In.Look = See::Ahead; }
		In.MenuX = 0; B.Toggle(true);
		return S ? S->Fits() : true;
	}

	// the whole way in, less what is left out
	void Round(const std::vector<int>& Sides = {0, 1, 2, 3})
	{
		const double Hx = Hull.Long / 2 + 1, Hy = Hull.Wide / 2 + 1;
		const double Px[4] = {Hx, 0, -Hx, 0}, Py[4] = {0, Hy, 0, -Hy}, Face[4] = {180, 90, 0, -90};      // where to stand, and which way the car is
		const double Cx[4] = {Hx, -Hx, -Hx, Hx}, Cy[4] = {Hy, Hy, -Hy, -Hy};                          // the corner after each side
		for (int I = 0; I < 4; ++I)
		{
			Head(0, 20);                        // eyes up while walking: nothing counts by chance
			if (I) Go(Cx[I - 1], Cy[I - 1]);
			Go(Px[I], Py[I]);
			for (int S : Sides) if (S == I) { Head(Face[I], -45); Wait(0.5); }
		}
		Head(0, 20);
		Go(0.1, -Hull.Wide / 2 - 0.7);
	}
	void GetIn(bool Look0 = true, bool Stop = true, bool Lock = true)
	{
		if (Look0) { Head(170, -5); Wait(0.3); }
		Head(75, -20); if (!Look0) Wait(3.2);
		Hold([this] { return B.Door >= Boarding::Wide + 0.02; });
		Tap();
		if (Stop) { Hold([this] { return B.Door < 0.11; }); Look(See::BackRight); }
		Hold([this] { return B.Door <= 0; });
		if (Lock) B.SetLock(true);
	}
	void Sets(bool Mirrors = true) { for (auto I : {Boarding::Item::Seat, Boarding::Item::Back, Boarding::Item::Wheel}) Set(I); Set(Boarding::Item::Room); if (Mirrors) for (auto I : {Boarding::Item::Left, Boarding::Item::Right}) Set(I); }
	void Start(bool Belt = true, bool Dials = true) { In.Belt = Belt; In.Brake = 0.5; Wait(0.2); In.Runs = true; Wait(0.3); if (Dials) Look(See::Dials); In.Belt = true; }
	void Drive() { In.Brake = 0; In.Kmh = 20; for (int I = 0; I < 200; ++I) { In.Odo += 5.6 * Dt; Wait(Dt * 0.5); } In.Kmh = 0; In.Brake = 0.5; Wait(0.5); }
	void AtGoal(bool Foot = true) { if (!Foot) In.Brake = 0; Wait(0.1); B.AtGoal(In); for (const Boarding::Hint& H : B.Hints) if (std::string(H.Key) == "hint_foot") { Told.insert(H.Key); All.insert(H.Key); } In.Runs = false; In.Brake = 0; Wait(0.1); }
	void GetOut(bool Ready = true, bool Stop = true, bool StopShut = true, bool Lock = true)
	{
		if (Ready) { Set(Boarding::Item::Seat, 0.97); Set(Boarding::Item::Back, 0.9); }
		In.Belt = false; B.SetLock(false);
		Look(See::RightMirror); Look(See::BackRight); Wait(1);
		if (Stop) { Hold([this] { return B.Door > 0.09; }); Look(See::BackRight); }
		Hold([this] { return B.Door >= Boarding::Wide + 0.02; });
		Tap();
		if (StopShut) { Hold([this] { return B.Door < 0.11; }); Head(170, -5); Wait(0.3); }
		Hold([this] { return B.Door <= 0; });
		if (Lock) B.SetLock(true);
		for (int I = 0; I < 800 && !B.IsGone(); ++I) Wait(Dt * 0.5);
		B.Over(); for (const Boarding::Hint& H : B.Hints) if (std::string(H.Key) == "hint_out_lock") { Told.insert(H.Key); All.insert(H.Key); }
	}
	std::string List() const { std::string S; for (const std::string& K : Told) S += (S.empty() ? "" : " ") + K; return S.empty() ? "nothing" : S; }
};

int main()
{
	std::string Error;
	Rules Book;
	if (!Load(Error) || !Book.Read(PointsText, Error)) { std::printf("FAIL %s\n", Error.c_str()); return 1; }

	for (double Dt : {1 / 30., 1 / 50., 1 / 144.})
	{
		Someone A; A.Dt = Dt;
		A.Round();
		CHECK((A.B.Round == std::vector<int>{0, 1, 2, 3}), "%.0f a second: once round the car, every side looked at (%d)", 1 / Dt, (int)A.B.Round.size());
		CHECK(!A.B.Fits() && !A.B.Aligned() && A.B.OnFoot(), "somebody else has driven the car last");
		A.GetIn();
		CHECK(A.B.Is == Boarding::Phase::Enter && A.B.Door <= 0 && A.B.Locked, "in the seat, the door shut and locked (door %.2f)", A.B.Door);
		A.Sets();
		CHECK(A.B.Fits() && A.B.Aligned(), "seat, backrest, steering wheel and mirrors are set");
		A.Start(); A.Drive();
		CHECK(A.B.Is == Boarding::Phase::Ride && A.Told.empty(), "driving, and there was nothing to say (%s)", A.List().c_str());
		A.AtGoal(); A.GetOut();
		CHECK(A.B.Is == Boarding::Phase::Away && A.B.IsGone() && A.B.Locked && A.Told.empty(), "out, the door locked: %s", A.List().c_str());
		CHECK(A.Shut == 2, "the door fell shut twice (%d)", A.Shut);
	}

	// each piece of advice: once when it is due, and nothing else
	const std::map<std::string, std::function<void(Someone&)>> One = {
		{"hint_walk", [](Someone& A) { A.Round({0, 1, 2}); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_in_look", [](Someone& A) { A.Round(); A.GetIn(false); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_door_close", [](Someone& A) { A.Round(); A.GetIn(true, false); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_lock", [](Someone& A) { A.Round(); A.GetIn(true, true, false); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_mirror_set", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(false); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_engine_order", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(false); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_lamps", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(true, false); A.Drive(); A.AtGoal(); A.GetOut(); }},
		{"hint_foot", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(false); A.GetOut(); }},
		{"hint_out_ready", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(false); }},
		{"hint_door_stop", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(true, false); }},
		{"hint_out_close", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(true, true, false); }},
		{"hint_out_lock", [](Someone& A) { A.Round(); A.GetIn(); A.Sets(); A.Start(); A.Drive(); A.AtGoal(); A.GetOut(true, true, true, false); }},
	};
	for (const auto& [Key, Do] : One)
	{
		Someone A(11); Do(A);
		const Rule* R = Book.Find(Key);
		CHECK(R && R->Is == Rule::Kind::Hint && !R->Zh.empty(), "%s is on the list of points as advice", Key.c_str());
		CHECK(A.List() == Key && A.B.IsGone(), "%s: told %s", Key.c_str(), A.List().c_str());
	}
	{ Someone A; A.Round({1, 0, 2, 3}); A.B.Round = {1, 0, 2, 3}; A.GetIn(); CHECK(A.List() == "hint_walk", "the wrong way round: %s", A.List().c_str()); }

	// things that must not be possible
	{
		Someone A; A.Go(0, 0);
		CHECK(std::abs(A.B.X) > Hull.Long / 2 || std::abs(A.B.Y) > Hull.Wide / 2, "nobody walks through the car (%.2f %.2f)", A.B.X, A.B.Y);
		A.Head(0, 0); A.In.Ahead = 1; A.Wait(20); A.In.Ahead = 0;
		CHECK(std::hypot(A.B.X, A.B.Y) < 11, "or away from it (%.1f m)", std::hypot(A.B.X, A.B.Y));
		A.Tap(); CHECK(A.B.Door <= 0 && A.B.Is == Boarding::Phase::Walk, "no door out of reach");
	}
	{
		Someone A; A.Round(); A.Hold([&A] { return A.B.Door > 0.3; });
		A.Tap(); CHECK(A.B.Is == Boarding::Phase::Walk, "not through a gap of %.2f m", A.B.Door);
	}
	{
		Someone A; A.Round(); A.GetIn(); A.In.Belt = true;
		A.Hold([&A] { return A.B.Door > 0.1; }); CHECK(A.B.Door <= 0, "a locked door stays shut");
		A.B.SetLock(false); A.Hold([&A] { return A.B.Door >= Boarding::Wide + 0.02; }); A.Tap();
		CHECK(A.B.Is == Boarding::Phase::Leave, "nobody gets out with the belt on");
		A.In.Belt = false; A.Tap(); CHECK(A.B.Is == Boarding::Phase::Walk && A.B.OnFoot(), "before the drive one may get out again");
	}
	{
		Someone A; A.Round(); A.GetIn(); A.In.Kmh = 20; A.B.SetLock(false);
		A.Hold([&A] { return A.B.Door > 0.1; }); CHECK(A.B.Door <= 0, "the door does not open while driving");
		A.B.Toggle(false); CHECK(!A.B.Menu, "nor the menu");
	}
	{
		Someone A; A.Round(); A.Head(75, -20); A.Hold([&A] { return A.B.Door >= Boarding::Wide + 0.02; }); A.Tap();
		A.Hold([&A] { return A.B.Door < 0.04; });
		CHECK(A.B.Door > Boarding::Ajar && A.B.Door < 0.05, "a door let go too early stays ajar (%.3f m)", A.B.Door);
		A.B.Slam(); A.Wait(0.5); CHECK(A.B.Door <= 0, "and is pulled shut from the menu");
	}
	{
		std::set<int> Seen;
		for (unsigned S = 1; S < 40; ++S) { Boarding B; B.Hull = Hull; B.Begin(S); if (B.Fits() || B.Aligned() || B.Seat.Fits() || B.Rest.Fits() || B.Wheel.Fits()) Seen.insert((int)S); }
		CHECK(Seen.empty(), "whoever was in the car before, everything has to be set");
		Boarding B; B.Hull = Hull; B.Begin(3); B.Ready();
		CHECK(B.Fits() && B.Aligned() && B.Is == Boarding::Phase::Ride && B.Hull.Long == Hull.Long, "in practice everything is set already");
	}
	{
		std::string Left;
		for (const std::string& K : OnlyOnBoard()) if (!Someone::All.count(K)) Left += " " + K;
		CHECK(Left.empty(), "every advice about getting in and out was given once%s", Left.empty() ? "" : (", but not:" + Left).c_str());
	}
	std::printf(Bad ? "%d FAILED\n" : "all passed\n", Bad);
	return Bad ? 1 : 0;
}
