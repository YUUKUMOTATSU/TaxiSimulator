// The practice half of AExamHud: menus, what to do next, the cards of the route, the questions, and the film of a drive with its time line.
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "ExamGameMode.h"
#include "ExamInk.h"
#include "ExamPawn.h"
#include "ExamYard.h"
#include "GinzaUnits.h"
#include "Sim/Chart.h"

using namespace ExamInk;

namespace
{
const TCHAR* EyeName(sim::See S)
{
	static const TCHAR* const N[] = {TEXT("车内镜"), TEXT("左镜"), TEXT("右镜"), TEXT("左"), TEXT("右"), TEXT("左后"), TEXT("右后"), TEXT("仪表"), TEXT("前方"), TEXT("别处")};
	return N[(int32)S];
}
FString DueName(const sim::Due& D)
{
	if (D.Lamp == 1) return TEXT("亮左灯");
	if (D.Lamp == -1) return TEXT("亮右灯");
	if (D.Lamp == 2) return TEXT("关掉转向灯");
	if (D.Lamp == 3) return TEXT("车窗开着");
	FString O;
	for (int32 I = 0; I < 10; ++I) if (D.Eyes & sim::Eyes::Bit((sim::See)I)) O += (O.IsEmpty() ? TEXT("看") : TEXT("或")) + FString(EyeName((sim::See)I));
	return O;
}
const FLinearColor& MissTone(const sim::Miss& M) { return M.Hint ? Blue : M.Cost ? Red : Amber; }
FString MissPoints(const sim::Miss& M) { return M.Hint ? FString(TEXT("提醒")) : M.R && M.R->Is == ERule::Stop ? FString(TEXT("中止")) : M.Cost ? FString::Printf(TEXT("−%d"), M.Cost) : FString(TEXT("记 1 次")); }
}

void AExamHud::Line(double X0, double Y0, double X1, double Y1, const FLinearColor& Color, double Thick)
{
	FCanvasLineItem L(FVector2D(X0 * Unit, Y0 * Unit), FVector2D(X1 * Unit, Y1 * Unit));
	L.SetColor(Color);
	L.LineThickness = (float)(Thick * Unit);
	L.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(L);
}

void AExamHud::Quad(const FVector2D (&P)[4], const FLinearColor& Color)
{
	for (const bool bUpper : {true, false})
	{
		FCanvasTriangleItem T(P[0] * Unit, (bUpper ? P[1] : P[2]) * Unit, (bUpper ? P[2] : P[3]) * Unit, GWhiteTexture);
		T.SetColor(Color);
		T.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(T);
	}
}

/** Text over as many lines as it needs; returns where the next one would stand. */
double AExamHud::Wrap(const FString& Text, double X, double Y, double Size, double Wide, const FLinearColor& Color, bool bBold, bool bDraw)
{
	const double Most = Wide / (Size * Em);
	FString Row;
	double Long = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		const double W = I < Text.Len() ? (Text[I] < 0x2000 ? 0.56 : 1.0) : 0;
		const bool bMark = I < Text.Len() && FString(TEXT("，。；：、）！？")).Contains(FString(1, &Text[I]));      // these do not begin a line
		if (I == Text.Len() || (Long + W > Most && !bMark)) { if (!Row.IsEmpty()) { if (bDraw) Say(Row, X, Y, Size, Color, bBold); Y += Size * 1.9; } Row.Reset(); Long = 0; }
		if (I < Text.Len()) { Row += Text[I]; Long += W; }
	}
	return Y;
}

/** A place on the ground in the picture. */
FVector2D AExamHud::Spot(const AExamPawn& Me, double X, double Y, double Up) const
{
	const FVector Q = Canvas->Project(Ginza::Pos(X, Y, Me.GetYard()->Sim.Stand(X, Y) + Up), false);
	return FVector2D(Q.X / Unit, Q.Y / Unit);
}

