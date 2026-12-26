#pragma once
// One drive as text: ten lines a second of what the car and the driver did, and every mistake with what the standard calls it, where in the drive to look at it again, and when what was forgotten should have been done. Replay.h reads it. No engine types.
#include <algorithm>
#include <cstdio>
#include <string>
#include "Examiner.h"

namespace sim
{
struct Record
{
	static constexpr double Around = 5;         // seconds to show before and after a mistake
	std::string Lines;                          // the drive so far
	double Next = 0;
	int Skip = 0;                               // the others stand in every third line

	void Clear() { Lines.clear(); Next = 0; Skip = 0; }
	// Late: seconds since the examiner stopped the test, which belong to its last mistake.
	void Step(const Moment& M, const Examiner& E, const Signals& Clock, double Late = 0)
	{
		const double T = E.T + Late;
		if (T < Next) return;
		Next = std::max(Next + 0.1, T + 1e-6);                                // ten a second, whatever the frame rate is
		static const char* const Gears[] = {"P", "R", "N", "D"};
		static const char* const Keys[] = {"off", "on", "run"};
		const Car& C = *M.C;
		Lines += Print("%.2f\t%.2f\t%.2f\t%.2f\t%.1f\t%.0f\t%.2f\t%.2f\t%s\t%d\t%d\t%s\t%.0f\t%.0f\t%s\t%d\t%d\t%d\t%.1f\t%d", T, C.X, C.Y, C.Yaw * 57.29577951308232, C.Kmh(), C.WheelTurn() * 57.29577951308232, M.Throttle, M.Brake, Gears[(int)C.G], M.Hand ? 1 : 0, M.Blinker,
			Eyes::Name(E.Sight.Now.At), M.Look, M.Nod, Keys[(int)M.D->Key], M.D->Belt ? 1 : 0, M.D->Window ? 1 : 0, M.D->Door ? 1 : 0, Clock.T, M.Alarm ? 1 : 0);
		if (M.Them.Any && Skip++ % 3 == 0)                                    // number (people from 100), place, direction, 1 left lamp, 2 right lamp, 4 brake lamps
		{
			Lines += "\t";
			for (const Mover& Q : M.Them.Near) Lines += Print("%d,%.2f,%.2f,%.1f,%d;", Q.Id + (Q.Walks ? 100 : 0), Q.X, Q.Y, Q.Yaw * 57.29577951308232, (Q.Lamp > 0 ? 1 : Q.Lamp < 0 ? 2 : 0) + (Q.Brakes ? 4 : 0));
			if (M.Them.Near.empty()) Lines += "-";
		}
		Lines += "\n";
	}
	// The whole file. Title: which course, when.
	std::string Text(const Examiner& E, const std::string& Title) const
	{
		const Sheet& S = E.Paper;
		std::string O = "\xEF\xBB\xBF" + Title + "\n";
		O += Print("得分\t%d\t合格线\t%d\t结果\t%s\n", S.Score(), S.Pass, S.Ended() ? "考试中止" : S.Passed() ? "合格" : "不合格");
		O += "\n[扣分]\n时间\t分数\t项目\t说明\t条文\t地点\tx\ty\t方向\tkm/h\t数值\t标准\t回放从\t到\t规则\t应该在什么时候做\n";
		for (size_t I = 0; I < S.List.size(); ++I) if (S.List[I].R->Is != Rule::Kind::Hint) O += Line(S, I);
		O += "\n[提醒]\n";
		for (size_t I = 0; I < S.List.size(); ++I) if (S.List[I].R->Is == Rule::Kind::Hint) O += Line(S, I);
		return O + "\n[行驶]\n时间\tx\ty\t方向\tkm/h\t方向盘\t油门\t刹车\t挡位\t手刹\t转向灯\t视线\t左右角\t上下角\t电源\t安全带\t车窗\t车门\t信号\t道口\t其他车和行人\n" + Lines;
	}
	static std::string Points(const Sheet& S, size_t I)
	{
		const Rule& R = *S.List[I].R;
		return R.Is == Rule::Kind::Stop ? "中止" : R.Is == Rule::Kind::Hint ? "提醒" : S.Held(I) ? "记 1 次，不扣" : "-" + std::to_string(R.Points);
	}
	// What to look at again: some mistakes are only certain long after the moment when something was forgotten.
	static double From(const Fault& F) { double T = F.At.T - Around; for (const Due& D : F.When) T = std::min(T, D.From - 1); return std::max({0.0, T, F.At.T - 40}); }
	// As the national standard writes it: 安全不確認[発進]
	static std::string Article(const Rule& R) { return R.Is == Rule::Kind::Hint ? "" : R.Group + (R.Short.empty() ? "" : "［" + R.Short + "］"); }

private:
	static std::string Line(const Sheet& S, size_t I)
	{
		const Fault& F = S.List[I];
		return Print("%.2f\t", F.At.T) + Points(S, I) + "\t" + F.R->Zh + "\t" + S.Says(I) + "\t" + Article(*F.R) + "\t" + F.At.Place + Print("\t%.2f\t%.2f\t%.1f\t%.1f\t%.3f\t%.3f\t%.1f\t%.1f\t", F.At.X, F.At.Y, F.At.Yaw * 57.29577951308232, F.At.Kmh, F.Value, F.Limit, From(F), F.At.T + Around) + F.R->Key + "\t" + Dues(F) + "\n";
	}
	// 12.3-15.6 back_left|left; 12.3-15.6 lamp_left
	static std::string Dues(const Fault& F)
	{
		std::string O;
		for (const Due& D : F.When)
		{
			O += Print(O.empty() ? "%.2f-%.2f " : "; %.2f-%.2f ", D.From, D.To);
			if (D.Lamp) O += D.Lamp == 1 ? "lamp_left" : D.Lamp == 2 ? "lamp_off" : D.Lamp == 3 ? "window_down" : "lamp_right";
			bool First = true;
			for (int I = 0; I < 10; ++I) if (D.Eyes & Eyes::Bit((See)I)) { O += std::string(First ? "" : "|") + Eyes::Name((See)I); First = false; }
		}
		return O;
	}
	template <class... A> static std::string Print(const char* Format, A... Values) { char Q[400]; std::snprintf(Q, sizeof Q, Format, Values...); return Q; }
};
}
