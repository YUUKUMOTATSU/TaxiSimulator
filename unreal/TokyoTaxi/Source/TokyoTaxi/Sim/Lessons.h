#pragma once
// Every mistake the examiner knows, made on purpose, and the same drive without it. Driven by Pupil.h: in unreal/tests/score_test.cpp and in the game with -ExamCheck -ExamDrives. No engine types.
#include <functional>
#include <string>
#include <vector>
#include "Pupil.h"
#include "Sheet.h"

namespace sim
{
struct Plan                                     // writes a lesson down in the order it is driven
{
	using Do = Act::Do;
	Lesson L;
	double S = 0;                               // where the last act was, metres of the bumper along the way

	Plan(const std::string& Id, const std::vector<Corner>& Way, double Kmh = 12) { L.Id = Id; L.Kmh = Kmh; L.Ways.push_back(Bent(Way, FineLine)); }
	double Along(bool Vertical, double V) const // the next place where the way crosses this line
	{
		const Outline& W = L.Ways.back();
		double Q = 0;
		for (size_t I = 1; I < W.size(); ++I)
		{
			const double A = Vertical ? W[I - 1].second : W[I - 1].first, B = Vertical ? W[I].second : W[I].first, D = std::hypot(W[I].first - W[I - 1].first, W[I].second - W[I - 1].second);
			if (A != B && (V - A) * (V - B) <= 0) { const double At = Q + D * (V - A) / (B - A); if (At > S - 0.01) return At; }
			Q += D;
		}
		return Q;
	}
	Plan& X(double V) { S = Along(false, V); Due = S; return *this; }      // the next act happens when the bumper is there
	Plan& Y(double V) { S = Along(true, V); Due = S; return *this; }
	Plan& At(double V) { S = Due = V; return *this; }
	Plan& Put(Do What, double A = 0, double B = 0, double C = 0) { L.Acts.push_back({What, Due, A, B, C}); Due = -1; return *this; }
	Plan& Look(See At, double Seconds = 0.5) { return Put(Do::Look, (int)At, Seconds); }
	Plan& Both() { return Look(See::Left).Look(See::Right); }
	Plan& Change(int Side) { return Look(See::Room).Look(Side > 0 ? See::LeftMirror : See::RightMirror).Look(Side > 0 ? See::BackLeft : See::BackRight); }
	Plan& Blink(int Side) { return Put(Do::Blink, Side); }
	Plan& Signal(int Side) { return Look(See::Room, 0.4).Look(Side > 0 ? See::LeftMirror : See::RightMirror, 0.4).Put(Do::Seen).Blink(Side); }      // the mirrors first, then the lamp
	Plan& Behind(int Side) { return Look(Side > 0 ? See::BackLeft : See::BackRight).Look(See::Ahead, 0.25); }      // over the shoulder, and to the front again before the wheel turns
	Plan& Go() { return Put(Do::Go); }
	Plan& Stop() { return Put(Do::Stop); }
	Plan& Wait(double T) { return Put(Do::Wait, T); }

private:
	double Due = -1;
};

struct Lessons
{
	const Course& C;
	const Rules& Book;
	std::vector<Lesson> All;

	Lessons(const Course& Yard, const Rules& Points) : C(Yard), Book(Points)
	{
		Test();
		Each("起步", {"door", "belt", "mirrors", "hand", "engine", "shift", "jump", "rev", "look_go", "hint_go_order", "go_signal_none", "go_signal_early", "go_signal_kept"}, [this](const std::string& M) { return Start(M); });
		Each("绕过停着的车", {"change_signal_none", "change_signal_early", "change_signal_kept", "change_signal_late", "look_change", "side_gap", "helped", "body_light", "body_hard"}, [this](const std::string& M) { return Around(M); });
		Each("指示速度的直线", {"task_speed", "over_speed", "brake_once", "brake_sharp", "sharp_wheel", "weave_small", "weave_big", "look_away", "right_side", "hint_middle", "coast"}, [this](const std::string& M) { return Straight(M); });
		Each("一时停止后左转", {"no_stop", "line_far", "look_cross", "look_left", "turn_signal_none", "turn_signal_early", "turn_signal_kept", "turn_signal_late", "cross_left_none", "left_open", "cross_left_late", "cross_left_swing", "left_wide"}, [this](const std::string& M) { return LeftTurn(M); });
		Each("不停车左转", {"slow_turn"}, [this](const std::string& M) { return Quick(M); });
		Each("信号路口右转", {"red", "amber", "dawdle", "stuck", "brake_wait", "creep", "cross_right_none", "cross_right_open", "cross_right_late", "cross_right_swing", "right_early", "right_outside", "hint_right_look", "on_zebra"}, [this](const std::string& M) { return RightTurn(M); });
		Each("S 路", {"narrow_none", "narrow_open", "narrow_late", "narrow_swing", "look_back", "look_backing", "kerb_touch", "kerb_up", "kerb_far", "cannot_pass"}, [this](const std::string& M) { return Snake(M); });
		Each("坡道", {"roll_small", "roll_mid", "roll_far", "slow_crest", "slow_steep", "hint_hill_look", "hint_hill_hand", "coast_hill"}, [this](const std::string& M) { return Hill(M); });
		Each("道口", {"rail_no_stop", "rail_alarm", "rail_inside", "look_rail"}, [this](const std::string& M) { return Rail(M); });
		Each("终点", {"pole", "park_far", "park_askew", "park_hand", "park_engine", "park_gear", "look_out", "look_mirror"}, [this](const std::string& M) { return Goal(M); });
		Each("弯道", {"bend_small", "bend_big", "bend_brake"}, [this](const std::string& M) { return Bend(M); });
		Each("看不清左右的路口", {"slow_blind", "brake_rough"}, [this](const std::string& M) { return Blind(M); });
		Each("一般直线", {"flow_speed", "horn"}, [this](const std::string& M) { return Flow(M); });
		Each("西侧路上变线", {"change_signal_soon"}, [this](const std::string& M) { return Over_(M); });
		Each("没有指示速度的路", {"fast_small", "fast_big"}, [this](const std::string& M) { return Hasty(M); });
		Each("S 路里的速度", {"fast_small"}, [this](const std::string& M) { return Snake(M.empty() ? "" : "fast"); });
		Each("直行过信号路口", {"cross_fast", "cross_rush"}, [this](const std::string& M) { return Over(M); });
		Each("停下看过左右以后", {"dawdle", "stuck_long"}, [this](const std::string& M) { return Idle(M); });
		Each("过了信号路口再左转", {"turn_signal_soon"}, [this](const std::string& M) { return Soon(M); });
		Each("停止线前让横着来的车", {"priority", "obstruct"}, [this](const std::string& M) { return GiveWay(M); });
		Each("后面有车时起步", {"rear_obstruct"}, [this](const std::string& M) { return PullOut(M); });
		Each("跟在慢车后面", {"follow_gap"}, [this](const std::string& M) { return Follow(M); });
		Each("路边站着人", {"walker_gap"}, [this](const std::string& M) { return Beside(M); });
		Each("左转时人行横道上有人", {"walker_stop"}, [this](const std::string& M) { return OnFoot(M); });
		Each("路口对面堵着", {"block_cross"}, [this](const std::string& M) { return Jam(M); });
		Each("绕障碍时对面来车", {"hint_oncoming", "right_oncoming"}, [this](const std::string& M) { return Oncoming(M); });
		Each("夜里开车", {"hint_lights"}, [this](const std::string& M) { Lesson L = Around(""); L.Dark = true; L.Lights = M.empty(); return L; });
	}

private:
	using Do = Act::Do;

