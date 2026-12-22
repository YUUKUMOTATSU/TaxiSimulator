#pragma once
// Taximeter: combined time and distance tariff, Tokyo 23 wards + Musashino, Mitaka (upper limit, from 2026-04-20).
#include <algorithm>
#include <cmath>

namespace sim
{
struct Tariff
{
	int Base = 500, Add = 100;
	double BaseM = 1000, AddM = 232, SlowKmh = 10, SlowS = 85, NightFrom = 22, NightTo = 5, NightRate = 1.2;
};

enum class Flag { Vacant, Hired, Pay, Off };     // 空車 賃走 支払 回送

struct Meter
{
	Tariff T;
	Flag State = Flag::Vacant;
	double Acc = 0, Dist = 0, Slow = 0;
	int Clicks = 0;
	bool Night = false;

	void Set(Flag F)
	{
		if (F == Flag::Hired && State != Flag::Pay) { Acc = Dist = Slow = 0; Clicks = 0; }
		State = F;
	}
	bool IsNight(double Hour) const { return Hour >= T.NightFrom || Hour < T.NightTo; }

	// Returns true when the fare goes up.
	bool Run(double Metres, double Dt, double Kmh, double Hour)
	{
		if (State != Flag::Hired) return false;
		Night = IsNight(Hour);
		const double K = Night ? T.NightRate : 1.0;
		Dist += Metres;
		if (Kmh <= T.SlowKmh) { Slow += Dt; Acc += Dt / T.SlowS * T.AddM * K; }
		else Acc += Metres * K;
		const int C = std::max(0, (int)std::ceil((Acc - T.BaseM) / T.AddM - 1e-6));
		if (C <= Clicks) return false;
		Clicks = C;
		return true;
	}
	int Fare() const { return State == Flag::Vacant || State == Flag::Off ? 0 : T.Base + Clicks * T.Add; }
};
}
