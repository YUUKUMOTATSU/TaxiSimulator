// A learner who does anything: whatever hands, feet and eyes do, nothing breaks, nothing is booked twice, and the record can be read back.
#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Replay.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Places Map_;
static Roads Net;
static Words Speech;
static Rules Book;

// Presses and turns at random, each thing for a while. Wild: the switches as well.
struct Monkey
{
	std::mt19937 Dice;
	double Wild = 1, Left = 0, Gaze = 0, Look = 0, Nod = 0;
	CarInput Now;
	explicit Monkey(unsigned Seed, double W) : Dice(Seed), Wild(W) {}
	double Between(double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); }
	bool Now_(double PerSecond, double Dt) { return Between(0, 1) < PerSecond * Dt; }
	void operator()(Orders& O, double Dt)
	{
		if ((Left -= Dt) < 0)
		{
			Left = Between(0.3, 5);
			const double S = Between(-1, 1), Q = Between(0, 1);
			Now = {};
			Now.Steer = Q < 0.4 ? S * 0.05 : S * S * S;
			if (const double P = Between(0, 1); P < 0.45) Now.Throttle = Between(0.03, 0.35); else if (P < 0.55) Now.Throttle = 1; else if (P < 0.7) Now.Brake = Between(0.02, 0.3); else if (P < 0.78) Now.Brake = 1; else if (P < 0.8) { Now.Throttle = 1; Now.Brake = 1; }
		}
		if ((Gaze -= Dt) < 0) { Gaze = Between(0.1, 2.5); const bool Away = Between(0, 1) < 0.6; Look = Away ? Between(-150, 150) : 0; Nod = Away ? Between(-45, 40) : 0; }
		O.In = Now; O.Look = Look; O.Nod = Nod; O.Over = false; O.Touched.clear();
		const auto Touch = [&](Act::Do What, double A) { Act K; K.What = What; K.A = A; O.Touched.push_back(K); };
		if (Now_(0.25, Dt)) Touch(Act::Do::Blink, std::floor(Between(-1, 1.999)));
		if (Now_(0.03, Dt)) Touch(Act::Do::Horn, 1);
		if (Now_(0.05 * Wild, Dt)) Touch(Act::Do::Hand, Between(0, 1) < 0.3);
		if (Now_(0.08 * Wild, Dt)) { const double G = Between(0, 1); Touch(Act::Do::Shift, (double)(int)(G < 0.6 ? Gear::D : G < 0.85 ? Gear::R : G < 0.95 ? Gear::N : Gear::P)); }
		if (Now_(0.02 * Wild, Dt)) Touch(Act::Do::Door, Between(0, 1) < 0.3);
		if (Now_(0.03 * Wild, Dt)) Touch(Act::Do::Window, Between(0, 1) < 0.5);
		if (Now_(0.02 * Wild, Dt)) Touch(Act::Do::Belt, Between(0, 1) < 0.8);
		if (Now_(0.02 * Wild, Dt)) Touch(Act::Do::Key, Between(0, 1) < 0.85);
	}
};

