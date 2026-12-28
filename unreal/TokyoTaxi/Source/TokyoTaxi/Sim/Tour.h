#pragma once
// One whole test: the way it takes through the course (Content/Exam/routes/*.json) with the examiner's words (words.csv), and the examiner as a guide, who follows the car along it, says where to go next, and leads it back when it went wrong. No engine types.
#include <algorithm>
#include <string>
#include <vector>
#include "Examiner.h"

namespace sim
{
struct Words                                    // what the examiner says
{
	struct Phrase { std::string Key, Ja, Zh; };
	std::vector<Phrase> All;
	const Phrase* Find(const std::string& Key) const { for (const Phrase& P : All) if (P.Key == Key) return &P; return nullptr; }
	bool Read(const std::string& Text, std::string& Error)
	{
		All.clear(); Error.clear();
		const auto Rows = Rules::Table(Text);
		for (size_t I = 1; I < Rows.size(); ++I)
			if (Rows[I].size() == 3 && !Rows[I][0].empty() && !Rows[I][1].empty() && !Find(Rows[I][0])) All.push_back({Rows[I][0], Rows[I][1], Rows[I][2]});
			else Error += " line " + std::to_string(I + 1) + ";";
		return Error.empty() && !All.empty();
	}
};

struct Node { int On = -1, Way = 1; bool operator==(const Node& B) const { return On == B.On && Way == B.Way; } };      // a street and the way along it; behind the streets come the narrow passages, 1 = from their beginning

struct Move                                     // from one street into another
{
	std::string Id, Say;                        // the crossing or bend
	Node From; double S = 0;                    // metres along the street where the crossing begins
	Node To; double ToS = 0;                    // and where it is over
	int Side = 0;                               // 1 left, -1 right
	bool Bend = false, Signal = false, End = false, Narrow = false, Slow = false;      // no crossing; with a signal; the street ends there; into or out of a narrow passage; not to be used without need
	double Wide = 0;                            // how far the crossing goes on along the first street
	std::vector<Corner> Via;                    // a bend that is no simple arc: its corners, in the lane
};

struct Roads
{
	std::vector<Move> All;
	std::vector<double> Long;                   // of the streets, then of the passages

	// By its name: the examiner has read the course for itself.
	int PassageAt(const Places& Map, const Passage* P) const { for (size_t I = 0; I < Map.Narrows.size(); ++I) if (Map.Narrows[I]->Id == P->Id) return (int)(Map.Streets.size() + I); return -1; }

