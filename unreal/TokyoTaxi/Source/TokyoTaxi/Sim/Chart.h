#pragma once
// A test drawn on the map of the course, as schools hand it out before the test: the line that is driven, and what there is to do on it, numbered. No engine types.
#include <cmath>
#include <string>
#include <vector>
#include "Tour.h"

namespace sim
{
struct Chart
{
	struct Pin { std::string Text; double X = 0, Y = 0; size_t At = 0; };     // something to do, where, and which point of the line that is
	std::vector<Point> Line;
	std::vector<Pin> Pins;

	static Point On(const Street& R, int Way, double S, double Left)
	{
		const double A = Way > 0 ? S : R.L - S, D = Left * Way;
		return {R.X0 + R.Cx * A - R.Cy * D, R.Y0 + R.Cy * A + R.Cx * D};
	}
	static std::vector<Point> Through(const Passage& P, int Way)
	{
		std::vector<Point> O;
		for (size_t I = 0; I < P.Middle.size(); ++I)
		{
			const Corner& C = P.Middle[I];
			if (C.R <= 0 || !I || I + 1 == P.Middle.size()) { O.push_back({C.X, C.Y}); continue; }
			// the arc that touches both sides of the corner
			const Corner &A = P.Middle[I - 1], &B = P.Middle[I + 1];
			const double Ha = std::atan2(C.Y - A.Y, C.X - A.X), Turn = Wrap(std::atan2(B.Y - C.Y, B.X - C.X) - Ha), Back = C.R * std::tan(std::abs(Turn) / 2), Side = Turn > 0 ? 1 : -1;
			const double Mx = C.X - std::cos(Ha) * Back - std::sin(Ha) * C.R * Side, My = C.Y - std::sin(Ha) * Back + std::cos(Ha) * C.R * Side;
			for (int K = 0; K <= 10; ++K) { const double H = Ha + Turn * K / 10; O.push_back({Mx + std::sin(H) * C.R * Side, My - std::cos(H) * C.R * Side}); }
		}
		if (Way < 0) std::reverse(O.begin(), O.end());
		return O;
	}
	// A bend from one heading into another, without its first point.
	static void Bow(std::vector<Point>& O, const Point& A, double Ha, const Point& B, double Hb)
	{
		const double Cx = std::cos(Ha), Cy = std::sin(Ha), Dx = std::cos(Hb), Dy = std::sin(Hb), X = B.first - A.first, Y = B.second - A.second, Den = Cx * Dy - Cy * Dx;
		const double T = std::abs(Den) > 0.2 ? (X * Dy - Y * Dx) / Den : -1, U = std::abs(Den) > 0.2 ? (X * Cy - Y * Cx) / -Den : -1;
		if (T <= 0 || U <= 0) { O.push_back(B); return; }
		const Point C{A.first + Cx * T, A.second + Cy * T};
		for (int I = 1; I <= 8; ++I) { const double K = I / 8.0, P = (1 - K) * (1 - K), Q = 2 * K * (1 - K), R = K * K; O.push_back({P * A.first + Q * C.first + R * B.first, P * A.second + Q * C.second + R * B.second}); }
	}

	void Draw(const Tour& T, const Places& Map)
	{
		Line.clear(); Pins.clear();
		const size_t N = Map.Streets.size();
		const auto Lane = [&](const Node& Q, double S) { const Street& R = Map.Streets[(size_t)Q.On]; return On(R, Q.Way, S, R.Side(Q.Way) / 2); };
		const auto Pin_ = [&](const std::string& Text, size_t At) { Pins.push_back({Text, Line[At].first, Line[At].second, At}); };
		for (const Leg_& L : T.Legs)
		{
			const Node &F = L.M.From, &G = L.M.To;
			double Ha = 0, Hb = 0;
			if ((size_t)F.On < N) { if (Line.empty()) Line.push_back(Lane(F, L.Begin)); Line.push_back(Lane(F, std::max(L.Begin, L.M.S))); Ha = Map.Streets[(size_t)F.On].Heading(F.Way); }
			else { const std::vector<Point> P = Through(*Map.Narrows[(size_t)F.On - N], F.Way); Line.insert(Line.end(), P.begin() + 1, P.end()); const Point &A = P[P.size() - 2], &B = P.back(); Ha = std::atan2(B.second - A.second, B.first - A.first); }
			if (L.Speed >= 0) { const Stretch& V = Map.Speeds[(size_t)L.Speed]; const Point P = Lane({V.On, V.Way}, (V.From + V.To) / 2); Pins.push_back({"开到 " + std::to_string((int)V.Kmh) + " 公里", P.first, P.second, Line.size() - 1}); }
			if (F.On == Map.RailOn && Map.RailOn >= 0) { const Point P{(Map.Rail.X0 + Map.Rail.X1) / 2, Line.back().second}; Pins.push_back({"道口", P.first, P.second, Line.size() - 1}); }
			if (L.Is == Leg_::Go::Halt) { Pin_("坡道中途停车", Line.size() - 1); continue; }
			if (L.Is == Leg_::Go::Pole) { Pin_("对准标杆停车", Line.size() - 1); continue; }
			Point To;
			if ((size_t)G.On < N) { To = Lane(G, L.M.ToS); Hb = Map.Streets[(size_t)G.On].Heading(G.Way); }
			else { const std::vector<Point> P = Through(*Map.Narrows[(size_t)G.On - N], G.Way); To = P[0]; Hb = std::atan2(P[1].second - P[0].second, P[1].first - P[0].first); }
			const size_t Was = Line.size();
			for (size_t I = 0; I + 1 < L.M.Via.size(); ++I)                       // half way between two of its corners it goes straight from one to the next
			{
				const Corner &A = L.M.Via[I], &B = L.M.Via[I + 1]; const double H = std::atan2(B.Y - A.Y, B.X - A.X);
				Bow(Line, Point(Line.back()), Ha, {(A.X + B.X) / 2, (A.Y + B.Y) / 2}, H); Ha = H;
			}
			Bow(Line, Point(Line.back()), Ha, To, Hb);
			if (L.M.Bend || !L.M.Side) continue;
			const std::string Side = L.M.Side > 0 ? "左转" : "右转";
			Pin_((size_t)G.On >= N ? Side + "进 " + Map.Narrows[(size_t)G.On - N]->Id : (size_t)F.On >= N ? "出口" + Side : L.M.Signal ? "信号" + Side : Side, (Was + Line.size() - 1) / 2);
		}
	}
	double Long() const { double L = 0; for (size_t I = 1; I < Line.size(); ++I) L += std::hypot(Line[I].first - Line[I - 1].first, Line[I].second - Line[I - 1].second); return L; }
	// A point so many metres along the line, and on which piece.
	Point Spot(double S, size_t& At) const
	{
		for (At = 1; At < Line.size(); ++At)
		{
			const Point &A = Line[At - 1], &B = Line[At];
			const double L = std::hypot(B.first - A.first, B.second - A.second);
			if (S <= L || At + 1 == Line.size()) { const double K = L > 1e-9 ? std::min(1.0, std::max(0.0, S / L)) : 0; return {A.first + (B.first - A.first) * K, A.second + (B.second - A.second) * K}; }
			S -= L;
		}
		return Line.empty() ? Point{0, 0} : Line[0];
	}
};
}
