#include "ExamGameMode.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "ExamCheck.h"
#include "ExamPawn.h"
#include "ExamYard.h"
#include "GameFramework/PlayerController.h"
#include "GinzaUnits.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
const FLinearColor White(0.95f, 0.96f, 0.98f), Dim(0.62f, 0.66f, 0.72f), Red(1.f, 0.10f, 0.05f), Amber(1.f, 0.62f, 0.05f), Green(0.2f, 0.95f, 0.45f), Blue(0.35f, 0.68f, 1.f), Back(0.01f, 0.012f, 0.018f, 0.72f);
using ERule = sim::Rule::Kind;
/** Points in red, what is only counted so far in amber, advice in blue. */
const FLinearColor& Tone(const sim::Sheet& S, size_t I) { const ERule K = S.List[I].R->Is; return K == ERule::Hint ? Blue : S.Held(I) ? Amber : Red; }
FString Clock(double T) { return FString::Printf(TEXT("%d:%02d"), (int32)T / 60, (int32)T % 60); }
const FLinearColor& Tone(sim::Contact C) { return C == sim::Contact::Up ? Red : C == sim::Contact::Touch ? Amber : Green; }
}

AExamGameMode::AExamGameMode()
{
	DefaultPawnClass = AExamPawn::StaticClass();
	HUDClass = AExamHud::StaticClass();
}

void AExamGameMode::StartPlay()
{
	const bool bCheck = FParse::Param(FCommandLine::Get(), TEXT("ExamCheck"));
	FString Name = bCheck ? TEXT("yard_step0") : TEXT("course");               // the check begins in the small yard and opens the course itself
	FParse::Value(FCommandLine::Get(), TEXT("ExamYard="), Name);
	AExamYard* Yard = GetWorld()->SpawnActor<AExamYard>();
	Yard->Open(Name);
	Super::StartPlay();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	if (bCheck) GetWorld()->SpawnActor<AExamCheck>();
}