	bool Read(const Json& Links, const Places& Map, std::string& Error)
	{
		All.clear(); Long.clear(); Error.clear();
		for (const Street& S : Map.Streets) Long.push_back(S.L);
		for (const Passage* P : Map.Narrows) { double Q = 0; for (size_t I = 1; I < P->Middle.size(); ++I) Q += std::hypot(P->Middle[I].X - P->Middle[I - 1].X, P->Middle[I].Y - P->Middle[I - 1].Y); Long.push_back(Q); }
		for (const Junction& K : Map.Junctions)
			for (int A = 0; A < 4; ++A)
				for (int B = 0; B < 4; ++B)
				{
					const Arm &In = K.Arms[A], &Out = K.Arms[B];
					if (A == B || !In.Is || !Out.Is || (In.On < 0 && Out.On < 0)) continue;
					Move M;
					M.Id = K.Id;
					const bool Mouth = K.Id.size() > 6 && K.Id.compare(K.Id.size() - 6, 6, "入口") == 0;      // of a passage: its beginning
					if (In.On >= 0) { M.From = {In.On, In.Way}; M.S = In.Edge; } else { M.From = {PassageAt(Map, In.Narrow), Mouth ? -1 : 1}; M.S = Long[(size_t)M.From.On]; }
					if (Out.On >= 0) { M.To = {Out.On, -Out.Way}; M.ToS = Map.Streets[(size_t)Out.On].L - Out.Edge; } else M.To = {PassageAt(Map, Out.Narrow), Mouth ? 1 : -1};
					const int Way = (B - A + 6) % 4;
					M.Side = Way == 1 ? 1 : Way == 3 ? -1 : 0;
					M.Narrow = M.Slow = In.On < 0 || Out.On < 0;
					M.End = !K.Tight && !K.Arms[(A + 2) % 4].Is;
					M.Wide = A % 2 ? K.Y1 - K.Y0 : K.X1 - K.X0;
					for (const StopLine& L : Map.Lines) M.Signal |= L.Is == StopLine::Kind::Signal && L.On == M.From.On && L.Way == M.From.Way && L.Place == K.Id;
					All.push_back(M);
				}
		for (const Json& O : Links.A)
		{
			const Json &F = O["from"], &T = O["to"];
			Move M;
			M.Id = O["id"].Text(); M.Say = O["say"].Text(); M.Bend = true;
			M.From = {Map.Find(F.At(0).Text()), F.At(1).Num() < 0 ? -1 : 1}; M.To = {Map.Find(T.At(0).Text()), T.At(1).Num() < 0 ? -1 : 1};
			if (M.From.On < 0 || M.To.On < 0) { Error += " link " + M.Id + ";"; continue; }
			const auto Along = [&](const Node& N, double V) { const Street& S = Map.Streets[(size_t)N.On]; const bool Flat = std::abs(S.Cx) > 0.5; return S.Along(Flat ? V : S.X0, Flat ? S.Y0 : V, N.Way); };
			M.S = Along(M.From, F.At(2).Num()); M.ToS = Along(M.To, T.At(2).Num());
			for (const Json& V : O["via"].A) M.Via.push_back({V.At(0).Num(), V.At(1).Num(), V.At(2).Num()});
			{                                                                 // how long it is
				const auto Place_ = [&](const Node& N, double S) { const Street& R = Map.Streets[(size_t)N.On]; const double A = R.Heading(N.Way); return Point{(N.Way > 0 ? R.X0 : R.X1) + S * std::cos(A), (N.Way > 0 ? R.Y0 : R.Y1) + S * std::sin(A)}; };
				Point A = Place_(M.From, M.S); const Point B = Place_(M.To, M.ToS);
				if (M.Via.empty()) M.Wide = (std::abs(B.first - A.first) + std::abs(B.second - A.second)) * 0.7854;
				else { for (const Corner& V : M.Via) { M.Wide += std::hypot(V.X - A.first, V.Y - A.second); A = {V.X, V.Y}; } M.Wide += std::hypot(B.first - A.first, B.second - A.second) - 2; }
			}
			for (const Ramp& R : Hills) for (const Node& N : {M.From, M.To}) { const Street& S = Map.Streets[(size_t)N.On]; M.Slow |= std::abs(S.Left((R.X0 + R.X1) / 2, (R.Y0 + R.Y1) / 2, 1)) < 1; }
			All.push_back(M);
		}
		if (Map.RailOn >= 0) for (Move& M : All) if (M.To.On == Map.RailOn) M.Slow = true;
		return Error.empty();
	}
	std::vector<Ramp> Hills;                    // set before Read

	const Move* Find(const std::string& Id, const Node& From, int Side) const { for (const Move& M : All) if (M.Id == Id && M.From == From && (M.Bend || M.Side == Side)) return &M; return nullptr; }

