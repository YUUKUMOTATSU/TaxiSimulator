#pragma once
// The coach: shows an item by driving it himself, without a mistake, and says before everything he does what it is and why (Content/Exam/coach.json). No engine types.
#include <functional>
#include <map>
#include <memory>
#include "Boarding.h"
#include "Lessons.h"
#include "Practice.h"

namespace sim
{
struct Tip { std::string Say, Why; };           // said and written; only written

struct Deed                                     // on foot and in the cabin
{
	enum class Do { Side, Behind, Open, Shut, Press, Eyes, Menu, Close, Lock, Belt, Start, Check } What;
	double A = 0;
	int B = 0;                                  // the side, where the eyes go, the row of the menu; what is checked by hand: 0 the handbrake, 1 the selector
	Tip Said;
};

struct Demo                                     // one item, shown
{
	std::string Id;
	Lesson L;                                   // no way: nothing is driven
	std::vector<Tip> Tips;                      // one for every act of it, mostly empty
	std::vector<Deed> Before, After;
};

struct Demos
{
	std::vector<Demo> All;
	std::map<std::string, std::string> Words;   // what the lines for eyes, hands and feet say

	const Demo* Find(const std::string& Id) const { for (const Demo& D : All) if (D.Id == Id) return &D; return nullptr; }
	std::string Word(const std::string& Key) const { const auto I = Words.find(Key); return I == Words.end() ? "" : I->second; }
	static std::string KeyOf(const Act& A)      // of Words
	{
		using Do = Act::Do;
		switch (A.What)
		{
		case Do::Look: return std::string("look:") + Eyes::Name((See)(int)A.A);
		case Do::Blink: return A.A > 0 ? "signal:left" : A.A < 0 ? "signal:right" : "signal:off";
		case Do::Hand: return A.A > 0 ? "hand:on" : "hand:off";
		case Do::Shift: return std::string("gear:") + GearName((Gear)(int)Clamp(A.A, 0, 4));
		case Do::Window: return A.A > 0 ? "window:down" : "window:up";
		case Do::Belt: return A.A > 0 ? "belt:on" : "belt:off";
		case Do::Key: return A.A > 0 ? "key:run" : "key:off";
		case Do::Horn: return "horn";
		case Do::Stop: return "stop";
		case Do::Light: return "light";
		case Do::Go: return "go";
		default: return "";
		}
	}

	bool Read(const std::string& Text, const Items& Of, const Course& C, double Axle, std::string& Error)      // Axle: metres from the middle of the car's weight back to its rear axle
	{
		All.clear(); Words.clear(); Error.clear();
		Json J;
		if (!Json::Parse(Text, J, Error)) return false;
		for (const auto& W : J["words"].O) Words[W.first] = W.second.Text();
		for (const Json& O : J["items"].A)
		{
			Demo D;
			D.Id = O["id"].Text();
			const Item* I = Of.Find(D.Id);
			const auto Wrong = [&](const std::string& What) { Error += " " + D.Id + ": " + What + ";"; };
			if (!I || Find(D.Id)) { Wrong("no such item, or twice"); continue; }
			for (const bool Later : {false, true}) for (const Json& Q : O[Later ? "after" : "before"].A) { Deed K; if (Read(Q, K)) (Later ? D.After : D.Before).push_back(K); else Wrong(Q["do"].Text()); }
			if (!O["way"].A.empty()) Drive(O, *I, C, Axle, D, Wrong);
			D.Tips.resize(D.L.Acts.size());
			All.push_back(D);
		}
		for (const Item& I : Of.All) if (!Find(I.Id)) Error += " nothing for " + I.Id + ";";
		for (const Demo& D : All) for (const Act& A : D.L.Acts) if (const std::string K = KeyOf(A); !K.empty() && Word(K).empty()) Error += " no words for " + K + ";";
		return Error.empty();
	}

