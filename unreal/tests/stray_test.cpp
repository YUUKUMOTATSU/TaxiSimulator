// A learner who drives well but does not listen: it glides along the lanes and at crossings goes where it likes, for thousands of kilometres.
// Does the examiner always say in time where to go, does everybody get home, and is nobody called lost who did as told?
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include "world.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Trips.h"

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

static Places Map_;
static Roads Net;
static Words Speech;
static Rules Book;

static bool OnStreet_(const Node& N) { return N.On < (int)Map_.Streets.size(); }
static const std::vector<Corner>& Middle(const Node& N) { return Map_.Narrows[(size_t)N.On - Map_.Streets.size()]->Middle; }
static double LaneAt(const Node& N) { const double H = Map_.Streets[(size_t)N.On].Side(N.Way); return H > 4.2 ? 2.2 : H / 2; }
// So far along a street, on its own lane.
static Point OnLane(const Node& N, double Along)
{
	const Street& R = Map_.Streets[(size_t)N.On];
	const double H = R.Heading(N.Way), X = N.Way > 0 ? R.X0 : R.X1, Y = N.Way > 0 ? R.Y0 : R.Y1;
	return {X + Along * std::cos(H) - LaneAt(N) * std::sin(H), Y + Along * std::sin(H) + LaneAt(N) * std::cos(H)};
}

struct Stray
{
	std::mt19937 Dice;
	double Wrong = 0;                           // how often it goes where it likes
	bool Tell = false;
	Examiner Ex; Guide Lead; Car C; Gauges G; Dash D; Moment M;
	double T = 0, Ran = 0, Talk = 0;
	int Defied = 0, Blind = 0, Unjust = 0;      // went another way than told; stood at the end of a street and had not been told anything; was called lost for no reason
	bool Home = false;
	std::string Story;                          // where it had not been told anything; words that are missing

	Stray(unsigned Seed, double P, bool V) : Dice(Seed), Wrong(P), Tell(V) {}
	void Run(const Tour& Way_)
	{
		std::string Error;
		Ex.Hull = Hull; Ex.Open(JudgeText, PointsText, CourseText, &Yard_, Error); Lead.Begin(Way_, Net, Map_); Lead.Goes = true;
		C.S = School; C.Manual = true; C.Road = &Yard_; D.Belt = true; D.Key = Dash::Power::On; D.Rpm = 900; M.C = &C; M.G = &G; M.D = &D;
		N = {Way_.First, Way_.FirstWay};
		const double A = Map_.Streets[(size_t)N.On].Along(Way_.X, Way_.Y, N.Way);
		Line = {OnLane(N, A - Rear), OnLane(N, 300)};
		for (const sim::Move& Q : Net.All) if (Q.From == N && Q.S < A + 3) Past.insert(Q.Id);
		while (!Home && Ran < 60000) Step(0.05);
	}

private:
	const double Rear = School.WheelBase - School.Front;                      // from the middle of the car back to the rear axle
	Node N; Outline Line; double S = 0;         // the way it glides along, and how far on it
	std::set<std::string> Past;                 // crossings on this street it has decided about
	std::map<std::string, double> Used;         // and when it last did so
	double EnterT = -1e9, LostT = -1e9, LostAt = -1e9, DefiedAt = -1e9, Rest = 0;
	size_t Rested = 9999; bool WasLost = false; int Before = 0;

	bool Likes() { return Lead.Is == Guide::Stage::Drive && Dice() / 4294967296.0 < Wrong; }
	double Long() const { double L = 0; for (size_t I = 1; I < Line.size(); ++I) L += std::hypot(Line[I].first - Line[I - 1].first, Line[I].second - Line[I - 1].second); return L; }
	template <class... Q> void Log(const char* Form, Q... More) const { if (Tell) { std::printf("%7.1f s %6.0f m (%.0f,%.0f) ", T, Ran, C.X, C.Y); std::printf(Form, More...); std::printf("\n"); } }

