// g++ -std=c++20 -O2 -Wall -Wextra -o sim_test sim_test.cpp && ./sim_test
#include <cstdio>
#include <vector>
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/DualSense.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Meter.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Synth.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Wave.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Traffic.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Vehicle.h"
using namespace sim;

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static double Drive(Car& C, CarInput In, double Seconds, double Dt = 1 / 60.) { double T = 0; for (; T < Seconds; T += Dt) C.Step(In, Dt); return T; }

static void Cars()
{
	{ Car C; CarInput I; I.Throttle = 1; double T = 0; while (C.Kmh() < 100 && T < 60) { C.Step(I, 1 / 60.); T += 1 / 60.; } CHECK(T > 11 && T < 18, "0-100 km/h in %.1f s", T);
	  I = {}; I.Brake = 1; const double X = C.X; double Q = 0; while (C.U > 0.01 && Q < 20) { C.Step(I, 1 / 60.); Q += 1 / 60.; } CHECK(C.X - X > 38 && C.X - X < 50, "stops from 100 km/h in %.1f m", C.X - X); CHECK(std::abs(C.V) < 0.05 && std::abs(C.Yaw) < 1e-6, "straight while braking"); }
	{ Car C; C.G = Gear::D; CarInput I; Drive(C, I, 12); CHECK(C.Kmh() > 3 && C.Kmh() < 8, "creeps at %.1f km/h", C.Kmh()); I.Brake = 0.25; Drive(C, I, 1.0); CHECK(std::abs(C.U) < 1e-3, "a light brake holds it"); }
	{ Car C; C.G = Gear::D; CarInput I; I.Steer = 1; I.Throttle = 0.12; double Mn = 1e9, Mx = -1e9; for (int K = 0; K < 60 * 40; ++K) { I.Throttle = C.U < 1.3 ? 0.12 : 0; C.Step(I, 1 / 60.); if (K > 600) { Mn = std::min(Mn, C.Y); Mx = std::max(Mx, C.Y); } }
	  CHECK((Mx - Mn) / 2 > 3.4 && (Mx - Mn) / 2 < 5.6, "full lock radius %.1f m at the middle of the car", (Mx - Mn) / 2); }
	{ Car C; C.G = Gear::D; C.U = 11; CarInput I; I.Steer = 1; I.Keys = true; I.Throttle = 0.25; double A = 0; for (int K = 0; K < 240; ++K) { C.Step(I, 1 / 60.); A = std::max(A, std::abs(C.Ay)); } CHECK(A > 3 && A < 7, "keyboard bend at 40 km/h pulls %.1f m/s2", A); CHECK(C.Yaw > 0.8, "and turns left"); CHECK(C.Roll > 0.01 && C.Roll < 0.1, "body rolls %.3f rad", C.Roll); }
	{ Car C; C.G = Gear::D; C.U = 20; C.Grip = 0.68; CarInput I; I.Steer = 0.35; for (int K = 0; K < 300; ++K) C.Step(I, 1 / 60.); CHECK(std::abs(C.V) < 6 && std::abs(C.R) < 1.2, "wet slide stays bounded (v %.2f r %.2f)", C.V, C.R); }
	{ const auto Way = [](double Grip, double Foot) { Car C; C.G = Gear::D; C.U = 30 / 3.6; C.Grip = Grip; CarInput I; I.Brake = Foot; for (int K = 0; K < 1200 && C.U > 0.01; ++K) C.Step(I, 1 / 60.); return C.X; };
	  CHECK(std::abs(Way(0.7, 0.3) - Way(1, 0.3)) < 0.01, "a gentle brake is the same in the wet (%.1f m from 30 km/h)", Way(0.7, 0.3)); CHECK(Way(0.7, 1) > Way(1, 1) * 1.3, "a full one is not: %.1f and %.1f m", Way(1, 1), Way(0.7, 1)); }
	{ Car C; CarInput I; I.Throttle = 0.5; Drive(C, I, 2); I = {}; I.Brake = 1; Drive(C, I, 4); CHECK(C.G == Gear::R && C.U < -1, "brake at rest reverses (%.1f km/h)", C.Kmh()); I = {}; I.Throttle = 1; Drive(C, I, 5); CHECK(C.G == Gear::D && C.U > 1, "throttle goes forward again"); }
	{ Car A, B; CarInput I; I.Throttle = 0.7; I.Steer = 0.08; Drive(A, I, 6, 1 / 30.); Drive(B, I, 6, 1 / 144.); CHECK(std::hypot(A.X - B.X, A.Y - B.Y) < 1.5, "30 and 144 fps agree within %.2f m", std::hypot(A.X - B.X, A.Y - B.Y)); }
	{ Car C; C.U = 10; const double L = C.Hit(-1, 0); CHECK(std::abs(L - 10) < 1e-9 && C.U <= 0 && C.U > -2, "wall takes %.1f m/s", L); }
}