	// A whole route as the lessons drive it, and out of the car properly at its end.
	Demo Route(const std::string& Id, const Lesson& L) const
	{
		Demo D;
		D.Id = Id; D.L = L;
		while (!D.L.Acts.empty() && (D.L.Acts.back().What == Act::Do::Door || D.L.Acts.back().What == Act::Do::Wait || D.L.Acts.back().What == Act::Do::Look)) D.L.Acts.pop_back();
		D.Tips.resize(D.L.Acts.size());
		if (const Demo* G = Find("goal")) D.After = G->After;
		return D;
	}

private:
	static bool Split(const std::string& Text, std::string& What, std::string& Id, std::vector<double>& V)      // "look:left 0.8"
	{
		const size_t S = Text.find(' '), P = Text.find(':');
		const std::string Head = Text.substr(0, S);
		What = Head.substr(0, P); Id = P == std::string::npos || P >= Head.size() ? "" : Head.substr(P + 1); V.clear();
		for (size_t I = S; I != std::string::npos;) { const size_t E = Text.find(' ', I + 1); const std::string N = Text.substr(I + 1, E == std::string::npos ? E : E - I - 1); char* End = nullptr; V.push_back(std::strtod(N.c_str(), &End)); if (N.empty() || *End) return false; I = E; }
		return !What.empty();
	}
	static bool Number(const std::string& S, double& V) { char* E = nullptr; V = std::strtod(S.c_str(), &E); return !S.empty() && !*E; }
	static bool Eye(const std::string& Id, int& At) { for (int I = 0; I < 9; ++I) if (Id == Eyes::Name((See)I)) { At = I; return true; } return false; }

	static bool Read(const Json& O, Deed& K)
	{
		using Do = Deed::Do;
		std::string What, Id; std::vector<double> V; double N = 0;
		K.Said = {O["say"].Text(), O["why"].Text()};
		if (!Split(O["do"].Text(), What, Id, V)) return false;
		if (What == "side") { K.What = Do::Side; K.B = Number(Id, N) ? (int)N : -1; return K.B >= 0 && K.B < 4; }
		if (What == "open" || What == "shut") { K.What = What == "open" ? Do::Open : Do::Shut; return Number(Id, K.A) && K.A >= 0 && K.A <= Boarding::Most; }
		if (What == "eyes") { K.What = Do::Eyes; K.A = V.empty() ? 0.8 : V[0]; return Eye(Id, K.B); }
		if (What == "menu" && Id == "shut") { K.What = Do::Close; return true; }
		if (What == "menu")
		{
			static const char* const Rows[] = {"seat", "back", "wheel", "room", "left", "right", "lock"};
			K.What = Do::Menu; K.A = V.empty() ? 0.5 : V[0];
			for (int I = 0; I < 7; ++I) if (Id == Rows[I]) { K.B = I; return true; }
			return false;
		}
		if (What == "check") { K.What = Do::Check; K.B = Id == "hand" ? 0 : Id == "gear" ? 1 : -1; return K.B >= 0; }
		const std::pair<const char*, Do> Plain[] = {{"behind", Do::Behind}, {"press", Do::Press}, {"lock", Do::Lock}, {"belt", Do::Belt}, {"start", Do::Start}};
		for (const auto& P : Plain) if (What == P.first && Id.empty()) { K.What = P.second; return true; }
		return false;
	}

