// The coach on the screen: what he says and why, what eyes, hands, feet and wheel do right now, and what comes next.
#include "Engine/Canvas.h"
#include "ExamGameMode.h"
#include "ExamInk.h"
#include "ExamPawn.h"

using namespace ExamInk;

void AExamHud::Show(const AExamPawn& Me, double W, double H, double Low)
{
	const sim::Coach& C = Me.GetCoach();
	if (!C.Is()) return;
	const FExamDesk& Desk = Me.GetDesk();
	const auto Word = [&](const std::string& Key, double Value) { return Me.Named(FExamDesk::Say(Desk.Shows.Word(Key)).Replace(TEXT("{}"), *FString::Printf(TEXT("%.0f km/h"), Value))); };
	const bool bWalks = Me.IsOnFoot(), bSits = !C.Drives() && !bWalks;

	// what comes next: with the way to it, if there is one
	FString Next;
	if (!C.Next_.Text.empty())
	{
		Next = C.Next_.Key ? Word(C.Next_.Text, 0) : FExamDesk::Say(C.Next_.Text);
		if (C.Next_.Metres >= 0) Next = FString::Printf(TEXT("再过 %.0f 米：%s"), C.Next_.Metres, *Next);
	}

	// the hands and feet, in the corner where the instructor would sit
	struct FRow { const TCHAR* Name; const sim::Coach::Row* R; const TCHAR* Else; };
	const FRow Rows[] = {{TEXT("眼睛"), &C.Eyes_, TEXT("看前方")}, {TEXT("手"), &C.Hands, TEXT("扶住方向盘")}, {TEXT("脚"), &C.Feet, TEXT("—")}, {TEXT("方向盘"), &C.Wheel, TEXT("正中")}};
	const int32 N = bWalks ? 2 : bSits ? 3 : 4;
	const double Wide = 560, RowH = 40, Tall = 52 + N * RowH + 92, X = 24, Y = H - 52 - Tall;
	Box(X, Y, Wide, Tall, Back);
	Box(X, Y, 6, Tall, Amber);
	Say(TEXT("教练示范"), X + 22, Y + 10, 16, Amber, true);
	Say(Desk.Drill.What ? FExamDesk::Say(Desk.Drill.What->Name) : FExamDesk::Say(Desk.Way.Title), X + 134, Y + 12, 15, White, true);
	const FString Pace = Me.IsShowStopped() ? FString(TEXT("暂停")) : Me.IsShowOver() ? FString(TEXT("结束")) : Me.IsShowSlow() ? FString(TEXT("慢放")) : Me.GetShowRate() < 0.9 ? FString(TEXT("放慢讲解")) : FString();
	if (!Pace.IsEmpty()) Say(Pace, X + Wide - 20 - Letters(Pace) * 13 * Em, Y + 14, 13, Amber, true);
	double Ly = Y + 48;
	for (int32 I = 0; I < N; ++I, Ly += RowH)
	{
		const sim::Coach::Row& R = *Rows[I].R;
		const bool bOn = R.On && !R.Key.empty(), bNew = bOn && C.T - R.At < 1.4 && R.Key != "look:ahead" && R.Key != "wheel:straight";
		if (bNew) Box(X + 14, Ly - 1, Wide - 28, RowH - 4, FLinearColor(0.10f, 0.28f, 0.85f, 0.7f));
		Say(Rows[I].Name, X + 24, Ly + 8, 12, bNew ? White : Dim);
		Say(bOn ? Word(R.Key, R.Value) : FString(bWalks && I ? TEXT("—") : Rows[I].Else), X + 100, Ly + 4, 16, bNew ? Amber : bOn ? White : Dim, bNew);
	}
	Box(X + 22, Ly + 2, Wide - 44, 1, FLinearColor(1, 1, 1, 0.16f));
	Say(Next.IsEmpty() ? FString(Me.IsShowOver() ? TEXT("示范结束") : TEXT("—")) : TEXT("接下来  ") + Next, X + 24, Ly + 10, 13, FLinearColor(0.75f, 0.85f, 1.f));
	Say(Me.Named(Me.IsShowStopped() ? TEXT("{hand} 继续   {start} 我来开") : TEXT("{hand} 暂停   {slow} 慢放   {view} 换视角   {start} 我来开")), X + 24, Ly + 42, 12, Dim);
	Say(Me.Named(TEXT("{again} 从头看   {menu} 菜单")), X + 24, Ly + 65, 12, Dim);

	// and what he says, where subtitles stand
	const bool bTalks = C.Fresh() && !C.Now.Say.empty();
	const FString Text = bTalks ? FExamDesk::Say(C.Now.Say) : Desk.IsLed() && C.Drives() ? Next : FString(), Why = bTalks ? FExamDesk::Say(C.Now.Why) : FString();
	if (Text.IsEmpty()) return;
	const double Size = bTalks ? 23 : 17, Long = FMath::Max(Letters(Text) * Size, Letters(Why) * 14) * Em + 60, High = (bTalks ? 56 : 44) + (Why.IsEmpty() ? 0 : 32);
	const double Left = FMath::Max((W - Long) / 2, X + Wide + 16), Top = Low - High;
	Box(Left, Top, Long, High, FLinearColor(0.01f, 0.012f, 0.018f, 0.78f));
	Middle(Text, Left, Top + 9, Size, bTalks ? White : FLinearColor(0.75f, 0.85f, 1.f), Long);
	if (!Why.IsEmpty()) Middle(Why, Left, Top + 52, 14, FLinearColor(1.f, 0.82f, 0.45f), Long);
}
