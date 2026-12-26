#pragma once
// Where the driver's eyes rest, and when. Looking counts, not pressing a button. No engine types; seconds and degrees, right and up positive.
#include <cmath>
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
	static void Middle(See S, double& Yaw, double& Pitch)      // of each of them, as the driver of this car turns the head
	{
		static const double D[10][2] = {{-22, 4}, {-50, -6}, {46, -6}, {-78, 0}, {78, 0}, {-138, 0}, {128, 0}, {0, -25}, {0, 0}, {25, 0}};
		Yaw = D[(int)S][0]; Pitch = D[(int)S][1];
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

// The right stick is the driver's head: a little for the door mirror, more for the side window, all the way for over the shoulder. It comes to rest on each of them, so that a thumb can hold the eyes still.
struct Neck
{
	double Mirror = 0.15, Side = 0.5, Back = 0.9;      // how far the stick is pushed for each
	double Quick = 12;                          // of the way that is left, per second
	double Yaw = 0, Pitch = 0;
	int Rest = 0;                               // 0 ahead, 1 mirror, 2 side window, 3 over the shoulder

	// X, Y: the stick, right and up positive. Held: where a key or button looks, See::Ahead for none. Free: where the mouse has left the head.
	void Step(double X, double Y, See Held, double FreeYaw, double FreePitch, double Dt)
	{
		static const See L[4] = {See::Ahead, See::LeftMirror, See::Left, See::BackLeft}, R[4] = {See::Ahead, See::RightMirror, See::Right, See::BackRight};
		const double A = std::abs(X), Edge[4] = {0, Mirror, Side, Back};
		while (Rest < 3 && A >= Edge[Rest + 1]) ++Rest;
		while (Rest > 0 && A < Edge[Rest] - 0.06) --Rest;                     // it does not flicker between two of them
		const See At = Held != See::Ahead ? Held : (X > 0 ? R : L)[Rest];
		double ToYaw = FreeYaw, ToPitch = FreePitch;
		if (At != See::Ahead) Eyes::Middle(At, ToYaw, ToPitch);
		const double K = 1 - std::exp(-Quick * Dt);
		Yaw += (ToYaw - Yaw) * K; Pitch += (ToPitch + Y * 30 - Pitch) * K;
	}
};
}
