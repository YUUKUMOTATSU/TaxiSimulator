#pragma once
// Where the driver's eyes rest, and when. Looking counts, not pressing a button. No engine types; seconds and degrees, right and up positive.
#include <deque>
#include <string>
#include "Json.h"

namespace sim
{
enum class See { Room, LeftMirror, RightMirror, Left, Right, BackLeft, BackRight, Dials, Ahead, Aside };

struct Glance { See At = See::Ahead; double From = 0, To = 0; };

struct Eyes
{
	double Long = 0.3;                          // seconds before a glance counts
	std::deque<Glance> Past;                    // those that counted, oldest first
	Glance Now;

	static unsigned Bit(See S) { return 1u << (unsigned)S; }
	template <class... More> static unsigned Bits(More... S) { return (0u | ... | Bit(S)); }
	static const char* Name(See S)
	{
		static const char* const N[] = {"room", "left_mirror", "right_mirror", "left", "right", "back_left", "back_right", "dials", "ahead", "aside"};
		return N[(int)S];
	}
	bool Read(const Json& J)                    // yaw from, to, pitch from, to
	{
		for (int I = 0; I < 9; ++I) { const Json& Z = J[Name((See)I)]; if (Z.A.size() != 4) return false; for (size_t K = 0; K < 4; ++K) Zone[I][K] = Z.At(K).Num(); }
		return true;
	}
	See Find(double Yaw, double Pitch) const
	{
		for (int I = 0; I < 9; ++I) if (Yaw >= Zone[I][0] && Yaw <= Zone[I][1] && Pitch >= Zone[I][2] && Pitch <= Zone[I][3]) return (See)I;
		return See::Aside;
	}
	void Reset(double T) { Past.clear(); Now = {See::Ahead, T, T}; }
	void Step(double Yaw, double Pitch, double T)
	{
		const See At = Find(Yaw, Pitch);
		if (At != Now.At) Now = {At, T, T};
		Now.To = T;
		if (Now.To - Now.From < Long - 1e-6) return;
		if (!Past.empty() && Past.back().From == Now.From && Past.back().At == At) Past.back().To = T;
		else Past.push_back(Now);
		while (Past.size() > 400) Past.pop_front();
	}
	// Did the eyes rest on one of these at some time between the two moments?
	bool Seen(unsigned Which, double From, double To = 1e18) const { for (const Glance& G : Past) if ((Which & Bit(G.At)) && G.To >= From && G.From + Long <= To + 1e-6) return true; return false; }
	// The last one of these that began before that moment.
	See Last(unsigned Which, double Before) const { See S = See::Ahead; for (const Glance& G : Past) if ((Which & Bit(G.At)) && G.From + Long <= Before + 1e-6) S = G.At; return S; }

private:
	double Zone[9][4] = {};
};
}