	void Take(const sim::Move& Q)
	{
		const auto Lane_ = [](const Node& Z, bool Leaving) -> std::pair<Point, Point>
		{
			if (OnStreet_(Z)) return {OnLane(Z, 0), OnLane(Z, 10)};
			const auto& Y = Middle(Z); const size_t A = Leaving != (Z.Way > 0) ? 0 : Y.size() - 2;
			return {{Y[A].X, Y[A].Y}, {Y[A + 1].X, Y[A + 1].Y}};
		};
		std::vector<Corner> V = {{C.X - Rear * std::cos(C.Yaw), C.Y - Rear * std::sin(C.Yaw), 0}};
		const auto [A, Z] = Lane_(Q.From, true); const auto [E, F] = Lane_(Q.To, false);
		const double Px = Z.first - A.first, Py = Z.second - A.second, Rx = F.first - E.first, Ry = F.second - E.second, X = Px * Ry - Py * Rx;
		if (std::abs(X) > 1) { const double U = ((E.first - A.first) * Ry - (E.second - A.second) * Rx) / X; if (!Q.Via.empty()) V.insert(V.end(), Q.Via.begin(), Q.Via.end()); else V.push_back({A.first + Px * U, A.second + Py * U, Q.Bend ? std::min(BendRadius(Map_, Q), std::max(4.0, std::hypot(A.first + Px * U - V[0].X, A.second + Py * U - V[0].Y) - 0.2)) : Q.Narrow ? 3.8 : 4.6}); }
		else if (OnStreet_(Q.From) && OnStreet_(Q.To)) { const Point U = OnLane(Q.From, Q.S - 1), O = OnLane(Q.To, Q.ToS + 1); V.push_back({U.first, U.second, 4}); V.push_back({O.first, O.second, 4}); }
		if (OnStreet_(Q.To)) { const Point O = OnLane(Q.To, Q.ToS + 200); V.push_back({O.first, O.second, 0}); }
		else
		{
			const auto& Y = Middle(Q.To);
			for (size_t I = 1; I < Y.size(); ++I) { Corner O = Y[Q.To.Way > 0 ? I : Y.size() - 1 - I]; O.R = I + 1 == Y.size() ? 0 : O.R > 0 ? O.R : 4.6; V.push_back(O); }
		}
		N = Q.To; Line = Bent(V); S = 0; EnterT = T; Past.clear();
		if (Q.To == Q.From) for (const sim::Move& K : Net.All) if (K.From == N && K.S < Q.ToS + 2) Past.insert(K.Id);
	}
	// The next crossing: as told, or straight on, or where it likes.
	void Decide(const std::vector<const sim::Move*>& O)
	{
		const double Near = O[0]->S, End = Net.Long[(size_t)N.On];
		const sim::Move* Told = nullptr; double When = std::max({EnterT - 25, LostT - 0.01, -1e6});      // what was asked for before it went wrong counts no more
		for (const sim::Move* Q : O) if (const double A = Ex.AskedT(Q->Id, Q->Side); A > When && A > Used[Q->Id]) { Told = Q; When = A; }
		const Leg_* L = Lead.Leg();
		const sim::Move* Next = Lead.Lost ? Lead.Back.empty() ? nullptr : &Lead.Back[0] : L && L->Is == Leg_::Go::Move ? &L->M : nullptr;
		const bool Slope = Next && Next->Bend && Next->Slow && Next->From == N;   // "and then up the slope" was said with the turn before
		if (!Told && Slope) for (const sim::Move* Q : O) if (Q->Id == Next->Id) Told = Q;
		const sim::Move* Ahead = nullptr;
		bool Mouth = true, Last = true;                                       // only mouths of something at the side; nothing comes after it
		for (const sim::Move* Q : O)
		{
			const bool Aside = Q->Bend && Q->Slow && Q->S < End - 12;
			if ((!Q->Side && !Q->Bend) || (Q->Bend && !Aside)) Ahead = Q;
			Mouth &= Q->Narrow || Aside;
		}
		for (const sim::Move& Q : Net.All) if (Q.From == N && Q.S > Near + 1.5) Last = false;
		if (Last) { Mouth = false; if (!Ahead) for (const sim::Move* Q : O) if (Q->Bend) Ahead = Q; }
		const bool Stays = OnStreet_(N) && (Mouth || (!Told && Slope && Next->S > Near));
		const bool Will = Likes();
		std::vector<const sim::Move*> Else;
		for (const sim::Move* Q : O) if (Q != Told && (!Q->Narrow || Dice() % 10 == 0)) Else.push_back(Q);
		const sim::Move* Go = nullptr;                                         // none: straight on, past it
		if (Told) { Go = Told; if (Will) { if (Stays) Go = nullptr; else if (!Else.empty()) Go = Else[Dice() % Else.size()]; } }
		else if (Stays) {}
		else if (Ahead) { Go = Ahead; if (Will && !Else.empty()) Go = Else[Dice() % Else.size()]; }
		else
		{
			// no way straight on, and no word: only right after a mistake, when there was no time
			if (Lead.Is == Guide::Stage::Drive && Ran - LostAt > 22 && Ran - DefiedAt > 24) { ++Blind; Story += " " + O[0]->Id + " after " + std::to_string((int)T) + " s"; }
			Go = O[Dice() % O.size()]; ++Defied;
		}
		if (Go != (Told ? Told : Stays ? nullptr : Ahead ? Ahead : Go)) { ++Defied; DefiedAt = Ran; }
		Past.insert(O[0]->Id); Used[O[0]->Id] = T;
		Log("%s: %s%s", O[0]->Id.c_str(), !Go || (!Go->Side && !Go->Bend) ? "straight on" : Go->Bend ? "bend" : Go->Side > 0 ? "left" : "right", Told && Go != Told ? ", told otherwise" : !Told && !Stays && !Ahead ? ", not told" : "");
		if (Go && !(Go->To == N && !Go->Bend && !Go->Side)) Take(*Go);
	}
	void Step(double Dt)
	{
		const Stand_ At = Ex.At();
		double V = 6.5;
		if ((At.In ? Net.PassageAt(Map_, At.In) : At.On) == N.On && (At.In || At.Way == N.Way))
		{
			const double Bumper = At.In ? Net.Long[(size_t)N.On] - Long() + S + School.WheelBase + Hull.Nose : At.S;
			double Near = 1e9;
			for (const sim::Move& Q : Net.All) if (Q.From == N && Q.S > Bumper - (Q.Bend && !Q.Slow ? 7 : 0.5) && !Past.count(Q.Id)) Near = std::min(Near, Q.S);
			if (Near - Bumper < 6)
			{
				std::vector<const sim::Move*> O;
				for (const sim::Move& Q : Net.All) if (Q.From == N && std::abs(Q.S - Near) < 1.5 && !Past.count(Q.Id) && (O.empty() || O[0]->Id == Q.Id)) O.push_back(&Q);      // two mouths may lie across from each other: one after the other
				Decide(O);
			}
			if (const Leg_* L = Lead.Leg(); L && !Lead.Lost && L->M.From == N)      // the pole, and the stop on the slope
			{
				if (L->Is == Leg_::Go::Pole && At.S > L->M.S - 0.4) V = 0;
				if (L->Is == Leg_::Go::Halt && Ex.Slope() > 0.03 && Lead.At != Rested) { V = 0; if ((Rest += Dt) > 6) { Rested = Lead.At; Rest = 0; } }
			}
		}
		C.U = V; S += V * Dt; Ran += V * Dt; T += Dt; Talk -= Dt;
		double Sum = 0;
		for (size_t I = 1; I < Line.size(); ++I)
		{
			const double X = Line[I].first - Line[I - 1].first, Y = Line[I].second - Line[I - 1].second, Q = std::hypot(X, Y);
			if (Sum + Q > S || I + 1 == Line.size()) { const double F = Q > 0 ? (S - Sum) / Q : 0; C.Yaw = std::atan2(Y, X); C.X = Line[I - 1].first + F * X + Rear * std::cos(C.Yaw); C.Y = Line[I - 1].second + F * Y + Rear * std::sin(C.Yaw); break; }
			Sum += Q;
		}
		C.G = V > 0 ? Gear::D : Gear::P; M.Hand = V <= 0; M.Brake = V <= 0;
		G.Slope = (Yard_.Height(C.X + 1.2 * std::cos(C.Yaw), C.Y + 1.2 * std::sin(C.Yaw)) - Yard_.Height(C.X - 1.2 * std::cos(C.Yaw), C.Y - 1.2 * std::sin(C.Yaw))) / 2.4;
		Ex.Step(M, Dt);
		Lead.Step(Ex, T < 1 ? Guide::Driver::Outside : Guide::Driver::Ready, Talk > 0, Dt);
		for (const std::string& K : Lead.Say)
		{
			const auto* P = Speech.Find(K);
			if (!P) { Story += " no words for " + K; continue; }
			if (K == "lost") { LostT = T; if (Defied == Before) { ++Unjust; Log("%s", "for no reason"); } Before = Defied; }
			Talk = std::max(Talk, 0.0) + 0.6 + 0.045 * (double)P->Ja.size(); Log("\"%s\"", P->Zh.c_str());
		}
		if (Lead.Lost && !WasLost) LostAt = Ran;
		WasLost = Lead.Lost; Home = Lead.Is == Guide::Stage::Out;
	}
};