int main(int N, char** V)
{
	std::string Error;
	Json J;
	bool Read = Load(Error) && Json::Parse(CourseText, J, Error) && Map_.Read(CourseText, Yard_, Error) && Book.Read(PointsText, Error) && Speech.Read(Text("words.csv"), Error);
	Net.Hills = Yard_.Ramps;
	Read = Read && Net.Read(J["judge"]["links"], Map_, Error);
	std::vector<Tour> Ways(4);
	for (int I = 0; I < 4; ++I) Read = Read && Ways[(size_t)I].Read(Text(("routes/route_" + std::to_string(I + 1) + ".json").c_str()), Map_, Net, Speech, Error);
	CHECK(Read, "car, course and points are read %s", Error.c_str());
	if (!Read) return 1;
	const int Only = N > 1 ? std::atoi(V[1]) : -1, Many = N > 2 ? std::atoi(V[2]) : 160;
	const Lessons Drives(Yard_, Book);
	std::atomic<int> Next{Only >= 0 ? Only : 0};
	std::mutex Lock;
	std::map<std::string, int> Kinds;
	std::map<std::string, std::pair<int, std::string>> Twice;
	std::string Broken, Unread, Unknown, Wordless;
	double Metres = 0, Seconds = 0;
	int Lines = 0, Most = 0, MostAt = 0, Led = 0, Again = 0, Words_ = 0;
	std::string Silent;
	std::vector<std::thread> Crew;
	for (unsigned T = 0; T < (Only >= 0 ? 1u : std::max(1u, std::thread::hardware_concurrency() - 1)); ++T) Crew.emplace_back([&]
	{
		for (int K; (K = Next++) < (Only >= 0 ? Only + 1 : Many);)
		{
			const bool Leads = K % 3 == 2;                                    // a whole test: they go where they like, and it is taken up again whenever it was stopped
			const Tour& Way_ = Ways[(size_t)K / 3 % 4];
			const Chauffeur Hand{Yard_, Map_, Net, Way_, Hull.Wide};
			Lesson L = Leads ? Hand.Whole("anything", {}) : Drives.All[(size_t)K * 7 % Drives.All.size()];
			L.Exam = K % 4 == 0;
			World W(L);
			W.Verbose = Only >= 0;
			if (Leads) { W.Speech = &Speech; W.Lead.Begin(Way_, Net, Map_); }
			if (K % 3) W.Join(3 + K % 3, 2, (unsigned)K + 1);
			Monkey Hands((unsigned)K * 7919 + 13, K % 2 ? 1 : 0.1);
			const double From = Leads ? 60 + K % 7 * 60 : 0;                  // they first follow the way for a while, properly
			W.Meddle = [&](Orders& O, double Dt) { if (W.Seconds >= From) Hands(O, Dt); };
			int Times = 0;
			const double Dt = K % 5 == 1 ? 1 / 144. : K % 5 == 2 ? 1 / 24. : 1 / 60.;
			std::string Odd;
			double Way = 0;
			while (W.Seconds < From + 100 && Odd.empty())
			{
				const double X = W.C.X, Y = W.C.Y;
				W.Step(Dt);
				if (Leads && W.Ex.Paper.Ended() && Times < 4 && W.Again(L)) { ++Times; if (!std::isfinite(W.C.X + W.C.Y) || W.Ex.Paper.Ended()) Odd = "taken up again, but it is still over"; continue; }
				const double Gone = std::hypot(W.C.X - X, W.C.Y - Y);
				Way += Gone;
				if (!std::isfinite(W.C.X + W.C.Y + W.C.Yaw + W.C.U + W.C.V + W.C.R + W.C.Steer)) Odd = "not a number";
				else if (Gone > 45 * Dt + 0.35) Odd = "jumped " + std::to_string(Gone) + " m";
				else if (std::abs(W.C.U) > 45) Odd = "too fast";
			}
			const Sheet& S = W.Ex.Paper;
			std::string Text_ = W.Tape.Text(W.Ex, "练习\t场地\t入口\t2026-01-02 03:04:05\t白天 晴"), Wrong;
			Replay R;
			if (!R.Read(Text_, Book)) Wrong = "not read";
			else if (R.Score != S.Score() || R.Misses.size() != S.List.size()) Wrong = "score or number of lines differ";
			else for (const Miss& M : R.Misses) { const double From = R.From(M), To = R.To(M); const Sample P = R.At(M.T); if (!std::isfinite(P.X + P.Y + From + To) || To < From) Wrong = "seconds of " + M.Key; }
			std::lock_guard<std::mutex> G(Lock);
			if (Leads) { ++Led; Again += Times; Words_ += (int)W.Heard.size(); for (const std::string& Q : W.Heard) if (Q[0] == '?') Silent += " " + Q; }
			Metres += Way; Seconds += W.Seconds; Lines += (int)S.List.size();
			if ((int)S.List.size() > Most) { Most = (int)S.List.size(); MostAt = K; }
			if (!Odd.empty()) Broken += "\n      drive " + std::to_string(K) + " after " + std::to_string(W.Seconds) + " s: " + Odd;
			if (!Wrong.empty()) Unread += "\n      drive " + std::to_string(K) + ": " + Wrong;
			Unknown += S.Missing();
			for (size_t I = 0; I < S.List.size(); ++I)
			{
				const Fault& F = S.List[I];
				++Kinds[F.R->Key];
				if (!std::isfinite(F.Value + F.Limit) || S.Says(I).find("nan") != std::string::npos || S.Says(I).find("inf") != std::string::npos || S.Says(I).find('{') != std::string::npos) Wordless += "\n      drive " + std::to_string(K) + ": " + F.R->Key + " " + S.Says(I);
				for (size_t J = 0; J < I; ++J) if (S.List[J].R == F.R && F.R->Key.rfind("kerb_", 0) != 0 && std::abs(S.List[J].At.T - F.At.T) < 2) { auto& Q = Twice[F.R->Key]; ++Q.first; if (Q.second.size() < 60) Q.second += " " + std::to_string(K) + "@" + std::to_string((int)F.At.T); break; }
			}
			if (Only >= 0) std::printf("%s\n", W.Story.c_str());
		}
	});
	for (std::thread& T : Crew) T.join();
	std::string Double; for (const auto& [K, Q] : Twice) Double += "\n      " + K + " " + std::to_string(Q.first) + " times:" + Q.second;
	CHECK(Broken.empty(), "%d drives of a learner who does anything, %.0f km in %.1f hours: the car stays a car%s", Many, Metres / 1000, Seconds / 3600, Broken.c_str());
	CHECK(Silent.empty() && Again > 0, "%d of them were led: taken up again %d times, %d sentences, for each there are words%s", Led, Again, Words_, Silent.c_str());
	CHECK(Unknown.empty(), "every key that is booked is in the table%s", Unknown.c_str());
	CHECK(Wordless.empty(), "%d lines, each with its words and numbers%s", Lines, Wordless.c_str());
	CHECK(Unread.empty(), "all of them can be read back from their records%s", Unread.c_str());
	CHECK(Double.empty(), "nothing is booked twice within two seconds, but for the two axles on a kerb%s", Double.c_str());
	std::vector<std::pair<int, std::string>> O; for (const auto& [K, Q] : Kinds) O.push_back({-Q, K});
	std::sort(O.begin(), O.end());
	std::printf("%d kinds of mistakes, most lines %d (drive %d):", (int)O.size(), Most, MostAt); for (const auto& [A, B] : O) std::printf(" %s %d", B.c_str(), -A); std::printf("\n");
	std::printf(Bad ? "FAILED\n" : "all passed\n");
	return Bad != 0;
}