static void Fares()
{
	Meter M; M.Set(Flag::Hired);
	for (int I = 0; I < 1000; ++I) M.Run(1, 0.1, 36, 12);
	CHECK(M.Fare() == 500, "500 yen up to 1000 m");
	M.Run(1, 0.1, 36, 12); CHECK(M.Fare() == 600, "600 yen after 1001 m");
	for (int I = 0; I < 232; ++I) M.Run(1, 0.1, 36, 12);
	CHECK(M.Fare() == 700, "700 yen after 1233 m");
	Meter Q; Q.Set(Flag::Hired); for (int I = 0; I < 1000 * 10 + 85 * 10; ++I) I < 10000 ? Q.Run(0.1, 0.01, 36, 12) : Q.Run(0, 0.1, 0, 12);
	CHECK(Q.Fare() == 600, "waiting 85 s counts as one step (%d)", Q.Fare());
	Meter C; C.T.BaseM = 1060; C.T.AddM = 221; C.T.SlowS = 80; C.Set(Flag::Hired);
	for (int I = 0; I < 1060; ++I) C.Run(1, 0.1, 36, 12);
	CHECK(C.Fare() == 500, "Chiba: 500 yen up to 1060 m"); C.Run(1, 0.1, 36, 12); CHECK(C.Fare() == 600, "Chiba: 600 yen after 1061 m");
	Meter N; N.Set(Flag::Hired); for (int I = 0; I < 1000; ++I) N.Run(1, 0.1, 36, 23); CHECK(N.Fare() == 600 && N.Night, "night rate: %d yen at 1000 m", N.Fare());
	N.Set(Flag::Pay); N.Run(500, 1, 40, 23); CHECK(N.Fare() == 600, "stops counting at the end of the ride"); N.Set(Flag::Vacant); N.Set(Flag::Hired); CHECK(N.Fare() == 500, "resets for the next guest");
}