void AExamHud::Page(const AExamPawn& Me, double W, double H)
{
	const FExamDesk& Desk = Me.GetDesk();
	using EPage = AExamPawn::EPage;
	const EPage P = Me.GetPage();
	const TArray<AExamPawn::FRow>& Rows = Me.GetRows();
	Box(0, 0, W, H, FLinearColor(0, 0, 0, 0.35f));
	if (P == EPage::Quiz) { Quiz(Me, W, H); return; }
	if (P == EPage::Route) { Route(Me, W, H); return; }
	const sim::Item* On = nullptr;                                            // the card of the chosen item stands beside the list
	if (Rows.IsValidIndex(Me.GetRow())) if (FString Id = Rows[Me.GetRow()].Id; Id.RemoveFromStart(TEXT("item:")) || Id.RemoveFromStart(TEXT("show:"))) On = Desk.Items.Find(TCHAR_TO_UTF8(*Id));
	const bool bSide = P == EPage::Items || P == EPage::Book || P == EPage::Places || P == EPage::Shows;
	const int32 Most = 15, N = Rows.Num(), Top = FMath::Clamp(Me.GetRow() - Most / 2, 0, FMath::Max(0, N - Most)), Shown = FMath::Min(N, Most);
	const double RowH = 48, Wide = P == EPage::Book ? 1080 : 860, Side = 560, Tall = 150 + Shown * RowH, All = Wide + (bSide ? Side + 16 : 0), X = (W - All) / 2, Y = (H - Tall) / 2;
	Box(X, Y, Wide, Tall, Paper);
	Say(P == EPage::Main ? TEXT("修了検定 练习") : P == EPage::Items ? TEXT("单项练习") : P == EPage::Shows ? TEXT("教练示范") : P == EPage::Shown ? TEXT("示范结束") : P == EPage::Book ? TEXT("错题本和回放") : TEXT("自由练习"), X + 32, Y + 22, 24, White, true);
	if (P == EPage::Items && Desk.Costs.Drives) Say(FString::Printf(TEXT("扣分最多的 3 项排在最前（最近 %d 次）"), Desk.Costs.Drives), X + 230, Y + 38, 12, Dim);
	for (int32 I = 0; I < Shown; ++I)
	{
		const AExamPawn::FRow& R = Rows[Top + I];
		const double Ly = Y + 84 + I * RowH;
		if (R.bHead) { Say(R.Text, X + 32, Ly + 12, 12, Dim, true); Box(X + 32, Ly + RowH - 5, Wide - 64, 1, FLinearColor(1, 1, 1, 0.14f)); continue; }
		const bool bOn = Top + I == Me.GetRow();
		if (bOn) Box(X + 16, Ly, Wide - 32, RowH - 5, Chosen);
		Say(R.Text, X + 32, Ly + 7, 16, bOn ? White : FLinearColor(0.8f, 0.84f, 0.9f), bOn);
		const bool bCost = R.Side.StartsWith(TEXT("最近扣"));
		if (!R.Side.IsEmpty()) Say(R.Side, X + Wide - 32 - Letters(R.Side) * 12 * Em, Ly + 11, 12, bCost ? Amber : bOn ? White : Dim);
	}
	if (N > Most) Say(FString::Printf(TEXT("%d / %d"), Me.GetRow() + 1, N), X + Wide - 110, Y + 38, 12, Dim);
	Say(Me.Named(TEXT("上下 选择     {ok} 确定     {back} 返回")), X + 32, Y + Tall - 42, 12, Dim);
	if (!bSide) return;
	const double Sx = X + Wide + 16;
	Box(Sx, Y, Side, Tall, Paper);
	if (On)
	{
		Say(FExamDesk::Say(On->Name), Sx + 26, Y + 22, 20, White, true);
		Say(FExamDesk::Say(On->Ja), Sx + 26, Y + 62, 13, Dim);
		double Ly = Y + 104;
		for (const std::string& C : On->Card) Ly = Wrap(FExamDesk::Say(C), Sx + 26, Ly, 14, Side - 52, White) + 8;
		Ly += 10;
		Say(TEXT("步骤"), Sx + 26, Ly, 12, Dim, true); Ly += 28;
		for (size_t I = 0; I < On->Steps.size() && Ly < Y + Tall - 40; ++I) Ly = Wrap(FString::Printf(TEXT("%d  "), (int32)I + 1) + Me.Named(FExamDesk::Say(On->Steps[I].Say)), Sx + 26, Ly, 12, Side - 52, Dim) + 2;
	}
	else if (P == EPage::Places && Me.GetYard()->Spots.IsValidIndex(Me.GetRow()))
	{
		Say(Rows[Me.GetRow()].Text, Sx + 26, Y + 22, 20, White, true);
		Wrap(Me.GetYard()->Spots[Me.GetRow()].Hint, Sx + 26, Y + 84, 14, Side - 52, White);
	}
	else if (P == EPage::Shows)
	{
		Say(TEXT("整场考试的示范"), Sx + 26, Y + 22, 20, White, true);
		Wrap(Me.Named(TEXT("教练从点火开始，把这条路线完整开一遍，一分不扣。考官照常说路线，屏幕上写着眼睛、手、脚和方向盘正在做什么，下一个动作还有多少米。大约十二分钟，随时可以按 {start} 自己来开。")), Sx + 26, Y + 84, 14, Side - 52, White);
	}
	else if (P == EPage::Book)
	{
		Say(TEXT("回放"), Sx + 26, Y + 22, 20, White, true);
		Wrap(Me.Named(TEXT("场地俯视图上标出每一处扣分和提醒。选一处按 {ok}，就看它前后各 5 秒：从上面、从驾驶座或从车后看。下面的时间轴画出当时看了哪里、灯、踏板和车速，绿框是应该做的时候。")), Sx + 26, Y + 84, 14, Side - 52, White);
	}
}