	void Each(const char* Name, const std::vector<std::string>& Keys, const std::function<Lesson(const std::string&)>& Make)
	{
		Lesson Right = Make("");
		Right.Id = std::string(Name) + "：全部做对";
		All.push_back(Right);
		for (const std::string& K : Keys)
		{
			Lesson L = Make(K);
			const Rule* R = Book.Find(K);
			L.Id = std::string(Name) + "：" + (R ? R->Zh : K);
			L.Jerky = true;                         // the slips are measured to the centimetre: hands and feet that do exactly what they are told
			if (L.Want.empty()) L.Want = {K};
			if (R) { L.Score = R->Is == Rule::Kind::Plain ? 100 - R->Points : 100; L.Ends = R->Is == Rule::Kind::Stop; }
			for (const std::string& Q : L.Want) if (Q != K) if (const Rule* O = Book.Find(Q)) L.Score -= O->Is == Rule::Kind::Plain ? O->Points : 0;
			All.push_back(L);
		}
	}

	// ---- the drives; M is the mistake, empty for none
	Lesson Start(const std::string& M) const
	{
		const bool Soon = M == "go_signal_kept";                              // in the lane sooner: the lamp stays on long enough before the bend
		Plan P("", {{38.56, 114.15, 0}, {Soon ? 43 : 42.5, 114.15, Soon ? 16.0 : 22.0}, {Soon ? 49.6 : 51.5, 112.3, Soon ? 16.0 : 22.0}, {76.2, 112.3, 15.35}, {76.2, 70, 0}});
		P.L.Cold = true;
		if (M == "jump") P.L.Traction = 9000;
		if (M == "engine") P.Put(Do::Hand, 0).Put(Do::Foot, 0).Wait(0.5);
		if (M != "belt") P.Put(Do::Belt, 1);
		P.Put(Do::Key, 1).Wait(0.6);
		if (M == "engine") P.Put(Do::Foot, 0.25);
		if (M == "door") P.Put(Do::Door, 1);
		if (M == "rev") P.Put(Do::Raw, 0.95, 0, 1.5).Put(Do::Hold).Wait(2.5);
		P.Look(See::Room).Look(See::LeftMirror);
		if (M != "mirrors") P.Look(See::RightMirror);
		P.Put(Do::Seen);
		if (M != "go_signal_none") P.Blink(-1);
		P.Wait(1.7);
		if (M == "shift") P.Put(Do::Hand, 0).Put(Do::Foot, 0).Wait(0.3);
		P.Put(Do::Shift, (int)Gear::D);
		if (M == "shift") P.Wait(0.1).Put(Do::Foot, 0.25);
		P.Wait(0.5);
		if (M != "hand") P.Put(Do::Hand, 0);
		P.Look(See::BackLeft);
		if (M != "look_go") P.Look(See::BackRight);
		if (M == "hint_go_order") P.Look(See::Room);
		P.Put(Do::Seen).Wait(0.1);
		if (M == "jump") P.Put(Do::Raw, 1, 0, 0.5);
		if (M == "hand") P.Put(Do::Raw, 1, 0, 4.5).Put(Do::Hand, 0);
		P.Go();
		if (M == "go_signal_kept") P.L.Caps = {{P.Along(false, 50), 999, 7}};
		if (M == "go_signal_early") P.X(47.8).Blink(0);
		else if (M != "go_signal_none") P.X(M == "go_signal_kept" ? 63 : 66).Blink(0);
		P.X(75).Stop();
		return P.L;
	}

