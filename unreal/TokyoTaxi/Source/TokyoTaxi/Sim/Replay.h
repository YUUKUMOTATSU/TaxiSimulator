#pragma once
// A drive read back from its record (Record.h), to be looked at again: where the car was at any time, what the driver looked at, which lamp and pedals were used, and every mistake with the moment when something was forgotten. The drive that has just ended and the files of earlier ones go the same way. No engine types.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "Record.h"

namespace sim
{
struct Sample
{
	double T = 0, X = 0, Y = 0, Yaw = 0, Kmh = 0, Wheel = 0, Throttle = 0, Brake = 0;      // metres, radians; the steering wheel in degrees
	Gear G = Gear::P;
	bool Hand = true, Belt = true, Window = false, Door = false, Alarm = false;
	Lamp Slope = Lamp::Green;                   // the lamp on the slope
	int Blinker = 0, Key = 2;                   // 1 left, -1 right; 0 off, 1 on, 2 the engine runs
	See Eyes = See::Ahead; double Look = 0, Nod = 0;
	double Clock = 0;                           // of the signals
	bool Told = false; std::vector<Mover> Them; // this line says where the others are
};

struct Miss                                     // one line of the sheet
{
	double T = 0, X = 0, Y = 0, Yaw = 0, Kmh = 0, Value = 0, Limit = 0, From = 0, To = 0;
	std::string Points, Name, Says, Article, Place, Key;
	const Rule* R = nullptr;
	bool Hint = false;
	int Cost = 0;                               // points; what ends the test counts as much as may be lost at all
	std::vector<Due> When;
};

struct Span { double From = 0, To = 0; int What = 0; };

struct Replay
{
	std::string Kind, Course, Name, When, Result;      // 模拟考试 or 练习; where; from which place; the date
	int Score = 100, Pass = 70;
	std::vector<Miss> Misses;                    // first those that cost points, then the advice, each in the order of the drive
	std::vector<Sample> Way;

	bool Read(const std::string& Text, const Rules& Book)
	{
		*this = Replay();
		enum class Part { Head, Faults, Hints, Drive } In = Part::Head;
		size_t P = Text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
		for (int Line = 0; P < Text.size(); ++Line)
		{
			const size_t E = std::min(Text.find('\n', P), Text.size());
			std::vector<std::string> F(1);
			for (size_t I = P; I < E; ++I) if (Text[I] == '\t') F.emplace_back(); else if (Text[I] != '\r') F.back() += Text[I];
			P = E + 1;
			if (Line == 0) { Kind = F[0]; if (F.size() > 3) { Course = F[1]; Name = F[2]; When = F[3]; } if (F.size() > 4) { Night = F[4].find("夜") != std::string::npos; Rain = F[4].find("雨") != std::string::npos; } continue; }
			if (F[0] == "得分" && F.size() > 5) { Score = std::atoi(F[1].c_str()); Pass = std::atoi(F[3].c_str()); Result = F[5]; continue; }
			if (F[0] == "[扣分]") { In = Part::Faults; continue; }
			if (F[0] == "[提醒]") { In = Part::Hints; continue; }
			if (F[0] == "[行驶]") { In = Part::Drive; continue; }
			if (F[0].empty() || F[0][0] < '0' || F[0][0] > '9') continue;      // headings
			if (In == Part::Drive) Drive(F); else if (In != Part::Head) Fault_(F, Book, In == Part::Hints);
		}
		return !Way.empty();
	}

	bool Night = false, Rain = false;
	double Start() const { return Way.empty() ? 0 : Way.front().T; }
	double End() const { return Way.empty() ? 0 : Way.back().T; }
	// What there is to see of a mistake.
	double From(const Miss& S) const { return std::max(Start(), std::min(S.From, End() - 0.2)); }
	double To(const Miss& S) const { return std::max(From(S) + 0.1, std::min(S.To, End())); }