/** The way of the test on the map of the course, as schools show it before: the line, a mark that runs along it, and what there is to do. */
void AExamHud::Route(const AExamPawn& Me, double W, double H)
{
	const FExamDesk& Desk = Me.GetDesk();
	const sim::Places& Map = Desk.Judge.Map;
	const TArray<AExamPawn::FRow>& Rows = Me.GetRows();
	sim::Chart C;
	C.Draw(Desk.Way, Map);
	const double Tall = 900, Left = 600, Wide = Left + 760, X = (W - Wide) / 2, Y = (H - Tall) / 2;
	Box(X, Y, Wide, Tall, Paper);
	double G[4] = {1e9, 1e9, -1e9, -1e9};
	for (const sim::Street& R : Map.Streets) { const double E = FMath::Max(R.Lw, R.Rw); G[0] = FMath::Min3(G[0], R.X0 - E, R.X1 - E); G[1] = FMath::Min3(G[1], R.Y0 - E, R.Y1 - E); G[2] = FMath::Max3(G[2], R.X0 + E, R.X1 + E); G[3] = FMath::Max3(G[3], R.Y0 + E, R.Y1 + E); }
	const double K = FMath::Min((Wide - Left - 60) / (G[2] - G[0]), (Tall - 90) / (G[3] - G[1])), Mx = X + Left + (Wide - Left - (G[2] - G[0]) * K) / 2, My = Y + (Tall - (G[3] - G[1]) * K) / 2;
	const auto To = [&](const sim::Point& P) { return FVector2D(Mx + (P.first - G[0]) * K, My + (G[3] - P.second) * K); };      // north is up
	Box(X + Left, Y + 20, Wide - Left - 20, Tall - 40, FLinearColor(0.055f, 0.09f, 0.05f, 0.95f));

	// the course
	const FLinearColor Road(0.17f, 0.18f, 0.2f, 1.f);
	const auto Band = [&](const std::vector<sim::Point>& P, double Metres, const FLinearColor& Color) { for (size_t I = 1; I < P.size(); ++I) { const FVector2D A = To(P[I - 1]), B = To(P[I]), D = (B - A).GetSafeNormal() * Metres * K * 0.18; Line(A.X - D.X, A.Y - D.Y, B.X + D.X, B.Y + D.Y, Color, Metres * K); } };
	for (int32 I = 0; I < (int32)Map.Streets.size(); ++I)                     // as far as one can turn off it: behind that begin the bends
	{
		const sim::Street& R = Map.Streets[(size_t)I];
		double From = R.L, End = 0;
		for (const sim::Move& M : Desk.Net.All) for (const bool bTo : {false, true}) if (const sim::Node& Q = bTo ? M.To : M.From; Q.On == I) { const double S = bTo ? M.ToS : M.S, A = Q.Way > 0 ? S : R.L - S; From = FMath::Min(From, A); End = FMath::Max(End, A); }
		Band({sim::Chart::On(R, 1, From, (R.Lw - R.Rw) / 2), sim::Chart::On(R, 1, End, (R.Lw - R.Rw) / 2)}, R.Lw + R.Rw, Road);
	}
	for (const sim::Passage* P : Map.Narrows) Band(sim::Chart::Through(*P, 1), 3.5, Road);
	for (const sim::Move& M : Desk.Net.All)
		if (M.Bend)
		{
			const sim::Street &A = Map.Streets[(size_t)M.From.On], &B = Map.Streets[(size_t)M.To.On];
			std::vector<sim::Point> P = {sim::Chart::On(A, M.From.Way, M.S, (A.Side(M.From.Way) - A.Side(-M.From.Way)) / 2)};
			sim::Chart::Bow(P, sim::Point(P[0]), A.Heading(M.From.Way), sim::Chart::On(B, M.To.Way, M.ToS, (B.Side(M.To.Way) - B.Side(-M.To.Way)) / 2), B.Heading(M.To.Way));
			Band(P, FMath::Min(A.Lw + A.Rw, B.Lw + B.Rw), Road);
		}

	// the way; the first things shine before the later ones as the mark runs along
	const double Long = C.Long(), Run = std::fmod(GetWorld()->GetRealTimeSeconds() * 75, Long + 200);
	double S = 0;
	for (size_t I = 1; I < C.Line.size(); ++I)
	{
		const sim::Point &A = C.Line[I - 1], &B = C.Line[I];
		const double L = std::hypot(B.first - A.first, B.second - A.second);
		const int32 N = FMath::Max(1, (int32)std::ceil(L / 6));
		for (int32 J = 0; J < N; ++J)
		{
			const double F0 = (double)J / N, F1 = (double)(J + 1) / N, Past = Run - (S + L * F1);
			const FVector2D P = To({A.first + (B.first - A.first) * F0, A.second + (B.second - A.second) * F0}), Q = To({A.first + (B.first - A.first) * F1, A.second + (B.second - A.second) * F1});
			const float Glow = Past > 0 && Past < 160 ? (float)(1 - Past / 160) : 0.f;
			Line(P.X, P.Y, Q.X, Q.Y, FMath::Lerp(FLinearColor(0.35f, 0.68f, 1.f, 0.5f), FLinearColor(1.f, 0.8f, 0.2f, 1.f), Glow), 3 + 4 * Glow);
		}
		S += L;
	}
	for (const sim::Passage* P : Map.Narrows)
	{
		double Sx = 0, Sy = 0;
		for (const sim::Corner& Q : P->Middle) { Sx += Q.X / P->Middle.size(); Sy += Q.Y / P->Middle.size(); }
		const FVector2D At = To({Sx, Sy});
		const FString Name = FExamDesk::Say(P->Id);
		const double Long1 = Letters(Name) * 11 * Em + 10;
		Box(At.X - Long1 / 2, At.Y - 10, Long1, 21, FLinearColor(0, 0, 0, 0.6f));
		Middle(Name, At.X - 80, At.Y - 10, 11, White, 160);
	}
	size_t Piece = 0;
	const FVector2D Mark = To(C.Spot(FMath::Min(Run, Long), Piece));
	int32 Next = 0;                                                           // what comes next for the running mark
	while (Next + 1 < (int32)C.Pins.size() && C.Pins[(size_t)Next].At < Piece) ++Next;
	TArray<FVector2D> Spots;                                                  // numbers at one place stand side by side
	for (int32 I = 0; I < (int32)C.Pins.size(); ++I)
	{
		FVector2D P = To({C.Pins[(size_t)I].X, C.Pins[(size_t)I].Y});
		for (int32 J = 0; J < Spots.Num(); ++J) if (FMath::Abs(Spots[J].X - P.X) < 23 && FMath::Abs(Spots[J].Y - P.Y) < 21) { P = FVector2D(Spots[J].X + 24, Spots[J].Y); J = -1; }
		Spots.Add(P);
		const bool bOn = I == Next;
		Box(P.X - 11, P.Y - 10, 22, 20, bOn ? Amber : FLinearColor(0.02f, 0.05f, 0.12f, 0.95f));
		Middle(FString::FromInt(I + 1), P.X - 11, P.Y - 10, 11, bOn ? FLinearColor(0.02f, 0.02f, 0.02f) : White, 22);
	}
	Box(Mark.X - 7, Mark.Y - 7, 14, 14, White); Box(Mark.X - 4, Mark.Y - 4, 8, 8, Red);

	// and in words
	Say(Me.IsForTips() ? TEXT("带提示走路线") : TEXT("模拟考试"), X + 32, Y + 22, 24, White, true);
	Say(FString::Printf(TEXT("%s   %.0f 米"), *FExamDesk::Say(Desk.Way.Title), Desk.Way.Length()), X + 32, Y + 74, 17, Amber, true);
	Say(TEXT("试开到出发点后开始计分。外周弯道不另外指示，沿着路走。"), X + 32, Y + 110, 12, Dim);
	const int32 N = (int32)C.Pins.size(), Half = (N + 1) / 2;
	const double RowH = FMath::Min(36.0, (Tall - 150 - 90 - 52.0 * Rows.Num()) / Half);
	for (int32 I = 0; I < N; ++I)
	{
		const double Lx = X + 32 + (I / Half) * 276, Ly = Y + 146 + (I % Half) * RowH;
		const bool bOn = I == Next;
		if (bOn) Box(Lx - 6, Ly - 2, 268, RowH - 3, FLinearColor(1.f, 0.7f, 0.1f, 0.18f));
		Middle(FString::FromInt(I + 1), Lx, Ly + 1, 12, bOn ? Amber : Dim, 26);
		Say(FExamDesk::Say(C.Pins[(size_t)I].Text), Lx + 34, Ly, 13, bOn ? White : FLinearColor(0.8f, 0.84f, 0.9f), bOn);
	}
	double Ly = Y + Tall - 60 - 52 * Rows.Num();
	for (int32 I = 0; I < Rows.Num(); ++I, Ly += 52)
	{
		const bool bOn = I == Me.GetRow();
		if (bOn) Box(X + 16, Ly, Left - 32, 47, Chosen);
		Say(Rows[I].Text, X + 32, Ly + 8, 17, bOn ? White : FLinearColor(0.8f, 0.84f, 0.9f), bOn);
		if (!Rows[I].Side.IsEmpty()) Say(Rows[I].Side, X + Left - 32 - Letters(Rows[I].Side) * 13 * Em, Ly + 12, 13, bOn ? White : Dim);
	}
	Say(Me.Named(TEXT("上下 选择     {ok} 确定     {back} 返回")), X + 32, Y + Tall - 40, 12, Dim);
}