void AExamHud::Box(double X, double Y, double W, double H, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(X * Unit, Y * Unit), FVector2D(W * Unit, H * Unit), Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

/** From above the body hides the wheels: draw where they stand. */
void AExamHud::Tyres(const AExamPawn& Me)
{
	const sim::Car& Car = Me.GetCar();
	for (int32 I = 0; I < 4; ++I)
	{
		double X, Y, A;
		Car.WheelAt(I, 0, X, Y, A);
		const double Z = Me.GetGauges().Wheel[I].Under.Z, C = std::cos(A), S = std::sin(A);
		FVector2D P[4];
		for (int32 K = 0; K < 4; ++K)
		{
			const double Lx = (K == 0 || K == 3 ? 1 : -1) * Me.GetYard()->Sim.Radius, Ly = (K < 2 ? 1 : -1) * Me.GetYard()->Sim.Half;
			const FVector Q = Canvas->Project(Ginza::Pos(X + Lx * C - Ly * S, Y + Lx * S + Ly * C, Z), false);
			P[K] = FVector2D(Q.X, Q.Y);
		}
		const FLinearColor Color = Tone(Me.GetGauges().Wheel[I].Is);
		for (const bool bUpper : {true, false})
		{
			FCanvasTriangleItem T(P[0], bUpper ? P[1] : P[2], bUpper ? P[2] : P[3], GWhiteTexture);
			T.SetColor(Color);
			T.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(T);
		}
	}
}

void AExamHud::DrawHUD()
{
	AHUD::DrawHUD();
	const AExamPawn* Me = PlayerOwner ? Cast<AExamPawn>(PlayerOwner->GetPawn()) : nullptr;
	if (!Canvas || !Me || !Me->GetYard() || !Me->bShowHud) return;
	Unit = Canvas->ClipY / 1080.0;
	Fps += (1.0 / FMath::Max(GetWorld()->DeltaRealTimeSeconds, 1e-4f) - Fps) * 0.05;
	const double W = Canvas->ClipX / Unit, H = 1080;
	const sim::Car& Car = Me->GetCar();
	const sim::Gauges& G = Me->GetGauges();
	const AExamYard& Yard = *Me->GetYard();
	if (Me->IsTopView()) Tyres(*Me);
	const FExamDesk& Desk = Me->GetDesk();
	if (Me->IsSheetShown()) { Sheet(*Me, W, H); return; }
	if (Desk.IsTest())                                                       // as in the real one: nothing but the windows and the examiner's voice
	{
		Notes(*Me, 24, H - 24);
		Score(*Me, W - 24, H - 24);
		return;
	}
	if (Me->IsInside() && !Me->IsTopView()) { Seat(*Me, W, H); return; }

	// what to try here
	Box(24, 20, 700, 82, Back);
	if (Yard.Spots.IsValidIndex(Me->GetSpot()))
	{
		const AExamYard::FSpot& S = Yard.Spots[Me->GetSpot()];
		Say(FString::Printf(TEXT("%s · %s"), *Yard.Title, *S.Id), 40, 28, 15, White, true);
		Say(S.Hint, 40, 62, 11, Dim);
	}

	// speed, selector, handbrake
	const double X = W - 424;
	double Y = 20;
	Box(X, Y, 400, 275, Back);
	Say(FString::Printf(TEXT("%.1f"), FMath::Abs(Car.Kmh())), X + 18, Y + 6, 42, White, true);
	Say(TEXT("km/h"), X + 158, Y + 46, 14, Dim);
	static const TCHAR* Gears[] = {TEXT("P"), TEXT("R"), TEXT("N"), TEXT("D")};
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bOn = (int32)Car.G == I;
		if (bOn) Box(X + 218 + I * 42, Y + 24, 36, 44, FLinearColor(0.10f, 0.28f, 0.85f, 0.95f));
		Say(Gears[I], X + 227 + I * 42, Y + 28, 20, bOn ? White : Dim, true);
	}
	const auto Row = [&](int32 Line, const TCHAR* Name, const FString& Value, const FLinearColor& Color) { Say(Name, X + 18, Y + 92 + Line * 25, 13, Dim); Say(Value, X + 128, Y + 92 + Line * 25, 13, Color, true); };
	const auto Bar = [&](int32 Line, double Share, const FLinearColor& Color) { Box(X + 222, Y + 98 + Line * 25, 160, 10, FLinearColor(1, 1, 1, 0.12f)); Box(X + 222, Y + 98 + Line * 25, 160 * FMath::Clamp(Share, 0.0, 1.0), 10, Color); };
	Row(0, TEXT("手刹"), Me->IsHandBrakeOn() ? TEXT("拉起") : TEXT("放下"), Me->IsHandBrakeOn() ? Amber : White);
	Row(1, TEXT("油门"), FString::Printf(TEXT("%.1f %%"), Me->GetThrottle() * 100), White); Bar(1, Me->GetThrottle(), Green);
	Row(2, TEXT("刹车"), FString::Printf(TEXT("%.1f %%"), Me->GetBrake() * 100), White); Bar(2, Me->GetBrake(), Red);
	const double Turn = FMath::RadiansToDegrees(Car.WheelTurn());
	Row(3, TEXT("方向盘"), FMath::Abs(Turn) < 1 ? FString(TEXT("正中")) : FString::Printf(TEXT("%s %.0f°"), Turn > 0 ? TEXT("左") : TEXT("右"), FMath::Abs(Turn)), White);
	Row(4, TEXT("坡度"), FMath::Abs(G.Slope) < 0.001 ? FString(TEXT("平地")) : FString::Printf(TEXT("%s %.1f %%"), G.Slope > 0 ? TEXT("上坡") : TEXT("下坡"), FMath::Abs(G.Slope) * 100), White);
	Row(5, TEXT("后溜"), FString::Printf(TEXT("%.2f 米"), G.RolledBack), G.RolledBack >= 0.5 ? Red : G.RolledBack >= 0.3 ? Amber : White);
	const sim::Dash& Dash = Me->GetDash();
	Row(6, TEXT("发动机"), Dash.Runs() ? FString::Printf(TEXT("%.0f 转"), Dash.Rpm) : FString(Dash.Live() ? TEXT("没启动，只通电") : TEXT("熄火")), Dash.Runs() ? White : Amber);
	Say(Dash.Belt ? TEXT("安全带 系好") : TEXT("安全带 没系"), X + 248, Y + 242, 13, Dash.Belt ? White : Red, true);
	if (Me->IsHazardOn() && Me->IsBlinkOn()) { Say(TEXT("◀"), X + 330, Y + 88, 18, Green); Say(TEXT("▶"), X + 356, Y + 88, 18, Green); }
	else if (Me->IsBlinkOn()) Say(Me->GetBlinker() > 0 ? TEXT("◀") : TEXT("▶"), Me->GetBlinker() > 0 ? X + 330 : X + 356, Y + 88, 18, Green);

	// the four wheels, as seen from above
	Y = 307;
	Box(X, Y, 400, 236, Back);
	Say(TEXT("车轮和路缘"), X + 18, Y + 8, 13, Dim);
	for (int32 I = 0; I < 4; ++I)
	{
		const sim::WheelState& S = G.Wheel[I];
		const double Cx = X + (I % 2 ? 206 : 18), Cy = Y + (I < 2 ? 40 : 136);
		const FLinearColor Color = Tone(S.Is);
		Box(Cx, Cy, 14, 84, Color);
		Say(AExamPawn::WheelName(I), Cx + 24, Cy, 14, White, true);
		Say(S.Is == sim::Contact::Up ? TEXT("压上路缘") : S.Is == sim::Contact::Touch ? TEXT("碰到路缘") : TEXT("没碰到"), Cx + 24, Cy + 28, 14, Color, true);
		Say(S.Is == sim::Contact::Up ? FString::Printf(TEXT("已压着走 %.2f 米"), S.Rolled) : S.Under.Gap > sim::Yard::See - 0.25 ? FString(TEXT("附近没有路缘")) : FString::Printf(TEXT("离路缘 %.0f 厘米"), FMath::Max(0.0, S.Under.Gap * 100)), Cx + 24, Cy + 56, 11, Dim);
	}

	// what happened, newest first
	Y = 555;
	const TArray<AExamPawn::FNote>& List = Me->GetNotes();
	if (List.Num())
	{
		Box(X, Y, 400, 16 + List.Num() * 26, Back);
		for (int32 I = 0; I < List.Num(); ++I) Say(List[I].Text, X + 18, Y + 8 + I * 26, 12, List[I].Level == 2 ? Red : List[I].Level == 1 ? Amber : Dim, I == 0);
	}
	Cards(*Me, 24, Me->bShowHelp ? H - 190 : H - 24);
	Score(*Me, W - 24, H - 44);
	Say(FString::Printf(TEXT("%.0f 帧/秒"), Fps), W - 116, H - 34, 11, Dim);

	if (Me->bShowHelp) Help(24, H - 180);
}