	// The shortest way from a place to one of the others, without turning round; the first crossing at least Room metres ahead, and rather a longer way than turns in quick succession.
	struct Place { Node N; double S = 0; };     // for a goal: not further along than S
	bool Way(const Place& From, const std::vector<Place>& Goals, double Room, std::vector<Move>& Out, size_t& Which) const
	{
		struct Stop { double Cost; int Move, Before; bool Done; };
		std::vector<Stop> At;
		Out.clear();
		const auto Reached = [&](const Node& N, double S) { for (size_t I = 0; I < Goals.size(); ++I) if (Goals[I].N == N && S <= Goals[I].S) { Which = I; return true; } return false; };
		const auto Go = [&](const Node& N, double S, double Least, double Cost, int Before)
		{
			for (size_t I = 0; I < All.size(); ++I)
			{
				const Move& M = All[I];
				if (!(M.From == N) || M.To.On == N.On || M.S < S + (M.Bend && !M.Slow ? std::min(Least, 0.0) - 3 : Least)) continue;      // a bend needs no preparing
				const bool Hasty = Before >= 0 && !M.Bend && M.Side && !All[(size_t)At[(size_t)Before].Move].Bend && All[(size_t)At[(size_t)Before].Move].Side && M.S - S < 48;
				const double C = Cost + M.S - S + 15 + (M.Narrow ? 2000 : M.Slow ? 250 : 0) + (Hasty ? 60 : 0);
				bool Known = false;
				for (Stop& Q : At) if (Q.Move == (int)I) { Known = true; if (C < Q.Cost - 1e-9 && !Q.Done) { Q.Cost = C; Q.Before = Before; } }
				if (!Known) At.push_back({C, (int)I, Before, false});
			}
		};
		if (Reached(From.N, From.S)) return true;
		Go(From.N, From.S, Room, 0, -1);
		while (true)
		{
			int Best = -1;
			for (size_t I = 0; I < At.size(); ++I) if (!At[I].Done && (Best < 0 || At[I].Cost < At[(size_t)Best].Cost)) Best = (int)I;
			if (Best < 0) return false;
			At[(size_t)Best].Done = true;
			const Move& M = All[(size_t)At[(size_t)Best].Move];
			if (Reached(M.To, M.ToS)) { for (int I = Best; I >= 0; I = At[(size_t)I].Before) Out.insert(Out.begin(), All[(size_t)At[(size_t)I].Move]); return true; }
			Go(M.To, M.ToS, 0, At[(size_t)Best].Cost, Best);
		}
	}
	// The way back after a wrong turn: enough room to say it and to signal, if there is any choice.
	bool Home(const Place& From, const std::vector<Place>& Goals, std::vector<Move>& Out, size_t& Which) const { for (const double Room : {56.0, 40.0, 14.0, 0.0}) if (Way(From, Goals, Room, Out, Which)) return true; return false; }
};

// How tight a bend from one street into the next is driven, for the middle of the rear axle.
inline double BendRadius(const Places& Map, const Move& M)
{
	const std::string& From = Map.Streets[(size_t)M.From.On].Id;
	const bool Clock = From == "外周路南侧" ? M.From.Way < 0 : From == "外周路北侧" ? M.From.Way > 0 : (From == "外周路西侧") == (M.From.Way > 0);
	return M.Id.find("坡道") != std::string::npos ? 8 : Clock ? 16.4 : 12.2;      // the middle line has 14.2 m
}

struct Leg_                                     // one part of the test
{
	enum class Go { Move, Pole, Halt } Is = Go::Move;
	std::string At;                             // the crossing, pole or slope where it ends
	Move M;                                     // for a pole and for a stop on the slope only From and S
	double Begin = 0;                           // metres along the street where it starts
	std::string Say; double Far = 0;            // said when so many metres are left; empty: by itself
	int Speed = -1, Berth = -1;                 // the stretch whose speed is asked for; the pole
	double Length() const { return std::max(0.0, M.S - Begin); }
};

struct Tour
{
	std::string Title;
	double X = 0, Y = 0, Yaw = 0;               // where the car is parked
	std::vector<Leg_> Trial, Legs;
	int First = -1;                             // the street it stands at
	int FirstWay = 1;

	// Where to be led after a wrong turn in part I: into it once more, or, when nothing special is missed, into the street behind it (the second goal).
	static std::vector<Roads::Place> Goals(const std::vector<Leg_>& L, size_t I, const Places& Map)
	{
		std::vector<Roads::Place> O;
		const bool In = L[I].M.From.On >= (int)Map.Streets.size(), More = I + 1 < L.size();
		if (!In) O.push_back({L[I].M.From, std::max(L[I].M.S - 25, L[I].Begin + 0.5)});
		if (More && (In || (L[I].Is == Leg_::Go::Move && !L[I].M.Narrow))) O.push_back({L[I].M.To, std::max(L[I + 1].M.S - 25, L[I + 1].Begin + 0.5)});
		return O;
	}

	double Length() const { double L = 0; for (size_t I = 0; I < Legs.size(); ++I) L += Legs[I].Length() + (Legs[I].Is == Leg_::Go::Move ? Legs[I].M.Wide : 0); return L; }

