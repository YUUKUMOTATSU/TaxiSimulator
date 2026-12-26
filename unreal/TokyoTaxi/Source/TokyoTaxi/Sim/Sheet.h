#pragma once
// The score sheet: what each mistake costs (Content/Exam/points.csv) and what the learner has collected so far. No engine types.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace sim
{
struct Rule
{
	enum class Kind { Plain, Special, Stop, Hint, Later };      // counted each time; the first one of its group only noted; ends the test; advice without points; not judged yet
	std::string Key;
	int Points = 0;
	Kind Is = Kind::Plain;
	std::string Group, Short, Zh, Says;         // the national standard's name of the item and its short form; Chinese; what was measured, {v.1} = the value, {l.0} = the limit, with so many decimals
};

struct Rules
{
	std::vector<Rule> All;

	const Rule* Find(const std::string& Key) const { for (const Rule& R : All) if (R.Key == Key) return &R; return nullptr; }

	bool Read(const std::string& Text, std::string& Error)
	{
		All.clear(); Error.clear();
		const std::vector<std::vector<std::string>> Rows = Table(Text);
		static const char* const Kinds[] = {"plain", "special", "stop", "hint", "later"};
		for (size_t I = 1; I < Rows.size(); ++I)
		{
			const std::vector<std::string>& C = Rows[I];
			int K = 0;
			while (K < 5 && (C.size() != 7 || C[2] != Kinds[K])) ++K;
			if (K == 5 || C[0].empty() || Find(C[0])) { Error += " line " + std::to_string(I + 1) + ";"; continue; }
			All.push_back({C[0], std::atoi(C[1].c_str()), (Rule::Kind)K, C[3], C[4], C[5], C[6]});
		}
		if (All.empty()) Error += " no rules;";
		return Error.empty();
	}

	static std::vector<std::vector<std::string>> Table(const std::string& T)        // as spreadsheets write it: quotes around what holds a comma
	{
		std::vector<std::vector<std::string>> Rows;
		std::vector<std::string> Row(1);
		bool Quoted = false;
		for (size_t P = T.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; P < T.size(); ++P)
		{
			const char C = T[P];
			if (Quoted) { if (C != '"') Row.back() += C; else if (P + 1 < T.size() && T[P + 1] == '"') { Row.back() += '"'; ++P; } else Quoted = false; }
			else if (C == '"') Quoted = true;
			else if (C == ',') Row.emplace_back();
			else if (C == '\n') { if (Row.size() > 1 || !Row[0].empty()) Rows.push_back(Row); Row.assign(1, ""); }
			else if (C != '\r') Row.back() += C;
		}
		if (Row.size() > 1 || !Row[0].empty()) Rows.push_back(Row);
		return Rows;
	}
};

struct Where { double T = 0, X = 0, Y = 0, Yaw = 0, Kmh = 0; std::string Place; int Leg = 0; };      // seconds since the start, metres, radians; which part of the test, from 1
struct Due { double From = 0, To = 0; unsigned Eyes = 0; int Lamp = 0; };      // what should have been done, and between which seconds: the eyes on one of these places (Eyes::Bit); or the lamp, 1 left, -1 right, 2 off; 3: the window down
struct Fault { const Rule* R = nullptr; Where At; double Value = 0, Limit = 0; std::vector<Due> When; };

struct Sheet
{
	const Rules* Book = nullptr;
	int Pass = 70;
	int Again = 0;                              // how often it was stopped and taken up again: then it is no longer a real test
	std::vector<Fault> List;

	int Add(const char* Key, const Where& At, double Value = 0, double Limit = 0)
	{
		const Rule* R = Book ? Book->Find(Key) : nullptr;
		if (!R || R->Is == Rule::Kind::Later) { Unknown += std::string(" ") + Key; return -1; }
		List.push_back({R, At, Value, Limit, {}});
		return (int)List.size() - 1;
	}
	// The same event got worse: the heavier item takes the place of the lighter one. True when the line changed.
	bool Raise(int Case, const char* Key, double Value = 0, double Limit = 0)
	{
		Fault& F = List[(size_t)Case];
		const Rule* R = Book->Find(Key);
		if (!R || Weight(*R) < Weight(*F.R)) return false;
		const bool New = R != F.R;
		F.R = R; F.Value = Value; F.Limit = Limit;
		return New;
	}
	int Count(const std::string& Key) const { int N = 0; for (const Fault& F : List) N += F.R->Key == Key; return N; }
	// A special item that stands alone in its group costs nothing yet.
	bool Held(size_t I) const
	{
		if (List[I].R->Is != Rule::Kind::Special) return false;
		int N = 0;
		for (const Fault& F : List) N += F.R->Is == Rule::Kind::Special && F.R->Group == List[I].R->Group;
		return N < 2;
	}
	// Which one of its group this is, from 1; 0 when it is not a special item.
	int Nth(size_t I) const { int N = 0; if (List[I].R->Is == Rule::Kind::Special) for (size_t K = 0; K <= I; ++K) N += List[K].R->Is == Rule::Kind::Special && List[K].R->Group == List[I].R->Group; return N; }
	int Cost(size_t I) const { const Rule& R = *List[I].R; return R.Is == Rule::Kind::Plain || (R.Is == Rule::Kind::Special && !Held(I)) ? R.Points : 0; }
	int Score() const { int S = 100; for (size_t I = 0; I < List.size(); ++I) S -= Cost(I); return S; }
	const Fault* Ended() const { for (const Fault& F : List) if (F.R->Is == Rule::Kind::Stop) return &F; return nullptr; }
	bool Passed() const { return !Ended() && Score() >= Pass; }
	std::string Says(size_t I) const { return Fill(List[I].R->Says, List[I].Value, List[I].Limit); }
	const std::string& Missing() const { return Unknown; }      // keys that were booked but are not in the table: a mistake in the program

	static std::string Fill(const std::string& Text, double Value, double Limit)
	{
		std::string O;
		for (size_t P = 0; P < Text.size(); ++P)
		{
			if (Text[P] != '{' || P + 4 >= Text.size() || Text[P + 4] != '}') { O += Text[P]; continue; }
			char Q[32], At[32];
			const bool Real = Text[P + 1] == 'v';
			for (int N = Text[P + 3] - '0', Most = N + 2;; ++N)               // just over the limit: as many digits as it takes to see it
			{
				std::snprintf(Q, sizeof Q, "%.*f", N, Real ? Value : Limit);
				std::snprintf(At, sizeof At, "%.*f", N, Limit);
				if (!Real || N >= Most || Limit <= 0 || std::abs(Value - Limit) < 1e-6 || std::strcmp(Q, At) != 0) break;
			}
			O += Q;
			P += 4;
		}
		return O;
	}

private:
	std::string Unknown;
	static int Weight(const Rule& R) { return R.Is == Rule::Kind::Stop ? 1000 : R.Points; }
};
}