void AExamHud::Quiz(const AExamPawn& Me, double W, double H)
{
	const std::vector<sim::Quiz::Asked>& Asked = Me.GetAsked();
	const TArray<AExamPawn::FRow>& Rows = Me.GetRows();
	const int32 At = Me.GetAskedAt(), N = (int32)Asked.size();
	const double Wide = 1100, Tall = 620, X = (W - Wide) / 2, Y = (H - Tall) / 2;
	Box(X, Y, Wide, Tall, Paper);
	int32 Right = 0;
	for (const sim::Quiz::Asked& A : Asked) Right += A.Right();
	Say(TEXT("规则小测"), X + 40, Y + 24, 24, White, true);
	if (At < N) Say(FString::Printf(TEXT("第 %d 题，共 %d 题"), At + 1, N), X + 220, Y + 40, 13, Dim);
	double Ly = Y + 104;
	const auto Row = [&](int32 I, const FString& Text, const FLinearColor& Color, bool bOn) { if (bOn) Box(X + 24, Ly - 6, Wide - 48, 48, Chosen); Say(Text, X + 48, Ly + 1, 16, Color, bOn); Ly += 56; };
	if (At >= N)
	{
		Middle(FString::Printf(TEXT("%d 题答对 %d 题"), N, Right), X, Ly + 30, 28, Right == N ? Green : Right ? White : Amber, Wide);
		Ly += 130;
		for (int32 I = 0; I < Rows.Num(); ++I) Row(I, Rows[I].Text, White, I == Me.GetRow());
	}
	else
	{
		const sim::Quiz::Asked& A = Asked[(size_t)At];
		Ly = Wrap(FExamDesk::Say(A.Q->Ask), X + 40, Ly, 19, Wide - 80, White, true) + 22;
		static const TCHAR* Letter[] = {TEXT("①  "), TEXT("②  "), TEXT("③  ")};
		for (int32 I = 0; I < 3; ++I)
		{
			const FString Text = Letter[I] + FExamDesk::Say(A.Q->Options[A.Order[I]]);
			if (A.Given < 0) { Row(I, Text, I == Me.GetRow() ? White : FLinearColor(0.8f, 0.84f, 0.9f), I == Me.GetRow()); continue; }
			const bool bRight = A.Order[I] == 0;
			Row(I, Text + (bRight ? TEXT("   ✓") : I == A.Given ? TEXT("   ✗") : TEXT("")), bRight ? Green : I == A.Given ? Red : Dim, false);
		}
		if (A.Given >= 0)
		{
			Ly += 8;
			Say(A.Right() ? TEXT("答对了") : TEXT("不对"), X + 40, Ly, 17, A.Right() ? Green : Red, true);
			Ly = Wrap(FExamDesk::Say(A.Q->Why), X + 40, Ly + 38, 15, Wide - 80, White) + 16;
			if (Rows.Num()) Row(0, Rows[0].Text, White, true);
		}
	}
	Say(Me.Named(TEXT("上下 选择     {ok} 确定     {back} 返回")), X + 40, Y + Tall - 42, 12, Dim);
}