double AExamHud::Cards(const AExamPawn& Me, double X, double Bottom)
{
	const FExamDesk& Desk = Me.GetDesk();
	const sim::Sheet& S = Desk.Judge.Paper;
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Shown = 0;
	for (int32 K = Desk.Cards.Num() - 1; K >= 0 && Shown < 4; --K)            // the newest stands lowest
	{
		const FExamDesk::FCard& C = Desk.Cards[K];
		if (Now - C.At > 12 || C.Line >= (int32)S.List.size()) continue;
		const size_t I = (size_t)C.Line;
		const sim::Rule& R = *S.List[I].R;
		const FLinearColor& Color = Tone(S, I);
		const bool bHint = R.Is == ERule::Hint, bStop = R.Is == ERule::Stop, bHeld = S.Held(I);
		const FString Says = FExamDesk::Say(S.Says(I)), Article = FExamDesk::Say(sim::Record::Article(R));
		const bool bTwo = !Says.IsEmpty() || !Article.IsEmpty();
		const double Tall = bTwo ? 66 : 40, Wide = 600;
		Bottom -= Tall + 6;
		Box(X, Bottom, Wide, Tall, Back);
		Box(X, Bottom, 6, Tall, Color);
		Say(bStop ? FString(TEXT("中止")) : bHint ? FString(TEXT("提醒")) : bHeld ? FString(TEXT("记 1 次")) : FString::Printf(TEXT("−%d"), R.Points), X + 20, Bottom + 5, bHeld || bHint || bStop ? 14 : 18, Color, true);
		Say(FExamDesk::Say(R.Zh), X + 108, Bottom + 8, 14, White, true);
		if (bTwo) Say(bHeld ? TEXT("第 1 次不扣，再犯一起扣   ") + Article : S.Nth(I) == 2 ? TEXT("第 2 次，连同第 1 次一起扣   ") + Article : Says + (Says.IsEmpty() || Article.IsEmpty() ? TEXT("") : TEXT("   ")) + Article, X + 108, Bottom + 38, 11, Dim);
		++Shown;
	}
	return Bottom;
}

