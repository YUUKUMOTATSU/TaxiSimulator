#pragma once
// What the instruments and warning lamps of the school car show, and its start button. No engine types.
#include <cmath>
#include "Vehicle.h"

namespace sim
{
struct Dash
{
	enum class Power { Off, On, Run };          // button once without the brake: electricity; with the brake: engine
	Power Key = Power::Run;
	bool Belt = true, Door = false, Window = false;      // belt fastened; the driver's door open, their window down
	double Idle = 750, Rpm = 750;               // engine speed
	double Trip = 0;                            // metres
	double Kmh = 0, Fuel = 0.7;                 // as the needles stand: speed, tank 0..1

	bool Live() const { return Key != Power::Off; }
	bool Runs() const { return Key == Power::Run; }
	bool LampBrake(bool bHand) const { return Live() && bHand; }
	bool LampBelt() const { return Live() && !Belt; }
	bool LampDoor() const { return Live() && Door; }
	bool LampEngine() const { return Key == Power::On; }                      // engine, oil and battery: lit until the engine runs

	enum class Press { Started, Stopped, Power, NeedBrake, NeedP };
	// The start button. The engine starts only with the foot on the brake and the selector in P or N, and stops only in P at rest.
	Press Button(const Car& C, double Brake)
	{
		if (Key == Power::Run)
		{
			if (C.G != Gear::P || C.Speed() > 0.1) return Press::NeedP;
			Key = Power::Off;
			return Press::Stopped;
		}
		if (Brake > 0.05)
		{
			if (C.G != Gear::P && C.G != Gear::N) return Press::NeedP;
			Key = Power::Run;
			Rpm = 1300;                                                       // a cold engine catches with a small swing
			return Press::Started;
		}
		const bool Was = Key == Power::On;
		Key = Was ? Power::Off : Power::On;
		return Was ? Press::Stopped : Press::NeedBrake;
	}

	void Step(const Car& C, double Throttle, double Dt)
	{
		const double Sp = std::abs(C.U), Drive = Drives(C.G) || C.G == Gear::R ? 1 : 0;
		const double Want = !Runs() ? 0 : Idle + Throttle * (Drive > 0 ? 2800 : 3600) + Drive * std::max(0.0, std::min(Sp, 30.0) - 2) * 32 + (C.G == Gear::B ? 700 * Clamp((Sp - 1.4) / 1.2, 0, 1) : 0);
		Rpm += (Want - Rpm) * std::min(1.0, Dt * (Want > Rpm ? 3.5 : 2.2));
		Kmh += ((Live() ? Sp * 3.6 : 0) - Kmh) * std::min(1.0, Dt * 9);
		Trip += Sp * Dt;
	}
};
}