	// The car at that time, between two lines of the record. Where it was put somewhere else it jumps.
	Sample At(double T) const
	{
		if (Way.empty()) return {};
		const size_t I = Before(T);
		Sample S = Way[I];
		if (I + 1 >= Way.size() || T <= S.T) return S;
		const Sample& N = Way[I + 1];
		if (std::hypot(N.X - S.X, N.Y - S.Y) > 3 || N.T - S.T > 1) return S;
		const double K = std::clamp((T - S.T) / std::max(N.T - S.T, 1e-6), 0.0, 1.0);
		const auto Mix = [K](double A, double B) { return A + (B - A) * K; };
		S.T = T;
		S.X = Mix(S.X, N.X); S.Y = Mix(S.Y, N.Y); S.Yaw += Wrap(N.Yaw - S.Yaw) * K; S.Kmh = Mix(S.Kmh, N.Kmh); S.Wheel = Mix(S.Wheel, N.Wheel);
		S.Throttle = Mix(S.Throttle, N.Throttle); S.Brake = Mix(S.Brake, N.Brake); S.Look = Mix(S.Look, N.Look); S.Nod = Mix(S.Nod, N.Nod); S.Clock = N.Clock >= S.Clock ? Mix(S.Clock, N.Clock) : S.Clock;
		return S;
	}
	// The others at that time, between two lines that tell of them.
	std::vector<Mover> Others(double T) const
	{
		if (Way.empty()) return {};
		size_t A = Before(T), B = A + 1;
		while (A > 0 && !Way[A].Told && T - Way[A].T < 1) --A;
		while (B < Way.size() && !Way[B].Told && Way[B].T - T < 1) ++B;
		std::vector<Mover> O = Way[A].Them;
		if (B >= Way.size() || !Way[B].Told || Way[B].T - Way[A].T > 1) return O;
		const double Long = Way[B].T - Way[A].T, K = std::clamp((T - Way[A].T) / std::max(Long, 1e-6), 0.0, 1.0);
		size_t Was = A; while (Was > 0 && (Was == A || !Way[Was].Told)) --Was;
		for (Mover& M : O)
		{
			bool Stays = false;
			for (const Mover& N : Way[B].Them)
			{
				if (N.Id != M.Id || N.Walks != M.Walks || std::hypot(N.X - M.X, N.Y - M.Y) > 5) continue;
				M.V = std::hypot(N.X - M.X, N.Y - M.Y) / std::max(Long, 1e-6);
				M.X += (N.X - M.X) * K; M.Y += (N.Y - M.Y) * K; M.Yaw += Wrap(N.Yaw - M.Yaw) * K;
				Stays = true;
				break;
			}
			if (Stays || Was == A || !Way[Was].Told || Way[A].T - Way[Was].T > 1) continue;
			for (const Mover& N : Way[Was].Them)                              // out of sight by the next line: it goes on as it came
				if (N.Id == M.Id && N.Walks == M.Walks && std::hypot(N.X - M.X, N.Y - M.Y) < 5) { const double F = (T - Way[A].T) / std::max(Way[A].T - Way[Was].T, 1e-6); M.V = std::hypot(N.X - M.X, N.Y - M.Y) / std::max(Way[A].T - Way[Was].T, 1e-6); M.X += (M.X - N.X) * F; M.Y += (M.Y - N.Y) * F; break; }
		}
		return O;
	}
	size_t Before(double T) const { const auto I = std::upper_bound(Way.begin(), Way.end(), T, [](double V, const Sample& S) { return V < S.T; }); return I == Way.begin() ? 0 : (size_t)(I - Way.begin()) - 1; }

