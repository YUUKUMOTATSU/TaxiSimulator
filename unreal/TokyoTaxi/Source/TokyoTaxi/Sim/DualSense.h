#pragma once
// PS5 DualSense reports. Layout: Linux kernel driver hid-playstation.c (public documentation of the format).
#include <cstdint>
#include <cstring>

namespace sim
{
struct Pad
{
	float Lx = 0, Ly = 0, Rx = 0, Ry = 0, L2 = 0, R2 = 0;           // sticks -1..1 (up and right positive), triggers 0..1
	bool Cross = false, Circle = false, Square = false, Triangle = false, L1 = false, R1 = false, L3 = false, R3 = false;
	bool Up = false, Down = false, Left = false, Right = false, Options = false, Create = false, Ps = false, Touch = false;
	// Is somebody using it?
	bool Any() const { const auto Far = [](float V) { return V > 0.25f || V < -0.25f; }; return Far(Lx) || Far(Ly) || Far(Rx) || Far(Ry) || Far(L2) || Far(R2) || Cross || Circle || Square || Triangle || L1 || R1 || L3 || R3 || Up || Down || Left || Right || Options || Create || Touch; }
};

inline float Stick(uint8_t B) { const float V = (B - 127.5f) / 127.5f; const float D = 0.08f; return V > D ? (V - D) / (1 - D) : V < -D ? (V + D) / (1 - D) : 0; }

// Data as read from the device, report id first. Handles USB (0x01, 64 bytes) and Bluetooth (0x31, 78 bytes; 0x01, 10 bytes).
inline bool Parse(const uint8_t* D, int N, Pad& P)
{
	const uint8_t* Q = nullptr;
	const uint8_t *B = nullptr;
	uint8_t L2 = 0, R2 = 0;
	if (N >= 64 && D[0] == 0x01) { Q = D + 1; B = D + 8; L2 = D[5]; R2 = D[6]; }
	else if (N >= 78 && D[0] == 0x31) { Q = D + 2; B = D + 9; L2 = D[6]; R2 = D[7]; }
	else if (N >= 10 && D[0] == 0x01) { Q = D + 1; B = D + 5; L2 = D[8]; R2 = D[9]; }
	else return false;
	P.Lx = Stick(Q[0]); P.Ly = -Stick(Q[1]); P.Rx = Stick(Q[2]); P.Ry = -Stick(Q[3]);
	P.L2 = L2 / 255.f; P.R2 = R2 / 255.f;
	const int H = B[0] & 15;
	P.Up = H == 7 || H == 0 || H == 1; P.Right = H >= 1 && H <= 3; P.Down = H >= 3 && H <= 5; P.Left = H >= 5 && H <= 7;
	P.Square = B[0] & 16; P.Cross = B[0] & 32; P.Circle = B[0] & 64; P.Triangle = B[0] & 128;
	P.L1 = B[1] & 1; P.R1 = B[1] & 2; P.Create = B[1] & 16; P.Options = B[1] & 32; P.L3 = B[1] & 64; P.R3 = B[1] & 128;
	P.Ps = B[2] & 1; P.Touch = B[2] & 2;
	return true;
}

inline uint32_t Crc32(uint32_t C, const uint8_t* D, int N)
{
	for (int I = 0; I < N; ++I) { C ^= D[I]; for (int K = 0; K < 8; ++K) C = C & 1 ? (C >> 1) ^ 0xEDB88320u : C >> 1; }
	return C;
}

// Rumble, light bar and trigger resistance. Out needs 78 bytes; returns the length to write.
inline int Compose(uint8_t* Out, bool Bluetooth, uint8_t Seq, float Strong, float Weak, uint8_t R, uint8_t G, uint8_t B, float BrakeFeel)
{
	std::memset(Out, 0, 78);
	uint8_t* C;
	if (Bluetooth) { Out[0] = 0x31; Out[1] = (uint8_t)(Seq << 4); Out[2] = 0x10; C = Out + 3; }
	else { Out[0] = 0x02; C = Out + 1; }
	C[0] = 0x03 | 0x04 | 0x08;                                       // rumble, both triggers
	C[1] = 0x04;                                                     // light bar
	C[2] = (uint8_t)(Weak * 255); C[3] = (uint8_t)(Strong * 255);
	if (BrakeFeel > 0) { C[21] = 0x01; C[22] = 40; C[23] = (uint8_t)(BrakeFeel * 200); }   // left trigger: steady resistance
	else C[21] = 0x05;
	C[10] = 0x05;
	C[44] = R; C[45] = G; C[46] = B;
	if (!Bluetooth) return 48;
	const uint8_t Seed = 0xA2;
	const uint32_t S = ~Crc32(Crc32(0xFFFFFFFFu, &Seed, 1), Out, 74);
	Out[74] = S & 255; Out[75] = (S >> 8) & 255; Out[76] = (S >> 16) & 255; Out[77] = S >> 24;
	return 78;
}
}
