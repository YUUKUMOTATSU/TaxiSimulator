#pragma once
// Learning the rules: practice of one item, with a card and what to do next (Content/Exam/practice.json); the right way for every rule (right.csv); which item a mistake belongs to, and which items cost most in the last drives; questions about them (quiz.csv). No engine types.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#include "Boarding.h"
#include "Examiner.h"
#include "Replay.h"
#include "Tour.h"
#include "Traffic.h"

namespace sim
{
struct Task                                     // one thing that has to be done: "look:left|back_left", "kmh<12"
{
	std::string What, Id;
	char Sign = 0; double V = 0;
	unsigned Eyes_ = 0;

	bool Read(const std::string& Text)
	{
		const size_t P = Text.find_first_of(":<>");
		What = Text.substr(0, P);
		if (P == std::string::npos) return What == "stop" || What == "go" || What == "slope";
		Id = Text.substr(P + 1);
		if (Text[P] != ':') { Sign = Text[P]; char* E = nullptr; V = std::strtod(Id.c_str(), &E); return (What == "kmh" || What == "x" || What == "y") && !Id.empty() && !*E; }
		if (What == "look")
		{
			for (size_t I = 0; I <= Id.size();)
			{
				const size_t K = std::min(Id.find('|', I), Id.size());
				bool Known = false;
				for (int S = 0; S < 10; ++S) if (Id.compare(I, K - I, Eyes::Name((See)S)) == 0) { Eyes_ |= Eyes::Bit((See)S); Known = true; }
				if (!Known) return false;
				I = K + 1;
			}
			return true;
		}
		const auto One = [this](std::initializer_list<const char*> Of) { for (const char* O : Of) if (Id == O) return true; return false; };
		if (What == "signal") return One({"left", "right", "off"});
		if (What == "hand" || What == "belt") return One({"on", "off"});
		if (What == "gear") return GearOf(Id) >= 0;
		if (What == "window") return One({"down", "up"});
		if (What == "key") return One({"run", "off"});
		if (What == "door") return One({"open", "shut"});
		if (What == "board") return One({"round", "in", "out", "shut", "lock", "seat", "room", "mirrors"});
		return (What == "light" || What == "in") && !Id.empty();
	}
};

struct Step_ { std::string Say; std::vector<Task> Do, Until; };

struct Item
{
	std::string Id, Name, Ja;
	double X = 0, Y = 0, Yaw = 0;
	bool Foot = false, Cold = false;            // beside the car; in the seat with the engine off
	std::vector<std::string> Card;
	std::vector<Step_> Steps;
};

struct Items
{
	std::vector<Item> All;
	const Item* Find(const std::string& Id) const { for (const Item& I : All) if (I.Id == Id) return &I; return nullptr; }
	bool Read(const std::string& Text, std::string& Error)
	{
		All.clear();
		Json J;
		if (!Json::Parse(Text, J, Error)) return false;
		Error.clear();
		for (const Json& O : J["items"].A)
		{
			Item I;
			I.Id = O["id"].Text(); I.Name = O["name"].Text(); I.Ja = O["ja"].Text();
			I.X = O["at"].At(0).Num(); I.Y = O["at"].At(1).Num(); I.Yaw = O["at"].At(2).Num() / 57.29577951308232;
			I.Foot = O["foot"].Num() > 0; I.Cold = O["cold"].Num() > 0;
			for (const Json& C : O["card"].A) I.Card.push_back(C.Text());
			for (const Json& S : O["steps"].A)
			{
				Step_ Q;
				Q.Say = S["say"].Text();
				for (const bool Until : {false, true}) for (const Json& T : S[Until ? "until" : "do"].A) { Task K; if (!K.Read(T.Text())) Error += " " + I.Id + ": " + T.Text() + ";"; (Until ? Q.Until : Q.Do).push_back(K); }
				if (Q.Do.empty() || Q.Say.empty()) Error += " " + I.Id + ": a step without anything to do;";
				I.Steps.push_back(Q);
			}
			if (I.Id.empty() || I.Name.empty() || I.Ja.empty() || I.Card.empty() || I.Card.size() > 3 || I.Steps.empty() || Find(I.Id)) Error += " item " + I.Id + ";";
			All.push_back(I);
		}
		return Error.empty() && !All.empty();
	}
};

struct Drill                                    // one item being practised
{
	enum class Mark { Open, Done, Missed };
	const Item* What = nullptr;
	size_t At = 0;                              // the step that is due
	std::vector<Mark> Marks;
	int Runs = 0;                               // how often it was begun