	Lesson Around(const std::string& M) const
	{
		if (M == "helped" || M == "body_light" || M == "body_hard")
		{
			Plan P("", {{2.45, 40, 0}, {2.45, 80, 0}}, M == "helped" ? 20 : 6);
			P.Go();
			if (M == "body_light") P.Y(65.9).Stop().Look(See::BackLeft, 0.6).Wait(0.8).Look(See::BackRight, 3).Put(Do::Back, 1);
			else P.Wait(20);
			return P.L;
		}
		const double Off = M == "side_gap" ? 3.55 : 3.98;
		Plan P("", {{2.45, 20, 0}, {2.45, 52, 25}, {Off, 61, 25}, {Off, 80, 25}, {2.45, 89, 25}, {2.45, 106, 0}});
		P.Go();
		if (M != "change_signal_none" && M != "change_signal_late") P.Y(35.3).Signal(-1); else P.Y(35.3).Look(See::Room).Look(See::RightMirror);
		P.Y(45).Behind(-1);
		if (M == "change_signal_late") P.Y(50.5).Blink(-1);
		if (M == "change_signal_kept") return P.L.Ways[0] = Bent({{2.45, 20, 0}, {2.45, 52, 25}, {3.98, 61, 25}, {3.98, 106, 0}}, FineLine), P.Y(82).Blink(0).Y(90).Stop(), P.L;
		if (M != "change_signal_none") P.Y(M == "change_signal_early" ? 57 : 65.5).Blink(0);
		if (M == "look_change") P.Y(69.5).Blink(1); else P.Y(66.5).Signal(1).Y(74.5).Behind(1);
		P.Y(96.5).Blink(0).Y(101).Stop();
		return P.L;
	}


	Lesson Straight(const std::string& M) const
	{
		const double X = M == "right_side" ? 74.5 : M == "hint_middle" ? 75.6 : 77.25;
		std::vector<Corner> Way = {{X, 80, 0}, {X, 10, 0}};
		if (M == "weave_small") Way = {{X, 80, 0}, {X, 60, 60}, {X - 0.6, 48, 60}, {X, 36, 60}, {X, 10, 0}};
		if (M == "weave_big") Way = {{X, 80, 0}, {X, 62, 60}, {X - 1.15, 48, 60}, {X, 34, 60}, {X, 10, 0}};
		if (M == "sharp_wheel") Way = {{X, 80, 0}, {X, 46, 0}, {X - 1.2, 45, 0}, {X - 1.2, 10, 0}};
		Plan P("", Way, M == "task_speed" ? 20 : M == "over_speed" ? 36 : 29);
		P.L.Hard = M == "brake_once";
		if (M == "sharp_wheel") { P.L.Side = 99; P.L.Sticky = true; }
		P.Go();
		if (M == "look_away") P.Y(60).Look(See::Left, 3.2);
		if (M == "sharp_wheel") P.Y(70).Blink(-1).Y(63).Change(-1).Y(29).Blink(0);
		if (M == "coast") P.Y(56).Put(Do::Shift, (int)Gear::N).Put(Do::Raw, 0, 0, 0.8).Put(Do::Shift, (int)Gear::D);
		if (M == "brake_sharp") P.Y(40).Put(Do::Raw, 0, 0.12, 0.3).Put(Do::Raw, 0, 0.75, 0.5);
		P.Y(17).Stop();
		return P.L;
	}

	Lesson LeftTurn(const std::string& M) const
	{
		double X0 = 47.85, X1 = 47.45, A = 73.7, B = 82.7, Out = 107.6;
		if (M == "cross_left_none") X0 = X1 = 48.08;
		if (M == "left_open") { X0 = 48.55; X1 = 48.1; }
		if (M == "cross_left_late") { X0 = 48.2; A = 89.7; B = 95.7; }
		std::vector<Corner> Way = {{X0, 55.7, 0}, {X0, A, 25}, {X1, B, 25}, {X1, Out, 4.4}, {25, Out, 0}};
		if (M == "cross_left_none") Way = {{X0, 55.7, 0}, {X0, Out, 4.4}, {25, Out, 0}};
		if (M == "cross_left_swing") Way = {{X0, 55.7, 0}, {X0, A, 25}, {X1, B, 25}, {X1, 93.7, 8}, {X1 + 0.55, 99.7, 6}, {X1 + 0.55, Out, 4.2}, {25, Out, 0}};
		if (M == "left_wide") Way = {{X0, 55.7, 0}, {X0, A, 25}, {X1, B, 25}, {X1, 109.55, 4.6}, {25, 108.5, 0}};
		Plan P("", Way);
		P.L.Sticky = M == "turn_signal_kept";
		P.Go();
		if (M == "look_left") P.Y(70.7).Blink(1);
		else
		{
			P.Y(67.5).Look(See::Room, 0.4).Look(See::LeftMirror, 0.4).Put(Do::Seen);
			if (M != "turn_signal_none" && M != "turn_signal_late") P.Y(70.7).Blink(1);
			P.Y(72).Behind(1);
			if (M == "turn_signal_late") P.Y(89.7).Blink(1);
			P.Y(92.7).Look(See::LeftMirror);
		}
		if (M == "line_far") P.Y(98.3).Stop().Wait(0.5).Go();
		if (M == "no_stop") P.Y(95.7); else P.Y(100.8).Stop().Wait(0.5);
		P.Look(See::Left, 0.6);
		if (M != "look_cross") P.Look(See::Right, 0.6);
		if (M == "look_left") P.Wait(6);
		else if (M == "no_stop") P.Look(See::BackLeft);
		else P.Wait(1.3).Look(See::BackLeft);
		P.Go();
		if (M == "turn_signal_early") P.Y(106.8).Blink(0);
		if (M == "turn_signal_kept") { P.L.Caps = {{P.X(43).S, 999, 8}}; P.X(30.6).Blink(0); }
		P.X(M == "turn_signal_kept" ? 29.1 : 35).Stop();
		return P.L;
	}