int main(int Count, char** V)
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
	const int Only = Count > 2 ? std::atoi(V[2]) : -1, Many = Count > 3 ? std::atoi(V[3]) : 800;      // stray_test [<how often it goes where it likes> [<drive>]]
	for (const double P : {0.0, 0.1, 0.4})
	{
		if (Count > 1 && std::abs(P - std::atof(V[1])) > 1e-6) continue;
		std::atomic<int> Next{0};
		std::mutex Lock;
		double Km = 0; int Home = 0, Lost = 0, Blind = 0, Defied = 0; std::string Never, Silent, Blamed;
		std::vector<std::thread> Crew;
		for (unsigned I = 0; I < (Only >= 0 ? 1u : std::max(1u, std::thread::hardware_concurrency())); ++I) Crew.emplace_back([&]
		{
			for (int K; (K = Next++) < Many;)
			{
				if (Only >= 0 && K != Only) continue;
				Stray Who((unsigned)K * 7919 + 5, P, Only >= 0);
				Who.Run(Ways[(size_t)K % 4]);
				const std::lock_guard<std::mutex> Hold(Lock);
				Km += Who.Ran / 1000; Home += Who.Home; Lost += Who.Lead.Losses; Blind += Who.Blind; Defied += Who.Defied;
				if (!Who.Home && Never.size() < 90) Never += " " + std::to_string(K);
				if (!Who.Story.empty() && Silent.size() < 200) Silent += "\n      drive " + std::to_string(K) + ":" + Who.Story;
				if (Who.Unjust && Blamed.size() < 90) Blamed += " " + std::to_string(K);
			}
		});
		for (std::thread& Q : Crew) Q.join();
		const int All = Only >= 0 ? 1 : Many;
		CHECK(Home == All && (P > 0 || Lost == 0), "%.0f %% of the turns as it likes: %d of %d find the goal, %.0f km, %d times led back%s", P * 100, Home, All, Km, Lost, Never.c_str());
		CHECK(Blind * 500 <= Defied && (P > 0 || Silent.empty()), "%.0f %%: told where to go wherever a street ends, but for %d times in %d turns of its own%s", P * 100, Blind, Defied, Silent.c_str());
		CHECK(Blamed.empty(), "%.0f %%: nobody is called lost who went as told%s", P * 100, Blamed.c_str());
	}
	std::printf("%s\n", Bad ? "FAILED" : "all passed");
	return Bad ? 1 : 0;
}
