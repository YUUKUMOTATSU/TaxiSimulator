#include "TaxiGameMode.h"
#include "CanvasItem.h"
#include "CityDirector.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "TaxiPawn.h"

ATaxiGameMode::ATaxiGameMode()
{
	DefaultPawnClass = ATaxiPawn::StaticClass();
	HUDClass = ATaxiHud::StaticClass();
}

void ATaxiGameMode::StartPlay()
{
	if (!ACityDirector::Get(GetWorld())) GetWorld()->SpawnActor<ACityDirector>();
	Super::StartPlay();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void ATaxiHud::Say(const FString& Text, double X, double Y, int32 Size, const FLinearColor& Color, bool bBold)
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(6, FMath::RoundToInt32(Size * Unit)));
	FCanvasTextItem Item(FVector2D(X * Unit, Y * Unit), FText::FromString(Text), GEngine->GetMediumFont(), Color);
	Item.SlateFontInfo = Font;                                           // 5.8 draws nothing without a UFont, but takes face and size from here
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.75f));
	Canvas->DrawItem(Item);
}

void ATaxiHud::DrawHUD()
{
	Super::DrawHUD();
	const ATaxiPawn* Me = PlayerOwner ? Cast<ATaxiPawn>(PlayerOwner->GetPawn()) : nullptr;
	const ACityDirector* City = ACityDirector::Get(GetWorld());
	if (!Canvas || !Me || !Me->bShowHud) return;
	Unit = Canvas->ClipY / 1080.0;
	const double W = Canvas->ClipX / Unit, H = 1080;
	const FLinearColor White(0.95f, 0.96f, 0.98f), Dim(0.7f, 0.74f, 0.8f), Red(1.f, 0.16f, 0.06f), Amber(1.f, 0.62f, 0.05f), Green(0.2f, 0.95f, 0.45f);
	const sim::Car& Car = Me->GetCar();
	const sim::Meter& Meter = Me->GetMeter();

	FCanvasTileItem Plate(FVector2D((W - 330) * Unit, (H - 196) * Unit), FVector2D(300 * Unit, 166 * Unit), FLinearColor(0.01f, 0.012f, 0.018f, 0.62f));
	Plate.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Plate);
	static const TCHAR* Flags[] = {TEXT("空車"), TEXT("賃走"), TEXT("支払"), TEXT("回送")};
	Say(Flags[(int32)Meter.State], W - 312, H - 186, 20, Meter.State == sim::Flag::Off ? Dim : Red, true);
	const int32 Fare = Meter.Fare();
	Say(Fare > 0 ? FString::Printf(TEXT("%d 円"), Fare) : FString(TEXT("--- 円")), W - 226, H - 192, 26, Fare > 0 ? White : Dim, true);
	Say(FString::Printf(TEXT("%.2f km%s"), Meter.Dist / 1000, Meter.State == sim::Flag::Hired && Meter.Night ? TEXT("  深夜2割増") : TEXT("")), W - 226, H - 144, 12, Dim);
	Say(FString::Printf(TEXT("%.0f"), FMath::Abs(Car.Kmh())), W - 312, H - 116, 44, White, true);
	Say(TEXT("km/h"), W - 192, H - 78, 14, Dim);
	Say(Car.G == sim::Gear::P ? TEXT("P") : Car.G == sim::Gear::R ? TEXT("R") : TEXT("D"), W - 122, H - 108, 34, Car.G == sim::Gear::R ? Amber : White, true);
	if (Me->IsBlinkOn()) Say(Me->GetBlinker() > 0 ? TEXT("◀") : TEXT("▶"), Me->GetBlinker() > 0 ? W - 74 : W - 56, H - 100, 20, Green);
	if (Me->DoorOpen()) Say(TEXT("车门开启"), W - 312, H - 50, 12, Amber);
	if (Me->HasPilot()) Say(TEXT("自动驾驶"), W - 200, H - 50, 12, Green);

	static const TCHAR* Times[] = {TEXT("下午 14:00"), TEXT("傍晚 16:27"), TEXT("晚上 20:30")};
	if (City) Say(FString::Printf(TEXT("%s · %s · %s"), *City->GetTitle(), Times[(int32)City->GetTime()], City->IsRaining() ? TEXT("雨") : TEXT("晴")), 34, 26, 15, White);
	if (!Me->bShowHelp) return;
	static const TCHAR* Help[] =
	{
		TEXT("W/S 油门·刹车   A/D 转向   空格 手刹   R 前进/倒车"), TEXT("C 视角   鼠标 环视   V 向后看   Q/E 转向灯   F 大灯   H 喇叭"),
		TEXT("T 计价器   B 回送   G 自动门   退格 放回路上"), TEXT("N 白天/傍晚/夜晚   K 下雨   P 自动驾驶   F1 收起说明   F2 隐藏界面"),
		TEXT("PS5：R2/L2 油门·刹车  △ 计价器  □ 车门  ↑ 视角  触摸板 昼夜  ↓ 下雨  OPTIONS 自动驾驶"),
	};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Help); ++I) Say(Help[I], 34, H - 158 + I * 25, 11, Dim);
}