	template <class F> static void Drive(const Json& O, const Item& I, const Course& C, double Axle, Demo& D, const F& Wrong)
	{
		std::vector<Corner> W = {{I.X - Axle * std::cos(I.Yaw), I.Y - Axle * std::sin(I.Yaw), 0}};
		for (const Json& Q : O["way"].A)
		{
			if (Q.Is != Json::Kind::Text) { W.push_back({Q.At(0).Num(), Q.At(1).Num(), Q.At(2).Num()}); continue; }
			const size_t P = Q.Text().find('@');
			const Passage* N = C.Find(Q.Text().substr(0, P));
			double R = 4.6;
			if (!N || (P != std::string::npos && !Number(Q.Text().substr(P + 1), R))) { Wrong("no passage " + Q.Text()); continue; }
			for (size_t K = 1; K + 1 < N->Middle.size(); ++K) { W.push_back(N->Middle[K]); if (W.back().R <= 0) W.back().R = R; }
		}
		Plan P(D.Id, W, O["kmh"].Num(12));
		P.L.Side = O["side"].Num(1.6); P.L.Clock = O["clock"].Num(); P.L.Cold = true;
		for (const Json& Q : O["do"].A)
		{
			if (Q.Has("x")) P.X(Q["x"].Num()); else if (Q.Has("y")) P.Y(Q["y"].Num());
			D.Tips.resize(P.L.Acts.size());
			const size_t First = P.L.Acts.size();
			const std::vector<Json> One = {Q["do"]};
			for (const Json& T : Q["do"].Is == Json::Kind::List ? Q["do"].A : One) if (!Put(P, T.Text())) Wrong(T.Text());
			D.Tips.resize(P.L.Acts.size());
			if (First < D.Tips.size()) D.Tips[First] = {Q["say"].Text(), Q["why"].Text()};
		}
		for (const Json& Q : O["caps"].A)
		{
			P.S = 0;
			const double A = Q.At(0).Text() == "x" ? P.X(Q.At(1).Num()).S : P.Y(Q.At(1).Num()).S;
			P.L.Caps.push_back({A, Q.At(2).Text() == "x" ? P.X(Q.At(3).Num()).S : P.Y(Q.At(3).Num()).S, Q.At(4).Num()});
		}
		D.L = P.L;
	}
	static bool Put(Plan& P, const std::string& Text)
	{
		using Do = Act::Do;
		std::string What, Id; std::vector<double> V; double N = 0; int At = 0;
		if (!Split(Text, What, Id, V)) return false;
		const auto One = [&](Do K, const char* On, const char* Off) { if (Id != On && Id != Off) return false; P.Put(K, Id == On ? 1 : 0); return true; };
		if (What == "talk") { P.Wait(0); return true; }
		if (What == "wait") { if (!Number(Id, N)) return false; P.Wait(N); return true; }
		if (What == "look") { if (!Eye(Id, At)) return false; P.Look((See)At, V.empty() ? 0.6 : V[0]); return true; }
		if (What == "signal") { if (Id != "left" && Id != "right" && Id != "off") return false; P.Blink(Id == "left" ? 1 : Id == "right" ? -1 : 0); return true; }
		if (What == "gear") { const int G = GearOf(Id); if (G < 0) return false; P.Put(Do::Shift, G); return true; }
		if (What == "gas") { if (!Number(Id, N) || V.empty()) return false; P.Put(Do::Raw, N, 0, V[0]); return true; }
		if (What == "green") { P.Put(Do::Green, Id == "S" ? 2 : Id == "A" ? 1 : 0); return Id == "A" || Id == "B" || Id == "S"; }
		if (What == "hand") return One(Do::Hand, "on", "off");
		if (What == "window") return One(Do::Window, "down", "up");
		if (What == "belt") return One(Do::Belt, "on", "off");
		if (What == "key") return One(Do::Key, "run", "off");
		if (What == "quiet") { P.Put(Do::Quiet); return true; }
		if (What == "seen") { P.Put(Do::Seen); return true; }
		if (What == "back") { if (!Number(Id, N) || N <= 0) return false; P.Put(Do::Back, N, 1); return true; }
		if (What == "stop") { P.Stop(); return true; }
		if (What == "go") { P.Go(); return true; }
		return false;
	}
};

struct Coach
{
	struct Row { std::string Key; double At = -99, Value = 0; bool On = false; };      // of Demos::Words, since when; Value: a speed that the words name; On: it is being done now
	struct Out
	{
		Orders O;                               // hands, feet and eyes while he drives, and in the cabin
		Boarding::Input B;                      // on foot, at the door and in the menu: only Ahead, TurnX, TurnY, Act, Lift, MenuX
		bool Toggle = false, Lock = false, Belt = false, Start = false; int Move = 0;      // buttons that are pressed once
		bool Held = false;                      // everything stands still until he has said it
		double Pace = 1;                        // how fast the world should go: slower when he needs more time for his words than is left
		bool Spoke = false;                     // Now is new
	};
	struct Ahead_ { std::string Text; double Metres = -1; bool Key = false; };      // what comes next; Key: Text is one of Demos::Words

	const Demo* D = nullptr;
	const Demos* All = nullptr;
	Tip Now; double NowAt = -99;                // what he says, and since when, his own seconds
	Row Eyes_, Hands, Feet, Wheel;
	Ahead_ Next_;
	double T = 0, Stood = 0, Pace = 1;          // his seconds; of them with everything held; how fast the world goes
	size_t Told = 0;                            // sentences
	std::function<double(const std::string&)> Long;      // how many seconds the voice needs for it; 0: there is no voice