static void Flow()
{
	Signals S; S.Cycle = {{"A", 38}, {"Ay", 3}, {"r", 3}, {"B", 30}, {"By", 3}, {"r", 3}};
	bool Both = false, Walk = false; for (int I = 0; I < 800; ++I) { S.Step(0.1); Both |= S.Car("A") != Lamp::Red && S.Car("B") != Lamp::Red; Walk |= S.Walk("A") != 0 && S.Car("B") != Lamp::Red; }
	CHECK(!Both && !Walk, "crossing directions never share a green"); CHECK(S.Car("Cx") == S.Car("B") && S.Car("D") == S.Car("A"), "side streets follow");
	Traffic T;
	auto Add = [&](double Y, double D, std::vector<Stop> St) { Lane L; L.X0 = -330 * D; L.X1 = 330 * D; L.Y0 = L.Y1 = Y * D; L.Stops = St; T.Lanes.push_back(L); };
	Add(5.55, 1, {{306.1, "A"}, {441.4, "C"}}); Add(1.95, 1, {{306.1, "A"}, {441.4, "C"}}); Add(5.55, -1, {{304.7, "A"}}); Add(1.95, -1, {{304.7, "A"}});
	for (int I = 0; I < 24; ++I) { Npc C; C.Lane = I % 4; C.S = 20 + (I / 4) * 45; C.V = 8; C.Temper = 0.9 + 0.2 * T.Rand(); C.Model = I; if (I % 6 == 5) C.Front = C.Rear = 5.3; T.Cars.push_back(C); }
	int Crash = 0, Ran = 0, Loops = 0; double Fast = 0, Moved = 0, Worst = 0;
	std::vector<Blocker> B(1); B[0] = {0, 5.4, 0, 0, 0, 2.2, 2.2, 0.85};
	for (int K = 0; K < 60 * 600; ++K)
	{
		const double Tm = K / 60.;
		B[0].X = Tm < 200 ? 40 : 1e5;                                  // the player blocks a lane for a while
		S.Step(1 / 60.);
		std::vector<double> Old; for (Npc& C : T.Cars) Old.push_back(C.S + C.Front);
		T.Step(1 / 60., S, B);
		for (size_t I = 0; I < T.Cars.size(); ++I)
		{
			Npc& C = T.Cars[I]; Fast = std::max(Fast, C.V); Moved += C.V / 60; Loops += C.Teleported; Worst = std::min(Worst, C.A);
			if (!C.Teleported) for (Stop& P : T.Lanes[C.Lane].Stops) if (Old[I] < P.S && C.S + C.Front >= P.S && S.Car(P.Phase) == Lamp::Red) ++Ran;
			for (size_t J = I + 1; J < T.Cars.size(); ++J) { Npc& O = T.Cars[J]; if (O.Lane == C.Lane && std::min(C.S + C.Front, O.S + O.Front) > std::max(C.S - C.Rear, O.S - O.Rear) + 0.01) ++Crash; }
			if (Tm < 200 && T.Lanes[C.Lane].Y0 == 5.55) { const double X = T.Lanes[C.Lane].X0 + C.S; if (std::abs(X - 40) < C.Front + 2.2 - 0.01) ++Crash; }
		}
	}
	CHECK(Crash == 0, "no overlaps in 10 minutes (%d)", Crash); CHECK(Ran == 0, "nobody runs a red light (%d)", Ran); CHECK(Loops > 60, "cars circulate (%d laps)", Loops);
	CHECK(Fast < 13, "top speed %.0f km/h", Fast * 3.6); CHECK(Moved / 24 / 600 > 2.5, "mean speed %.0f km/h", Moved / 24 / 600 * 3.6); CHECK(Worst > -7.6, "hardest braking %.1f m/s2", Worst);
}