	// For how long something was the same: where the eyes were (without looking ahead), the lamp, the handbrake.
	template <class Of> std::vector<Span> Spans(double From, double To, int None, Of What) const
	{
		std::vector<Span> O;
		for (size_t I = Before(From); I < Way.size() && Way[I].T < To; ++I)
		{
			const int V = What(Way[I]);
			const double A = std::max(From, Way[I].T), B = std::min(To, I + 1 < Way.size() ? Way[I + 1].T : Way[I].T + 0.1);
			if (V == None || B <= A) continue;
			if (!O.empty() && O.back().What == V && A - O.back().To < 0.15) O.back().To = B; else O.push_back({A, B, V});
		}
		return O;
	}
	std::vector<Span> Looks(double From, double To) const { return Spans(From, To, (int)See::Ahead, [](const Sample& S) { return (int)S.Eyes; }); }
	std::vector<Span> Lamps(double From, double To) const { return Spans(From, To, 0, [](const Sample& S) { return S.Blinker; }); }
	std::vector<Span> Hands(double From, double To) const { return Spans(From, To, 0, [](const Sample& S) { return S.Hand ? 1 : 0; }); }
	// Was this done in time?
	bool Done(const Due& D, double Long = 0.25) const
	{
		if (D.Lamp == 2) return Lamps(D.From, D.To).empty();
		if (D.Lamp == 3) return At(D.To).Window;
		if (D.Lamp) { double N = 0; for (const Span& S : Lamps(D.From, D.To)) if (S.What == D.Lamp) N += S.To - S.From; return N > D.To - D.From - 0.3; }
		for (const Span& S : Looks(D.From, D.To)) if ((D.Eyes & Eyes::Bit((See)S.What)) && S.To - S.From >= Long) return true;
		return false;
	}

private:
	static double Num(const std::vector<std::string>& F, size_t I) { return I < F.size() ? std::atof(F[I].c_str()) : 0; }
	static See Find(const std::string& Name) { for (int I = 0; I < 10; ++I) if (Name == Eyes::Name((See)I)) return (See)I; return See::Ahead; }
	void Drive(const std::vector<std::string>& F)
	{
		if (F.size() < 19) return;
		Sample S;
		S.T = Num(F, 0); S.X = Num(F, 1); S.Y = Num(F, 2); S.Yaw = Num(F, 3) / 57.29577951308232; S.Kmh = Num(F, 4); S.Wheel = Num(F, 5); S.Throttle = Num(F, 6); S.Brake = Num(F, 7);
		S.G = (Gear)std::max(0, GearOf(F[8]));
		S.Hand = Num(F, 9) > 0; S.Blinker = (int)Num(F, 10); S.Eyes = Find(F[11]); S.Look = Num(F, 12); S.Nod = Num(F, 13);
		S.Key = F[14] == "run" ? 2 : F[14] == "on" ? 1 : 0; S.Belt = Num(F, 15) > 0; S.Window = Num(F, 16) > 0; S.Door = Num(F, 17) > 0; S.Clock = Num(F, 18); S.Alarm = (int)Num(F, 19) % 2 > 0; S.Slope = (Lamp)(int)Clamp((int)Num(F, 19) / 2, 0, 2);
		S.Told = F.size() > 20 && !F[20].empty();
		if (S.Told)
			for (const char* P = F[20].c_str(); *P && *P != '-';)
			{
				char* E = nullptr;
				double V[5] = {};
				for (double& N : V) { N = std::strtod(P, &E); if (E == P) break; P = *E == ',' || *E == ';' ? E + 1 : E; }
				if (E == P) break;
				Mover M;
				M.Id = (int)V[0] % 100; M.Walks = V[0] >= 100; M.X = V[1]; M.Y = V[2]; M.Yaw = V[3] / 57.29577951308232; M.Lamp = ((int)V[4] & 1) ? 1 : ((int)V[4] & 2) ? -1 : 0; M.Brakes = ((int)V[4] & 4) != 0;
				if (M.Walks) M.L = M.W = 0.5;
				S.Them.push_back(M);
			}
		if (Way.empty() || S.T >= Way.back().T) Way.push_back(S);
	}
	void Fault_(const std::vector<std::string>& F, const Rules& Book, bool Hint)
	{
		if (F.size() < 14) return;
		Miss S;
		S.T = Num(F, 0); S.Points = F[1]; S.Name = F[2]; S.Says = F[3]; S.Article = F[4]; S.Place = F[5]; S.X = Num(F, 6); S.Y = Num(F, 7); S.Yaw = Num(F, 8) / 57.29577951308232; S.Kmh = Num(F, 9); S.Value = Num(F, 10); S.Limit = Num(F, 11); S.From = Num(F, 12); S.To = Num(F, 13);
		S.Hint = Hint;
		if (F.size() > 14) S.R = Book.Find(F[14]);
		if (!S.R) for (const Rule& R : Book.All) if (R.Zh == S.Name && Record::Article(R) == S.Article) { S.R = &R; break; }      // a record from before the rule was written down
		if (S.R) S.Key = S.R->Key;
		if (!Hint) S.Cost = F[1].size() > 1 && F[1][0] == '-' ? std::atoi(F[1].c_str() + 1) : S.R && S.R->Is == Rule::Kind::Stop ? 100 - Pass : 0;
		if (F.size() > 15) Dues(F[15], S.When);
		Misses.push_back(S);
	}
	static void Dues(const std::string& Text, std::vector<Due>& To)
	{
		for (size_t P = 0; P < Text.size();)
		{
			const size_t E = std::min(Text.find("; ", P), Text.size()), Gap = Text.find(' ', P);
			if (Gap >= E) return;
			Due D;
			char* Next = nullptr;
			D.From = std::strtod(Text.c_str() + P, &Next);
			if (*Next != '-') return;
			D.To = std::strtod(Next + 1, nullptr);
			for (size_t I = Gap + 1; I < E;)
			{
				const size_t K = std::min(Text.find('|', I), E);
				const std::string W = Text.substr(I, K - I);
				if (W == "lamp_left") D.Lamp = 1; else if (W == "lamp_right") D.Lamp = -1; else if (W == "lamp_off") D.Lamp = 2; else if (W == "window_down") D.Lamp = 3; else D.Eyes |= Eyes::Bit(Find(W));
				I = K + 1;
			}
			To.push_back(D);
			P = E + 2;
		}
	}
};
}