	Lesson Quick(const std::string& M) const    // from the south side of the outer road into the main road, no stop line there
	{
		Plan P("", {{6, 3.9, 0}, {22.6, 3.9, M == "slow_turn" ? 5.6 : 5.2}, {22.6, 30, 0}}, M == "slow_turn" ? 12 : 10);
		if (M == "slow_turn") P.L.Side = 3.4;
		P.Signal(1).Wait(0.5).Go().X(12).Look(See::Right).Look(See::BackLeft).Look(See::Ahead, 0.25).Y(24).Stop();
		return P.L;
	}

	Lesson RightTurn(const std::string& M) const
	{
		double X0 = 22.8, X1 = 23.35, A = 19.5, B = 27.5, Out = 51.0, R = 6.2;
		if (M == "cross_right_none") X0 = X1 = 22.65;
		if (M == "cross_right_open") { X0 = 22.4; X1 = 23.0; }
		if (M == "cross_right_late") { A = 32.6; B = 37.6; }
		std::vector<Corner> Way = {{X0, 9.5, 0}, {X0, A, 20}, {X1, B, 20}, {X1, Out, R}, {60, Out, 0}};
		if (M == "cross_right_none") Way = {{X0, 9.5, 0}, {X0, Out, 7.5}, {60, Out, 0}};
		if (M == "cross_right_swing") Way = {{X0, 9.5, 0}, {X0, A, 20}, {X1, B, 20}, {X1, 35.6, 8}, {X1 - 0.5, 42.1, 8}, {X1 - 0.5, 50.8, 6.4}, {60, 50.8, 0}};
		if (M == "right_early") Way = {{X0, 9.5, 0}, {X0, A, 20}, {X1, B, 20}, {X1, 41.6, 6}, {29.6, 50.3, 6}, {60, 50.3, 0}};
		if (M == "right_outside") Way = {{X0, 9.5, 0}, {X0, A, 20}, {X1, B, 20}, {X1, 51.9, 3.7}, {60, 51.9, 0}};
		Plan P("", Way);
		P.L.Clock = M == "amber" ? 11.8 : M == "stuck" || M == "dawdle" ? 30 : 23;
		P.Go().Y(12.9).Signal(-1).Y(17.5).Behind(-1).Y(35.6).Look(See::RightMirror);
		if (M == "creep") P.Y(39.55).Stop().Wait(1).Put(Do::Raw, 0, 0.02, 1.5).Put(Do::Raw, 0, 0.4, 0.6).Put(Do::Hold).Put(Do::Foot, 0.3).Put(Do::Green, 1).Go();
		else if (M == "brake_wait") P.Y(40.35).Stop().Put(Do::Shift, (int)Gear::N).Put(Do::Foot, 0).Wait(2.5).Put(Do::Foot, 0.3).Wait(0.5).Put(Do::Shift, (int)Gear::D).Put(Do::Green, 1).Go();
		else if (M == "stuck") return P.Y(40.35).Stop().Put(Do::Green, 1).Wait(19.5), P.L;
		else if (M != "red" && M != "amber") { P.Y(40.35).Stop().Put(Do::Green, 1); if (M == "dawdle") P.Wait(6.5); P.Go(); }
		if (M != "hint_right_look") P.Look(See::Right).Look(See::BackRight);
		else { for (Act& Q : P.L.Acts) if (Q.What == Do::Look) Q.A = (int)See::Room; }
		if (M == "on_zebra") P.X(33.3).Stop().Wait(2).Go();
		if (M == "right_early") { P.L.Sticky = true; P.X(36.5).Blink(0); }
		P.X(39.5).Stop();
		return P.L;
	}

	Lesson Middle() const                       // right at the signals: into the middle on green, two come the other way, and round when the lamp has changed
	{
		Plan P("", {{22.65, 9.5, 0}, {22.65, 19.5, 20}, {23.4, 27.5, 20}, {23.4, 51.0, 6.2}, {60, 51.0, 0}});
		P.L.Clock = 23; P.L.Others = {{"干道", -1, 42.7, 10}, {"干道", -1, 22.7, 10, false, 24}};
		P.Go().Y(12.9).Signal(-1).Y(17.5).Behind(-1).Y(35.6).Look(See::RightMirror).Y(40.35).Stop().Put(Do::Green, 1).Go().Look(See::Right).Look(See::BackRight).Y(47.1).Stop().Wait(12.5).Look(See::Right).Go().X(39.5).Stop();
		return P.L;
	}

	Lesson Late(double Waits) const             // stands at the line and drives off just about when the lamp turns amber
	{
		Plan P("", {{22.65, 29.65, 0}, {22.65, 35.65, 12}, {22.65, 62, 25}});
		P.L.Clock = 12;
		P.Go().Y(40.35).Stop().Wait(Waits).Go().Y(58).Stop();
		return P.L;
	}

