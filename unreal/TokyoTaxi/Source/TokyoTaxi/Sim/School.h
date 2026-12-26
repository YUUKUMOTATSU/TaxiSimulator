#pragma once
// From the published numbers of a car (Content/Exam/school_car.json) to what the driving model needs. No engine types.
#include <cmath>
#include "Vehicle.h"

namespace sim
{
struct CarNumbers
{
	double WheelBase = 0, TrackFront = 0, TrackRear = 0, Tyre = 0;            // metres
	double Mass = 0, Nose = 0;                                                // kilograms, share of them on the front axle
	double Turning = 0, Turns = 0;                                            // smallest radius of the outer front wheel; steering wheel from lock to lock
	double Power = 0, Traction = 0, Creep = 0, CreepTo = 0;                 // newtons at rest, and the speed (m/s) at which nothing is left of them
};

inline CarSpec SpecOf(const CarNumbers& N)
{
	CarSpec S;
	S.WheelBase = N.WheelBase; S.Track = (N.TrackFront + N.TrackRear) / 2; S.Tyre = N.Tyre;
	S.Mass = N.Mass;
	S.Front = N.WheelBase * (1 - N.Nose);                                     // from the centre of gravity to the front axle
	S.CgHeight = 0.54;
	S.Inertia = 0.9 * N.Mass * S.Front * (N.WheelBase - S.Front);
	S.StiffFront = N.Mass * 9.81 * N.Nose * 10; S.StiffRear = N.Mass * 9.81 * (1 - N.Nose) * 12.5;
	S.Power = N.Power; S.Traction = N.Traction; S.Creep = N.Creep; S.CreepTo = N.CreepTo;
	S.DragArea = 0.60;
	const double Middle = std::sqrt(N.Turning * N.Turning - N.WheelBase * N.WheelBase) - S.Track / 2;     // of the rear axle's middle
	S.MaxSteer = std::atan(N.WheelBase / Middle);
	S.SteerRatio = N.Turns * 3.14159265358979 / S.MaxSteer;
	return S;
}
}
