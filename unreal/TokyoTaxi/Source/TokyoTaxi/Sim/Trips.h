#pragma once
// The whole tests that are driven to see whether the sheet is right: without a mistake, with many on purpose, the wrong way and back, stopped and done again. For tests/tour_test.cpp and, the ones marked for it, for the game's own check.
#include <algorithm>
#include <map>
#include <set>
#include "Chauffeur.h"

namespace sim
{
struct Trip                                     // one whole test and what has to be on its sheet
{
	std::string Id;
	std::vector<Slip> Slips;
	std::vector<std::string> Want;              // "part key"
	int Wrong = 0, Times = 1;                   // here it turns off the way, so often
	bool Ends = false, Keep = false;            // a mistake ends it; it goes on below 70 points
	bool Again = false;                         // stopped, it is taken up again from the last good place, now without a mistake
	double Dt = 1 / 50., Clock = 3;             // frame time; the signals at the start
	bool Rings = false;                         // the level crossing begins to ring just before it gets there
	bool Any = false;                           // looked at by itself
	bool Game = false;                          // also driven in the game
};

struct Trips
{
	std::vector<Trip> List;
	size_t Red0 = 0, Red1 = 0; int RedAt = 0;   // those that pass the signal without a look, and the part it stands in
	std::string Error;
	int Games() const { int N = 0; for (const Trip& Q : List) N += Q.Game; return N; }

	// By part, then by name.
	static std::string Sorted(std::vector<std::string> V)
	{
		std::sort(V.begin(), V.end(), [](const std::string& A, const std::string& B) { const int X = std::atoi(A.c_str()), Y = std::atoi(B.c_str()); return X != Y ? X < Y : A < B; });
		std::string S; for (const std::string& Q : V) S += (S.empty() ? "" : ", ") + Q; return S;
	}

	// Taken up again at this place: how the rest is driven. Front: from the pupil's own point to the bumper; Along: how far it had come.
	static Lesson Rest(const Lesson& From, const Guide& Lead, const Car& C, double Along, double Front)
	{
		const Leg_* Q = Lead.Leg();
		const bool Street_ = Q && Q->M.From.On < (int)Lead.Map->Streets.size();
		const double Here = Street_ ? Lead.Map->Streets[(size_t)Q->M.From.On].Along(C.X, C.Y, Q->M.From.Way) : 0;
		return Chauffeur::Rest(From, Along + Front, Q && Q->Is == Leg_::Go::Move && !Q->M.Bend && !Q->M.Narrow && Q->M.S - Here < 55 ? Q->M.Side : 0);
	}

