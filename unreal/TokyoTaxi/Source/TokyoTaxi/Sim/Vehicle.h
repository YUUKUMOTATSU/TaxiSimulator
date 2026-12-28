#pragma once
// Car dynamics without any engine types, so they can be tested on their own (unreal/tests).
// Metres, seconds, radians. x forward, y left, yaw counter-clockwise.
#include <algorithm>
#include <cmath>
#include <string>

namespace sim
{
inline double Clamp(double V, double A, double B) { return V < A ? A : V > B ? B : V; }
inline double Approach(double V, double To, double Step) { return V < To ? std::min(V + Step, To) : std::max(V - Step, To); }
inline double Wrap(double A) { while (A > 3.14159265358979) A -= 6.28318530717959; while (A < -3.14159265358979) A += 6.28318530717959; return A; }

struct CarSpec                                  // JPN TAXI class hybrid van
{
	double Mass = 1480, Inertia = 2250, WheelBase = 2.75, Front = 1.28, Track = 1.46, CgHeight = 0.62;
	double Power = 73500, Traction = 4600, Creep = 1000, CreepTo = 1.7, DragArea = 0.84, Rolling = 0.012;
	double MaxSteer = 0.61, SteerRatio = 15.0;  // 5.3 m turning radius
	double StiffFront = 78000, StiffRear = 92000;
	double Tyre = 0.305;
};

struct CarInput
{
	double Throttle = 0, Brake = 0, Steer = 0;  // 0..1, 0..1, -1 (right) .. 1 (left)
	bool HandBrake = false, Keys = false;       // Keys: digital steering, smoothed and limited with speed
};

enum class Gear { P, R, N, D, B };          // B: like D, but the engine holds the car back
inline constexpr const char* GearName(Gear G) { constexpr const char* Names[] = {"P", "R", "N", "D", "B"}; return Names[(int)G]; }
inline int GearOf(const std::string& Name) { for (int I = 0; I < 5; ++I) if (Name == GearName((Gear)I)) return I; return -1; }
inline bool Drives(Gear G) { return G == Gear::D || G == Gear::B; }

// What one wheel stands on. Lift is the part of the height that comes from a kerb, in metres.
struct Tread
{
	double Z = 0, Lift = 0;                                 // Z includes Lift
	double Gap = 1e9;                                       // from the tyre to the nearest kerb; below 0: it touches or is up
	int Kerb = -1;                                          // which kerb that is
	double High = 0;                                        // and how high it stands
};
struct Ground { virtual ~Ground() = default; virtual Tread Under(double X, double Y, double Yaw) const = 0; };

struct Car
{
	CarSpec S;
	double X = 0, Y = 0, Yaw = 0, U = 0, V = 0, R = 0;      // pose, forward and sideways speed, yaw rate
	double Steer = 0, Ax = 0, Ay = 0;
	double Pitch = 0, PitchV = 0, Roll = 0, RollV = 0;      // body on its springs
	double Spin = 0;                                        // wheel angle for drawing
	double Grip = 1.0;                                      // 1 dry, about 0.68 wet
	double Pull = 0;                                        // -1..1 share of drive force, for the sound
	bool Braking = false, Slipping = false;
	Gear G = Gear::P;
	double Hold = 0;
	bool Engine = true;                                     // off: neither creeps nor pulls
	bool Manual = false;                                    // the driver moves the selector, and the engine creeps against a light brake
	const Ground* Road = nullptr;                           // slopes and kerbs that push the car; null: flat

	double Kmh() const { return U * 3.6; }
	double Speed() const { return std::hypot(U, V); }
	double WheelTurn() const { return Steer * S.SteerRatio; }

	// Where a wheel (front left, front right, rear left, rear right) is once the car has rolled Ds further along its path. Returns how far the wheel itself goes per metre.
	double WheelAt(int I, double Ds, double& Wx, double& Wy, double& Wa) const
	{
		const double Bend = std::tan(Steer) / S.WheelBase, Rear = S.WheelBase - S.Front;
		const double Lx = I < 2 ? S.Front : -Rear, Ly = (I % 2 ? -0.5 : 0.5) * S.Track;
		const double Tx = 1 - Bend * Ly, Ty = Bend * (Rear + Lx), Px = Lx + Tx * Ds, Py = Ly + Ty * Ds, C = std::cos(Yaw), N = std::sin(Yaw);
		Wx = X + Px * C - Py * N; Wy = Y + Px * N + Py * C;
		Wa = Yaw + Bend * Ds + (I < 2 ? Steer : 0);
		return std::hypot(Tx, Ty);
	}
	Tread Under(int I, double Ds = 0) const
	{
		double Wx, Wy, Wa;
		WheelAt(I, Ds, Wx, Wy, Wa);
		return Road ? Road->Under(Wx, Wy, Wa) : Tread();
	}
	// Push of slopes and kerbs along the path, N: every wheel lifts its share of the weight.
	double Downhill() const
	{
		if (!Road) return 0;
		const double E = 0.002;
		double F = 0;
		for (int I = 0; I < 4; ++I)
		{
			const Tread P = Under(I, E), Q = Under(I, -E);
			const double Flat = (P.Z - P.Lift - Q.Z + Q.Lift) / (2 * E);
			double Kerb = (P.Lift - Q.Lift) / (2 * E);
			// the tyre swallows the blow on the way up, and off the kerb the wheel sinks slowly instead of pushing the car away
			Kerb *= Kerb * U < 0 ? Clamp((0.2 - std::abs(U)) / 0.1, 0, 1) : 1 + 2 * std::min(std::abs(U), 1.0);
			F -= S.Mass * 9.81 * (I < 2 ? S.WheelBase - S.Front : S.Front) / S.WheelBase / 2 * (Flat + Kerb);
		}
		return F;
	}