	void Begin(const Item* I) { Runs = I && I == What ? Runs + 1 : 1; What = I; At = 0; Since = -1e9; Marks.assign(I ? I->Steps.size() : 0, Mark::Open); }
	bool Over() const { return What && At >= What->Steps.size(); }
	const Step_* Now() const { return What && At < What->Steps.size() ? &What->Steps[At] : nullptr; }
	int Missed() const { return (int)std::count(Marks.begin(), Marks.end(), Mark::Missed); }

	// After the examiner's own step. True when a step was finished or missed.
	bool Step(const Moment& M, const Examiner& Ex, const Signals& Clock, const Boarding& Board)
	{
		bool News = false;
		while (const Step_* S = Now())
		{
			if (Since < 0) Since = Ex.T;
			const auto Is = [&](const Task& T) { return Met(T, M, Ex, Clock, Board, Since - 4); };      // what was looked at just before counts as well
			const bool All = std::all_of(S->Do.begin(), S->Do.end(), Is), End = std::any_of(S->Until.begin(), S->Until.end(), Is);
			if (!All && !End) break;
			Marks[At++] = All ? Mark::Done : Mark::Missed;
			Since = Ex.T; News = true;
		}
		return News;
	}

	static bool Met(const Task& T, const Moment& M, const Examiner& Ex, const Signals& Clock, const Boarding& Board, double Since)
	{
		const Car& C = *M.C;
		const double Kmh = std::abs(C.Kmh()), Nose = C.S.Front + Ex.Hull.Nose;
		if (T.Sign) { const double V = T.What == "kmh" ? Kmh : T.What == "x" ? C.X + Nose * std::cos(C.Yaw) : C.Y + Nose * std::sin(C.Yaw); return T.Sign == '<' ? V < T.V : V > T.V; }
		if (T.What == "look") return Ex.Sight.Seen(T.Eyes_, std::max(Since, 0.0));
		if (T.What == "signal") return M.Blinker == (T.Id == "left" ? 1 : T.Id == "right" ? -1 : 0);
		if (T.What == "hand") return M.Hand == (T.Id == "on");
		if (T.What == "belt") return M.D->Belt == (T.Id == "on");
		if (T.What == "gear") return (int)C.G == GearOf(T.Id);
		if (T.What == "window") return M.D->Window == (T.Id == "down");
		if (T.What == "key") return M.D->Runs() == (T.Id == "run");
		if (T.What == "door") return M.D->Door == (T.Id == "open");
		if (T.What == "stop") return Ex.At().Rest;
		if (T.What == "go") return Kmh > 1;
		if (T.What == "slope") return std::abs(M.G->Slope) > 0.03;
		if (T.What == "light") return Clock.Car(T.Id) == Lamp::Green;
		if (T.What == "in") return Ex.At().In && Ex.At().In->Id == T.Id;
		if (T.Id == "round") return Board.Round.size() >= 4;
		if (T.Id == "in") return !Board.OnFoot();
		if (T.Id == "out") return Board.Is == Boarding::Phase::Away;
		if (T.Id == "shut") return Board.Door <= Boarding::Ajar;
		if (T.Id == "lock") return Board.Locked;
		if (T.Id == "seat") return Board.Fits();
		return T.Id == "room" ? Board.Aligned(0) : Board.Aligned();
	}

private:
	double Since = -1e9;                        // when this step became due
};

struct Advice                                   // right.csv
{
	struct Line { std::string Key, Item, Row, Right; };      // Row: where the time line shows it: eyes, lamp, speed, brake, gas, hand, signal, path
	std::vector<Line> All;
	const Line* Find(const std::string& Key) const { for (const Line& L : All) if (L.Key == Key) return &L; return nullptr; }
	bool Read(const std::string& Text, const Rules& Book, const Items& Known, std::string& Error)
	{
		All.clear(); Error.clear();
		const auto Rows = Rules::Table(Text);
		for (size_t I = 1; I < Rows.size(); ++I)
		{
			const auto& R = Rows[I];
			if (R.size() == 1 && R[0].empty()) continue;
			if (R.size() != 4 || !Book.Find(R[0]) || R[3].empty() || (!R[1].empty() && !Known.Find(R[1]))) { Error += " line " + std::to_string(I + 1) + ";"; continue; }
			All.push_back({R[0], R[1], R[2], R[3]});
		}
		for (const Rule& R : Book.All) if (R.Is != Rule::Kind::Later && !Find(R.Key)) Error += " nothing about " + R.Key + ";";
		return Error.empty();
	}
	// The item a mistake belongs to: the narrow passages, the slope and the rails have their own, whatever it was.
	std::string ItemOf(const std::string& Key, const std::string& Place) const
	{
		const Line* L = Find(Key);
		const auto In = [&Place](const char* Name) { return Place.compare(0, std::string(Name).size(), Name) == 0; };
		if (In("S 路")) return "s";
		if (In("直角弯")) return "crank";
		if (In("坡道") && Key.compare(0, 5, "look_")) return "hill";
		if (In("道口路") && L && L->Item == "left") return "right";              // there is only a right turn into it
		return L ? L->Item : "";
	}
};

struct Tally                                    // what the last drives cost, by item
{
	struct One { std::string Id; int Cost = 0, Times = 0; std::vector<std::pair<std::string, int>> Keys; };
	std::vector<One> All;                       // the most expensive first
	int Drives = 0;

