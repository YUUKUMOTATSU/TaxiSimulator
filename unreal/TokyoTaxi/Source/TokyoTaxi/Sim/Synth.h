#pragma once
// Procedural car, rain and indicator sound; mono, one sample at a time.
#include <cmath>

namespace sim
{
struct Synth
{
	double Rate = 48000;
	// targets, written by the game thread
	double Speed = 0, Pull = 0, Rain = 0, Wet = 0, Inside = 1, Slip = 0, Bell = 0;             // Bell: how loud that of the level crossing is here
	double Rpm = -1;                             // of a petrol engine; below 0: the hybrid taxi, which works it out itself
	bool Blink = false, Horn = false;
	double Beep = 0;                             // seconds of meter tone left
	double Thud = 0;                             // a wheel or the body has just hit something, 0 to 1
	int Knocks = 0;                              // clicks of levers and switches still to come

	double Ph[11] = {}, Sm[8] = {}, Since = 0, Ring = 0, Lp[8] = {}, Tick = 0, Click = 0, Knock = 0, Wait = 0;
	unsigned Seed = 22222;

	double Noise() { Seed = Seed * 1664525u + 1013904223u; return (Seed >> 8) / 8388608.0 - 1.0; }
	double Osc(int I, double Hz) { Ph[I] += Hz / Rate; if (Ph[I] > 1) Ph[I] -= 1; return std::sin(6.28318530718 * Ph[I]); }
	double Low(int I, double X, double Hz) { Lp[I] += (X - Lp[I]) * (1 - std::exp(-6.28318530718 * Hz / Rate)); return Lp[I]; }
	double Smooth(int I, double To, double Hz = 6) { Sm[I] += (To - Sm[I]) * (Hz / Rate) * 6.283; return Sm[I]; }

	double Next()
	{
		const double V = Smooth(0, Speed), P = Smooth(1, Pull), R = Smooth(2, Rain, 1), W = Smooth(3, Wet, 1), In = Smooth(4, Inside), Sl = Smooth(5, Slip);
		// LPG engine cuts in under load or above town speed, electric whine otherwise
		const bool Own = Rpm >= 0;
		const double Turns = Smooth(6, Own ? Rpm : 0, 3), Load = P > 0 ? P : 0, On = Own ? (Turns < 500 ? Turns / 500 : 1) * 0.8 : 1 / (1 + std::exp(-(Load * 3 + V / 9 - 2.0) * 3));
		const double Rev = Own ? Turns / 30 : 21 + V * 1.35 + Load * 22;            // four cylinders fire twice a turn
		double O = On * (0.30 * Osc(0, Rev) + 0.22 * Osc(1, Rev * 2) + 0.10 * Osc(2, Rev * 3) + 0.05 * Osc(3, Rev * 4.02)) * (0.35 + 0.65 * Load);
		if (!Own) O += 0.035 * (Load + 0.15) * Osc(4, 180 + V * 52) * std::exp(-V / 14);
		const double N = Noise();
		const double Road = Low(0, N, 90 + V * 26);
		O += Road * V * (0.030 + 0.012 * W) + (N - Low(1, N, 2600)) * V * W * 0.0045 + (Low(2, N, 700) - Low(3, N, 120)) * V * V * 0.00035;
		O += R * ((N - Low(4, N, 1500)) * 0.035 + (Noise() > 0.9993 ? 0.5 * In : 0));       // drops on the roof
		O += Sl * 0.25 * Osc(5, 640 + 60 * N) * 0.6;
		if (Blink) { Tick += 1 / Rate; if (Tick > 0.36) { Tick -= 0.36; Click = 1; } } else Tick = 0.36;
		Click *= std::exp(-1 / (Rate * 0.0025));
		O += Click * 0.35 * N * In;
		if (Knocks > 0 && (Wait -= 1 / Rate) <= 0) { --Knocks; Wait = 0.045; Knock = 1; }
		Knock *= std::exp(-1 / (Rate * 0.004));
		O += Knock * 0.5 * N * In;
		if (Thud > 1e-4) { O += Thud * (0.9 * Osc(10, 52) + 2.2 * Low(6, N, 260)); Thud *= std::exp(-1 / (Rate * 0.07)); }
		const double Be = Smooth(7, Bell, 8);
		if (Be > 1e-3) { if ((Since += 1 / Rate) > 0.44) { Since = 0; Ring = 1; } Ring *= std::exp(-1 / (Rate * 0.13)); O += Be * Ring * 0.5 * (Osc(8, 742) + 0.7 * Osc(9, 1113)); }
		if (Horn) O += 0.32 * (Osc(6, 415) + Osc(7, 523) > 0 ? 1 : -1) * 0.5;
		else if (Beep > 0) { Beep -= 1 / Rate; O += 0.10 * Osc(6, 2000); }
		O = Low(5, O, In > 0.5 ? 1900 : 9000);
		return O / (1 + std::fabs(O));
	}
};
}