	bool Read(const std::string& Text, const Places& Map, const Roads& Net, const Words& W, std::string& Error)
	{
		*this = Tour();
		Json J;
		if (!Json::Parse(Text, J, Error)) return false;
		Title = J["title"].Text();
		X = J["park"].At(0).Num(); Y = J["park"].At(1).Num(); Yaw = J["park"].At(2).Num() * 3.14159265358979 / 180;
		Node Now; double S = 0;
		for (size_t I = 0; I < Map.Streets.size(); ++I)
			for (const int Way : {1, -1})
			{
				const Street& R = Map.Streets[I];
				if (std::abs(Wrap(Yaw - R.Heading(Way))) < 0.5 && R.Holds(X, Y) && R.Along(X, Y, Way) > 0 && R.Along(X, Y, Way) < R.L) { Now = {(int)I, Way}; S = R.Along(X, Y, Way); }
			}
		First = Now.On; FirstWay = Now.Way;
		if (Now.On < 0) { Error = "the car is parked beside every street"; return false; }
		std::string Wrong;
		for (const bool Run : {true, false})
			for (const Json& O : J[Run ? "trial" : "legs"].A)
			{
				Leg_ L;
				L.At = O["at"].Text(); L.Say = O["say"].Text(); L.Far = O["far"].Num(70); L.Begin = S;
				const std::string Go = O["go"].Text();
				if (Go == "pole")
				{
					L.Is = Leg_::Go::Pole;
					for (size_t I = 0; I < Map.Berths.size(); ++I) if (Map.Berths[I].Id == L.At && Map.Berths[I].On == Now.On && Map.Berths[I].Way == Now.Way) { L.Berth = (int)I; L.M.S = Map.Berths[I].Pole; }
					if (L.Berth < 0) Wrong += " no pole " + L.At + ";";
				}
				else if (Go == "halt") { L.Is = Leg_::Go::Halt; L.M.S = Map.Streets[(size_t)Now.On].L * 0.62; if (Map.Streets[(size_t)Now.On].Id != L.At) Wrong += " no slope " + L.At + ";"; }
				else if (const Move* M = Net.Find(L.At, Now, Go == "left" ? 1 : Go == "right" ? -1 : 0)) L.M = *M;
				else { Wrong += " no way " + Go + " at " + L.At + " from " + (Now.On < (int)Map.Streets.size() ? Map.Streets[(size_t)Now.On].Id : "a passage") + ";"; break; }
				L.M.Id = L.At; L.M.From = Now;
				if (O.Has("speed")) { for (size_t I = 0; I < Map.Speeds.size(); ++I) if (Map.Speeds[I].Id == O["speed"].Text()) L.Speed = (int)I; if (L.Speed < 0) Wrong += " no stretch " + O["speed"].Text() + ";"; }
				if (!L.Say.empty() && !W.Find(L.Say)) Wrong += " no words " + L.Say + ";";
				if (L.M.S < S - 1) Wrong += " " + L.At + " lies behind;";
				if (L.Is == Leg_::Go::Move) { Now = L.M.To; S = L.M.ToS; } else S = L.M.S;
				(Run ? Trial : Legs).push_back(L);
			}
		if (Trial.empty() || Trial.back().Is != Leg_::Go::Pole) Wrong += " the trial does not end at a pole;";
		if (Legs.empty() || Legs.back().Is != Leg_::Go::Pole) Wrong += " the test does not end at a pole;";
		Error = Wrong;
		return Wrong.empty();
	}
};

struct Guide
{
	enum class Stage { Boarding, Trial, Start, Drive, Out, Over } Is = Stage::Boarding;
	const Tour* T = nullptr;
	const Roads* Net = nullptr;
	const Places* Map = nullptr;
	size_t At = 0;                              // the leg, of the trial and then of the test
	bool Lost = false;
	std::vector<Move> Back;                     // the way back
	std::vector<std::string> Say;               // said in the last step
	bool Fresh = false;                         // a good place to begin this part again: straight in the lane, on the way
	int Losses = 0;                             // how often it went wrong
	bool Goes = false;                          // practice: no mistake ends it

	void Begin(const Tour& Way, const Roads& Streets, const Places& Places_) { *this = Guide(); T = &Way; Net = &Streets; Map = &Places_; }
	const std::vector<Leg_>& Legs() const { return Is == Stage::Boarding || Is == Stage::Trial ? T->Trial : T->Legs; }
	const Leg_* Leg() const { return T && At < Legs().size() ? &Legs()[At] : nullptr; }