	Lesson Snake(const std::string& M) const
	{
		const Passage* Q = C.Find("S 路 1");
		if (M == "kerb_touch" || M == "kerb_up" || M == "kerb_far")           // the left front wheel against the side of the main road
		{
			Plan P("", M == "kerb_touch" ? std::vector<Corner>{{22.45, 59.1, 0}, {22.45, 81.1, 15}, {19.75, 101.1, 0}} : std::vector<Corner>{{22.45, 59.1, 0}, {22.45, 85.1, 6}, {14.0, 101.1, 0}}, 12);
			P.L.Ways.push_back(Bent({{22.45, 59.1, 0}, {22.45, 105.1, 0}}, FineLine));
			P.L.Caps = {{22, 60, M == "kerb_touch" ? 2.0 : 7.0}};
			P.Go().Put(Do::Kerb, M == "kerb_touch" ? 0 : M == "kerb_up" ? 0.75 : 1.6);
			if (M == "kerb_far") return P.L;
			const auto Off = [&P](double Way) { P.Look(See::BackLeft, 0.7).Wait(0.8).Look(See::BackRight, 4).Put(Do::Back, Way); };
			Off(M == "kerb_up" ? 2.4 : 1.2);
			if (M == "kerb_up") { P.Go().Put(Do::Kerb, 0); Off(1.6); }        // the same place once more
			P.Put(Do::Way, 1).Go().At(40).Stop();
			return P.L;
		}
		double X0 = 22.5, X1 = 22.5, A = 81, B = 88;
		if (M == "narrow_none") X0 = X1 = 22.7;
		if (M == "narrow_open") { X0 = 23.2; X1 = 22.75; }
		if (M == "narrow_late") { X0 = 22.9; A = 87; B = 92.5; }
		std::vector<Corner> Way = {{X0, 59.05, 0}};
		if (X0 != X1) { Way.push_back({X0, A, 25}); Way.push_back({X1, B, 25}); }
		if (M == "narrow_swing") for (const Corner& E : {Corner{X1, 88, 7}, Corner{X1 + 0.8, 94, 5}}) Way.push_back(E);
		Way.push_back(M == "narrow_swing" ? Corner{X1 + 0.8, 100.5, 4.4} : Corner{X1, 100.5, 3.9});
		for (size_t I = 1; I + 1 < Q->Middle.size(); ++I) Way.push_back(Q->Middle[I]);
		Way.push_back({2.45, 80.87, 5}); Way.push_back({2.45, 97, 0});
		Plan P("", Way);
		P.L.Side = 1.2;
		if (M == "fast") { P.L.Side = 2.6; P.L.Kmh = 17; P.L.Caps = {{0, P.Along(true, 100) + 4, 10}, {P.L.Ways[0].empty() ? 0 : P.Along(false, 9), 999, 10}}; }
		P.Go().Y(66).Signal(1).Y(76).Behind(1).Y(90).Look(See::Right).Look(See::LeftMirror).Look(See::BackLeft).Look(See::Ahead, 0.25);
		const int Times = M == "cannot_pass" ? 4 : M == "back2" ? 2 : M == "back1" || M == "look_back" || M == "look_backing" ? 1 : 0;
		const double In = P.X(18).Y(94).S;
		for (int I = 0; I < Times; ++I)
		{
			P.At(In + I * 0.9).Stop();
			if (M != "look_back") P.Look(See::BackLeft, 0.6);
			P.Wait(0.8);
			if (M != "look_back" && M != "look_backing") P.Look(See::BackLeft, 2);
			P.Put(Do::Back, M == "look_backing" ? 1.8 : 0.6).Go();
		}
		if (M == "cannot_pass") { P.L.Want = {"switch_back", "switch_back", "cannot_pass"}; return P.L; }
		P.X(13.5).Signal(-1).Both().Look(See::BackRight).Look(See::Ahead, 0.25).Y(93).Stop();
		return P.L;
	}


	Lesson Hill(const std::string& M) const
	{
		Plan P("", {{78.6, 12.6, 0}, {82.7, 17.5, 10}, {82.7, 68, 0}}, M == "slow_crest" || M == "slow_steep" ? 15.5 : 10);
		if (M == "slow_crest") P.L.Caps = {{P.Along(true, 44.5), 99, 10}};
		if (M == "slow_steep") P.L.Caps = {{0, P.Along(true, 44.3), 10}, {P.Along(true, 57.6), 99, 10}};
		P.Go().Y(31.2).Stop().Wait(0.5);
		const auto Roll = [&P](double To) { P.Look(See::BackRight).Put(Do::Roll, To).Wait(0.6); };
		if (M.rfind("roll_", 0) == 0) P.Put(Do::Green, 2);                    // on red it is not the time to try
		if (M == "roll_none" || M == "roll_twice") Roll(0.2);
		if (M == "roll_small" || M == "roll_twice") Roll(0.4);
		if (M == "roll_mid") Roll(0.7);
		if (M == "roll_far") return Roll(1.1), P.L;
		if (M != "hint_hill_hand") P.Put(Do::Hand, 1).Wait(0.5);
		P.Put(Do::Green, 2).Look(See::Room).Look(See::RightMirror);
		if (M != "hint_hill_look") P.Look(See::BackRight);
		P.Wait(1.6).Put(Do::Raw, M == "hint_hill_hand" ? 0.8 : 0.5, 0, 0.7);
		if (M != "hint_hill_hand") P.Put(Do::Hand, 0);
		P.Go();
		if (M == "coast_hill") P.Y(48).Put(Do::Shift, (int)Gear::N).Put(Do::Raw, 0, 0.1, 1.2).Put(Do::Shift, (int)Gear::D);
		else P.Y(47).Put(Do::Shift, (int)Gear::B);
		P.Y(55.5).Stop().Wait(0.5).Put(Do::Shift, (int)Gear::D).Signal(1).Both().Look(See::Ahead).Look(See::Right).Look(See::BackRight).Look(See::BackLeft).Put(Do::Seen).Go().Y(64.5).Stop();
		return P.L;
	}


