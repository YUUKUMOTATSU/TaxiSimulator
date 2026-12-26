#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Yard.h"
#include "ExamYard.generated.h"

class FJsonObject;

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
	UPROPERTY(Config) double KeyThrottle = 0.35;
	UPROPERTY(Config) double KeyBrake = 0.40;
	UPROPERTY(Config) double KeyLightBrake = 0.03;
	UPROPERTY(Config) double KerbTouch = 0.004;
	UPROPERTY(Config) double KerbUp = 0.7;
	UPROPERTY(Config) double RollForget = 1.0;
	UPROPERTY(Config) double SeatUp = 0;
	UPROPERTY(Config) double SeatBack = 0;
	UPROPERTY(Config) double Fov = 86;
	UPROPERTY(Config) double EyeTilt = -9;
	UPROPERTY(Config) double LookIntoBend = 0;
	UPROPERTY(Config) double CabinLight = 7000;
	UPROPERTY(Config) double MirrorPixels = 640;
	UPROPERTY(Config) double MirrorBright = 0.85;
};

/** The course of the driving school, built when the game starts from Content/Exam/<name>.json: ground, kerbs, slopes, lines, posts, sky. */
UCLASS()
class AExamYard : public AActor
{
	GENERATED_BODY()
public:
	AExamYard();
	static AExamYard* Get(const UWorld* World);
	/** Reads and builds. False, with a line in the log, when the file is missing or wrong. */
	bool Open(const FString& Name);

	struct FSpot { FString Id, Hint; double X = 0, Y = 0, Yaw = 0; };       // places to practise from
	FString Title;
	TArray<FSpot> Spots;
	sim::Yard Sim;
	FString KerbName(int32 Kerb) const;

private:
	void Read(const FJsonObject& Root);
	void Build(const FJsonObject& Root);
	void Sky();
	UPROPERTY() TObjectPtr<class UStaticMesh> Mesh;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Shape;
	UPROPERTY() TObjectPtr<class UBoxComponent> Floor;
};