	bool Is() const { return D != nullptr; }
	bool Fresh() const { return T < Until + 2.5; }      // what he said still stands on the screen
	bool Over() const { return D && At == Part::Over && Rests > 1; }
	bool Drives() const { return D && At == Part::Drive; }
	const Lesson& Lesson_() const { return Copy.L; }
	Pupil& Hand() { return *P; }

	void Begin(const Demos& From, const Demo& What, double Reach)
	{
		const auto Voice = Long;
		*this = Coach(); Long = Voice;
		All = &From; Copy = What; D = &Copy;
		At = Part::Before;
		P = std::make_shared<Pupil>(Copy.L.Ways.empty() ? Nowhere() : Copy.L, Reach);
		Find();
		Turn();
	}
	void End() { *this = Coach(); }

	// One frame, before the car's own step. Dt: seconds of the world, Real: of whoever listens.
	Out Step(const Car& C, const Gauges& G, const Signals& Clock, const Boarding& Seat, const Dash& Panel, bool Hand_, double Dt, double Real)
	{
		Out O;
		if (!D) return O;
		T += Real;
		if (At == Part::Before || At == Part::After) Foot(O, Seat, Panel, Dt);
		else if (At == Part::Drive) Ride(O, C, G, Clock, Hand_, Dt, Real);
		else { O.O.In.Brake = 0.3; Rests += Real; }
		if (At != Part::Drive) O.O.In.Steer = C.Steer / C.S.MaxSteer;         // the wheel stays as it is
		if (O.Held) Stood += Real;
		Pace += (O.Pace - Pace) * std::min(1.0, 8 * Real); O.Pace = O.Held ? 1 : Pace;
		return O;
	}

private:
	enum class Part { Before, Drive, After, Over } At = Part::Over;
	Demo Copy;
	std::shared_ptr<Pupil> P;                   // looks at Copy
	double Until = -99;                         // when he has said it
	double Rests = 0;                           // after the last of it
	size_t Due = 0; bool Said = false;          // the next act with a sentence; it was said
	// on foot and in the cabin
	size_t Step_ = 0; int Stage = 0; double Passed = 0; bool Began = false; std::vector<Point> Path;
	// what the feet and hands do has to last a little before it is told
	std::string Foot_, Rim; double FootT = 0, RimT = 0, Last = 0;

	static const Lesson& Nowhere() { static const Lesson L = [] { Lesson Q; Q.Ways.push_back({{0, 0}, {1, 0}}); return Q; }(); return L; }
	static double Letters(const std::string& S) { double N = 0; for (const char C : S) N += (C & 0xC0) != 0x80; return N; }
	double Seconds(const std::string& S) const { const double V = Long ? Long(S) : 0; return V > 0 ? V + 0.15 : 0.7 + 0.15 * Letters(S); }
	void Tell(const Tip& W, Out& O) { Now = W; NowAt = T; Until = T + Seconds(W.Say); O.Spoke = true; ++Told; }
	bool Talks() const { return T < Until; }
	void Find() { while (Due < Copy.Tips.size() && Copy.Tips[Due].Say.empty()) ++Due; P->Gate = Due; Said = false; }
	void Set(Row& R, const std::string& Key, double Value = 0) { if (R.Key != Key || !R.On) { R.Key = Key; R.At = T; } R.Value = Value; R.On = true; }
	void Turn()                                 // to the next part that has something to do
	{
		if (At == Part::Before && Step_ >= Copy.Before.size()) At = Part::Drive;
		if (At == Part::Drive && (Copy.L.Ways.empty() || Done)) { At = Part::After; Step_ = 0; Stage = 0; Began = false; }
		if (At == Part::After && Step_ >= Copy.After.size() && !Talks()) At = Part::Over;
	}
	bool Done = false;                          // the drive