void AExamHud::Score(const AExamPawn& Me, double Right, double Bottom)
{
	const FExamDesk& Desk = Me.GetDesk();
	if (!Desk.IsOpen()) return;
	const sim::Sheet& S = Desk.Judge.Paper;
	const FString Text = Desk.IsTest() ? FString::Printf(TEXT("模拟考试   %s"), *Clock(Desk.Judge.T)) : FString::Printf(TEXT("练习   %s"), S.Ended() ? TEXT("按标准已中止") : *FString::Printf(TEXT("%d 分"), S.Score()));
	const double Wide = Desk.IsTest() ? 210 : S.Ended() ? 220 : 160;
	Box(Right - Wide, Bottom - 36, Wide, 36, Back);
	Say(Text, Right - Wide + 16, Bottom - 30, 14, Desk.IsTest() || S.Passed() ? White : Red, true);
}

void AExamHud::Notes(const AExamPawn& Me, double X, double Bottom)
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (const AExamPawn::FNote& N : Me.GetNotes())                           // the newest stands lowest and goes after a while
	{
		if (Now - N.At > 7 || (Me.GetDesk().IsTest() && N.Level > 0)) continue;
		Bottom -= 32;
		Box(X, Bottom, 24 + 17 * N.Text.Len(), 30, Back);
		Say(N.Text, X + 12, Bottom + 4, 12, N.Level == 2 ? Red : N.Level == 1 ? Amber : White, true);
	}
}

/** The result: on the left what costs points, on the right what is only advice. */
void AExamHud::Sheet(const AExamPawn& Me, double W, double H)
{
	const FExamDesk& Desk = Me.GetDesk();
	const sim::Sheet& S = Desk.Judge.Paper;
	const FLinearColor Paper(0.012f, 0.015f, 0.022f, 0.93f), Rule(1, 1, 1, 0.14f);
	const double Wide = 1720, Tall = 950, X = (W - Wide) / 2, Y = (H - Tall) / 2, Left = X + 40, Mid = X + 1090, End = X + Wide - 40;
	Box(X, Y, Wide, Tall, Paper);
	Say(TEXT("成绩表"), Left, Y + 26, 26, White, true);
	Say(FString::Printf(TEXT("%s   用时 %s   行驶 %.0f 米"), Desk.IsTest() ? (Desk.WasLeft() ? TEXT("模拟考试（中途放弃）") : TEXT("模拟考试")) : Desk.IsOver() ? TEXT("练习") : TEXT("练习，进行中"), *Clock(Desk.Judge.T), Desk.Judge.Odo), Left + 150, Y + 44, 13, Dim);
	const bool bEnded = S.Ended() != nullptr;
	Say(FString::Printf(TEXT("%d"), S.Score()), Mid, Y + 8, 44, bEnded ? Dim : S.Passed() ? Green : Red, true);
	Say(FString::Printf(TEXT("/ 100   %d 分合格"), S.Pass), Mid + 140, Y + 44, 13, Dim);
	Say(bEnded ? TEXT("考试中止") : S.Passed() ? TEXT("合格") : TEXT("不合格"), Mid + 330, Y + 26, 24, bEnded || !S.Passed() ? Red : Green, true);
	Box(Left, Y + 92, Wide - 80, 2, Rule);

	const int32 Rows = 14;
	int32 Faults = 0, Hints = 0;
	for (const sim::Fault& F : S.List) ++(F.R->Is == ERule::Hint ? Hints : Faults);
	Say(FString::Printf(TEXT("扣分（警察庁标准）  %d 处"), Faults), Left, Y + 104, 14, Red, true);
	Say(FString::Printf(TEXT("提醒（不计分）  %d 处"), Hints), Mid, Y + 104, 14, Blue, true);
	Box(Mid - 24, Y + 104, 2, Tall - 180, Rule);
	double Ly = Y + 138, Ry = Y + 138;
	int32 L = 0, R = 0;
	for (size_t I = 0; I < S.List.size(); ++I)
	{
		const sim::Fault& F = S.List[I];
		const FString Says = FExamDesk::Say(S.Says(I)), Name = FExamDesk::Say(F.R->Zh), Place = FExamDesk::Say(F.At.Place);
		if (F.R->Is == ERule::Hint)
		{
			if (++R > Rows) continue;
			Say(Clock(F.At.T), Mid, Ry + 2, 12, Dim);
			Say(Name, Mid + 66, Ry, 13, White, true);
			Say(Place + (Says.IsEmpty() ? TEXT("") : TEXT("   ")) + Says, Mid + 66, Ry + 26, 10, Dim);
			Ry += 52;
			continue;
		}
		if (++L > Rows) continue;
		const FLinearColor& Color = Tone(S, I);
		Say(Clock(F.At.T), Left, Ly + 2, 12, Dim);
		Say(F.R->Is == ERule::Stop ? FString(TEXT("中止")) : S.Held(I) ? FString(TEXT("记 1 次")) : FString::Printf(TEXT("−%d"), F.R->Points), Left + 66, Ly, 14, Color, true);
		Say(Name, Left + 156, Ly, 13, White, true);
		Say(FString::Printf(TEXT("%s   %.0f km/h"), *Place, F.At.Kmh), Left + 640, Ly + 2, 12, Dim);
		Say(FString::Printf(TEXT("回放 %s–%s"), *Clock(FMath::Max(0.0, F.At.T - sim::Record::Around)), *Clock(F.At.T + sim::Record::Around)), Left + 860, Ly + 2, 11, Dim);
		Say(FExamDesk::Say(sim::Record::Article(*F.R)) + (S.Held(I) ? TEXT("   第 1 次不扣，再犯一起扣") : TEXT("")) + (Says.IsEmpty() ? TEXT("") : TEXT("   ")) + Says, Left + 156, Ly + 26, 10, Dim);
		Ly += 52;
	}
	if (!L) Say(TEXT("没有扣分"), Left, Ly, 13, Green);
	if (!R) Say(TEXT("没有提醒"), Mid, Ry, 13, Dim);
	if (L > Rows) Say(FString::Printf(TEXT("还有 %d 处，见记录文件"), L - Rows), Left, Ly, 12, Amber);
	if (R > Rows) Say(FString::Printf(TEXT("还有 %d 处，见记录文件"), R - Rows), Mid, Ry, 12, Amber);
	Box(Left, Y + Tall - 58, Wide - 80, 2, Rule);
	Say(Desk.IsTest() ? TEXT("退格 再考一次   F4 或长按菜单键 回到练习") : TEXT("F3 或触摸板 收起   退格 从这里重来   F4 或长按菜单键 开始模拟考试"), Left, Y + Tall - 46, 12, White);
	if (!Desk.File.IsEmpty()) Say(TEXT("记录：Saved/Exam/") + FPaths::GetCleanFilename(Desk.File), Mid, Y + Tall - 46, 12, Dim);
}

