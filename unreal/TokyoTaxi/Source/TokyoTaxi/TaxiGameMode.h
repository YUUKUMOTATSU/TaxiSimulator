#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "TaxiGameMode.generated.h"

UCLASS()
class ATaxiGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ATaxiGameMode();
	virtual void StartPlay() override;
};

/** Speed, gear, meter and key help. */
UCLASS()
class ATaxiHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;

protected:
	void Say(const FString& Text, double X, double Y, int32 Size, const FLinearColor& Color, bool bBold = false);
	double Unit = 1;
};