	Lesson Rail(const std::string& M) const
	{
		Plan P("", {{50, 37.9, 0}, {80, 37.9, 0}}, 10);
		P.L.Alarm = M == "rail_alarm";
		P.Go();
		if (M != "look_rail") P.X(55.5).Put(Do::Window, 1);
		if (M != "rail_no_stop") P.X(59.6).Stop().Wait(0.5).Both().Wait(1.2).Go();
		else P.X(57).Both();
		if (M == "rail_inside") P.X(62.4).Stop().Wait(1).Go();
		P.X(68.6).Stop().Put(Do::Window, 0);
		return P.L;
	}

	Lesson Goal(const std::string& M) const
	{
		const double Y = M == "park_far" ? 114.0 : 114.22;
		std::vector<Corner> Way = {{2.45, 86, 0}, {2.45, 112.3, 16.4}, {26.5, 112.3, 18}, {35.2, Y, 18}, {60, Y, 0}};
		if (M == "park_askew") Way = {{2.45, 86, 0}, {2.45, 112.3, 16.4}, {26.5, 112.3, 16}, {33.2, 113.8, 16}, {37.2, 113.8, 5}, {60, 118.33, 0}};
		Plan P("", Way, 9.5);
		P.Go().X(17).Look(M == "look_mirror" ? See::LeftMirror : See::Room, 0.4).Look(See::LeftMirror, 0.4).X(19.5).Blink(1).X(23.5).Behind(1);
		P.X(M == "pole" ? 41.6 : M == "pole_near" ? 41.8 : 41.97).Stop().Wait(0.5);
		if (M != "park_hand") P.Put(Do::Hand, 1);
		if (M != "park_gear") P.Put(Do::Shift, (int)Gear::P); else P.Put(Do::Shift, (int)Gear::N);
		P.Wait(0.3).Blink(0);
		if (M == "park_gear") P.Put(Do::Key, -1); else if (M != "park_engine") P.Put(Do::Key, 0);
		P.Wait(0.3).Put(Do::Belt, 0).Wait(0.5);
		if (M != "look_out") P.Look(See::RightMirror).Look(See::BackRight).Wait(1.1);
		P.Put(Do::Door, 1).Wait(1).Put(Do::Door, 0).Wait(0.3);
		return P.L;
	}

	Lesson Bend(const std::string& M) const
	{
		Plan P("", {{77.25, 46, 0}, {77.25, -0.5, 16.4}, {19, -0.5, 0}}, M == "bend_small" ? 24.9 : M == "bend_big" ? 31.4 : 15);
		if (M == "bend_small" || M == "bend_big") P.L.Side = 9;
		P.Go();
		if (M == "bend_brake") P.X(72).Put(Do::Raw, 0, 0.16, 0.6);
		P.X(31).Stop();
		return P.L;
	}

	Lesson Blind(const std::string& M) const
	{
		Plan P("", {{47.85, 14, 0}, {47.85, 72, 0}}, M == "slow_blind" ? 18 : 10);
		P.L.Kmh = M == "brake_rough" ? 8 : P.L.Kmh;
		P.Go();
		if (M == "brake_rough") P.Y(26).Put(Do::Raw, 0, 0.75, 0.3);
		P.Y(M == "slow_blind" ? 36 : 41).Both().Y(62).Stop();
		return P.L;
	}

	Lesson Flow(const std::string& M) const
	{
		Plan P("", {{68, -0.5, 0}, {15, -0.5, 0}}, M == "flow_speed" ? 12 : 19.5);
		P.Go();
		if (M == "horn") P.X(40).Put(Do::Horn);
		P.X(19.4).Stop();
		return P.L;
	}

	Lesson Hasty(const std::string& M) const    // down the west side, nobody has named a speed
	{
		Plan P("", {{6.6, 97, 0}, {6.6, 12, 0}}, 38);
		if (!M.empty()) P.Put(Do::Raw, 1, 0, M == "fast_small" ? 3.75 : 4.2);      // the foot flat on the floor
		P.Go().Y(16).Stop();
		return P.L;
	}

	Lesson Over(const std::string& M) const     // straight on at the signals
	{
		Plan P("", {{22.65, 9.5, 0}, {22.65, 90, 0}}, M == "cross_fast" ? 35 : 28);
		P.L.Clock = M == "cross_rush" ? 8 : 0;
		if (M == "cross_rush") P.L.Caps = {{0, P.Along(true, 26), 18}};
		P.Go().Y(80).Stop();
		return P.L;
	}

	Lesson Over_(const std::string& M) const    // down the west side, to the middle line
	{
		Plan P("", {{6.9, 97, 0}, {6.9, 48, 20}, {5.85, 40, 20}, {5.85, 18, 0}}, 20);
		P.Go().Y(M.empty() ? 70.5 : 95).Signal(-1).Y(62).Look(See::RightMirror, 0.4).Y(58).Behind(-1).Y(35.5).Blink(0).Y(24).Stop();
		return P.L;
	}

