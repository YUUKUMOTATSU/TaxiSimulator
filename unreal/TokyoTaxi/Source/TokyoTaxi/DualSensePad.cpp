#include "DualSensePad.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <setupapi.h>
extern "C"
{
#include <hidsdi.h>
}
#include "Windows/HideWindowsPlatformTypes.h"

static_assert(sizeof(OVERLAPPED) <= 64, "Overlap buffer too small");

bool FDualSensePad::Open()
{
	GUID Hid;
	HidD_GetHidGuid(&Hid);
	HDEVINFO Set = SetupDiGetClassDevsW(&Hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
	if (Set == INVALID_HANDLE_VALUE)
	{
		return false;
	}
	SP_DEVICE_INTERFACE_DATA Face;
	Face.cbSize = sizeof(Face);
	for (DWORD Index = 0; !Handle && SetupDiEnumDeviceInterfaces(Set, nullptr, &Hid, Index, &Face); ++Index)
	{
		alignas(8) unsigned char Buffer[1024] = {};
		SP_DEVICE_INTERFACE_DETAIL_DATA_W* Detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(Buffer);
		Detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
		if (!SetupDiGetDeviceInterfaceDetailW(Set, &Face, Detail, sizeof(Buffer), nullptr, nullptr))
		{
			continue;
		}
		HANDLE Dev = CreateFileW(Detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (Dev == INVALID_HANDLE_VALUE)
		{
			continue;
		}
		HIDD_ATTRIBUTES Attr;
		Attr.Size = sizeof(Attr);
		PHIDP_PREPARSED_DATA Data = nullptr;
		HIDP_CAPS Caps = {};
		const bool bSony = HidD_GetAttributes(Dev, &Attr) && Attr.VendorID == 0x054C && (Attr.ProductID == 0x0CE6 || Attr.ProductID == 0x0DF2);
		if (bSony && HidD_GetPreparsedData(Dev, &Data))
		{
			HidP_GetCaps(Data, &Caps);
			HidD_FreePreparsedData(Data);
		}
		if (!bSony || Caps.UsagePage != 1 || Caps.Usage != 5)
		{
			CloseHandle(Dev);
			continue;
		}
		Handle = Dev;
		InLength = Caps.InputReportByteLength;
		bBluetooth = InLength > 64;
		if (bBluetooth)
		{
			unsigned char Cal[64] = { 0x05 };              // asking for the calibration report switches the pad to full reports
			HidD_GetFeature(Dev, Cal, 41);
		}
	}
	SetupDiDestroyDeviceInfoList(Set);
	if (Handle && !Event)
	{
		Event = CreateEventW(nullptr, 1, 0, nullptr);
	}
	return Handle != nullptr;
}

void FDualSensePad::Close()
{
	if (Handle)
	{
		CancelIo(Handle);
		CloseHandle(Handle);
	}
	if (Event)
	{
		CloseHandle(Event);
	}
	Handle = Event = nullptr;
	bPending = false;
}

bool FDualSensePad::Poll(double Now, sim::Pad& Out)
{
	if (!Handle)
	{
		if (Now < NextTry)
		{
			return false;
		}
		NextTry = Now + 2.0;
		if (!Open())
		{
			return false;
		}
	}
	OVERLAPPED* Ov = reinterpret_cast<OVERLAPPED*>(Overlap);
	for (int Guard = 0; Guard < 32; ++Guard)             // drain the queue, keep the newest
	{
		DWORD Got = 0;
		if (!bPending)
		{
			memset(Overlap, 0, sizeof(Overlap));
			Ov->hEvent = Event;
			ResetEvent(Event);
			if (!ReadFile(Handle, In, FMath::Min(InLength, 128), nullptr, Ov) && GetLastError() != ERROR_IO_PENDING)
			{
				Close();
				return false;
			}
			bPending = true;
		}
		if (!GetOverlappedResult(Handle, Ov, &Got, 0))
		{
			if (GetLastError() == ERROR_IO_INCOMPLETE)
			{
				break;
			}
			Close();
			return false;
		}
		bPending = false;
		sim::Parse(In, static_cast<int>(Got), Last);
	}
	Out = Last;
	return true;
}

void FDualSensePad::Feel(double Now, float Strong, float Weak, FColor Bar, float BrakeResistance)
{
	if (!Handle || Now < NextFeel)
	{
		return;
	}
	NextFeel = Now + 0.03;
	uint8 Report[80] = {};
	const int Length = sim::Compose(Report, bBluetooth, 0, Strong, Weak, Bar.R, Bar.G, Bar.B, BrakeResistance);
	if (memcmp(Report, Sent, 70) == 0)
	{
		return;
	}
	memcpy(Sent, Report, 80);
	sim::Compose(Report, bBluetooth, Seq++ & 15, Strong, Weak, Bar.R, Bar.G, Bar.B, BrakeResistance);
	OVERLAPPED Write = {};
	Write.hEvent = CreateEventW(nullptr, 1, 0, nullptr);
	DWORD Done = 0;
	if (!WriteFile(Handle, Report, Length, nullptr, &Write) && GetLastError() == ERROR_IO_PENDING)
	{
		if (WaitForSingleObject(Write.hEvent, 5) != WAIT_OBJECT_0)
		{
			CancelIoEx(Handle, &Write);
		}
		GetOverlappedResult(Handle, &Write, &Done, 1);
	}
	CloseHandle(Write.hEvent);
}

#else

bool FDualSensePad::Open() { return false; }
void FDualSensePad::Close() {}
bool FDualSensePad::Poll(double, sim::Pad&) { return false; }
void FDualSensePad::Feel(double, float, float, FColor, float) {}

#endif