void AExamHud::Help(double X, double Y)
{
	static const TCHAR* Lines[] =
	{
		TEXT("手柄：左摇杆 方向（按住保持角度）   RT 油门   LT 刹车   十字键上下 换挡   A 手刹   LB/RB 转向灯   返回键 视角   菜单键 换场地，长按 模拟考试"),
		TEXT("手柄看：右摇杆推一点 侧镜，推多一点 左右，推到底 侧后方，往下 仪表；按下 车内后视镜     十字键左 车窗   B 车门   触摸板 成绩表"),
		TEXT("键盘：A/D 方向   Shift 保持角度   W 油门   S 刹车   X 轻刹车   1/2/3/4 = P/R/N/D   空格 手刹   Q/E 转向灯   R 车窗   Y 车门"),
		TEXT("键盘看（按住）：Z 车内后视镜   U/O 左右侧镜   J/L 左右   N/M 左后、右后   K 仪表     鼠标 随便看"),
		TEXT("车内：I 或手柄 Y 启动键（踩住刹车再按）   B 或十字键右 安全带   G 或手柄 X 双闪   F 车灯   H 喇叭"),
		TEXT("F3 成绩表   F4 模拟考试   C 视角（驾驶座、车后、引擎盖、俯视）   T 换场地   退格 重来   F1 收起说明   F2 隐藏界面"),
	};
	Box(X, Y, 1130, 162, Back);
	for (int32 I = 0; I < UE_ARRAY_COUNT(Lines); ++I) Say(Lines[I], X + 16, Y + 6 + I * 26, 11, White);
}