// A lane with bends (a loop round a station square) and crossings that switch one after the other.
static void Bends()
{
	Signals S; S.Cycle = {{"A", 45}, {"Ay", 3}, {"r", 3}, {"B", 28}, {"By", 3}, {"r", 3}}; S.Offset = {0, 60};
	CHECK(S.Length() == 85 && S.Car("A0") == Lamp::Green && S.Car("A1") == Lamp::Red && S.Car("B1") == Lamp::Green, "crossings keep their own time");
	bool Both = false; for (int I = 0; I < 900; ++I) { S.Step(0.1); for (const char* P : {"0", "1"}) Both |= S.Car(std::string("A") + P) != Lamp::Red && S.Car(std::string("B") + P) != Lamp::Red; }
	CHECK(!Both, "and never give both directions green");
	Lane L; L.X0 = 0; L.Y0 = 200; L.X1 = 24; L.Y1 = 200; L.Limit = 30 / 3.6;
	for (int K = 0; K <= 12; ++K) { const double A = 3.14159265 * (1 + K / 12.); L.Via.push_back({12 + 12 * std::cos(A), 12 * std::sin(A)}); }
	CHECK(std::abs(L.Length() - (400 + 3.14159265 * 12)) < 0.5, "loop is %.1f m long", L.Length());
	double X, Y, Q, D, Jump = 0, Off = 0, Old = L.Yaw(0);
	for (double V = 0.5; V < L.Length(); V += 0.5) { const double A = L.Yaw(V); Jump = std::max(Jump, std::abs(std::remainder(A - Old, 6.28318530717959))); Old = A; L.At(V, X, Y); L.Local(X, Y, Q, D); Off = std::max(Off, std::abs(Q - V) + std::abs(D)); }
	CHECK(Jump < 0.06 && Off < 1e-6, "heading turns smoothly (%.3f rad per half metre), there and back within %.1e m", Jump, Off);
	L.Local(5, 100, Q, D); CHECK(std::abs(Q - 100) < 1e-9 && std::abs(D - 5) < 1e-9, "left of a lane that runs down the page is +x");
	Traffic T; T.Lanes = {L}; Npc N; N.S = 20; N.V = 8; T.Cars = {N}; double Bend = 0, Fast = 0;
	for (int K = 0; K < 60 * 40; ++K) { T.Step(1 / 60., S, {}); if (T.Cars[0].Teleported) break; const Npc& C = T.Cars[0]; (C.S > 203 && C.S < 234 ? Bend : Fast) = std::max(C.S > 203 && C.S < 234 ? Bend : Fast, C.V); }
	CHECK(Bend < 5.8 && Fast > 7.5, "takes the bend at %.0f km/h, the straight at %.0f", Bend * 3.6, Fast * 3.6);
	Car C; C.X = 0.5; C.Y = 190; C.Yaw = -1.5707963; C.G = Gear::D; T.Cars.clear(); Off = 0; double Tm = 0;
	for (; Tm < 120 && !(C.X > 20 && C.Y > 150); Tm += 1 / 60.) { CarInput I; T.Pilot({C.X, C.Y, C.Yaw, C.U, 0, 2.2, 2.2, 0.85}, C.U, S, I.Throttle, I.Brake, I.Steer); C.Step(I, 1 / 60.); L.Local(C.X, C.Y, Q, D); Off = std::max(Off, std::abs(D)); }
	CHECK(Tm < 100 && Off < 1.1, "autopilot follows it round in %.0f s, %.2f m off at most", Tm, Off);
}

static void Autopilot()
{
	Signals S; S.Cycle = {{"A", 38}, {"Ay", 3}, {"r", 3}, {"B", 30}, {"By", 3}, {"r", 3}};
	Traffic T; Lane L; L.X0 = -330; L.X1 = 330; L.Y0 = L.Y1 = 5.55; L.Stops = {{306.1, "A"}}; T.Lanes = {L};
	Npc N; N.S = 200; N.V = 5; N.Temper = 0.7; T.Cars = {N};
	Car C; C.X = -300; C.Y = 4.2; C.G = Gear::D; double Off = 0, Gap = 1e9; bool Red = false; double T0 = 0;
	S.T = 45;
	while (C.X < 60 && T0 < 200)
	{
		CarInput I; const Blocker Me{C.X, C.Y, C.Yaw, C.U, 0, 2.2, 2.2, 0.85};
		T.Pilot(Me, C.U, S, I.Throttle, I.Brake, I.Steer);
		const double Old = C.X; C.Step(I, 1 / 60.); S.Step(1 / 60.); T.Step(1 / 60., S, {Me}); T0 += 1 / 60.;
		if (C.X > -270) Off = std::max(Off, std::abs(C.Y - 5.55));
		if (T.Cars[0].S > C.X + 330) Gap = std::min(Gap, T.Cars[0].S - 2.2 - (C.X + 332.2));
		Red |= Old + 2.2 < -23.9 && C.X + 2.2 >= -23.9 && S.Car("A") == Lamp::Red;
	}
	CHECK(C.X >= 60 && Off < 0.3 && Gap > 1 && !Red, "autopilot drives the block in %.0f s, %.2f m off the lane, closest %.1f m", T0, Off, Gap);
}

