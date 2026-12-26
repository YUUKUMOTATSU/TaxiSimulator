#pragma once
// Bell, lamps and arms of the level crossing. No train comes at a driving school: it rings for a while now and then, so that waiting is practised too.
#include <algorithm>
#include <cmath>

namespace sim
{
struct Crossing
{
	enum class Mode { Off, On, Sometimes } Is = Mode::Sometimes;
	double Quiet = 25, Rang = 0;                // seconds until it rings by itself; how long it has been ringing, 0: not at all
	double Arm = 1;                             // 1 upright, 0 across the road
	unsigned Seed = 1;
	static constexpr double Long = 16, Late = 4, Swing = 3.5, Grace = 1.5;

	bool Rings() const { return Rang > 0; }
	// Nobody may go in. Who was on the way in when it began has done nothing wrong.
	bool Closed() const { return Rang > Grace || Arm < 0.6; }
	int Lamp() const { return !Rings() ? 0 : std::fmod(Rang, 1.0) < 0.5 ? 1 : 2; }
	void Begin() { if (!Rings()) Rang = 1e-6; }
	void Set(Mode To) { Is = To; Rang = To == Mode::On ? 10 : 0; Arm = To == Mode::On ? 0 : 1; }

	// Near: a car is so close that it could not stop any more; it does not begin then.
	void Step(double Dt, bool Near)
	{
		if (Rings()) { Rang += Dt; if (Is != Mode::On && Rang > Long) { Rang = 0; Seed = Seed * 1103515245u + 12345u; Quiet = 40 + (Seed >> 16) % 36; } }
		else if (Is == Mode::Sometimes && (Quiet -= Dt) <= 0 && !Near) Begin();
		Arm = std::clamp(Arm + (Rang > Late ? -Dt : Dt) / Swing, 0.0, 1.0);
	}
};
}
