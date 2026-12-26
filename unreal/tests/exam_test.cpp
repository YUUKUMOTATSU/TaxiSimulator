// g++ -std=c++20 -O2 -Wall -Wextra -o exam_test exam_test.cpp && ./exam_test
// The car as the driving school exam needs it: creeping, slopes, selector, kerbs under single wheels.
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Controls.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Dash.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Gauges.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/School.h"
#include "../TokyoTaxi/Source/TokyoTaxi/Sim/Yard.h"
using namespace sim;

static int Bad = 0;
#define CHECK(C, ...) do { const bool Ok = (C); std::printf("%s ", Ok ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!Ok) ++Bad; } while (0)

// The car of the school with the numbers the game reads.
static CarSpec School;
static double Width = 0;
static bool ReadCar()
{
	std::string Path = __FILE__;
	Path = Path.substr(0, Path.find_last_of("/\\") + 1) + "../TokyoTaxi/Content/Exam/school_car.json";
	std::ifstream File(Path);
	const std::string Text((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
	bool Ok = true;
	const auto Get = [&](const char* Key) { const size_t P = Text.find('"' + std::string(Key) + "\":"); if (P == std::string::npos) { Ok = false; return 0.0; } return std::atof(Text.c_str() + Text.find(':', P) + 1); };
	CarNumbers N;
	N.WheelBase = Get("wheelbase"); N.TrackFront = Get("track_front"); N.TrackRear = Get("track_rear"); N.Tyre = Get("tyre_radius"); N.Mass = Get("mass"); N.Nose = Get("front_weight");
	N.Turning = Get("turning_radius"); N.Turns = Get("steering_turns"); N.Power = Get("power"); N.Traction = Get("traction"); N.Creep = Get("creep");
	Width = Get("tyre_width");
	School = SpecOf(N);
	return Ok;
}
static double Reach() { return std::sqrt(School.Tyre * School.Tyre - std::pow(School.Tyre - 0.1, 2)); }      // how far before its middle a tyre meets a kerb of 10 cm
static Yard Course() { Yard Y; Y.Radius = School.Tyre; Y.Half = Width / 2; return Y; }

struct Run
{
	Car C; Gauges G; double T = 0; std::vector<KerbEvent> All;
	explicit Run(const Yard* Y = nullptr, double X = 0, double Yo = 0, double Yaw = 0) { C.S = School; C.Manual = true; C.G = Gear::D; C.Road = Y; C.X = X; C.Y = Yo; C.Yaw = Yaw; }
	void For(double Seconds, const CarInput& In, double Dt = 1 / 60.) { Until(Seconds, In, [] { return false; }, Dt); }
	bool Until(double Seconds, const CarInput& In, const std::function<bool()>& Done, double Dt = 1 / 60.)
	{
		for (double Q = 0; Q < Seconds; Q += Dt) { C.Step(In, Dt); G.Step(C); T += Dt; for (const KerbEvent& E : G.News) All.push_back(E); if (Done()) return true; }
		return false;
	}
	bool Only(int Wheel, Contact Is) const { for (int I = 0; I < 4; ++I) if (G.Wheel[I].Is != (I == Wheel ? Is : Contact::Clear)) return false; return true; }
	std::string Wheels() const { std::string S; for (const WheelState& W : G.Wheel) S += W.Is == Contact::Clear ? '-' : W.Is == Contact::Touch ? 't' : 'U'; return S; }
};

static CarInput Pedals(double Throttle, double Brake, double Steer = 0, bool Hand = false) { CarInput I; I.Throttle = Throttle; I.Brake = Brake; I.Steer = Steer; I.HandBrake = Hand; return I; }

static void Creep()
{
	Run R; R.For(12, Pedals(0, 0)); const double Free = R.C.Kmh();
	double Last = Free; bool Falls = true; std::string Text;
	for (double B : {0.015, 0.03, 0.045}) { R.For(6, Pedals(0, B)); Falls &= R.C.Kmh() < Last - 0.5 && R.C.Kmh() > 0.3; Last = R.C.Kmh(); char Q[32]; std::snprintf(Q, sizeof Q, " %.1f", Last); Text += Q; }
	CHECK(Free > 4 && Free < 7, "creeps at %.1f km/h with no pedal", Free);
	CHECK(Falls, "a light brake sets the creeping speed:%s km/h at 1.5, 3 and 4.5 %% pedal", Text.c_str());
	R.For(3, Pedals(0, 0.08)); const double X = R.C.X; R.For(5, Pedals(0, 0.08)); CHECK(R.C.U == 0 && R.C.X == X, "8 %% pedal holds it still");
	R.For(6, Pedals(0, 1)); CHECK(R.C.G == Gear::D && R.C.U == 0, "standing on the brake does not select reverse");
	R.C.G = Gear::R; R.For(6, Pedals(0, 0)); CHECK(R.C.Kmh() < -3 && R.C.Kmh() > -7, "creeps backwards in R at %.1f km/h", R.C.Kmh());
	R.For(2, Pedals(0, 0.2)); R.C.G = Gear::N; const double N = R.C.X; R.For(5, Pedals(0.5, 0)); CHECK(R.C.X == N, "N does not drive");
	Run A, B; A.For(4, Pedals(0, 0.03), 1 / 30.); B.For(4, Pedals(0, 0.03), 1 / 144.); CHECK(std::abs(A.C.X - B.C.X) < 0.03, "the same at 30 and 144 fps within %.0f mm", std::abs(A.C.X - B.C.X) * 1000);
}

static Yard Hill()
{
	Yard Y = Course(); Ramp R; R.Id = "hill"; R.X0 = 0; R.X1 = 40; R.Width = 8; R.Profile = {{0, 0}, {13.6, 1.5}, {18, 1.5}, {36, 0}}; Y.Ramps = {R};
	return Y;
}

static void Slopes()
{
	const Yard Y = Hill();
	CHECK(std::abs(Y.Height(6.8, 0) - 0.75) < 1e-9 && Y.Height(6.8, 4.1) == 0 && Y.Height(-1, 0) == 0 && Y.Height(16, 3) == 1.5, "hill heights");
	{ Run R(&Y, 7); R.For(3, Pedals(0, 0.5)); CHECK(R.C.U == 0 && std::abs(R.G.Slope - 1.5 / 13.6) < 1e-6, "brake holds it on %.1f %%", R.G.Slope * 100); R.C.G = Gear::P; R.For(5, Pedals(0, 0)); CHECK(R.C.X == 7, "P holds it"); R.C.G = Gear::N; R.For(5, Pedals(0, 0, 0, true)); CHECK(R.C.X == 7, "the handbrake holds it in N"); }
	{ Run R(&Y, 7); R.For(2.0, Pedals(0, 0)); CHECK(R.G.RolledBack > 0.05 && R.C.U < 0, "on 11 %% the engine alone is too weak: %.2f m back in 2 s", R.G.RolledBack); }
	for (double Want : {0.2, 0.4, 0.7, 1.1})
	{
		Run R(&Y, 9); R.C.G = Gear::N; R.For(1, Pedals(0, 0.5)); R.Until(9, Pedals(0, 0), [&] { return R.G.RolledBack + R.C.U * R.C.U / 17 > Want - 0.01; }); R.For(2, Pedals(0, 1));
		CHECK(std::abs(R.G.RolledBack - (9 - R.C.X)) < 1e-3 && std::abs(R.G.RolledBack - Want) < 0.03 && R.C.U == 0, "rolls back %.3f m, gauge says %.3f, at %.4f m/s", 9 - R.C.X, R.G.RolledBack, R.C.U);
	}
	{ Run R(&Y, 9); R.C.G = Gear::N; for (int K = 1; K < 3; ++K) { R.Until(9, Pedals(0, 0), [&] { return R.G.RolledBack > 0.19 * K; }); R.For(1, Pedals(0, 0.8)); } CHECK(std::abs(R.G.RolledBack - 0.4) < 0.05, "two small slips add up to %.2f m", R.G.RolledBack);
	  R.C.G = Gear::D; R.For(4, Pedals(0.5, 0)); CHECK(R.G.RolledBack == 0, "and are forgotten a metre further on"); }
	{ Run R(&Y, 7); R.For(1, Pedals(0, 0.5, 0, true)); R.For(1, Pedals(0.6, 0, 0, true)); const double X = R.C.X; double Low = 0; R.Until(3, Pedals(0.6, 0), [&] { Low = std::min(Low, R.C.X - X); return false; }); CHECK(Low > -1e-3 && R.C.X > X + 1.5 && R.G.RolledBack == 0, "handbrake start: %.1f m up in 3 s, never back", R.C.X - X); }
	{ Run R(&Y, 20); R.C.U = 2; R.For(4, Pedals(0, 0)); const double V = R.C.Kmh(); CHECK(V > 6 && R.G.Slope < -0.07, "gathers speed downhill (%.0f km/h)", V); }
}

static Yard Kerbs()
{
	Yard Y = Course();
	Island A; A.Id = "front"; A.Pts = {{8, -10}, {10, -10}, {10, 10}, {8, 10}};
	Island B; B.Id = "corner"; B.Pts = {{100, 2}, {120, 2}, {120, 30}, {100, 30}};      // a left turn round its near right-hand corner (120, 2)
	Island E; E.Id = "side"; E.Pts = {{200, 1.2}, {240, 1.2}, {240, 3}, {200, 3}};
	Y.Islands = {A, B, E};
	for (Island& I : Y.Islands) I.Close();
	return Y;
}

static void Wheels()
{
	const Yard Y = Kerbs();
	const Tread Far = Y.Under(5, 0, 0), On = Y.Under(9, 0, 0), Edge = Y.Under(8 - Reach(), 0, 0), Mid = Y.Under(8 - 0.1, 0, 0), Side = Y.Under(210, 1.2 - Y.Half - 0.0001, 0), Rub = Y.Under(210, 1.2 - Y.Half + 0.0025, 0);
	CHECK(Far.Lift == 0 && Far.Gap > 100 && On.Lift == 0.1 && On.Gap < 0 && On.Kerb == 0 && Edge.Lift < 0.002 && Mid.Lift > 0.05 && Mid.Lift < 0.1, "a tyre meets the kerb 23 cm before its middle does, and climbs (%.3f, %.3f m)", Edge.Lift, Mid.Lift);
	CHECK(Side.Gap > 0 && Rub.Gap < 0 && Rub.Kerb == 2, "beside a kerb it is the tyre's flank that touches");

	{ Run R(&Y, 4); double Bounce = 0, High = 0; R.Until(10, Pedals(0, 0), [&] { if (!R.All.empty()) Bounce = std::max(Bounce, R.G.Wheel[0].Under.Gap); High = std::max(High, R.G.Wheel[0].Under.Lift); return false; }); CHECK(Bounce < 0.03 && High < 0.05 && R.C.U == 0, "a creeping car neither climbs a kerb (%.0f mm) nor bounces far (%.0f mm)", High * 1000, Bounce * 1000); CHECK(R.Wheels() == "tt--" && std::abs(R.C.U) < 0.01 && std::abs(R.C.X + R.C.S.Front + Reach() - 8) < 0.01, "creeping square into a kerb stops there (%s, front wheels %.0f mm in)", R.Wheels().c_str(), (R.C.X + R.C.S.Front + Reach() - 8) * 1000);
	  R.C.G = Gear::R; R.For(2, Pedals(0, 0)); CHECK(R.Wheels() == "----", "and backs off clear"); }
	{ Run R(&Y, 6.4); R.For(3, Pedals(0, 0)); const std::string Was = R.Wheels(); R.For(3, Pedals(0.4, 0)); const std::string Weak = R.Wheels(); const bool Up = R.Until(4, Pedals(1, 0), [&] { return R.Wheels() == "UU--"; }); CHECK(Was == "tt--" && Weak == "tt--" && !Up, "standing against it even full throttle does not lift both front wheels"); }
	{ Island P; P.Pts = {{8, 0}, {10, 0}, {10, 10}, {8, 10}}; P.Close(); Yard One = Course(); One.Islands = {P}; Run R(&One, 6.4); R.For(3, Pedals(0, 0)); const std::string Was = R.Wheels(); CHECK(Was == "t---" && R.Until(6, Pedals(1, 0), [&] { return R.G.Wheel[0].Is == Contact::Up; }) && R.Only(0, Contact::Up), "but one wheel climbs with enough throttle (%s)", R.Wheels().c_str()); }
	{ Run R(&Y, 2); R.C.U = 2.8; R.Until(6, Pedals(0, 0), [&] { return R.C.X > 7.6; }); CHECK(R.Wheels() == "UU--" && R.C.U > 0.3, "at 10 km/h both front wheels go up (%s)", R.Wheels().c_str()); const double Was = R.G.Wheel[0].Rolled; { Run Q = R; Q.For(0.6, Pedals(0, 1)); Q.C.G = Gear::R; Q.Until(5, Pedals(0.3, 0), [&] { return Q.C.X < 6.499; }); Q.C.G = Gear::D; bool Again = false; for (const KerbEvent& E : Q.All) Again |= E.Is == Contact::Touch && E.Was == Contact::Up; CHECK(Again && Q.G.Wheel[0].Is != Contact::Up, "rolled down again it only leans against the kerb (%s)", Q.Wheels().c_str()); } R.For(0.5, Pedals(0.2, 0)); CHECK(R.G.Wheel[0].Rolled > Was, "distance on the kerb: %.2f m", R.G.Wheel[0].Rolled); }

	// left turn too early: the front wheels go round the corner, the left rear one cuts it
	{
		Run R(&Y, 112, -0.6, 0); int First = -1; double Rolled = 0, V = 0;
		R.Until(20, Pedals(0.06, 0), [&] { return R.C.X > 118.4; });
		R.Until(20, Pedals(0.10, 0, 1), [&] { for (const KerbEvent& E : R.G.News) if (E.Is == Contact::Up && First < 0) { First = E.Wheel; V = E.Kmh; } Rolled = std::max(Rolled, R.G.Wheel[2].Rolled); return First >= 0 && R.G.Wheel[2].Rolled > 0.2; });
		CHECK(First == 2 && R.Only(2, Contact::Up) && Rolled > 0.2, "cutting a corner puts the left rear wheel up, and only that one (%s, %.1f km/h, %.2f m)", R.Wheels().c_str(), V, Rolled);
		R.For(1, Pedals(0, 0.5, 1)); R.C.G = Gear::R; R.Until(9, Pedals(0.1, 0, 1), [&] { return R.G.Wheel[2].Is == Contact::Clear; }); CHECK(R.Wheels() == "----" && R.All.back().Wheel == 2 && R.All.back().Is == Contact::Clear, "back the same way it is clear again (%s, %.1f km/h, %.2f m from the kerb)", R.Wheels().c_str(), R.C.Kmh(), R.G.Wheel[2].Under.Gap);
	}
	{ Run R(&Y, 205, 0.33, 0.02); R.Until(9, Pedals(0, 0), [&] { return R.G.Wheel[0].Is != Contact::Clear; }); CHECK(R.Only(0, Contact::Touch), "drifting left along a kerb touches with the left front wheel (%s)", R.Wheels().c_str()); }
	{ Run Q(&Y, 230, 3.95, -0.02); Q.Until(9, Pedals(0, 0), [&] { return Q.G.Wheel[1].Is != Contact::Clear; }); CHECK(Q.Only(1, Contact::Touch), "with the kerb on the right it is the right front wheel (%s)", Q.Wheels().c_str()); }
	{ Run A(&Y, 2), B(&Y, 2); A.C.U = B.C.U = 2.8; A.For(3, Pedals(0.1, 0), 1 / 30.); B.For(3, Pedals(0.1, 0), 1 / 144.); const auto Ups = [](const Run& R) { std::string S; for (int W = 0; W < 4; ++W) for (const KerbEvent& E : R.All) if (E.Wheel == W && E.Is == Contact::Up) S += char('0' + W); return S; };
	  CHECK(std::abs(A.C.X - B.C.X) < 0.25 && Ups(A) == Ups(B) && !Ups(A).empty(), "kerbs do not depend on the frame rate (%.0f mm, wheels up in turn: %s and %s)", std::abs(A.C.X - B.C.X) * 1000, Ups(A).c_str(), Ups(B).c_str()); }
}

static void Corners()
{
	const auto Area = [](const std::vector<std::pair<double, double>>& P) { double A = 0; for (size_t I = 0, J = P.size() - 1; I < P.size(); J = I++) A += P[J].first * P[I].second - P[I].first * P[J].second; return A / 2; };
	const auto Q = Rounded({{0, 0, 1}, {4, 0, 1}, {4, 4, 1}, {0, 4, 1}}, 32), Back = Rounded({{0, 4, 1}, {4, 4, 1}, {4, 0, 1}, {0, 0, 1}}, 32), Plain = Rounded({{0, 0, 0}, {4, 0, 0}, {4, 4, 0}});
	CHECK(std::abs(Area(Q) - (12 + 3.14159265)) < 0.01 && std::abs(Area(Back) + Area(Q)) < 1e-9 && Plain.size() == 3, "rounded corners, either way round (%.3f m2)", Area(Q));
	// an L: the corner in its dent is rounded to the other side and fills it a little
	const auto L = Rounded({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {2, 2, 1}, {2, 4, 0}, {0, 4, 0}}, 32);
	CHECK(std::abs(Area(L) - (12 + 1 - 3.14159265 / 4)) < 0.01, "and in a dent (%.3f m2)", Area(L));
	Yard Y; Island I; I.Pts = Q; I.Close(); Y.Islands = {I};
	const double D = std::sqrt(0.5), Gap = Y.Under(1 - D * 1.5, 1 - D * 1.5, 0.7853982).Gap; CHECK(std::abs(Gap - (0.5 - 0.2256)) < 0.002, "a wheel sees the arc, not the corner (%.3f m)", Gap);
}

static void Hands()
{
	SteeringWheel W; W.Step(1, false, 0.5); CHECK(std::abs(W.At - 0.5) < 1e-9, "half a second turns half the lock"); W.Step(0, true, 5); CHECK(W.At == 0.5, "holding keeps the angle"); W.Step(0, false, 0.5); CHECK(W.At < 0.2 && W.At > 0, "letting go runs back slower"); W.Step(-1, false, 9); CHECK(W.At == -1, "full lock to the right"); SteeringWheel F; F.Step(0.3, false, 9); CHECK(F.At < 0.15, "a third of the stick is %.2f of the lock", F.At);
	CHECK(Pedal(0.5, 2.2) < 0.25 && Pedal(1, 2.2) == 1 && Pedal(0, 2.2) == 0, "half a trigger is a light brake (%.2f)", Pedal(0.5, 2.2));
	double T = 0.6; CHECK(OneFoot(T, 0.1) && T == 0, "brake wins over throttle"); T = 0.6; CHECK(!OneFoot(T, 0) && T == 0.6, "throttle alone is untouched");
}

static void Numbers()
{
	Run R; R.C.U = 1; double X0 = 1e9, X1 = -1e9, W = 0;
	R.Until(60, Pedals(0, 0, 1), [&] { double X, Y, A; R.C.WheelAt(1, 0, X, Y, A); if (R.T > 8) { X0 = std::min(X0, X); X1 = std::max(X1, X); } W = std::max(W, R.C.WheelTurn()); return false; });
	CHECK(std::abs((X1 - X0) / 2 - 4.9) < 0.05, "full lock: the outer front wheel turns on a radius of %.2f m", (X1 - X0) / 2);
	CHECK(std::abs(W / 3.14159265 - 3.3) < 0.01, "%.2f turns of the steering wheel from lock to lock", W / 3.14159265);
	Run Q; double T = 0; Q.Until(20, Pedals(1, 0), [&] { T = Q.T; return Q.C.Kmh() >= 40; }); CHECK(T > 3 && T < 6, "0 to 40 km/h in %.1f s", T);
}

static void Start()
{
	using P = Dash::Press;
	Car C; C.S = School; C.Manual = true; C.G = Gear::P; Dash D; D.Key = Dash::Power::Off; D.Rpm = 0;
	CHECK(D.Button(C, 0) == P::NeedBrake && D.Live() && !D.Runs() && D.LampEngine() && D.LampBrake(true), "the button without the brake only switches the power on, and the warning lamps");
	CHECK(D.Button(C, 0) == P::Stopped && !D.Live() && !D.LampBrake(true), "and off again, all lamps dark");
	C.G = Gear::D; CHECK(D.Button(C, 1) == P::NeedP && !D.Runs(), "no start in D");
	C.G = Gear::P; CHECK(D.Button(C, 1) == P::Started && D.Runs() && !D.LampEngine(), "with the foot on the brake the engine starts");
	for (int I = 0; I < 300; ++I) D.Step(C, 0, 1 / 60.); CHECK(std::abs(D.Rpm - D.Idle) < 5, "and settles at %.0f a minute", D.Rpm);
	C.G = Gear::D; CHECK(D.Button(C, 1) == P::NeedP && D.Runs(), "it stops only in P");
	D.Belt = false; CHECK(D.LampBelt() && !D.LampDoor(), "the belt lamp is on while the belt is open");
	Run R; R.C.Engine = false; R.For(5, Pedals(0.5, 0)); CHECK(R.C.X == 0, "without the engine it does not move");
}

int main() { if (!ReadCar()) { std::printf("FAIL school_car.json was not found or lacks a number\n"); return 1; } Numbers(); Start(); Creep(); Slopes(); Wheels(); Corners(); Hands(); std::printf(Bad ? "%d checks failed\n" : "all checks passed\n", Bad); return Bad != 0; }