	Lesson Idle(const std::string& M) const     // at a stop sign, and nobody comes
	{
		Lesson L = LeftTurn("");
		if (M.empty()) return L;
		for (size_t I = 0; I < L.Acts.size(); ++I) if (L.Acts[I].What == Do::Stop) { L.Acts.insert(L.Acts.begin() + (long)I + 1, Act{Do::Wait, -1, M == "dawdle" ? 12.0 : 63.0}); break; }
		if (M == "stuck_long") L.Want = {"dawdle", "stuck_long"};
		return L;
	}

	Lesson Soon(const std::string& M) const     // the lamp on before the signals already, for the turn after them
	{
		Plan P("", {{22.65, 12, 0}, {22.65, 76, 25}, {22.05, 85, 25}, {22.05, 107.6, 4.4}, {3, 107.6, 0}}, 18);
		P.Go().Y(M.empty() ? 69 : 38).Signal(1).Y(80).Behind(1).Y(95).Look(See::LeftMirror).Y(104.5).Stop().Wait(0.5).Look(See::Left, 0.6).Look(See::Right, 0.6).Wait(1.3).Look(See::BackLeft).Go().X(13).Stop();
		return P.L;
	}

	// ---- among others; S of a guest is counted along its street in its own direction
	Lesson GiveWay(const std::string& M) const  // left out of a stop sign, and somebody comes along the road
	{
		Plan P("", {{47.85, 55.7, 0}, {47.85, 73.7, 25}, {47.45, 82.7, 25}, {47.45, 107.6, 4.4}, {25, 107.6, 0}});
		P.L.Others = {{"外周路东侧", 1, M == "priority" ? 22.3 : 27.5, 22}};
		P.L.Minds = M.empty();
		P.Go().Y(68).Signal(1).Y(72).Behind(1).Y(92.7).Look(See::LeftMirror).Y(100.8).Stop().Wait(0.5);
		if (M.empty()) P.Put(Do::Clear);
		P.Look(See::Left, 0.6).Look(See::Right, 0.6).Wait(1.3).Look(See::BackLeft);
		if (M.empty()) P.Put(Do::Clear, 1);
		P.Go().X(35).Stop();
		return P.L;
	}

	Lesson PullOut(const std::string& M) const  // away from the pole while a car comes up from behind
	{
		Lesson L = Start("");
		L.Others = {{"外周路北侧", 1, 10.6, 30, false, 3.35}};
		L.Minds = M.empty();
		if (M.empty()) for (size_t I = 0; I < L.Acts.size(); ++I) if (L.Acts[I].What == Do::Look && L.Acts[I].A == (int)See::BackRight) { L.Acts.insert(L.Acts.begin() + (long)I, Act{Do::Clear, -1, 2}); break; }
		return L;
	}

	Lesson Follow(const std::string& M) const
	{
		Plan P("", {{68, -0.5, 0}, {19, -0.5, 0}}, 21);
		P.L.Others = {{"外周路南侧", -1, M.empty() ? 40.7 : 32.3, 16.5}};
		P.L.Minds = M.empty();
		if (!M.empty()) P.L.Caps = {{P.Along(false, 38), 999, 14}};
		P.Go().X(24).Stop();
		return P.L;
	}

	Lesson Beside(const std::string& M) const   // straight on past somebody who waits at the kerb
	{
		const double X = M.empty() ? 22.65 : 21.8;
		Plan P("", {{X, 14, 0}, {X, 74, 0}}, 18);
		P.L.Others = {{"1", 1, 999, 0, true}};
		P.L.Clock = 0;
		P.Go().Y(68).Stop();
		return P.L;
	}

	Lesson OnFoot(const std::string& M) const   // left at the signals, and somebody walks over the road it turns into
	{
		Plan P("", {{22.65, 9.5, 0}, {22.65, 20, 25}, {22.05, 28, 25}, {22.05, 46.5, 4.4}, {5, 46.5, 0}}, 12);
		P.L.Others = {{"3", -1, 9, 0, true}};
		P.L.Minds = M.empty();
		P.Go().Y(16).Signal(1).Y(22).Behind(1).Y(35).Look(See::Right).Look(See::BackLeft).Look(See::Ahead, 0.25).X(12).Stop();
		return P.L;
	}

	Lesson Jam(const std::string& M) const      // somebody stands right behind the crossing
	{
		Plan P("", {{33, 51.1, 0}, {60, 51.1, 0}}, 12);
		P.L.Others = {{"横向道路", 1, 50.4, 0}};
		P.Go().X(M.empty() ? 44.5 : 51.9).Stop().Wait(4);
		return P.L;
	}

	Lesson Oncoming(const std::string& M) const // round the parked car while somebody comes the other way
	{
		Lesson L = Around("");
		if (!M.empty())                                                       // too far over: the other one has to stop for it
		{
			Plan P("", {{2.45, 20, 0}, {2.45, 52, 25}, {5.5, 63, 25}, {5.5, 80, 0}});
			P.Go().Y(35.3).Signal(-1).Y(45).Behind(-1).Y(67).Stop().Wait(1);
			L = P.L;
		}
		L.Others = {{"外周路北侧", -1, M == "right_oncoming" ? 48.5 : 35.0, 20}};
		L.Minds = M.empty();
		return L;
	}

