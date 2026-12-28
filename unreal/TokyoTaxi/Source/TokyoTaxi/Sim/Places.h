#pragma once
// The parts of the course the examiner knows: streets, crossings with their stop lines, bends, stretches with a speed, obstacles, poles, the level crossing. From "judge" in Content/Exam/<name>.json. No engine types.
#include "Course.h"

namespace sim
{
struct Street                                   // straight, with a line in its middle; drive on the left
{
	std::string Id;
	double X0 = 0, Y0 = 0, X1 = 1, Y1 = 0, Lw = 3.5, Rw = 3.5, L = 1, Cx = 1, Cy = 0;      // Lw, Rw: how wide it is to the left and right of that line, for its own direction
	double Along(double X, double Y, int Way) const { const double S = (X - X0) * Cx + (Y - Y0) * Cy; return Way > 0 ? S : L - S; }
	double Left(double X, double Y, int Way) const { return ((Y - Y0) * Cx - (X - X0) * Cy) * Way; }      // of its middle line
	double Heading(int Way) const { return std::atan2(Cy * Way, Cx * Way); }
	double Side(int Way) const { return Way > 0 ? Lw : Rw; }        // the half that belongs to those who drive that way
	bool Holds(double X, double Y, double More = 0) const { const double D = Left(X, Y, 1); return D < Lw + More && D > -Rw - More; }
	bool Wide() const { return std::max(Lw, Rw) > 4.2; }            // the outer road, not one between the blocks
};

struct Arm                                      // the side of a crossing where a street or a narrow passage joins it, as it looks to somebody driving in
{
	bool Is = false, Stop = false, Blind = false;
	int On = -1, Way = 1;                       // the street
	double Edge = 0;                            // where the crossing begins, metres along the street
	const Passage* Narrow = nullptr;
};
struct Junction                                 // sides and headings: 0 east, 1 north, 2 west, 3 south
{
	std::string Id;
	double X0 = 0, Y0 = 0, X1 = 0, Y1 = 0, Mx = 0, My = 0;      // Mx, My: where the middle lines meet
	Arm Arms[4];
	bool Tight = false;                         // at the mouth of a narrow passage
	bool Inside(double X, double Y) const { return X > X0 && X < X1 && Y > Y0 && Y < Y1; }
};
struct StopLine { enum class Kind { Sign, Signal, Rail } Is = Kind::Sign; int On = -1, Way = 1; double S = 0; std::string Phase, Place; bool Alone = false; };      // S: its near edge; Alone: at no crossing
struct Box { std::string Id; double X0 = 0, Y0 = 0, X1 = 0, Y1 = 0; bool Inside(double X, double Y) const { return X > X0 && X < X1 && Y > Y0 && Y < Y1; } };
struct Stretch { std::string Id; int On = -1, Way = 1; double From = 0, To = 0, Kmh = 0; bool Told = false; };      // Told: the examiner names the speed
struct Block { std::string Id; int On = -1; double From = 0, To = 0, Gap = 0.5; std::vector<size_t> Things; int Side = 1; };        // From, To: along the street in its own direction; Side: 1 = in the way of those who drive in that direction, -1 = of the others
struct Berth { std::string Id; int On = -1, Way = 1; double Pole = 0; };                                              // where to stop: the bumper level with the pole

struct Places
{
	std::vector<Street> Streets;
	std::vector<Junction> Junctions;
	std::vector<StopLine> Lines;
	std::vector<Box> Bends;
	std::vector<Stretch> Speeds;
	std::vector<Block> Blocks;
	std::vector<Berth> Berths;
	std::vector<const Passage*> Narrows;
	std::vector<Solid> Zebras;
	Box Rail;
	int RailOn = -1;

	int Find(const std::string& Id) const { for (size_t I = 0; I < Streets.size(); ++I) if (Streets[I].Id == Id) return (int)I; return -1; }

