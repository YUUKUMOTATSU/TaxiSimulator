// A learner who drives the whole test without a mistake, but once stops for three seconds in the middle of the way, somewhere on it: a hundred places on the four routes.
// Does the test go on to its end, and is nothing written down but what such a stop deserves?
#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Trips.h"

int main(int Argc, char** Argv)
{
	const double Every = Argc > 1 ? std::atof(Argv[1]) : 67;                  // metres from one place to the next
	static Places Map;
	static Roads Net;
	static Words Speech;
	static Rules Book;
	std::string Error;
	Json J;
	if (!Load(Error) || !Map.Read(CourseText, Yard_, Error) || !Book.Read(PointsText, Error) || !Speech.Read(Text("words.csv"), Error) || !Json::Parse(CourseText, J, Error)) { std::printf("FAIL cannot read: %s\n", Error.c_str()); return 1; }
	Net.Hills = Yard_.Ramps;
	Net.Read(J["judge"]["links"], Map, Error);
	std::vector<Tour> Ways(4);
	for (int I = 0; I < 4; ++I) if (!Ways[(size_t)I].Read(Text(("routes/route_" + std::to_string(I + 1) + ".json").c_str()), Map, Net, Speech, Error)) { std::printf("FAIL cannot read: %s\n", Error.c_str()); return 1; }

	struct Job { size_t Way; double At; bool Clean; };
	std::vector<Job> Jobs = {{2, 796, true}, {1, 802, true}, {0, 1121, true}, {3, 926, true}, {2, 920, true}};      // the lamp of a turn while it stands, and moving up at the red light
	for (size_t W = 0; W < 4; ++W) for (double A = 5 + 13 * (double)W; A < 1500; A += Every) Jobs.push_back({W, A, false});
	// a brake in a bend, one hard push from full speed, no hand brake on the hill, too far from the line, on a zebra or the rails, and not looking again before it turns or changes lanes
	static const std::set<std::string> Fair = {"bend_brake", "brake_once", "hint_hill_hand", "hint_hill_look", "line_far", "on_zebra", "rail_inside", "look_left", "look_change", "go_signal_early"};
	std::atomic<size_t> Next{0};
	std::mutex Lock;
	std::map<std::string, int> Found;
	int Stops = 0, Lost = 0, Bad = 0;
	std::vector<std::thread> Crew;
	for (unsigned T = 0; T < std::max(2u, std::thread::hardware_concurrency()); ++T) Crew.emplace_back([&]
	{
		for (size_t K; (K = Next++) < Jobs.size();)
		{
			const Job Q = Jobs[K];
			const Chauffeur Hand{Yard_, Map, Net, Ways[Q.Way], Hull.Wide};
			Lesson L = Hand.Whole("person", {}, 0, 0);
			L.Clock = 5;
			World W(L);
			W.Verbose = false; W.Longest = 2600; W.Speech = &Speech; W.Lead.Begin(Ways[Q.Way], Net, Map);
			bool Over = false, On = false;
			double Stood = 0;
			W.Meddle = [&](Orders& O, double Dt)
			{
				if (Over || W.Ex.Odo < Q.At) return;
				if (!On) { if (W.C.U < 1.5) { Over = true; return; } On = true; }      // it stands there anyway
				O.In.Throttle = 0; O.In.Brake = std::max(O.In.Brake, 0.22);
				if (W.C.U < 0.02 && (Stood += Dt) > 3) Over = true;
			};
			while (W.Step(0.02)) if (Over && !On) break;
			if (!On) continue;
			const std::lock_guard<std::mutex> G(Lock);
			++Stops;
			if (!W.Ex.Done && !W.Ex.Paper.Ended()) { ++Lost; std::printf("FAIL route %d, stop after %.0f m: not finished, at %.1f, %.1f\n", (int)Q.Way + 1, Q.At, W.C.X, W.C.Y); }
			for (const Fault& F : W.Ex.Paper.List)
			{
				++Found[F.R->Key];
				if (Fair.count(F.R->Key) && !Q.Clean) continue;
				++Bad; std::printf("FAIL route %d, stop after %.0f m: %s at %.1f, %.1f\n", (int)Q.Way + 1, Q.At, F.R->Key.c_str(), F.At.X, F.At.Y);
			}
		}
	});
	for (std::thread& T : Crew) T.join();
	std::string All;
	for (const auto& [Key, N] : Found) All += " " + Key + " " + std::to_string(N);
	std::printf("%s %d stops of three seconds on the way of the test: %d not finished, %d times blamed for nothing; written down:%s\n", Lost || Bad || Stops < 20 ? "FAIL" : "ok  ", Stops, Lost, Bad, All.c_str());
	return Lost || Bad || Stops < 20;
}
