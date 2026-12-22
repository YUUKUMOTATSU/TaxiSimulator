#pragma once
// Direct HID access to a PS5 DualSense on Windows, because Unreal's own pad support covers XInput only.
#include "CoreMinimal.h"
#include "Sim/DualSense.h"

class FDualSensePad
{
public:
	~FDualSensePad() { Close(); }
	/** Finds a pad (at most every two seconds) and reads the newest report. False when none is connected. */
	bool Poll(double Now, sim::Pad& Out);
	void Feel(double Now, float Strong, float Weak, FColor Bar, float BrakeResistance);
	bool IsBluetooth() const { return bBluetooth; }

private:
	bool Open();
	void Close();

	void* Handle = nullptr;
	void* Event = nullptr;
	alignas(8) uint8 Overlap[64] = {};
	uint8 In[128] = {};
	bool bPending = false, bBluetooth = false;
	int32 InLength = 64;
	double NextTry = 0, NextFeel = 0;
	uint8 Seq = 0;
	sim::Pad Last;
	uint8 Sent[80] = {};
};