/** What to do next in the item that is being practised, or the card of the part of the route that comes next. Returns where it ends. */
double AExamHud::Coach(const AExamPawn& Me, double X, double Y)
{
	const FExamDesk& Desk = Me.GetDesk();
	const double Wide = 640;
	if (Desk.IsTips())
	{
		const sim::Item* I = Desk.IsOver() ? nullptr : Desk.Items.Find(TCHAR_TO_UTF8(*Desk.CardId));
		if (!I) return Y;
		const double Old = GetWorld()->GetTimeSeconds() - Desk.CardAt, Tall = 54 + 27 * (double)I->Card.size();
		Box(X, Y, Wide, Tall, Back);
		Box(X, Y, 6, Tall, Old < 3 && std::fmod(Old, 0.6) < 0.3 ? White : Amber);
		Say(FExamDesk::Say(I->Name), X + 22, Y + 8, 17, White, true);
		Say(FExamDesk::Say(I->Ja), X + 36 + Letters(FExamDesk::Say(I->Name)) * 17 * Em, Y + 16, 12, Dim);
		for (size_t K = 0; K < I->Card.size(); ++K) Say(FExamDesk::Say(I->Card[K]), X + 22, Y + 44 + 27 * (double)K, 13, White);
		return Y + Tall + 8;
	}
	const sim::Drill& D = Desk.Drill;
	if (!D.What) return Y;
	const sim::Item& I = *D.What;
	const int32 N = (int32)I.Steps.size(), At = (int32)D.At;
	const bool bCard = !D.Over() && Desk.Judge.Odo < 6 && !(At > 2);          // to be read before it begins
	const int32 From = FMath::Max(0, FMath::Min(At - 1, N - 4)), To = FMath::Min(N, From + 4);
	double Tall = 50 + (bCard ? 8 + 25 * (double)I.Card.size() : 0) + (D.Over() ? 84 : 0);
	for (int32 K = From; K < To && !D.Over(); ++K) Tall += K == At ? 42 : 28;
	Box(X, Y, Wide, Tall, Back);
	Box(X, Y, 6, Tall, D.Over() ? (D.Missed() ? Amber : Green) : Blue);
	Say(FExamDesk::Say(I.Name), X + 22, Y + 8, 17, White, true);
	Say(FExamDesk::Say(I.Ja), X + 36 + Letters(FExamDesk::Say(I.Name)) * 17 * Em, Y + 16, 12, Dim);
	Say(FString::Printf(TEXT("%d / %d"), FMath::Min(At + 1, N), N), X + Wide - 70, Y + 14, 12, Dim);
	double Ly = Y + 46;
	if (bCard) { for (const std::string& C : I.Card) { Say(FExamDesk::Say(C), X + 22, Ly, 12, Dim); Ly += 25; } Ly += 8; }
	if (D.Over())
	{
		Say(D.Missed() ? FString::Printf(TEXT("走完了，漏了 %d 步"), D.Missed()) : FString(TEXT("每一步都做到了")), X + 22, Ly + 2, 16, D.Missed() ? Amber : Green, true);
		Say(Me.Named(Me.IsShown() ? TEXT("看完了，{start} 轮到你来开") : TEXT("{again} 再来一次     {menu} 下一项")), X + 22, Ly + 44, 13, White);
		return Y + Tall + 8;
	}
	for (int32 K = From; K < To; ++K)
	{
		const sim::Drill::Mark M = D.Marks[(size_t)K];
		const FString Text = Me.Named(FExamDesk::Say(I.Steps[(size_t)K].Say));
		if (K == At) { Box(X + 10, Ly, Wide - 20, 38, FLinearColor(0.10f, 0.28f, 0.85f, 0.55f)); Say(TEXT("▶"), X + 18, Ly + 5, 14, Amber, true); Say(Text, X + 50, Ly + 4, 16, White, true); Ly += 42; continue; }
		Say(M == sim::Drill::Mark::Done ? TEXT("✓") : M == sim::Drill::Mark::Missed ? TEXT("✗") : TEXT("·"), X + 22, Ly + 3, 12, M == sim::Drill::Mark::Done ? Green : M == sim::Drill::Mark::Missed ? Red : Dim, true);
		Say(Text + (M == sim::Drill::Mark::Missed ? TEXT("   没做到") : TEXT("")), X + 50, Ly + 3, 12, M == sim::Drill::Mark::Missed ? Red : Dim);
		Ly += 28;
	}
	return Y + Tall + 8;
}

/** How far the steering wheel is turned, and where the front wheels point. */
void AExamHud::Wheel(const AExamPawn& Me, double Right, double Bottom)
{
	const double Turn = Me.GetCar().WheelTurn(), Tilt = Me.GetCar().Steer, Wide = 236, Tall = 128, X = Right - Wide, Y = Bottom - Tall, Cx = X + 66, Cy = Y + 56, R = 42;
	Box(X, Y, Wide, Tall, Back);
	for (int32 I = 0; I < 32; ++I) { const double A = I * UE_TWO_PI / 32, B = A + UE_TWO_PI / 32; Line(Cx + R * std::cos(A), Cy + R * std::sin(A), Cx + R * std::cos(B), Cy + R * std::sin(B), White, 5); }
	for (const double A : {90.0, 0.0, 180.0}) { const double Q = FMath::DegreesToRadians(A) - Turn; Line(Cx, Cy, Cx + (R - 3) * std::cos(Q), Cy + (R - 3) * std::sin(Q), Dim, 4); }
	const double Q = -UE_HALF_PI - Turn;                                      // the mark at the top of the rim
	Line(Cx + (R - 7) * std::cos(Q), Cy + (R - 7) * std::sin(Q), Cx + (R + 7) * std::cos(Q), Cy + (R + 7) * std::sin(Q), Amber, 7);
	const double Deg = FMath::RadiansToDegrees(Turn);
	Middle(FMath::Abs(Deg) < 1 ? FString(TEXT("正中")) : FString::Printf(TEXT("%s %.0f°"), Deg > 0 ? TEXT("左") : TEXT("右"), FMath::Abs(Deg)), X, Y + Tall - 26, 12, White, 132);
	const double Bx = X + 184, By = Y + 56;                                   // the car from above
	Box(Bx - 20, By - 44, 40, 88, FLinearColor(1, 1, 1, 0.12f));
	for (const double S : {-1.0, 1.0}) for (const double F : {-1.0, 1.0})
	{
		const double A = F < 0 ? -Tilt : 0, C = std::cos(A), Z = std::sin(A), Px = Bx + S * 20, Py = By + F * 27;
		FVector2D P[4];
		for (int32 K = 0; K < 4; ++K) { const double Lx = (K == 0 || K == 3 ? -5 : 5), Ly = K < 2 ? -13 : 13; P[K] = FVector2D(Px + Lx * C - Ly * Z, Py + Lx * Z + Ly * C); }
		Quad(P, F < 0 ? Amber : White);
	}
	Middle(TEXT("前轮"), X + 132, Y + Tall - 26, 12, Dim, 104);
}