	void Add(const Replay& R, const Advice& A)
	{
		++Drives;
		for (const Miss& S : R.Misses)
		{
			if (S.Hint) continue;
			const std::string Id = A.ItemOf(S.Key, S.Place);
			if (Id.empty()) continue;
			auto I = std::find_if(All.begin(), All.end(), [&](const One& O) { return O.Id == Id; });
			if (I == All.end()) { All.push_back({Id, 0, 0, {}}); I = All.end() - 1; }
			I->Cost += S.Cost; ++I->Times;
			auto K = std::find_if(I->Keys.begin(), I->Keys.end(), [&](const auto& Q) { return Q.first == S.Key; });
			if (K == I->Keys.end()) I->Keys.push_back({S.Key, 1}); else ++K->second;
		}
		for (One& O : All) std::stable_sort(O.Keys.begin(), O.Keys.end(), [](const auto& X, const auto& Y) { return X.second > Y.second; });
		std::stable_sort(All.begin(), All.end(), [](const One& X, const One& Y) { return X.Cost != Y.Cost ? X.Cost > Y.Cost : X.Times > Y.Times; });
	}
	// The items as they are offered: the three that cost most stand first.
	std::vector<const Item*> Order(const Items& Of, size_t First = 3) const
	{
		std::vector<const Item*> O;
		for (const One& Q : All) if (O.size() < First && Q.Cost > 0) if (const Item* I = Of.Find(Q.Id)) O.push_back(I);
		for (const Item& I : Of.All) if (std::find(O.begin(), O.end(), &I) == O.end()) O.push_back(&I);
		return O;
	}
};

// Which card belongs to the part of the route that comes next.
inline std::string CardFor(const Guide& Lead, const Examiner& Ex)
{
	using Stage = Guide::Stage;
	if (Lead.Is == Stage::Start) return "start";
	if (Lead.Is == Stage::Out) return "goal";
	if (Lead.Is != Stage::Drive || !Lead.Leg()) return "";
	if (Lead.At == 0 && Lead.T->Legs[0].M.S - Ex.At().S > Lead.T->Legs[0].Length() - 25) return "start";
	const Places& Map = *Lead.Map;
	const int Streets = (int)Map.Streets.size();
	const Leg_& L = *Lead.Leg();
	const Stand_ C = Ex.At();
	const auto Narrow = [&](int On) { return On >= Streets ? Map.Narrows[(size_t)(On - Streets)]->Id.compare(0, 1, "S") == 0 ? "s" : "crank" : ""; };
	if (C.In) return Narrow(L.M.From.On >= Streets ? L.M.From.On : L.M.To.On);
	if (C.On >= 0)
	{
		const double Long = Map.Streets[(size_t)C.On].L;
		for (const Block& B : Map.Blocks)
		{
			const double A = C.Way > 0 ? B.From : Long - B.To, E = C.Way > 0 ? B.To : Long - B.From;
			if (B.On == C.On && B.Side == C.Way && C.S > A - 45 && C.S < E + 12) return "obstacle";
		}
		for (const Junction& J : Map.Junctions) for (const Arm& A : J.Arms) if (A.Is && A.Blind && A.On == C.On && A.Way == C.Way && A.Edge < L.M.S + 1 && C.S > A.Edge - 30 && C.S < A.Edge + 7) return "blind";
		for (size_t I = 0; I < Map.Speeds.size(); ++I) if (const Stretch& Q = Map.Speeds[I]; Q.Told && I < Ex.Asked.size() && Ex.Asked[I] && Q.On == C.On && Q.Way == C.Way && C.S < Q.To) return "speed";
	}
	if (L.Is == Leg_::Go::Pole) return "goal";
	if (L.Is == Leg_::Go::Halt) return "hill";
	if (const std::string N = Narrow(L.M.To.On); !N.empty()) return N;
	if (const std::string N = Narrow(L.M.From.On); !N.empty()) return N;
	if (L.M.To.On == Map.RailOn || (L.M.From.On == Map.RailOn && C.S < Map.Streets[(size_t)Map.RailOn].L - 6)) return "rail";
	if (L.M.Bend && Lead.At + 1 < Lead.T->Legs.size() && Lead.T->Legs[Lead.At + 1].Is == Leg_::Go::Pole && L.M.S - C.S < 60) return "goal";      // it stands right behind the bend
	if (L.M.Bend) return L.M.Slow ? "hill" : "bend";
	if (L.M.Side > 0) return "left";
	if (L.M.Side < 0) return "right";
	return L.M.Signal ? "signal" : "";
}

struct Quiz                                     // quiz.csv: three questions about what has just gone wrong
{
	struct Question { std::vector<std::string> Keys; std::string Ask, Options[3], Why; };      // the first of the options is the right one
	struct Asked { const Question* Q = nullptr; int Order[3] = {0, 1, 2}; int Given = -1; bool Right() const { return Given >= 0 && Order[Given] == 0; } };
	std::vector<Question> All;