	// Automatic selector: pressing the brake at rest for a moment engages reverse, the throttle engages drive.
	void Select(double& Thr, double& Brk, double Dt)
	{
		if (Manual) return;
		const bool Rest = std::abs(U) < 0.25;
		if (G == Gear::P && Thr > 0.05) G = Gear::D;
		if (G == Gear::D && Rest && Brk > 0.3 && Thr < 0.05) { Hold += Dt; if (Hold > 0.55) { G = Gear::R; Hold = 0; } }
		else if (G == Gear::R && Rest && Thr > 0.3 && Brk < 0.05) { Hold += Dt; if (Hold > 0.25) { G = Gear::D; Hold = 0; } }
		else Hold = 0;
		if (G == Gear::R) std::swap(Thr, Brk);
	}

	void Step(const CarInput& In, double Dt)
	{
		const int N = std::max(1, (int)std::ceil(Dt / 0.004));
		double Thr = Clamp(In.Throttle, 0, 1), Brk = Clamp(In.Brake, 0, 1);
		Select(Thr, Brk, Dt);
		for (int I = 0; I < N; ++I) Sub(In, Thr, Brk, Dt / N);
	}

	void Sub(const CarInput& In, double Thr, double Brk, double Dt)
	{
		const double Sp = std::abs(U);
		// steering: keys may only ask for what the tyres can take
		double Lim = S.MaxSteer;
		if (In.Keys) Lim = std::min(Lim, std::atan(S.WheelBase * 4.6 * Grip / std::max(Sp * Sp, 1.0)) + 0.012);
		const double Want = Clamp(In.Steer, -1, 1) * Lim;
		const double Rate = In.Keys ? (std::abs(In.Steer) < 0.05 ? 1.1 + Sp * 0.05 : 0.75) : 2.4;
		Steer = Approach(Steer, Want, Rate * Dt);

		// longitudinal force
		const double Dir = G == Gear::R ? -1 : 1;
		double F = 0;
		if (Engine && (G == Gear::R || Drives(G)))
		{
			const double Lam = G == Gear::R ? 0.45 : 1.0;
			F = Dir * Thr * Lam * std::min(S.Traction, S.Power / std::max(Sp, 1.0));
			const double Idle = S.Creep * Clamp((S.CreepTo - U * Dir) / S.CreepTo, 0, 1);
			if (Thr < 0.02) { if (Manual || Brk < 0.02) F += Dir * Idle; }
			else if (Manual) F = Dir * std::max(F * Dir, Idle);                // a light foot on the throttle never pulls less than none
			F -= Clamp(1.5 - Thr / 0.04, 0, 1) * (U * 22.0 + Clamp((Sp - 1.5) / 1, 0, 1) * (U > 0 ? 1 : -1) * 170.0);      // regeneration when coasting; a light foot on the throttle takes it away little by little
			if (G == Gear::B) F -= Clamp(1 - Thr / 0.08, 0, 1) * Clamp((U - 1.4) / 1.2, 0, 1) * (0.012 + 0.063 * Clamp((U - 3) / 6, 0, 1)) * S.Mass * 9.81;      // little at a walking pace: down the slope the brake is still needed
		}
		if (G == Gear::R && U < -7.5) F = std::max(F, 0.0);
		Pull = Clamp(F / S.Traction, -1, 1);
		F += Downhill();
		const double Mu = 0.95 * Grip, Gv = 9.81, W = S.Mass * Gv;
		double Bf = std::min((Brk * 0.98 + (In.HandBrake || G == Gear::P ? 0.33 : 0)) * 0.95, Mu) * W;      // the pedal does what it always does, until the tyres (with ABS) have no more
		Braking = Brk > 0.02;
		Bf += S.Rolling * W + 0.5 * 1.2 * S.DragArea * U * U;
		double Fx = F;
		const double Stop = std::abs(U) * S.Mass / Dt + (U > 0 ? F : -F);                    // brakes can hold, never push
		if (Sp < 1e-4 && std::abs(F) <= Bf) Fx = U = 0;
		else if (Sp < 1e-4) Fx = F - (F > 0 ? 1 : -1) * Bf;
		else Fx = F - (U > 0 ? 1 : -1) * std::min(Bf, std::max(Stop, 0.0));

		// lateral: slip-angle tyres above walking pace, pure rolling below
		const double A = S.Front, B = S.WheelBase - S.Front;
		const double K = Clamp((Sp - 1.5) / 2.5, 0, 1);
		const double Load = -Ax * S.Mass * S.CgHeight / S.WheelBase;
		const double Nf = std::max(W * B / S.WheelBase + Load, 500.0), Nr = std::max(W * A / S.WheelBase - Load, 500.0);
		const double Ud = std::max(Sp, 1.5), Sg = U >= 0 ? 1 : -1;
		const double Af = Steer * Sg - std::atan2(V + A * R, Ud), Ar = -std::atan2(V - B * R, Ud);
		const double Lf = std::sqrt(std::max(1 - std::pow(Clamp(Bf * 0.62 / (Mu * Nf), 0, 0.94), 2), 0.05));
		const double Lr = std::sqrt(std::max(1 - std::pow(Clamp((Bf * 0.38 + (In.HandBrake ? 0.3 * W : 0)) / (Mu * Nr), 0, 0.97), 2), 0.05));
		const double Ff = Tyre(S.StiffFront * Af, Mu * Nf * Lf), Fr = Tyre(S.StiffRear * Ar, Mu * Nr * Lr);
		Slipping = K > 0.5 && (std::abs(Af) > 0.14 || std::abs(Ar) > 0.14);
		const double Vd = (Ff * std::cos(Steer) + Fr) / S.Mass - R * U;
		const double Rd = (A * Ff * std::cos(Steer) - B * Fr) / S.Inertia;
		double Vn = V + Vd * Dt, Rn = R + Rd * Dt;
		const double Rk = U * std::tan(Steer) / S.WheelBase, Vk = Rk * B;
		Vn = Vk + (Vn - Vk) * K; Rn = Rk + (Rn - Rk) * K;
		const double AyNow = (Vn - V) / Dt + R * U;
		double Ud2 = Fx / S.Mass + V * R * K - std::abs(Ff * std::sin(Steer)) / S.Mass * K * Sg;
		double Un = U + Ud2 * Dt;
		if (Un * U < 0 && Bf > std::abs(F)) Un = 0;
		Ax += ((Un - U) / Dt - Ax) * std::min(1.0, Dt * 14);
		Ay += (Clamp(AyNow, -14, 14) - Ay) * std::min(1.0, Dt * 14);
		U = Un; V = Vn; R = Rn;
		Yaw = Wrap(Yaw + R * Dt);
		X += (U * std::cos(Yaw) - V * std::sin(Yaw)) * Dt;
		Y += (U * std::sin(Yaw) + V * std::cos(Yaw)) * Dt;
		Spin = std::fmod(Spin + U / S.Tyre * Dt, 6.28318530717959);

		// body: 1.4 Hz springs, nose down under braking (+), leaning out of the bend (+ = right side down)
		PitchV += ((-Ax * 0.0052 - Pitch) * 77 - PitchV * 7.0) * Dt; Pitch += PitchV * Dt;
		RollV += ((Ay * 0.0085 - Roll) * 77 - RollV * 7.0) * Dt; Roll += RollV * Dt;
	}

	static double Tyre(double Lin, double Max) { const double Q = Lin / Max; return Max * Q / std::pow(1 + std::pow(std::abs(Q), 2.6), 1 / 2.6); }

	// Contact with something whose outward normal is (Nx, Ny). Returns the speed lost into it.
	double Hit(double Nx, double Ny, double OtherVx = 0, double OtherVy = 0)
	{
		const double C = std::cos(Yaw), Sn = std::sin(Yaw);
		double Vx = U * C - V * Sn - OtherVx, Vy = U * Sn + V * C - OtherVy;
		const double In = Vx * Nx + Vy * Ny;
		if (In >= 0) return 0;
		Vx -= 1.15 * In * Nx; Vy -= 1.15 * In * Ny;
		const double T = std::max(0.0, 1 - 0.25 * -In / std::max(std::hypot(Vx, Vy), 0.1));  // scraping
		Vx = Vx * T + OtherVx; Vy = Vy * T + OtherVy;
		U = Vx * C + Vy * Sn; V = -Vx * Sn + Vy * C; R *= 0.5;
		return -In;
	}
};
}
