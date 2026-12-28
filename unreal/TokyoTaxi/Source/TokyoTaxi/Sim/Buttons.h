#pragma once
// What the texts for the player call the buttons: "{brake}" is L2, LT or S, whichever is in the player's hands. And what to press when the accelerator is down and the car stays where it is. No engine types.
#include <cmath>
#include <string>
#include "Dash.h"

namespace sim
{
struct Buttons
{
	enum class Set { PlayStation, Xbox, Keys };
	struct One { const char* Id; const char* Name[3]; };
	static const One* Find(const std::string& Id)
	{
		static const One All[] =
		{
			// driving
			{"gas", {"R2", "RT", "W"}}, {"brake", {"L2", "LT", "S"}}, {"light", {"轻按 L2", "轻按 LT", "X"}}, {"steer", {"左摇杆", "左摇杆", "A/D"}}, {"hold", {"按住左摇杆", "按住左摇杆", "Shift"}},
			{"start", {"△", "Y", "I"}}, {"hand", {"×", "A", "空格"}}, {"left", {"L1", "LB", "Q"}}, {"right", {"R1", "RB", "E"}}, {"belt", {"十字键右", "十字键右", "B"}}, {"window", {"十字键左", "十字键左", "R"}}, {"hazard", {"□", "X", "G"}},
			{"to_d", {"按住十字键下", "按住十字键下", "按 4"}}, {"to_p", {"按住十字键上", "按住十字键上", "按 1"}}, {"next_d", {"按十字键下", "按十字键下", "按 4"}}, {"to_b", {"再按十字键下", "再按十字键下", "再按 4"}}, {"from_b", {"按十字键上", "按十字键上", "按 4"}}, {"to_n", {"按十字键上", "按十字键上", "按 3"}}, {"to_r", {"再按十字键上", "再按十字键上", "按 2"}}, {"gears", {"十字键上下", "十字键上下", "1/2/3/4"}},
			// looking
			{"look", {"右摇杆", "右摇杆", "鼠标"}}, {"room", {"按下右摇杆", "按下右摇杆", "按住 Z"}}, {"mirrors", {"右摇杆轻推左右", "右摇杆轻推左右", "按住 U、O"}}, {"sides", {"右摇杆推向左右", "右摇杆推向左右", "按住 J、L"}},
			{"back_left", {"右摇杆向左推到底", "右摇杆向左推到底", "按住 N"}}, {"back_right", {"右摇杆向右推到底", "右摇杆向右推到底", "按住 M"}}, {"dials", {"右摇杆往下", "右摇杆往下", "按住 K"}},
			// round the car and in the cabin
			{"walk", {"左摇杆", "左摇杆", "W/A/S/D"}}, {"door", {"○", "B", "Y"}}, {"lock", {"□", "X", "分号键"}}, {"cabin", {"长按 □", "长按 X", "按 Tab"}}, {"adjust", {"按住 ×", "按住 A", "按住回车"}},
			// menus
			{"ok", {"×", "A", "回车"}}, {"back", {"○", "B", "Esc"}}, {"again", {"OPTIONS", "菜单键", "退格"}}, {"menu", {"长按 OPTIONS", "长按菜单键", "Esc"}}, {"view", {"CREATE", "返回键", "C"}}, {"slow", {"□", "X", "G"}}, {"half", {"十字键左右", "十字键左右", "方向键左右"}},
		};
		for (const One& B : All) if (Id == B.Id) return &B;
		return nullptr;
	}
	// The text with the names in it. What is not known stays as it is and is told in Wrong.
	static std::string Fill(const std::string& Text, Set Is, std::string* Wrong = nullptr)
	{
		std::string Out;
		for (size_t I = 0; I < Text.size();)
		{
			const size_t A = Text.find('{', I), B = A == std::string::npos ? A : Text.find('}', A);
			if (B == std::string::npos) { Out += Text.substr(I); break; }
			const std::string Id = Text.substr(A + 1, B - A - 1);
			const One* Q = Find(Id);
			if (!Q && Wrong) *Wrong += " " + Id;
			Out += Text.substr(I, A - I) + (Q ? std::string(Q->Name[(int)Is]) : Text.substr(A, B - A + 1));
			I = B + 1;
		}
		return Out;
	}
};

// Why does it not go? Told when the accelerator has been down in vain for Patience seconds; to a beginner who has just been put into the car also by itself.
struct Stuck
{
	const char* Says = nullptr;                 // nullptr: nothing

	void Reset() { Says = nullptr; Vain = Quiet = Still = 0; Moved = false; }
	void Step(const Car& C, const Dash& D, bool Hand, double Throttle, double Brake, double Patience, bool Beginner, double Dt)
	{
		const bool Rests = std::abs(C.U) < 0.1;
		if (!Rests) Moved = true;
		Still = Rests ? Still + Dt : 0;
		const char* Why = !Rests ? nullptr
			: !D.Runs() ? (C.G == Gear::P || C.G == Gear::N ? "发动机没有启动：踩住刹车（{brake}），按启动键（{start}）" : "发动机没有启动：先{to_p}挂到 P，再踩住刹车启动")
			: C.G == Gear::P ? (Brake > 0.02 ? "现在是 P 挡：踩着刹车{to_d}，挂到 D" : "现在是 P 挡：踩住刹车（{brake}），{to_d}，挂到 D")
			: C.G == Gear::N ? "现在是 N 挡：{next_d}，挂到 D"
			: Hand ? "手刹还拉着：按{hand}放下，再松开刹车" : nullptr;
		const bool Pressed = Throttle > 0.05;
		Vain = Pressed && Why ? Vain + Dt : 0;
		Quiet = Pressed ? 0 : Quiet + Dt;
		if (!Why || Quiet > 8) Says = nullptr;
		const double Wait = Patience + (Why && D.Runs() && Hand && (Drives(C.G) || C.G == Gear::R) ? 2.5 : 0);      // on a slope the accelerator comes before the handbrake
		if (Why && (Says || Vain > Wait)) Says = Why;                         // one thing after the other, until it goes
		if (Why && Beginner && !Moved && D.Runs() && Still > 1.5) Says = Why;
	}

private:
	double Vain = 0, Quiet = 0, Still = 0;
	bool Moved = false;
};
}