	bool Read(const std::string& Text, const Rules& Book, std::string& Error)
	{
		All.clear(); Error.clear();
		const auto Rows = Rules::Table(Text);
		for (size_t I = 1; I < Rows.size(); ++I)
		{
			const auto& R = Rows[I];
			if (R.size() == 1 && R[0].empty()) continue;
			Question Q;
			bool Good = R.size() == 6;
			if (Good)
			{
				for (size_t P = 0; P < R[0].size();) { const size_t E = std::min(R[0].find(' ', P), R[0].size()); Q.Keys.push_back(R[0].substr(P, E - P)); Good &= Book.Find(Q.Keys.back()) != nullptr; P = E + 1; }
				Q.Ask = R[1]; Q.Why = R[5];
				for (size_t K = 0; K < 3; ++K) { Q.Options[K] = R[2 + K]; Good &= !Q.Options[K].empty(); }
				Good &= !Q.Keys.empty() && !Q.Ask.empty();
			}
			if (Good) All.push_back(Q); else Error += " line " + std::to_string(I + 1) + ";";
		}
		return Error.empty() && All.size() >= 3;
	}
	// About these rules first, then about others; in another order every time.
	std::vector<Asked> Draw(const std::vector<std::string>& Broken, unsigned Seed, size_t N = 3) const
	{
		const auto Next = [&Seed](size_t Below) { Seed = Seed * 1103515245u + 12345u; return (size_t)(Seed >> 16 & 0x7fff) % Below; };
		std::vector<Asked> O;
		const auto Take = [&](std::vector<const Question*> From)
		{
			while (O.size() < N && !From.empty())
			{
				const size_t K = Next(From.size());
				const Question* Q = From[K];
				From.erase(From.begin() + (long)K);
				if (std::any_of(O.begin(), O.end(), [Q](const Asked& A) { return A.Q == Q; })) continue;
				Asked A; A.Q = Q;
				for (int I = 2; I > 0; --I) std::swap(A.Order[I], A.Order[Next((size_t)I + 1)]);
				O.push_back(A);
			}
		};
		for (const std::string& K : Broken)                                   // one for each of them
		{
			std::vector<const Question*> Of;
			for (const Question& Q : All) if (std::find(Q.Keys.begin(), Q.Keys.end(), K) != Q.Keys.end() && std::none_of(O.begin(), O.end(), [&Q](const Asked& A) { return A.Q == &Q; })) Of.push_back(&Q);
			if (!Of.empty()) Take({Of[Next(Of.size())]});
		}
		std::vector<const Question*> Rest;
		for (const Question& Q : All) Rest.push_back(&Q);
		Take(Rest);
		return O;
	}
};
}