// ---- the film

void AExamHud::Film(const AExamPawn& Me, double W, double H)
{
	using EView = AExamPawn::FFilm::EView;
	const AExamPawn::FFilm& F = Me.GetFilm();
	if (F.View == EView::Map) FilmMap(Me, W, H); else FilmPlay(Me, W, H);
}

/** What was wrong, and how it is done. Returns where it ends. */
double AExamHud::Story(const AExamPawn& Me, const sim::Miss& M, double X, double Y, double Wide, bool bDraw)
{
	const sim::Replay& R = Me.GetFilm().R;
	const double Head = Letters(MissPoints(M)) * 17 * Em + 14;
	if (bDraw) Say(MissPoints(M), X, Y, 17, MissTone(M), true);
	Y = Wrap(FExamDesk::Say(M.Name), X + Head, Y, 17, Wide - Head, White, true, bDraw) + 4;
	if (!M.Says.empty()) Y = Wrap(FExamDesk::Say(M.Says), X, Y, 14, Wide, Amber, false, bDraw) + 2;
	Y = Wrap(FString::Printf(TEXT("%s   %s   %.0f km/h"), *Clock(M.T), *FExamDesk::Say(M.Place), M.Kmh), X, Y, 12, Wide, Dim, false, bDraw);
	if (!M.Article.empty()) Y = Wrap(FExamDesk::Say(M.Article), X, Y, 12, Wide, Dim, false, bDraw);
	Y += 8;
	for (const sim::Due& D : M.When)
	{
		const bool bDone = R.Done(D, 0.3);
		Y = Wrap(FString::Printf(TEXT("%s  %s：%s"), bDone ? TEXT("✓") : TEXT("✗"), *(DueName(D)), bDone ? TEXT("做到了") : TEXT("没做到")), X, Y, 13, Wide, bDone ? Green : Red, true, bDraw);
	}
	if (const sim::Advice::Line* A = Me.GetDesk().Advice.Find(M.Key)) Y = Wrap(TEXT("正确做法：") + FExamDesk::Say(A->Right), X, Y + 4, 14, Wide, Green, false, bDraw) + 4;
	return Y;
}

void AExamHud::FilmMap(const AExamPawn& Me, double W, double H)
{
	const AExamPawn::FFilm& F = Me.GetFilm();
	const sim::Replay& R = F.R;
	const int32 N = (int32)R.Misses.size();
	// the way that was driven, and brighter the seconds of the chosen mistake
	const sim::Miss* On = F.Miss();
	const double From = On ? R.From(*On) : 0, To = On ? R.To(*On) : 0;
	FVector2D Last(0, 0);
	double Lx = 1e9, Ly = 1e9;
	bool bLast = false;
	for (const sim::Sample& S : R.Way)
	{
		const double Far = std::hypot(S.X - Lx, S.Y - Ly);
		if (Far < 1.5) continue;
		const FVector2D P = Spot(Me, S.X, S.Y);
		if (bLast && Far < 6) Line(Last.X, Last.Y, P.X, P.Y, On && S.T >= From && S.T <= To ? Amber : FLinearColor(0.35f, 0.68f, 1.f, 0.55f), On && S.T >= From && S.T <= To ? 6 : 3);
		Last = P; Lx = S.X; Ly = S.Y; bLast = true;
	}
	TArray<FVector2D> Marks;                                                  // several at one place stand side by side
	for (const sim::Miss& M : R.Misses)
	{
		FVector2D P = Spot(Me, M.X, M.Y);
		for (int32 I = 0; I < Marks.Num(); ++I) if (FMath::Abs(Marks[I].X - P.X) < 27 && FMath::Abs(Marks[I].Y - P.Y) < 27) { P = FVector2D(Marks[I].X + 28, Marks[I].Y); I = -1; }
		Marks.Add(P);
	}
	const auto Mark = [&](int32 I, bool bOn)
	{
		const sim::Miss& M = R.Misses[(size_t)I];
		const FVector2D P = Marks[I];
		const double A = bOn ? 19 : 13;
		if (bOn) Box(P.X - A - 4, P.Y - A - 4, A * 2 + 8, A * 2 + 8, White);
		Box(P.X - A, P.Y - A, A * 2, A * 2, FLinearColor(0.02f, 0.02f, 0.03f, 0.95f)); Box(P.X - A + 2, P.Y - A + 2, A * 2 - 4, A * 2 - 4, MissTone(M) * 0.8f);
		Middle(FString::FromInt(I + 1), P.X - A, P.Y - (bOn ? 15 : 11), bOn ? 16 : 11, White, A * 2);
	};
	for (int32 I = N - 1; I >= 0; --I) if (I != F.At) Mark(I, false);
	if (On) Mark(F.At, true);

	int32 Costly = 0;
	for (const sim::Miss& M : R.Misses) Costly += !M.Hint;
	const double X = 20, Y = 20, Wide = 560, RowH = 40;
	Box(X, Y, Wide, H - 40, Paper);
	Say(TEXT("回放"), X + 24, Y + 16, 22, White, true);
	Say(FExamDesk::Say(R.Kind) + TEXT("   ") + FExamDesk::Say(R.When).Left(16), X + 104, Y + 28, 12, Dim);
	Say(FString::Printf(TEXT("%d 分   %s"), R.Score, *FExamDesk::Say(R.Result)), X + 24, Y + 60, 16, R.Result == "合格" ? Green : Red, true);
	const int32 Most = (int32)((H - 40 - 200) / RowH), Top = FMath::Clamp(F.At - Most / 2, 0, FMath::Max(0, N - Most));
	double Row = Y + 100;
	if (!N) Say(TEXT("没有扣分，也没有提醒"), X + 24, Row + 10, 15, Green, true);
	for (int32 I = Top; I < FMath::Min(N, Top + Most); ++I)
	{
		const sim::Miss& M = R.Misses[(size_t)I];
		if (I == Top || I == Costly) { Say(I < Costly ? FString::Printf(TEXT("扣分  %d 处"), Costly) : FString::Printf(TEXT("提醒（不计分）  %d 处"), N - Costly), X + 24, Row + 4, 12, I < Costly ? Red : Blue, true); Row += 28; }
		const bool bOn = I == F.At;
		if (bOn) Box(X + 10, Row, Wide - 20, RowH - 3, Chosen);
		Middle(FString::FromInt(I + 1), X + 14, Row + 7, 12, MissTone(M), 40);
		Say(Clock(M.T), X + 58, Row + 9, 11, bOn ? White : Dim);
		Say(MissPoints(M), X + 112, Row + 7, 13, MissTone(M), true);
		Say(FExamDesk::Say(M.Name), X + 186, Row + 7, 13, White, bOn);
		Row += RowH;
	}
	Say(Me.Named(TEXT("上下 选一处     {ok} 看那 10 秒     {back} 返回")), X + 24, H - 58, 13, White);

	if (!On) return;
	const double Rx = W - 460;
	Box(Rx, 20, 440, Story(Me, *On, Rx + 22, 36, 396, false), Paper);
	Story(Me, *On, Rx + 22, 36, 396);
}