/** From the driver's seat the car's own instruments tell the most; what they do not show stands in one line at the bottom, so that windows and mirrors stay free. */
void AExamHud::Seat(const AExamPawn& Me, double W, double H)
{
	const sim::Car& Car = Me.GetCar();
	const sim::Gauges& G = Me.GetGauges();
	const AExamYard& Yard = *Me.GetYard();
	const double Y = H - 40;
	Box(0, Y, W, 40, Back);
	const double Turn = FMath::RadiansToDegrees(Car.WheelTurn());
	const auto Cell = [&](double X, const TCHAR* Name, const FString& Value, const FLinearColor& Color) { Say(Name, X, Y + 8, 12, Dim); Say(Value, X + 14 + 17 * FCString::Strlen(Name), Y + 8, 12, Color, true); };
	Cell(24, TEXT("车速"), FString::Printf(TEXT("%.1f km/h"), FMath::Abs(Car.Kmh())), White);
	Cell(214, TEXT("油门"), FString::Printf(TEXT("%.0f %%"), Me.GetThrottle() * 100), White);
	Box(330, Y + 15, 70, 10, FLinearColor(1, 1, 1, 0.12f)); Box(330, Y + 15, 70 * FMath::Clamp(Me.GetThrottle(), 0.0, 1.0), 10, Green);
	Cell(424, TEXT("刹车"), FString::Printf(TEXT("%.1f %%"), Me.GetBrake() * 100), White);
	Box(552, Y + 15, 70, 10, FLinearColor(1, 1, 1, 0.12f)); Box(552, Y + 15, 70 * FMath::Clamp(Me.GetBrake(), 0.0, 1.0), 10, Red);
	Cell(646, TEXT("方向盘"), FMath::Abs(Turn) < 1 ? FString(TEXT("正中")) : FString::Printf(TEXT("%s %.0f°"), Turn > 0 ? TEXT("左") : TEXT("右"), FMath::Abs(Turn)), White);
	Cell(826, TEXT("手刹"), Me.IsHandBrakeOn() ? TEXT("拉起") : TEXT("放下"), Me.IsHandBrakeOn() ? Amber : White);
	Cell(946, TEXT("坡度"), FMath::Abs(G.Slope) < 0.001 ? FString(TEXT("平地")) : FString::Printf(TEXT("%s %.1f %%"), G.Slope > 0 ? TEXT("上坡") : TEXT("下坡"), FMath::Abs(G.Slope) * 100), White);
	Cell(1126, TEXT("后溜"), FString::Printf(TEXT("%.2f 米"), G.RolledBack), G.RolledBack >= 0.5 ? Red : G.RolledBack >= 0.3 ? Amber : White);
	int32 Worst = 0;
	for (int32 I = 1; I < 4; ++I) if ((int32)G.Wheel[I].Is > (int32)G.Wheel[Worst].Is || (G.Wheel[I].Is == G.Wheel[Worst].Is && G.Wheel[I].Under.Gap < G.Wheel[Worst].Under.Gap)) Worst = I;
	const sim::WheelState& S = G.Wheel[Worst];
	const bool bFar = S.Is == sim::Contact::Clear && S.Under.Gap > sim::Yard::See - 0.25;
	Cell(1286, TEXT("路缘"), bFar ? FString(TEXT("附近没有")) : FString::Printf(TEXT("%s %s"), AExamPawn::WheelName(Worst), S.Is == sim::Contact::Up ? TEXT("压上") : S.Is == sim::Contact::Touch ? TEXT("碰到") : *FString::Printf(TEXT("还差 %.0f 厘米"), FMath::Max(0.0, S.Under.Gap * 100))), bFar ? White : Tone(S.Is));
	for (int32 I = 0; I < 4; ++I) Box(1612 + (I % 2) * 18, Y + 5 + (I / 2) * 16, 7, 13, Tone(G.Wheel[I].Is));
	Say(FString::Printf(TEXT("%.0f 帧/秒"), Fps), W - 100, Y + 9, 11, Dim);

	double Top = Y - 8;
	if (Me.bShowHelp)
	{
		Help(24, Top - 162);
		Top -= 170;
		if (Yard.Spots.IsValidIndex(Me.GetSpot()))
		{
			const AExamYard::FSpot& At = Yard.Spots[Me.GetSpot()];
			Box((W - 760) / 2, 16, 760, 74, Back);
			Say(FString::Printf(TEXT("%s · %s"), *Yard.Title, *At.Id), (W - 760) / 2 + 16, 22, 14, White, true);
			Say(At.Hint, (W - 760) / 2 + 16, 54, 11, Dim);
		}
	}
	Score(Me, W - 24, Y - 12);
	Notes(Me, 24, Cards(Me, 24, Top) - 4);
}
