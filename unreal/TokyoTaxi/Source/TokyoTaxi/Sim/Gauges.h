#pragma once
// What an examiner would read off the car: which wheel is on which kerb, how far it rolled back, how steep it stands. No engine types.
#include <cmath>
#include <vector>
#include "Vehicle.h"

namespace sim
{
enum class Contact { Clear, Touch, Up };        // beside the kerb, tyre against it, on top of it

struct WheelState
{
	Contact Is = Contact::Clear;
	double Rolled = 0;                          // metres driven since it went up
	Tread Under;
};

struct KerbEvent { int Wheel; Contact Is; int Kerb; double Kmh; Contact Was; };

struct Gauges
{
	double Against = 0.004, Away = 0.012;       // metres: closer than this touches, further than that is clear again
	double UpShare = 0.7;                       // lifted by this part of the kerb's height counts as up
	double Forget = 1.0;                        // metres forward after which rolling back starts from zero again
	WheelState Wheel[4];
	double RolledBack = 0, Forward = 0;         // metres; several small slips add up
	double Slope = 0;                           // rise per metre, nose up positive
	std::vector<KerbEvent> News;                // since the last step

	void Reset() { for (WheelState& W : Wheel) W = WheelState(); RolledBack = Forward = 0; News.clear(); Seen = false; }

	void Step(const Car& C)
	{
		News.clear();
		const double Moved = Seen ? (C.X - LastX) * std::cos(C.Yaw) + (C.Y - LastY) * std::sin(C.Yaw) : 0;
		LastX = C.X; LastY = C.Y; Seen = true;
		double Flat[4];
		for (int I = 0; I < 4; ++I)
		{
			WheelState& W = Wheel[I];
			double X, Y, A;
			const double Way = C.WheelAt(I, 0, X, Y, A) * std::abs(Moved);
			W.Under = C.Road ? C.Road->Under(X, Y, A) : Tread();
			Flat[I] = W.Under.Z - W.Under.Lift;
			const Contact Was = W.Is;
			if (W.Under.Gap > (Was == Contact::Clear ? Against : Away)) W.Is = Contact::Clear;
			else if (W.Under.Lift >= UpShare * W.Under.High) W.Is = Contact::Up;
			else if (Was == Contact::Clear || W.Under.Lift < 0.1 * W.Under.High) W.Is = Contact::Touch;       // on the way down it stays up until the tyre is back on the road
			W.Rolled = W.Is != Contact::Up ? 0 : Was == Contact::Up ? W.Rolled + Way : 0;
			if (W.Is != Was) News.push_back({I, W.Is, W.Under.Kerb, C.Kmh(), Was});
		}
		Slope = (Flat[0] + Flat[1] - Flat[2] - Flat[3]) / 2 / C.S.WheelBase;
		if (C.G == Gear::R || C.G == Gear::P) { RolledBack = Forward = 0; return; }
		if (Moved < 0) { RolledBack -= Moved; Forward = 0; }
		else if (RolledBack > 0 && (Forward += Moved) > Forget) RolledBack = Forward = 0;
	}

private:
	double LastX = 0, LastY = 0;
	bool Seen = false;
};
}