	// After the examiner's own step. The driver: outside, seated, seated with the engine running; and at the end gone.
	enum class Driver { Outside, Seated, Ready, Gone };
	void Step(Examiner& Ex, Driver D, bool Talking, double Dt)
	{
		Say.clear(); Fresh = false;
		if (!T || Is == Stage::Over) return;
		Clock += Dt;
		for (const std::string& S : Ex.Said) Say.push_back(S);
		if (Ex.Paper.Ended() && !Goes) { Say.clear(); Tell("stop"); Tell("stop_" + Ex.Paper.Ended()->R->Key); Is = Stage::Over; return; }
		const Stand_ C = Ex.At();
		switch (Is)
		{
		case Stage::Boarding:
			if (!Welcomed && Clock > 0.8) { Welcomed = true; Tell("walk"); }
			if (D == Driver::Seated && !Seated) { Seated = true; Tell("ready"); }
			if (D == Driver::Ready) { Ex.Muted = true; Is = Stage::Trial; At = 0; Said = 0; Tell("trial"); }
			return;
		case Stage::Trial: Follow(Ex, C, Talking); if (At >= T->Trial.size()) { Is = Stage::Start; At = 0; Said = 0; Clock = 0; } return;
		case Stage::Start:
			if (Clock < 1) return;
			Is = Stage::Drive; Tell("begin");
			Ex.Led = true; Ex.Asked.assign(Map->Speeds.size(), false); Ex.Goal = T->Legs.back().Berth; Ex.Leg = 1; Ex.Formal();
			Fresh = true;
			Mark(Ex);
			return;
		case Stage::Drive:
			Follow(Ex, C, Talking); if (At < T->Legs.size()) Mark(Ex);
			Lamp_(Ex);
			if (Ex.Out) Is = Stage::Out;
			else if (At >= T->Legs.size()) { Is = Stage::Out; Clock = 0; Tell("arrived"); }
			return;
		case Stage::Out: if (D == Driver::Gone) { Is = Stage::Over; Tell(Ex.Paper.Passed() ? "passed" : "failed"); } return;
		case Stage::Over: return;
		}
	}
	// Goes on from here after a break: what is due now is said once more.
	void Resume(const Examiner& Ex) { Say.clear(); Said = At; SaidBack.assign(Back.size(), false); SaidOn = false; Since = 0; Last = Ex.Odo; WrongFrom = -1; Stood = Asked = false; }
	// Metres to the end of this part; and which way it goes there, for the display of the checks.
	double Left(const Examiner& Ex) const { const Leg_* L = Leg(); return L ? L->M.S - Ex.At().S : 0; }

private:
	double Clock = 0;
	bool Welcomed = false, Seated = false, Asked = false;
	size_t Said = 0;                            // legs whose words are said, this one and those after it
	std::vector<bool> SaidBack;                 // of the way back
	bool SaidOn = false;                        // and of the part it leads to
	int Missed = 0;                             // the same instruction
	double WrongFrom = -1, Since = 0, Last = 0;
	Node WrongOn;
	bool Stood = false;                         // on the slope
	double StoodT = 0;

	void Tell(const std::string& Key) { Say.push_back(Key); }
	Node Here(const Stand_& C) const { return {C.In ? Net->PassageAt(*Map, C.In) : C.On, C.Way}; }
	// Red on the slope where this test wants a stop there, else green.
	void Lamp_(const Examiner& Ex) const
	{
		using Mode = Sensor::Mode;
		Mode To = Mode::Goes;
		for (size_t I = At; I < std::min(At + 2, T->Legs.size()); ++I) if (T->Legs[I].Is == Leg_::Go::Halt) To = Mode::Stops;
		if (!Ex.Light().There) Ex.Light().Is = To;
	}
	// Which part it is, and the side of the turn that was announced.
	void Mark(Examiner& Ex) const
	{
		Ex.Leg = (int)At + 1; Ex.NextSide = 0;
		if (Is != Stage::Drive) return;
		if (Lost) { for (const Move& M : Back) if (!M.Bend) { Ex.NextSide = M.Side; return; } return; }
		for (size_t I = At; I < std::min(std::max(Said, At + 1), T->Legs.size()); ++I)
		{
			const Leg_& L = T->Legs[I];
			if (L.Is == Leg_::Go::Pole) { Ex.NextSide = 1; return; }
			if (L.Is == Leg_::Go::Move && !L.M.Bend && L.M.Side) { Ex.NextSide = L.M.Side; return; }
		}
	}
	void Next(Examiner& Ex) { if (const int V = Legs()[At].Speed; V >= 0 && (size_t)V < Ex.Asked.size()) Ex.Asked[(size_t)V] = false; ++At; Said = std::max(Said, At); Missed = 0; Stood = false; Asked = false; WrongFrom = -1; Since = 0; if (Is == Stage::Drive && At < T->Legs.size()) Mark(Ex); }