	void Ride(Out& O, const Car& C, const Gauges& G, const Signals& Clock, bool Hand_, double Dt, double Real)
	{
		const bool Rest = std::abs(C.U) < 0.03;
		const double S = P->Bumper(), V = std::max(0.0, C.U);
		if (Due < Copy.Tips.size() && !Said && !Talks())
		{
			const Act& A = Copy.L.Acts[Due];
			const Tip& W = Copy.Tips[Due];
			const double Way = A.At - S, Needs = V * Seconds(W.Say);
			const bool Halts = A.What == Act::Do::Stop;
			if (A.At >= 0 ? Way < Needs + (Halts ? V * V / 2 + 4 : 0.2) : P->Due() == Due && P->Quiet()) { Tell(W, O); Said = true; }
		}
		if (Said && (!Talks() || Copy.L.Acts[Due].What == Act::Do::Stop)) { ++Due; Find(); }      // said: now he may do it
		// it is time to do it, and he has not said it yet: everything waits for him, but for somebody who stands anyway
		const bool Late = Due < Copy.Tips.size() && P->Due() == Due && P->Quiet() && (Copy.L.Acts[Due].At < 0 || Copy.L.Acts[Due].At <= S);
		if (Late && !(Rest && (Hand_ || P->Stands()))) { O.Held = true; return; }
		if (Due < Copy.Tips.size() && Copy.L.Acts[Due].At >= 0 && V > 0.3 && !(Said && Copy.L.Acts[Due].What == Act::Do::Stop))
		{
			const double Needs = Said ? Until - T : std::max(0.0, Until - T) + Seconds(Copy.Tips[Due].Say), Has = (Copy.L.Acts[Due].At - S) / V;
			if (Has < Needs + 0.1) O.Pace = Clamp(Has / (Needs + 0.1), 0.2, 1);
		}
		O.O = P->Step(C, G, Clock, Dt);
		Rows(O, C, Rest, Real);
		Look();
		if (O.O.Over && Rest && !Talks()) { Done = true; Turn(); }
		O.O.Over = false;
	}

	void Rows(const Out& O, const Car& C, bool Rest, double Dt)
	{
		if (O.O.Gaze >= 0) Set(Eyes_, Demos::KeyOf(Copy.L.Acts[(size_t)O.O.Gaze])); else if (Eyes_.On && T - Eyes_.At > 0.5) Set(Eyes_, "look:ahead");
		for (const Act& A : O.O.Touched) { Set(Hands, Demos::KeyOf(A)); Hands.At = T; }
		if (T - Hands.At > 3) Hands.On = false;
		const CarInput& In = O.O.In;
		const double V = std::abs(C.Kmh());
		const std::string F = In.Brake > 0.02 ? (Rest ? "hold" : C.G == Gear::R && In.Brake < 0.15 ? "creep" : O.O.Halt >= 0 || O.O.To < 1 ? "halt" : "brake") : In.Throttle > 0.02 ? (C.Kmh() > 9 && In.Throttle < 0.12 ? "keep" : "gas") : V > 8 ? "coast" : V > 0.3 ? "creep" : "rest";
		if (F != Foot_) { Foot_ = F; FootT = 0; }
		if ((FootT += Dt) > 0.25 && Feet.Key != F) Set(Feet, F);
		if (F == "brake" && O.O.To > 0) Feet.Value = O.O.To;
		const double Z = C.Steer / C.S.MaxSteer, Rate = (Z - Last) / std::max(Dt, 1e-4); Last = Z;      // left positive
		const std::string W = std::abs(Z) < 0.03 ? "wheel:straight" : std::abs(Z) > 0.88 ? (Z > 0 ? "wheel:full_left" : "wheel:full_right") : std::abs(Rate) < 0.04 ? "wheel:keep" : Rate * Z < 0 ? "wheel:back" : Z > 0 ? "wheel:left" : "wheel:right";
		if (W != Rim) { Rim = W; RimT = 0; }
		if ((RimT += Dt) > 0.2 && Wheel.Key != W) Set(Wheel, W);
	}
	void Look()                                 // for the line that says what comes next
	{
		Next_ = Ahead_();
		const double S = P->Bumper();
		for (size_t I = P->Due(); I < Copy.L.Acts.size(); ++I)
		{
			const Act& A = Copy.L.Acts[I];
			if (A.At < 0 || A.At < S + 0.3) continue;
			const std::string Key = Demos::KeyOf(A);
			if (!Copy.Tips[I].Say.empty()) { if (I < Due || (I == Due && Said)) continue; Next_ = {Copy.Tips[I].Say, A.At - S, false}; return; }
			if (!Key.empty()) { Next_ = {Key, A.At - S, true}; return; }
		}
	}