static void Pads()
{
	uint8_t D[78] = {}; D[0] = 1; D[1] = 255; D[2] = 0; D[3] = D[4] = 128; D[5] = 255; D[6] = 51; D[8] = 0x20 | 2; D[9] = 2; D[10] = 1;
	Pad P; CHECK(Parse(D, 64, P) && P.Lx > 0.99f && P.Ly > 0.99f && P.Rx == 0 && P.L2 == 1 && std::abs(P.R2 - 0.2f) < 1e-3 && P.Cross && !P.Circle && P.Right && !P.Up && P.R1 && P.Ps, "USB report");
	uint8_t E[78] = {}; E[0] = 0x31; for (int I = 1; I < 64; ++I) E[I + 1] = D[I];
	Pad Q; CHECK(Parse(E, 78, Q) && Q.Lx == P.Lx && Q.R2 == P.R2 && Q.Cross && Q.Right, "Bluetooth report");
	uint8_t O[78]; const int N = Compose(O, true, 3, 0.5f, 0.2f, 0, 40, 90, 0.5f);
	const uint8_t Seed = 0xA2; uint32_t C = ~Crc32(Crc32(~0u, &Seed, 1), O, 74); CHECK(N == 78 && O[74] == (C & 255) && O[77] == C >> 24, "Bluetooth checksum");
	CHECK(~Crc32(~0u, (const uint8_t*)"123456789", 9) == 0xCBF43926u, "CRC-32 reference value"); CHECK(Compose(O, false, 0, 0, 0, 0, 0, 0, 0) == 48, "USB output length");
}