	// C must stay where it is: the narrow passages are looked up in it.
	bool Read(const std::string& Text, const Course& C, std::string& Error)
	{
		*this = Places();
		Json All;
		if (!Json::Parse(Text, All, Error)) return false;
		const Json& J = All["judge"];
		std::string Wrong;
		const auto Street_ = [&](const Json& O) { const int I = Find(O["street"].Text()); if (I < 0) Wrong += " " + O["id"].Text() + " has no street;"; return I; };
		for (const Json& O : J["streets"].A)
		{
			Street S;
			S.Id = O["id"].Text(); S.X0 = O["from"].At(0).Num(); S.Y0 = O["from"].At(1).Num(); S.X1 = O["to"].At(0).Num(); S.Y1 = O["to"].At(1).Num(); const Json& H = O["half"]; S.Lw = H.Is == Json::Kind::List ? H.At(0).Num() : H.Num(3.5); S.Rw = H.Is == Json::Kind::List ? H.At(1).Num() : S.Lw;
			S.L = std::hypot(S.X1 - S.X0, S.Y1 - S.Y0);
			if (S.L < 1) { Wrong += " street " + S.Id + ";"; continue; }
			S.Cx = (S.X1 - S.X0) / S.L; S.Cy = (S.Y1 - S.Y0) / S.L;
			Streets.push_back(S);
		}
		const double Paint = J["line_width"].Num(0.45) / 2;
		static const char* const Sides[4] = {"E", "N", "W", "S"};
		for (const Json& O : J["junctions"].A)
		{
			Junction K = Square(O["id"].Text(), O["box"]);
			for (int I = 0; I < 4; ++I)
			{
				const Json& A = O["arms"][Sides[I]];
				if (A.Is != Json::Kind::Object) continue;
				if (!Join(K, I)) { Wrong += " " + K.Id + " has no street in the " + Sides[I] + ";"; continue; }
				Arm& M = K.Arms[I];
				M.Stop = A["stop"].Num() != 0; M.Blind = A["blind"].Num() != 0;
				if (!A.Has("line")) continue;
				const Street& S = Streets[(size_t)M.On];
				const double At = A["line"].Num(), X = I % 2 ? K.Mx : At, Y = I % 2 ? At : K.My;
				Lines.push_back({A.Has("phase") ? StopLine::Kind::Signal : StopLine::Kind::Sign, M.On, M.Way, S.Along(X, Y, M.Way) - Paint, A["phase"].Text(), K.Id});
			}
			Junctions.push_back(K);
		}
		for (const Json& O : J["narrows"].A)
		{
			const Passage* P = C.Find(O.Text());
			if (!P || P->Middle.size() < 2) { Wrong += " no passage " + O.Text() + ";"; continue; }
			Narrows.push_back(P);
			for (const bool In : {true, false})      // both mouths are crossings with the street in front of them
			{
				const Corner &E = In ? P->Middle.front() : P->Middle.back(), &B = In ? P->Middle[1] : P->Middle[P->Middle.size() - 2];
				const double Dx = E.X - B.X, Dy = E.Y - B.Y, D = std::hypot(Dx, Dy);      // outwards
				const int Out = (int)std::lround(std::atan2(Dy, Dx) / 1.5707963267949 + 4) % 4, Side = (Out + 2) % 4;
				Junction K;
				K.Id = P->Id + (In ? "入口" : "出口"); K.Tight = true;
				for (const Street& S : Streets)
				{
					const double A = S.Along(E.X + Dx / D, E.Y + Dy / D, 1);
					if (!S.Holds(E.X + Dx / D, E.Y + Dy / D) || A < 0 || A > S.L || std::abs(S.Cx * Dx / D + S.Cy * Dy / D) > 0.5) continue;
					const double Wide = (S.Lw + S.Rw) / 2, Off = (S.Lw - S.Rw) / 2, Hx = std::abs(S.Cx) * 1.5 + std::abs(S.Cy) * Wide, Hy = std::abs(S.Cy) * 1.5 + std::abs(S.Cx) * Wide, X = S.X0 + S.Cx * A - S.Cy * Off, Y = S.Y0 + S.Cy * A + S.Cx * Off;
					K.X0 = X - Hx; K.X1 = X + Hx; K.Y0 = Y - Hy; K.Y1 = Y + Hy;
				}
				K.Mx = (K.X0 + K.X1) / 2; K.My = (K.Y0 + K.Y1) / 2;
				if (K.X1 <= K.X0) { Wrong += " " + K.Id + " meets no street;"; continue; }
				Join(K, (Side + 1) % 4); Join(K, (Side + 3) % 4);
				K.Arms[Side].Is = true; K.Arms[Side].Narrow = P;
				Junctions.push_back(K);
			}
		}
		for (const Json& O : J["bends"].A) { const Junction K = Square(O["id"].Text(), O["box"]); Bends.push_back({K.Id, K.X0, K.Y0, K.X1, K.Y1}); }
		for (const Json& O : J["speeds"].A)
		{
			Stretch S;
			S.Id = O["id"].Text(); S.On = Street_(O); S.Kmh = O["kmh"].Num(); S.Told = O["told"].Num() != 0;
			if (S.On < 0) continue;
			const Street& R = Streets[(size_t)S.On];
			const double A = R.Along(O["from"].At(0).Num(), O["from"].At(1).Num(), 1), B = R.Along(O["to"].At(0).Num(), O["to"].At(1).Num(), 1);
			S.Way = B > A ? 1 : -1; S.From = S.Way > 0 ? A : R.L - A; S.To = S.Way > 0 ? B : R.L - B;
			Speeds.push_back(S);
		}
		for (const Json& O : J["obstacles"].A)
		{
			Block B;
			const Junction K = Square("", O["box"]);
			B.Id = O["id"].Text(); B.On = Street_(O); B.Gap = O["gap"].Num(0.5);
			if (B.On < 0) continue;
			B.From = 1e9; B.To = -1e9;
			for (size_t I = 0; I < C.Solids.size(); ++I)
			{
				const Solid& S = C.Solids[I];
				if (!K.Inside(S.X, S.Y)) continue;
				B.Things.push_back(I);
				const double A = Streets[(size_t)B.On].Along(S.X, S.Y, 1), H = std::hypot(S.L, S.W) / 2;
				B.From = std::min(B.From, A - H); B.To = std::max(B.To, A + H);
			}
			double Left = 0;
			for (const size_t I : B.Things) Left += Streets[(size_t)B.On].Left(C.Solids[I].X, C.Solids[I].Y, 1);
			B.Side = Left < 0 ? -1 : 1;
			if (B.Things.empty()) Wrong += " nothing stands at " + B.Id + ";";
			Blocks.push_back(B);
		}
		for (const Json& O : J["berths"].A)
		{
			Berth B;
			B.Id = O["id"].Text(); B.On = Street_(O); B.Way = O["way"].Num(1) < 0 ? -1 : 1;
			if (B.On < 0) continue;
			B.Pole = Streets[(size_t)B.On].Along(O["pole"].At(0).Num(), O["pole"].At(1).Num(), B.Way);
			Berths.push_back(B);
		}
		for (const Json& O : J["lines"].A)                                    // away from the crossings
		{
			const int On = Street_(O), Way = O["way"].Num(1) < 0 ? -1 : 1;
			if (On >= 0) Lines.push_back({O.Has("phase") ? StopLine::Kind::Signal : StopLine::Kind::Sign, On, Way, Streets[(size_t)On].Along(O["at"].At(0).Num(), O["at"].At(1).Num(), Way) - Paint, O["phase"].Text(), O["id"].Text(), true});
		}
		if (J.Has("rail"))
		{
			const Json& O = J["rail"];
			const Junction K = Square(O["id"].Text(), O["box"]);
			Rail = {K.Id, K.X0, K.Y0, K.X1, K.Y1};
			RailOn = Street_(O);
			for (size_t I = 0; I < 2 && RailOn >= 0; ++I)      // seen by somebody driving along the street, and against it
			{
				const int Way = I ? -1 : 1;
				Lines.push_back({StopLine::Kind::Rail, RailOn, Way, Streets[(size_t)RailOn].Along(O["lines"].At(I).At(0).Num(), O["lines"].At(I).At(1).Num(), Way) - Paint, "", K.Id});
			}
		}
		for (const Json& O : All["zebras"].A)
		{
			const double X0 = O["from"].At(0).Num(), Y0 = O["from"].At(1).Num(), X1 = O["to"].At(0).Num(), Y1 = O["to"].At(1).Num();
			Zebras.push_back({"人行横道", (X0 + X1) / 2, (Y0 + Y1) / 2, std::atan2(Y1 - Y0, X1 - X0), std::hypot(X1 - X0, Y1 - Y0), O["width"].Num(3), 0, 0});
		}
		Error = Wrong;
		return Wrong.empty();
	}

private:
	static Junction Square(const std::string& Id, const Json& B) { Junction K; K.Id = Id; K.X0 = B.At(0).Num(); K.Y0 = B.At(1).Num(); K.X1 = B.At(2).Num(); K.Y1 = B.At(3).Num(); K.Mx = (K.X0 + K.X1) / 2; K.My = (K.Y0 + K.Y1) / 2; return K; }
	bool Join(Junction& K, int Side) const
	{
		const double X = Side == 0 ? K.X1 : Side == 2 ? K.X0 : (K.X0 + K.X1) / 2, Y = Side == 1 ? K.Y1 : Side == 3 ? K.Y0 : (K.Y0 + K.Y1) / 2;
		const double Hx = Side == 0 ? -1 : Side == 2 ? 1 : 0, Hy = Side == 1 ? -1 : Side == 3 ? 1 : 0;      // heading of somebody driving in
		for (size_t I = 0; I < Streets.size(); ++I)
		{
			const Street& S = Streets[I];
			const double Same = S.Cx * Hx + S.Cy * Hy, A = S.Along(X, Y, 1);
			if (std::abs(Same) < 0.7 || std::abs(S.Left(X, Y, 1)) > 1 || A < -0.5 || A > S.L + 0.5) continue;
			Arm& M = K.Arms[Side];
			M.Is = true; M.On = (int)I; M.Way = Same > 0 ? 1 : -1; M.Edge = S.Along(X, Y, M.Way);
			if (Side % 2) K.Mx = S.X0 + S.Cx * A; else K.My = S.Y0 + S.Cy * A;
			return true;
		}
		return false;
	}
};
}