	// ---- on foot and in the cabin
	void Foot(Out& O, const Boarding& B, const Dash& H, double Dt)
	{
		using Do = Deed::Do;
		const std::vector<Deed>& List = At == Part::Before ? Copy.Before : Copy.After;
		if (B.OnFoot()) { O.O.In.Brake = 0; } else if (H.Runs() || At == Part::After) O.O.In.Brake = 0.3;
		if (T - Hands.At > 3) Hands.On = false;
		if (Step_ >= List.size()) { Turn(); return; }
		const Deed& K = List[Step_];
		if (!Began)
		{
			if (!K.Said.Say.empty() && Talks()) return;                         // one after the other
			if (!K.Said.Say.empty()) Tell(K.Said, O);
			Began = true; Stage = 0; Passed = 0; Path.clear(); Eyes_.On = false;
			Begin_(K, B);
			Next_ = Ahead_();
			for (size_t I = Step_ + 1; I < List.size(); ++I) if (!List[I].Said.Say.empty()) { Next_ = {List[I].Said.Say, -1, false}; break; }
		}
		Passed += Dt;
		const bool Heard = K.Said.Say.empty() || T > NowAt + 0.55 * (Until - NowAt);      // he does it while he says it
		bool Is = false;
		switch (K.What)
		{
		case Do::Side:
			if (!Path.empty()) { Set(Hands, "walk"); if (Walk(O, B, Path.front(), Dt)) Path.erase(Path.begin()); Passed = 0; break; }
			Set(Eyes_, K.B == 0 ? "look:ahead" : K.B == 1 ? "look:right" : "look:ahead"); Eyes_.On = false;
			if (!Down(O, B, K.B, Dt)) Passed = 0;
			Is = Passed > 1;
			break;
		case Do::Behind: Set(Eyes_, "look:back_right"); if (!Face(O, B, 180, -8, Dt)) Passed = 0; Is = Passed > 0.8; break;
		case Do::Open:
			if (B.OnFoot() && Stage == 0 && !Face(O, B, -75, -18, Dt)) break;
			if (!Heard) break;
			Set(Hands, "door:hold"); Stage = 1;
			if (B.Door < K.A) O.B.Act = true; else Is = true;
			break;
		case Do::Shut:
			if (B.OnFoot() && Stage == 0 && !Face(O, B, -75, -18, Dt)) break;
			if (!Heard) break;
			Set(Hands, "door:hold"); Stage = 1;
			if (B.Door > std::max(K.A, Boarding::Ajar)) O.B.Act = true; else Is = true;
			break;
		case Do::Press:
			if (Stage == 0) { if (!Heard) break; Stage = 1; Passed = 0; }
			Set(Hands, "door:press");
			O.B.Act = Passed < 0.1; Is = Passed > 0.7;
			break;
		case Do::Eyes: Set(Eyes_, std::string("look:") + Eyes::Name((See)K.B)); Eyes::Middle((See)K.B, O.O.Look, O.O.Nod); Is = Passed > K.A; break;
		case Do::Menu: Is = Row_(O, B, K, Dt); break;
		case Do::Close: if (B.Menu && Stage == 0) { Set(Hands, "menu:shut"); O.Toggle = true; Stage = 1; } Is = !B.Menu && Passed > 0.3; break;
		case Do::Lock: if (Stage == 0 && Heard) { Set(Hands, "lock"); O.Lock = true; Stage = 1; Passed = 0; } Is = Stage == 1 && Passed > 0.8; break;
		case Do::Belt: if (Stage == 0 && Heard) { Set(Hands, "belt:on"); O.Belt = true; Stage = 1; Passed = 0; } Is = Stage == 1 && Passed > 0.8; break;
		case Do::Check: O.O.In.Brake = 0.45; Set(Feet, "hold"); if (Heard) Set(Hands, K.B ? "gear:check" : "hand:check"); else Passed = 0; Is = Passed > 0.8; break;
		case Do::Start:
			O.O.In.Brake = 0.45; Set(Feet, "hold");
			if (Stage == 0 && Heard && Passed > 0.6) { Set(Hands, "key:run"); O.Start = true; Stage = 1; Passed = 0; }
			Is = Stage == 1 && Passed > 1;
			break;
		}
		if (Is) { ++Step_; Began = false; }
	}
	void Begin_(const Deed& K, const Boarding& B)                              // the way round the car, against the clock: 0 front, 1 left, 2 rear, 3 right
	{
		if (K.What != Deed::Do::Side) return;
		const double X = B.Hull.Long / 2, Y = B.Hull.Wide / 2;
		if (K.B == 1) Path = {{X + 1.0, Y + 0.9}, {0.4, Y + 1.25}};
		if (K.B == 2) Path = {{-X - 0.9, Y + 1.0}, {-X - 1.35, 0}};
		if (K.B == 3) Path = {{-X - 0.9, -Y - 1.0}, {0.2, -Y - 0.95}};
	}
	static double Off(double A) { return Wrap(A / 57.29577951308232) * 57.29577951308232; }
	bool Face(Out& O, const Boarding& B, double Yaw, double Pitch, double Dt) const      // turns the head there; true when it has come round
	{
		const double Y = Off(Yaw - B.Yaw), Q = Pitch - B.Pitch, Most = 170 * Dt;
		O.B.TurnX = Clamp(Y * std::min(1.0, 7 * Dt), -Most, Most); O.B.TurnY = Clamp(Q * std::min(1.0, 7 * Dt), -Most, Most);
		return std::abs(Y) < 6 && std::abs(Q) < 6;
	}
	bool Walk(Out& O, const Boarding& B, const Point& To, double Dt) const
	{
		const double X = To.first - B.X, Y = To.second - B.Y, L = std::hypot(X, Y), Yaw = -std::atan2(Y, X) * 57.29577951308232;
		if (L < 0.12) return true;
		Face(O, B, Yaw, -10, Dt);
		if (std::abs(Off(Yaw - B.Yaw)) < 28) O.B.Ahead = L < 0.5 ? 0.6 : 1;
		return false;
	}
	bool Down(Out& O, const Boarding& B, int Side, double Dt) const            // at the foot of the car on this side
	{
		const double Lx = B.Hull.Long / 2, Ly = B.Hull.Wide / 2;
		const double Px = Side == 0 ? Lx : Side == 2 ? -Lx : Clamp(B.X, -Lx, Lx), Py = Side == 1 ? Ly : Side == 3 ? -Ly : Clamp(B.Y, -Ly, Ly), X = Px - B.X, Y = Py - B.Y;
		return Face(O, B, -std::atan2(Y, X) * 57.29577951308232, std::atan2(0.3 - Boarding::Eye, std::hypot(X, Y)) * 57.29577951308232, Dt);
	}
	bool Row_(Out& O, const Boarding& B, const Deed& K, double)
	{
		if (!B.Menu) { if (Stage == 0) { Set(Hands, "menu:open"); O.Toggle = true; Stage = 1; Passed = 0; } else if (Passed > 0.5) Stage = 0; return false; }
		const int By = K.B - (int)B.Chosen;
		if (By) { if (Passed > 0.22) { Set(Hands, "menu:move"); O.Move = By > 0 ? 1 : -1; Passed = 0; } return false; }
		if (Stage < 2) { Stage = 2; Passed = 0; }
		if (Passed < 0.4) return false;
		if (K.B < 3)
		{
			const Boarding::Slide& S = K.B == 0 ? B.Seat : K.B == 1 ? B.Rest : B.Wheel;
			Set(Hands, "menu:slide");
			if (std::abs(K.A - S.At) > 0.02) { O.B.MenuX = K.A > S.At ? 0.8 : -0.8; return false; }
		}
		else if (K.B < 6)
		{
			const See M = K.B == 3 ? See::Room : K.B == 4 ? See::LeftMirror : See::RightMirror;
			Set(Hands, "menu:mirror"); Set(Eyes_, std::string("look:") + Eyes::Name(M));
			Eyes::Middle(M, O.O.Look, O.O.Nod);
			if (std::abs(B.Off[K.B - 3]) > 0.03) { O.B.Lift = true; return false; }
		}
		else if (Stage == 2) { Set(Hands, "lock"); O.Lock = true; Stage = 3; Passed = 0.4; return false; }
		return Passed > 0.9 && !Talks();
	}
};
}