	// Every mistake that can be made in some part, spread over a few tests; each of them has to be on the sheet, under its part, and nothing else.
	Trips(const Chauffeur& Hand, const Rules& Book)
	{
		const auto Named = [](const std::string& What) { return What == "look_blind" ? std::string("look_cross") : What; };
		const Tour& Way = Hand.T;
		List.push_back({"nothing wrong", {}, {}});
		std::vector<Slip> Ends;
		std::map<size_t, std::vector<std::string>> Left;
		std::set<std::string> Kinds;
		for (size_t I = 0; I < Way.Legs.size(); ++I)
			for (const std::string& K : Hand.Can(I)) { Kinds.insert(Named(K)); const Rule* R = Book.Find(Named(K)); if (!R) Error += " no rule " + K; else if (R->Is == Rule::Kind::Stop) Ends.push_back({(int)I + 1, K}); else Left[I].push_back(K); }
		const std::vector<std::vector<std::string>> Starts = {{"mirrors"}, {"look_go"}, {"go_signal_none"}, {"belt"}, {"seat"}};      // and not the lamp kept on: the bend comes too soon and turns it off
		for (size_t Round = 0; !Left.empty() || Round < Starts.size(); ++Round)
		{
			Trip Q; Q.Id = "many mistakes " + std::to_string(Round + 1); Q.Keep = true; Q.Clock = 3 + 7.0 * (double)Round;
			if (Round < Starts.size()) for (const std::string& K : Starts[Round]) { Q.Slips.push_back({0, K}); Q.Want.push_back("1 " + K); Kinds.insert(K); }
			for (auto E = Left.begin(); E != Left.end();)
			{
				const std::string K = E->second.back(); E->second.pop_back();
				Q.Slips.push_back({(int)E->first + 1, K}); Q.Want.push_back(std::to_string(E->first + 1) + " " + Named(K));
				if (E->second.empty()) E = Left.erase(E); else ++E;
			}
			List.push_back(Q);
		}
		{ std::set<std::string> Had; for (const Slip& E : Ends) if (E.What != "red" && Had.insert(E.What).second) List.push_back({"ended by " + E.What, {E}, {std::to_string(E.Leg) + " " + E.What}, 0, 1, true}); }
		for (size_t I = 0; I < Way.Legs.size(); ++I) if (Way.Legs[I].Is == Leg_::Go::Move && Way.Legs[I].M.Side && !Way.Legs[I].M.Bend && !Way.Legs[I].M.Narrow) List.push_back({"the wrong way in part " + std::to_string(I + 1), {}, {}, (int)I + 1});
		int Again3 = 0;
		for (size_t I = 0; I < Way.Legs.size(); ++I)
		{
			const Move& M = Way.Legs[I].M;
			if (Way.Legs[I].Is != Leg_::Go::Move || !M.Side || M.Bend || M.Narrow || !Hand.Again(I)) continue;
			Again3 = (int)I + 1;
			List.push_back({"three times the wrong way in part " + std::to_string(I + 1), {}, {std::to_string(I + 1) + " order"}, (int)I + 1, 3, true});
			break;
		}
		// one mistake after the other until the points are gone, each in the first part behind the last one where it can be made
		std::vector<Slip> Sum = {{0, "belt"}};
		std::vector<std::string> Spent = {"1 belt"};
		for (const char* K : {"turn_signal_none", "look_cross", "look_left", "look_cross"})
			for (size_t I = (size_t)Sum.back().Leg; I < Way.Legs.size(); ++I) { const std::vector<std::string> Can = Hand.Can(I); if (std::find(Can.begin(), Can.end(), K) == Can.end()) continue; Sum.push_back({(int)I + 1, K}); Spent.push_back(std::to_string(I + 1) + " " + K); break; }
		const Slip Early = Sum[1];
		const std::string Last = std::to_string(Sum.back().Leg);
		{ Trip Q; Q.Id = "too many mistakes"; Q.Slips = Sum; Q.Want = Spent; Q.Want.push_back(Last + " below_pass"); Q.Ends = true; List.push_back(Q); }
		// stopped and taken up again: what came before stays on the sheet, what came after the place is gone
		{ std::set<std::string> Had; for (const Slip& E : Ends) if (E.What != "red" && E.Leg > Early.Leg && Had.insert(E.What).second) { Trip Q; Q.Id = "again after " + E.What; Q.Slips = {Early, E}; Q.Want = {Spent[1]}; Q.Again = true; List.push_back(Q); } }
		{ Trip Q; Q.Id = "again after the points were gone"; Q.Slips = Sum; Q.Want = Spent; Q.Want.pop_back(); Q.Again = true; List.push_back(Q); }
		{ Trip Q; Q.Id = "again after three wrong turns"; Q.Wrong = Again3; Q.Times = 3; Q.Again = true; List.push_back(Q); }
		// the level crossing rings: waiting is right, going in is the end
		for (size_t I = 0; I < Way.Legs.size(); ++I)
		{
			if (Hand.Map.RailOn < 0 || Way.Legs[I].M.From.On != Hand.Map.RailOn) continue;
			Trip Q; Q.Id = "waits at the level crossing"; Q.Rings = true; List.push_back(Q);
			Q.Id = "into the ringing level crossing"; Q.Slips = {{(int)I + 1, "rail_alarm"}}; Q.Want = {std::to_string(I + 1) + " rail_alarm"}; Q.Ends = true; List.push_back(Q);
			break;
		}
		// a red lamp: when it comes there depends on when it set out
		Red0 = List.size();
		for (const Slip& E : Ends) if (E.What == "red" && !RedAt) RedAt = E.Leg;
		for (int K = 0; K < 6; ++K) { Trip Q; Q.Id = "past the signal without a look, " + std::to_string(K * 8) + " s"; Q.Slips = {{RedAt, "red"}}; Q.Clock = K * 8; Q.Any = true; List.push_back(Q); }
		Red1 = List.size();
		for (const double Fps : {30.0, 144.0}) { Trip Q = List[0]; Q.Id += " at " + std::to_string((int)Fps) + " fps"; Q.Dt = 1 / Fps; List.push_back(Q); Q = List[2]; Q.Id += " at " + std::to_string((int)Fps) + " fps"; Q.Dt = 1 / Fps; List.push_back(Q); }
		for (const double Clock : {11.0, 19.0, 27.0, 35.0, 43.0}) { Trip Q = List[0]; Q.Id += ", signals " + std::to_string((int)Clock) + " s on"; Q.Clock = Clock; List.push_back(Q); }
		// in the game: all the mistakes, and one of every other kind
		std::set<std::string> Had;
		for (Trip& Q : List)
		{
			if (Q.Any || Q.Dt != 1 / 50. || Q.Id.find("signals") != std::string::npos) continue;
			const std::string Kind = Q.Id.substr(0, 9);
			Q.Game = Kind == "many mist" || Had.insert(Kind).second;
		}
	}
};
}