void AExamHud::FilmPlay(const AExamPawn& Me, double W, double H)
{
	using EView = AExamPawn::FFilm::EView;
	const AExamPawn::FFilm& F = Me.GetFilm();
	const sim::Replay& R = F.R;
	const sim::Miss* M = F.Miss();
	if (!M) return;
	const double From = R.From(*M), To = R.To(*M);
	const sim::Sample Now = R.At(F.T);
	const sim::Advice::Line* A = Me.GetDesk().Advice.Find(M->Key);

	if (F.View == EView::Above)
	{
		// where the eyes are
		static const double Yaws[] = {180, 205, -205, 0, 0, 0, 0, 0, 0, 0};
		const double C = std::cos(Now.Yaw), S = std::sin(Now.Yaw), Hx = Now.X - 0.1 * C + 0.38 * S, Hy = Now.Y - 0.1 * S - 0.38 * C;
		const int32 E = (int32)Now.Eyes;
		const double Look = E < 3 ? Yaws[E] : Now.Look, Half = E < 3 ? 9 : 16, Far = Now.Eyes == sim::See::Dials ? 1.2 : 11;      // a mirror shows what is behind
		const FVector2D Eye = Spot(Me, Hx, Hy, 1.2);
		FVector2D P[4] = {Eye, Eye, Eye, Eye};
		for (const int32 K : {1, 2}) { const double Q = Now.Yaw - FMath::DegreesToRadians(Look + (K == 1 ? -Half : Half)); P[K] = Spot(Me, Hx + Far * std::cos(Q), Hy + Far * std::sin(Q)); }
		Quad(P, Now.Eyes == sim::See::Ahead ? FLinearColor(1, 1, 1, 0.13f) : FLinearColor(0.35f, 0.68f, 1.f, 0.38f));
		Middle(EyeName(Now.Eyes), Eye.X - 100, Eye.Y - 58, 13, Now.Eyes == sim::See::Ahead ? Dim : Blue, 200);
		if (Now.Blinker) Middle(Now.Blinker > 0 ? TEXT("◀ 左灯") : TEXT("右灯 ▶"), Eye.X - 100, Eye.Y + 40, 13, Amber, 200);
		const FVector2D At = Spot(Me, M->X, M->Y);                            // where it was written down
		for (int32 I = 0; I < 24; ++I) { const double B = I * UE_TWO_PI / 24, D = B + UE_TWO_PI / 24; Line(At.X + 16 * std::cos(B), At.Y + 16 * std::sin(B), At.X + 16 * std::cos(D), At.Y + 16 * std::sin(D), MissTone(*M), 4); }
		Tyres(Me);
	}

	Box(20, 20, 560, Story(Me, *M, 40, 34, 500, false) - 10, Back);
	Say(FString::Printf(TEXT("%d / %d"), F.At + 1, (int32)R.Misses.size()), 500, 28, 12, Dim);
	Story(Me, *M, 40, 34, 500);
	const double Vx = W - 260;
	Box(Vx, 20, 240, 74, Back);
	Say(F.View == EView::Above ? TEXT("俯视") : F.View == EView::Seat ? TEXT("驾驶座") : TEXT("车后"), Vx + 18, 28, 14, White, true);
	Say(F.bPlay ? (F.Slow < 1 ? TEXT("慢放") : TEXT("播放")) : TEXT("暂停"), Vx + 130, 28, 14, F.bPlay ? Green : Amber, true);
	Say(FString::Printf(TEXT("%.1f km/h   %s 挡"), FMath::Abs(Now.Kmh), Now.G == sim::Gear::P ? TEXT("P") : Now.G == sim::Gear::R ? TEXT("R") : Now.G == sim::Gear::N ? TEXT("N") : TEXT("D")), Vx + 18, 58, 13, White);

	// the time line
	const double Tall = 302, X = 20, Y = H - Tall - 16, Wide = W - 40, L = X + 118, Long = Wide - 118 - 24, K = Long / FMath::Max(To - From, 0.1);
	const auto At = [&](double T) { return L + (FMath::Clamp(T, From, To) - From) * K; };
	Box(X, Y, Wide, Tall, Paper);
	struct FTrack { const TCHAR* Name; const char* Id; double Y, High; };
	const FTrack Tracks[] = {{TEXT("视线"), "eyes", 30, 34}, {TEXT("转向灯"), "lamp", 68, 26}, {TEXT("手刹 车窗"), "hand", 98, 26}, {TEXT("油门"), "gas", 128, 34}, {TEXT("刹车"), "brake", 166, 34}, {TEXT("车速"), "speed", 204, 60}};
	for (const FTrack& T : Tracks)
	{
		const bool bThis = A && A->Row == T.Id;
		Box(L, Y + T.Y, Long, T.High, FLinearColor(1, 1, 1, bThis ? 0.12f : 0.05f));
		Say(T.Name, X + 16, Y + T.Y + T.High / 2 - 10, 12, bThis ? Amber : Dim, bThis);
	}
	for (int32 S = (int32)std::ceil(From - M->T); S <= To - M->T + 0.01; ++S)      // seconds before and after
	{
		Box(At(M->T + S), Y + 26, 1, Tall - 64, FLinearColor(1, 1, 1, 0.10f));
		if (To - From < 16 || S % 5 == 0) Middle(S ? FString::Printf(TEXT("%+d"), S) : FString(TEXT("扣分")), At(M->T + S) - 40, Y + 4, 11, S ? Dim : MissTone(*M), 80);
	}
	for (const sim::Due& D : M->When)                                         // the right time for it
	{
		const FTrack& T = Tracks[D.Lamp == 3 ? 2 : D.Lamp ? 1 : 0];
		const double A0 = At(D.From), A1 = FMath::Max(At(D.To), A0 + 4);
		Box(A0, Y + T.Y - 3, A1 - A0, T.High + 6, FLinearColor(0.2f, 0.95f, 0.45f, 0.16f));
		for (const double E : {A0, A1 - 2}) Box(E, Y + T.Y - 3, 2, T.High + 6, Green);
		Box(A0, Y + T.Y - 3, A1 - A0, 2, Green); Box(A0, Y + T.Y + T.High + 1, A1 - A0, 2, Green);
	}
	for (const sim::Span& S : R.Looks(From, To))
	{
		const double Bx = At(S.From), Bw = FMath::Max(3.0, At(S.To) - Bx);
		Box(Bx, Y + 32, Bw - 1, 30, FLinearColor(0.16f, 0.42f, 0.86f, 0.95f));
		const FString Name = EyeName((sim::See)S.What);
		if (Bw > Letters(Name) * 11 * Em) Middle(Name, Bx, Y + 36, 11, White, Bw);
	}
	for (const sim::Span& S : R.Lamps(From, To)) { const double Bx = At(S.From), Bw = FMath::Max(3.0, At(S.To) - Bx); Box(Bx, Y + 70, Bw - 1, 22, FLinearColor(0.75f, 0.42f, 0.02f, 0.95f)); if (Bw > 60) Middle(S.What > 0 ? TEXT("◀ 左") : TEXT("右 ▶"), Bx, Y + 70, 11, White, Bw); }
	for (const sim::Span& S : R.Hands(From, To)) { const double Bx = At(S.From), Bw = FMath::Max(3.0, At(S.To) - Bx); Box(Bx, Y + 100, Bw - 1, 11, FLinearColor(0.75f, 0.1f, 0.06f, 0.9f)); }
	for (const sim::Span& S : R.Spans(From, To, 0, [](const sim::Sample& Q) { return Q.Window ? 1 : 0; })) { const double Bx = At(S.From), Bw = FMath::Max(3.0, At(S.To) - Bx); Box(Bx, Y + 112, Bw - 1, 11, FLinearColor(0.2f, 0.7f, 0.75f, 0.9f)); }
	double Fast = 32;
	for (size_t I = R.Before(From); I < R.Way.size() && R.Way[I].T < To; ++I) Fast = FMath::Max(Fast, FMath::Abs(R.Way[I].Kmh) + 2);
	for (size_t I = R.Before(From); I < R.Way.size() && R.Way[I].T < To; ++I)
	{
		const sim::Sample& S = R.Way[I];
		const double A0 = At(S.T), A1 = At(I + 1 < R.Way.size() ? R.Way[I + 1].T : S.T + 0.1);
		if (A1 <= A0) continue;
		const double Gas = 32 * FMath::Clamp(S.Throttle, 0.0, 1.0), Stop = 32 * FMath::Clamp(S.Brake, 0.0, 1.0), V = 58 * FMath::Abs(S.Kmh) / Fast;
		if (Gas > 0.3) Box(A0, Y + 161 - Gas, A1 - A0, Gas, Green);
		if (Stop > 0.3) Box(A0, Y + 199 - Stop, A1 - A0, Stop, Red);
		if (V > 0.3) Box(A0, Y + 263 - V, A1 - A0, V, FLinearColor(0.35f, 0.68f, 1.f, 0.6f));
	}
	for (const double V : {10.0, 20.0, 30.0}) if (V < Fast) { Box(L, Y + 263 - 58 * V / Fast, Long, 1, FLinearColor(1, 1, 1, 0.14f)); Say(FString::Printf(TEXT("%.0f"), V), L - 26, Y + 254 - 58 * V / Fast, 9, Dim); }
	if (A && A->Row == "speed" && M->Limit > 5 && M->Limit < Fast) { Box(L, Y + 263 - 58 * M->Limit / Fast, Long, 2, Amber); Say(FString::Printf(TEXT("标准 %.0f"), M->Limit), L + 6, Y + 240 - 58 * M->Limit / Fast + (M->Limit > Fast * 0.7 ? 26 : 0), 10, Amber, true); }
	Box(At(M->T) - 1, Y + 26, 3, Tall - 64, MissTone(*M));
	Box(At(F.T) - 1, Y + 22, 3, Tall - 56, White);
	Say(Me.Named(TEXT("绿框：应该做的时候     {ok} 播放/暂停     {half} 前后半秒     {slow} 慢放     {left}/{right} 上一处/下一处     {view} 换视角     {back} 回到场地图")), X + 16, Y + Tall - 28, 12, White);
}
