#pragma once
// From the driver's hands and feet to the car: a steering wheel that takes time to turn, pedals that are fine at the start. No engine types.
#include <cmath>
#include "Vehicle.h"

namespace sim
{
struct SteeringWheel
{
	double Turn = 1.0, Back = 0.7;              // full locks per second, turning in and running back
	double Fine = 1.8;                          // above 1: small stick movements turn less
	double At = 0;                              // -1 (right) .. 1 (left)

	void Step(double Stick, bool Hold, double Dt)
	{
		if (Hold) return;
		const double Want = std::copysign(std::pow(std::abs(Clamp(Stick, -1, 1)), Fine), Stick);
		const bool Homing = std::abs(Want) < std::abs(At) && Want * At >= 0;
		At = Approach(At, Want, (Homing ? Back : Turn) * Dt);
	}
};

// Trigger travel 0..1 to pedal 0..1.
inline double Pedal(double Pull, double Fine) { return std::pow(Clamp(Pull, 0, 1), Fine); }

// One right foot: with both triggers pulled only the brake counts. Returns true when that happened.
inline bool OneFoot(double& Throttle, double Brake)
{
	if (Brake < 0.01 || Throttle < 0.02) return false;
	Throttle = 0;
	return true;
}
}