	void Follow(Examiner& Ex, const Stand_& C, bool Talking)
	{
		const Leg_* L = Leg();
		if (!L) return;
		const Node H = Here(C);
		Since += std::abs(Ex.Odo - Last); Last = Ex.Odo;
		// has this part been done?
		if (!Lost)
		{
			if (L->Is == Leg_::Go::Pole)
			{
				if (H == L->M.From && C.Rest && std::abs(L->M.S - C.S) < Ex.L.BerthM)
				{
					if (Ex.Parking()) { Next(Ex); return; }
					if (!Asked && Clock - StoodT > 3) { Asked = true; Tell("set_hand"); }
				}
				else { StoodT = Clock; Asked = false; }
			}
			else if (L->Is == Leg_::Go::Halt)
			{
				if (H == L->M.From && C.Rest && Ex.Slope() > 0.03) { if (!Stood) { Stood = true; StoodT = Clock; } }
				if (Stood && !Asked && Clock - StoodT > 1.5) { Asked = true; Since = 0; }      // the lamp there says when to go on
				if (Asked && Since > 2) { Asked = false; Next(Ex); return; }
			}
			else if (H == L->M.To && (H.On != L->M.From.On || H.Way != L->M.From.Way || C.S > L->M.ToS)) { Next(Ex); return; }
		}
		else if (Back.empty() ? H == L->M.From : H == Back.front().To)
		{
			if (!Back.empty()) { Back.erase(Back.begin()); SaidBack.erase(SaidBack.begin()); }
			if (Back.empty()) { Lost = false; Said = At + SaidOn; Since = 0; Ask(Ex, C, H); Tell("back"); }      // the way first
			if (Is == Stage::Drive) Mark(Ex);
			return;
		}
		// is it where it should be?
		const Move& M = Lost ? Back.front() : L->M;
		const bool Turn = Lost || L->Is == Leg_::Go::Move;
		bool Wrong = false;
		if (H.On >= 0 && H == M.From) { WrongFrom = -1; Wrong = C.In ? false : Turn ? !(M.Side == 0 && !M.Bend) && C.S > M.S + M.Wide + (M.Narrow ? 2 : 6) : C.S > M.S + (L->Is == Leg_::Go::Pole ? Ex.L.BerthM : 6) && !Stood; }
		else if (H.On >= 0 && std::abs(C.H) < 0.35)
		{
			if (WrongFrom < 0 || !(WrongOn == H)) { WrongFrom = Ex.Odo; WrongOn = H; }
			Wrong = Ex.Odo - WrongFrom > 2.5;
		}
		else if (H.On < 0) WrongFrom = -1;
		if (Wrong) { Astray(Ex, C, H); return; }
		if (H == M.From && !C.In && std::abs(C.H) < 0.06 && std::abs(Ex.Slope()) < 0.02 && Since > 1 && !Lost && Is == Stage::Drive && (Since < 4 || M.S - C.S > (M.Bend || L->Is != Leg_::Go::Move ? 12 : 36))) Fresh = true;      // early enough to get ready for the turn
		// what comes next is said in time
		if (Talking) return;
		if (Lost)
		{
			Lead(Ex, C, H);
			return;
		}
		Ask(Ex, C, H);
	}
	// What comes next on the way itself.
	void Ask(Examiner& Ex, const Stand_& C, const Node& H)
	{
		const Leg_* L = Leg();
		if (!L) return;
		const Move& M = L->M;
		double Far = (H == M.From && !C.In ? M.S - C.S : M.S - L->Begin);
		const std::vector<Leg_>& All = Legs();
		int Before = 0, Side = 0;                                             // Side: of a turn that comes before this part
		double Turned = 0;
		for (size_t I = At; I < All.size(); ++I)
		{
			const Leg_& Q = All[I];
			Before += Crossings(Q.M, I == At && H == M.From ? C.S : Q.Begin) + (I > At && All[I - 1].Is == Leg_::Go::Move && !All[I - 1].M.Bend);
			if (I > At) Far += (All[I - 1].Is == Leg_::Go::Move ? All[I - 1].M.Wide : 0) + Q.Length();
			if (I >= Said)
			{
				// two turns close together are asked for in one go: after the first there is no time left to signal
				if (Side && (Q.Is != Leg_::Go::Move || Q.Speed >= 0 || Far - Turned > Ex.L.Pair || Q.M.From.On >= (int)Map->Streets.size() || (Q.M.Bend && !Q.Say.empty()) || (C.In && Since < 12))) break;
				if (!Side && Far > Q.Far) break;
				const std::string K = !Q.Say.empty() ? Q.Say : Q.Is == Leg_::Go::Move ? Auto(Q.M, Before) : "";
				if (K == "-") break;
				Said = I + 1;
				if (Q.Speed >= 0 && (size_t)Q.Speed < Ex.Asked.size()) Ex.Asked[(size_t)Q.Speed] = true;
				if (!K.empty()) { if (Side) Tell(Side > 0 ? "after_left" : "after_right"); Tell(K); if (Q.Is == Leg_::Go::Move && Q.M.Side) Ex.Hear(Q.M.Id, Q.M.Side); return; }
			}
			if (Q.M.Bend || (Q.Is == Leg_::Go::Move && Q.M.Side == 0)) continue;
			if (Side || Q.Is != Leg_::Go::Move) break;                        // never more than two
			Side = Q.M.Side; Turned = Far; Before = -1;
		}
	}
	// The next turn on the way back, when it is time for it.
	void Lead(Examiner& Ex, const Stand_& C, const Node& H)
	{
		if (Back.empty()) return;
		const Leg_* L = Leg();
		const bool More = L && L->Is == Leg_::Go::Move && L->M.From == Back.back().To && L->M.From.On < (int)Map->Streets.size();      // where the way goes on is told as well when it is near
		const size_t N = Back.size() + More;
		const auto At_ = [&](size_t I) -> const Move& { return I < Back.size() ? Back[I] : L->M; };
		const auto Told = [&](size_t I) { return I < Back.size() ? (bool)SaidBack[I] : SaidOn; };
		const auto Words_ = [&](size_t I, int Before) { return I >= Back.size() && !L->Say.empty() ? L->Say : Auto(At_(I), Before); };
		const auto Set = [&](size_t I) { if (I < Back.size()) SaidBack[I] = true; else SaidOn = true; };
		double Far = H == At_(0).From ? At_(0).S - C.S : At_(0).S;
		int Before = 0; bool Now_ = false;
		for (size_t I = 0; I < N && Far < 70; ++I)
		{
			const Move& M = At_(I);
			Before += Crossings(M, H == M.From && I == 0 ? C.S : I ? At_(I - 1).ToS : 0);
			if (I >= Back.size()) break;
			if (!Told(I)) { const std::string K = Words_(I, Before); if (K == "-") break; Set(I); if (!K.empty()) { Tell(K); Ex.Hear(M.Id, M.Side); Now_ = true; } }
			if (I + 1 >= N || (!M.Bend && I > 0)) break;                      // the next one belongs to it when it is close, and is said in the same breath
			const Move& Q = At_(I + 1);
			const double On = 16 + Q.S - M.ToS;
			if (!M.Bend && M.Side)                                            // two turns close together
			{
				const std::string K = Q.Bend || Told(I + 1) || On > Ex.L.Pair || Q.From.On >= (int)Map->Streets.size() ? "-" : Words_(I + 1, Crossings(Q, M.ToS));
				if (K != "-" && !K.empty()) { Set(I + 1); Tell(M.Side > 0 ? "after_left" : "after_right"); Tell(K); Ex.Hear(Q.Id, Q.Side); }
				return;
			}
			if (!M.Bend || Now_) break;
			Far += On;
		}
	}
	// How many crossings where one could turn off lie between here and there.
	int Crossings(const Move& M, double From) const
	{
		int N = 0;
		for (const Move& Q : Net->All)
		{
			if (!(Q.From == M.From) || Q.Bend || Q.Narrow || Q.S < From || Q.S > M.S - 1 || Q.To.On == Q.From.On) continue;
			bool First = true;                                                // two ways to turn are still one crossing
			for (const Move& R : Net->All) { if (&R == &Q) break; if (R.From == Q.From && R.Id == Q.Id && R.To.On != R.From.On) First = false; }
			N += First;
		}
		return N;
	}
	// The words for a turn behind so many other crossings; "-": not yet, there are too many of them.
	std::string Auto(const Move& M, int Before) const
	{
		if (!M.Say.empty()) return M.Say;
		if (M.Bend || M.Side == 0) return "";
		const std::string Side = M.Side > 0 ? "left" : "right";
		if (M.Narrow) return M.From.On >= (int)Map->Streets.size() ? "out_" + Side : "-";
		if (M.Signal) return "signal_" + Side;
		if (M.End) return "end_" + Side;
		return Before == 0 ? "next_" + Side : Before == 1 ? "second_" + Side : "-";
	}
	void Astray(Examiner& Ex, const Stand_& C, const Node& H)
	{
		const Leg_* L = Leg();
		const bool Again = Lost;                                              // on the way back
		const std::vector<Roads::Place> Goals = Tour::Goals(Legs(), At, *Map);
		const bool In = L->M.From.On >= (int)Map->Streets.size();
		size_t Which = 0;
		std::vector<Move> Way;
		if (!Net->Home({H, C.S}, Goals, Way, Which)) { WrongFrom = -1; return; }      // the street ends at once: told where to go in the next one
		if (!Lost)
		{
			++Losses;
			if (++Missed >= 3 && Is == Stage::Drive) { Ex.Note("order", Missed); if (!Goes) return; Missed = 0; }
		}
		Back = Way; SaidBack.assign(Back.size(), false); SaidOn = false;
		if ((In || Which == 1) && At + 1 < Legs().size()) Next(Ex);           // the way goes on from there: what was asked for before is of no use any more
		Lost = !Back.empty(); Said = At; Since = 0; WrongFrom = -1; Stood = false;
		if (Lost) Lead(Ex, C, H);                                             // where to go first: that cannot wait
		if (!Again) Tell("lost");
		if (Is == Stage::Drive) Mark(Ex);
	}
};

// Places on the way where a stopped test can be taken up again: the last good one far enough before the mistake.
struct Bookmark
{
	Car C; Gauges G; Dash D; Guide Lead;
	std::vector<bool> Asked; size_t Lines = 0; double Odo = 0; bool Start = false;
	size_t Number = 0;                          // of all that were taken
};
struct Bookmarks
{
	std::vector<Bookmark> All;
	size_t Count = 0;
	void Clear() { All.clear(); Count = 0; }
	// After examiner and guide. True when one was taken.
	bool Step(const Examiner& Ex, const Car& C, const Gauges& G, const Dash& D, const Guide& Lead)
	{
		if (!Lead.Fresh || Ex.Muted || Ex.Paper.Ended() || (!All.empty() && Ex.Odo - All.back().Odo < 8)) return false;
		if (All.size() >= 12) All.erase(All.begin() + 1);                     // the start stays
		All.push_back({C, G, D, Lead, Ex.Asked, Ex.Paper.List.size(), Ex.Odo, Ex.Starting(), Count++});
		return true;
	}
	const Bookmark* Last(double Odo, double Least = 20) const { for (size_t I = All.size(); I-- > 0;) if (All[I].Odo <= Odo - Least) return &All[I]; return All.empty() ? nullptr : &All[0]; }
	// Puts everything back there, standing in P. The handbrake is the caller's.
	const Bookmark* Back(Examiner& Ex, Car& C, Gauges& G, Dash& D, Guide& Lead)
	{
		const Bookmark* Found = Last(Ex.Odo);
		if (!Found) return nullptr;
		while (&All.back() != Found) All.pop_back();
		const Bookmark& B = All.back();
		C = B.C; C.U = C.V = C.R = C.Ax = C.Ay = C.Steer = 0; C.G = Gear::P;
		G = B.G; D = B.D; Lead = B.Lead;
		Ex.Again(B.Lines, B.Asked, B.Start);
		Lead.Resume(Ex);
		return &B;
	}
};
}