static void Sound()
{
	{ const auto Level = [](double Rpm, int Knocks) { Synth Q; Q.Rpm = Rpm; Q.Knocks = Knocks; double E = 0; for (int I = 0; I < 48000; ++I) { const double V = Q.Next(); if (I > 24000 || Knocks) E += V * V; } return std::sqrt(E / 48000); };
	  const double Off = Level(0, 0), Idle = Level(750, 0), Fast = Level(3000, 0), Click = Level(0, 5); CHECK(Off < Idle * 0.5 && Idle > 0.001 && Fast > 0.001 && Click > Off, "petrol engine: off %.4f, idle %.4f, fast %.4f, levers click %.4f", Off, Idle, Fast, Click); }
	{ const auto Level = [](double Bell, double Thud, int From, int To) { Synth Q; Q.Rpm = 0; Q.Bell = Bell; Q.Thud = Thud; double E = 0, Top = 0; for (int I = 0; I < To; ++I) { const double V = Q.Next(); Top = std::max(Top, std::abs(V)); if (I >= From) E += V * V; } return Top < 1 ? std::sqrt(E / (To - From)) : -1; };
	  const double None = Level(0, 0, 0, 48000), Far = Level(0.1, 0, 0, 96000), Near = Level(1, 0, 0, 96000), Hit = Level(0, 1, 0, 9600), Gone = Level(0, 1, 48000, 57600);
	  CHECK(None < 1e-6 && Far > 1e-4 && Near > Far * 4 && Hit > 0.02 && Gone < Hit * 0.01, "level crossing: %.4f far, %.4f near; a kerb %.4f, gone after a second", Far, Near, Hit); }
	{
		// half a second of silence, one of a tone, half a second of silence, at 16 kHz; in two channels the second one is silent
		const auto File = [](int Channels, bool Streamed) {
			std::vector<uint8_t> F; const auto Put = [&F](uint32_t V, int Bytes) { for (int I = 0; I < Bytes; ++I) F.push_back((uint8_t)(V >> 8 * I)); }; const auto Name = [&F](const char* N) { for (int I = 0; I < 4; ++I) F.push_back((uint8_t)N[I]); };
			const uint32_t Size = 32000u * 2 * (uint32_t)Channels;
			Name("RIFF"); Put(Streamed ? 0xFFFFFFFFu : 50 + Size, 4); Name("WAVE"); Name("LIST"); Put(5, 4); for (int I = 0; I < 6; ++I) F.push_back(0);      // a part of odd length is filled up
			Name("fmt "); Put(16, 4); Put(1, 2); Put((uint32_t)Channels, 2); Put(16000, 4); Put(32000u * (uint32_t)Channels, 4); Put(2u * (uint32_t)Channels, 2); Put(16, 2); Name("data"); Put(Streamed ? 0xFFFFFFFFu : Size, 4);
			for (int I = 0; I < 32000; ++I) for (int C = 0; C < Channels; ++C) Put((uint32_t)(uint16_t)(int16_t)(C == 0 && I >= 8000 && I < 24000 ? 16000 * std::sin(I * 0.3) : 0), 2);
			return F; };
		std::string Error; Wave One, Two, Cut, None; const std::vector<uint8_t> A = File(1, false), B = File(2, true); std::vector<uint8_t> C = A; C.resize(A.size() - 20001);
		const bool Read = One.Read(A.data(), A.size(), Error) && Two.Read(B.data(), B.size(), Error) && Cut.Read(C.data(), C.size(), Error) && !None.Read(A.data(), 11, Error) && !None.Read(A.data() + 4, A.size() - 4, Error);
		CHECK(Read && std::abs(One.Seconds() - 1.16) < 0.01 && std::abs(Two.Seconds() - 1.16) < 0.01 && Two.Data[4000] * 2 - One.Data[4000] < 1e-3, "wave files: %.2f s without the silence around it", One.Seconds());
		Speaker P; P.Rate = 48000; P.Add(std::make_shared<Wave>(One)); P.Add(std::make_shared<Wave>(One));
		double First = -1, Last = 0, Peak = 0; int Starts = 0; bool Was = false; double Still = 1;
		for (int I = 0; I < 48000 * 4; ++I) { const double V = std::abs(P.Next()), T = I / 48000.; Peak = std::max(Peak, V); Still = V > 0.02 ? 0 : Still + 1 / 48000.; if (V > 0.02 && !Was) { ++Starts; Was = true; if (First < 0) First = T; } if (Still > 0.1) Was = false; if (V > 0.02) Last = T; }
		CHECK(Starts == 2 && std::abs(Last - (1.16 * 2 + 0.25 - 0.08)) < 0.02 && Peak < 0.5 && P.Queue.empty(), "two sentences one after the other: %d, until %.2f s", Starts, Last);
		P.Add(std::make_shared<Wave>(One)); for (int I = 0; I < 20000; ++I) P.Next(); P.Stop(); CHECK(P.Next() == 0 && P.Queue.empty(), "and silence when it is told to stop");
	}
	Synth S; double Pk = 0, E0 = 0, E1 = 0;
	for (int I = 0; I < 48000; ++I) { const double V = S.Next(); Pk = std::max(Pk, std::abs(V)); if (I > 24000) E0 += V * V; }
	S.Speed = 14; S.Pull = 0.8; S.Rain = 1; S.Wet = 1; S.Blink = true; S.Beep = 0.1; for (int I = 0; I < 96000; ++I) { const double V = S.Next(); Pk = std::max(Pk, std::abs(V)); if (I > 72000) E1 += V * V; }
	CHECK(Pk < 1 && Pk > 0.05, "peak %.2f", Pk); CHECK(E1 > E0 * 20, "driving is louder than standing (%.4f, %.4f rms)", std::sqrt(E0 / 24000), std::sqrt(E1 / 24000));
}

int main() { Cars(); Fares(); Flow(); Bends(); Autopilot(); Pads(); Sound(); std::printf(Bad ? "%d checks failed\n" : "all checks passed\n", Bad); return Bad != 0; }
