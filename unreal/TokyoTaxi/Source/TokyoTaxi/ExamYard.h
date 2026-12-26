#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GinzaUnits.h"
#include "Sim/Course.h"
#include "Sim/Crossing.h"
#include "ExamYard.generated.h"

/** Numbers that are tuned by driving: Config/DefaultExam.ini. */
UCLASS(Config = Exam)
class UExamSettings : public UObject
{
	GENERATED_BODY()
public:
	UPROPERTY(Config) double BrakeFine = 2.2;
	UPROPERTY(Config) double ThrottleFine = 1.8;
	UPROPERTY(Config) double SteerFine = 1.8;
	UPROPERTY(Config) double SteerTurn = 1.0;
	UPROPERTY(Config) double SteerBack = 0.7;
	UPROPERTY(Config) double LookSide = 140;
	UPROPERTY(Config) double LookMirror = 0.15;
	UPROPERTY(Config) double LookWindow = 0.5;
	UPROPERTY(Config) double LookBack = 0.9;
	UPROPERTY(Config) double LookQuick = 12;
	UPROPERTY(Config) bool KeepGoing = false;
	UPROPERTY(Config) FString Route = TEXT("random");
	UPROPERTY(Config) int32 Subtitles = 2;
	UPROPERTY(Config) double VoiceLoud = 1;
	UPROPERTY(Config) double KeyThrottle = 0.35;
	UPROPERTY(Config) double KeyBrake = 0.40;
	UPROPERTY(Config) double KeyLightBrake = 0.03;
	UPROPERTY(Config) double KerbTouch = 0.004;
	UPROPERTY(Config) double KerbUp = 0.7;
	UPROPERTY(Config) double RollForget = 1.0;
	UPROPERTY(Config) int32 OtherCars = 5;
	UPROPERTY(Config) int32 Walkers = 2;
	UPROPERTY(Config) double SeatUp = 0;
	UPROPERTY(Config) double SeatBack = 0;
	UPROPERTY(Config) double Fov = 86;
	UPROPERTY(Config) double EyeTilt = -9;
	UPROPERTY(Config) double LookIntoBend = 0;
	UPROPERTY(Config) double CabinLight = 7000;
	UPROPERTY(Config) double MirrorPixels = 640;
	UPROPERTY(Config) double MirrorBright = 0.85;
};

/** The course of the driving school, built when the game starts from Content/Exam/<name>.json (Sim/Course.h reads it): ground, kerbs, slopes, paint, posts, signs, signals, sky. */
UCLASS()
class AExamYard : public AActor
{
	GENERATED_BODY()
public:
	AExamYard();
	static AExamYard* Get(const UWorld* World);
	virtual void Tick(float Dt) override;
	/** Reads and builds, in place of the course that was there. False, with a line in the log, when the file is missing or wrong. */
	bool Open(const FString& Name);

	struct FSpot { FString Id, Hint; double X = 0, Y = 0, Yaw = 0; };       // places to practise from
	FString Title;
	TArray<FSpot> Spots;
	sim::Course Sim;
	std::string Text;                                                         // the file, for the examiner
	int32 Opened = 0;                                                         // how often a course was built here
	FString KerbName(int32 Kerb) const;
	/** What this is that the car ran into; empty when it does not belong to the course. */
	FString SolidName(const UPrimitiveComponent* Hit) const;
	/** The lamps that are lit, one letter for each head: G, Y, R, - for none. */
	FString SignalsNow() const;
	sim::Crossing Rail;                                                      // bell, lamps and arms of the level crossing
	double ArmAngle() const;                                                  // of its arms, 0: across the road
	int32 MissingMeshes = 0;
	bool bNear = false;                                                       // the car is close to the level crossing: it does not begin to ring now
	bool bHeld = false;                                                       // the signals stand still while the game is paused
	/** Day or night, dry or rain. At once: the road is wet already. */
	void SetWeather(bool bNight, bool bRain, bool bAtOnce = true);
	bool IsNight() const { return bDark; }
	bool IsRaining() const { return bWet; }
	Ginza::FWeather Air;
	UPROPERTY() TObjectPtr<class AExamOthers> Others;                          // the other cars and the people

private:
	void Build();
	void Furnish();
	void Sky();
	bool bDark = false, bWet = false;
	double Fresh = 0;                                                         // seconds for which all kept light is worked out anew
	struct FHead { std::string Phase; bool bWalk = false; class UMaterialInstanceDynamic* Lamp[3] = {}; int32 Lit = -1; };       // green, yellow, red
	void ShowSignals();
	TArray<FHead> Heads;
	class UMaterialInstanceDynamic* RailLamp[2] = {};
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	int32 RailLit = -1;
	TMap<const UPrimitiveComponent*, FString> Solids;
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Things;               // everything that stands on the ground
	UPROPERTY() TObjectPtr<class ADirectionalLight> Sun;
	UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Lamps;           // along the roads, at night
	UPROPERTY() TObjectPtr<class APostProcessVolume> Grade;
	UPROPERTY() TObjectPtr<class AExponentialHeightFog> Haze;
	UPROPERTY() TObjectPtr<class ASkyAtmosphere> Air_;
	UPROPERTY() TObjectPtr<class AVolumetricCloud> Clouds;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Shape;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Meadow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Marks;                       // of tyres, tar and oil on the ground
	UPROPERTY() TObjectPtr<class UBoxComponent> Floor;
};