	// ---- the list of tests in the plan of the game
	void Add(Lesson L, const char* Id, std::vector<std::string> Want, int Score, bool Ends = false) { L.Id = std::string("清单：") + Id; L.Want = Want; L.Score = Score; L.Ends = Ends; L.Jerky = true; All.push_back(L); }
	Lesson Forget(int Times) const              // three changes of lane: out, back in behind the parked car, out again on the next side
	{
		Plan P("", {{2.45, 20, 0}, {2.45, 52, 25}, {3.98, 61, 25}, {3.98, 80, 25}, {2.45, 89, 25}, {2.45, 112.3, 16.4}, {31, 112.3, 25}, {42, 111.25, 25}, {80, 111.25, 0}});
		P.Go();
		if (Times < 1) P.Y(38).Blink(-1);
		P.Y(42).Change(-1);
		if (Times < 1) P.Y(68.5).Blink(0);
		if (Times < 2) P.Y(69.5).Blink(1);
		P.Y(74).Change(1);
		if (Times < 2) P.Y(96.5).Blink(0);
		if (Times < 3) P.X(20).Blink(-1);
		P.X(25).Change(-1);
		if (Times < 3) P.X(49).Blink(0);
		P.X(65).Stop().Wait(7);
		return P.L;
	}
	void Test()
	{
		Add(Hill("roll_none"), "坡上后溜 0.2 米", {}, 100);
		Add(Hill("roll_small"), "坡上后溜 0.4 米", {"roll_small"}, 90);
		Add(Hill("roll_mid"), "坡上后溜 0.7 米", {"roll_mid"}, 80);
		Add(Hill("roll_far"), "坡上后溜 1.1 米", {"roll_far"}, 100, true);
		Add(Hill("roll_twice"), "连续后溜两次，各 0.2 米", {"roll_small"}, 90);
		Add(Forget(1), "变线忘了打灯 1 次", {"change_signal_none"}, 100);
		Add(Forget(2), "变线忘了打灯 2 次", {"change_signal_none", "change_signal_none"}, 90);
		Add(Forget(3), "变线忘了打灯 3 次", {"change_signal_none", "change_signal_none", "change_signal_none"}, 85);
		Add(Goal("pole_near"), "终点离标杆 0.2 米", {}, 100);
		Add(Middle(), "信号路口右转，在中间等对面的车过完", {}, 100);
		Add(Late(1.8), "起步的瞬间变黄，来不及反应", {}, 100);
		{
			Plan P("", {{22.65, 29.65, 0}, {22.65, 35.65, 12}, {22.65, 62, 25}});
			P.L.Clock = 24;
			P.Go().Y(39.05).Stop().Wait(1).Go().Y(40.45).Stop().Put(Do::Green, 1).Go().Y(58).Stop();
			Add(P.L, "等红灯时踩油门往前挪 1.4 米", {}, 100);
		}
		Add(Late(2.6), "黄灯亮了 0.7 秒以后才起步", {"amber"}, 100, true);
		Add(Goal("pole"), "终点离标杆 0.4 米", {"pole"}, 95);
		for (const double At : {40.0, 41.0, 42.0, 43.0})
		{
			Lesson L = Snake("");
			size_t K = 0; while (K < L.Acts.size() && L.Acts[K].At <= At) ++K;
			Act S; S.What = Do::Stop; S.At = At; Act W; W.What = Do::Wait; W.A = 1; Act E; E.What = Do::Look; E.A = (int)See::BackLeft; E.B = 0.6; Act G; G.What = Do::Go;
			L.Acts.insert(L.Acts.begin() + (long)K, {S, W, E, G});
			Add(L, "进 S 路前在路口停一下看清楚", {}, 100);
		}
		Add(Snake("back1"), "S 路里倒车重来 1 次", {}, 100);
		Add(Snake("back2"), "S 路里倒车重来 2 次", {"switch_back"}, 95);
		Add(Snake("cannot_pass"), "S 路里倒车重来 4 次", {"switch_back", "switch_back", "cannot_pass"}, 90, true);
		Add(Snake("kerb_up"), "前轮压上路缘 1 米后退回来，同一处再碰一次", {"kerb_up"}, 80);
		Add(Rail("look_rail"), "道口停了但没有开窗", {"look_rail"}, 90);
		{
			Lesson L = LeftTurn("");
			for (Act& A : L.Acts) if (A.What == Do::Stop) { A.At += 101.075 + 0.10 - 100.8; break; }
			Add(L, "车头超过停止线 10 厘米才停", {"no_stop"}, 100, true);
		}
		{
			Lesson L = Start("door");
			for (size_t I = L.Acts.size(); I-- > 0;) { const Act& A = L.Acts[I]; if (A.What == Do::Belt || A.What == Do::Blink || (A.What == Do::Look && A.A != (int)See::Room)) L.Acts.erase(L.Acts.begin() + (long)I); }
			L.Exam = true;
			Add(L, "扣到 70 分以下就中止", {"door", "belt", "mirrors", "look_go", "go_signal_none", "below_pass"}, 65, true);
		}
		{                                                                     // the wrong way round and back again: only the look that was forgotten counts
			Plan P("", {{47.85, 55.7, 0}, {47.85, 73.7, 25}, {47.45, 82.7, 25}, {47.45, 107.6, 4.4}, {7.2, 107.6, 11.6}, {7.2, 51.7, 4.4}, {30, 51.7, 0}}, 18);
			P.L.Side = 1.4;
			P.Go().Y(68).Signal(1).Y(72).Behind(1).Y(92.7).Look(See::LeftMirror).Y(100.8).Stop().Wait(0.5).Look(See::Left, 0.6).Look(See::Right, 0.6).Wait(1.3).Look(See::BackLeft).Go();
			P.X(16).Y(83).Blink(1).X(15).Stop();
			Add(P.L, "走错路绕回来，绕路时左转没看左后方", {"look_left"}, 90);
		}
	}
};
}
