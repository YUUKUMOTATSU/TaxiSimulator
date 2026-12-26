#pragma once
#include "CoreMinimal.h"
#include "DualSensePad.h"
#include "GameFramework/Pawn.h"
#include "Sim/Meter.h"
#include "Sim/Vehicle.h"
#include "TaxiPawn.generated.h"

class ACityDirector;
class UBoxComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UCameraComponent;
class USpotLightComponent;
class UTaxiSynth;

/** Sizes of the car on screen and of the box that carries its collision; the taxi's when nothing else is said. */
struct FCarShape
{
	double HullZ = 1.05, Axle = 1.375, HalfTrack = 0.73, Tyre = 0.305, CgAhead = 0.095, HullAhead = 0;                  // metres; CgAhead: centre of gravity before the mesh origin; HullAhead: middle of the box before the centre of gravity
	FVector Hull{215, 84, 70}, Eye{30, 36, 128.5}, Bonnet{152, 0, 122}, Beam{220, 62, 70};                              // centimetres; Beam: the right headlamp
	double Fov = 76, Tilt = -3.5, Look = 0.45;                          // from the driver's seat: width of the picture, degrees downwards, how much the head follows the front wheels
};

/** The player's JPN TAXI: driving model, cockpit, meter, doors, lamps, cameras and controls. */
UCLASS()
class ATaxiPawn : public APawn
{
	GENERATED_BODY()
public:
	ATaxiPawn();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void PossessedBy(AController* Driver) override;

	double Kmh() const { return Car.Kmh(); }
	bool IsInside() const { return View == 0; }
	static constexpr float Longest = 1.f / 15;                               // the most that one frame moves the car, in seconds: with fewer frames the game gets slower
	void SetView(int32 V) { View = V % 3; LookYaw = LookPitch = 0; bSnap = true; }
	void SetPilot(bool bOn) { bPilot = bOn; }
	/** Velocity in Unreal axes, m/s. */
	FVector GetDrive() const;

	// for the HUD
	const sim::Car& GetCar() const { return Car; }
	const sim::Meter& GetMeter() const { return Meter; }
	bool HasPilot() const { return bPilot; }
	bool HasPad() const { return bPad; }
	bool IsBlinkOn() const { return bBlinkOn; }
	int32 GetBlinker() const { return Blinker; }
	bool DoorOpen() const { return DoorWant > 0.5f; }
	bool bShowHud = true, bShowHelp = true;

protected:                                                          // AExamPawn drives the same car with other controls, on another ground
	enum EAct : uint32
	{
		ActView = 1, ActMeter = 2, ActDoor = 4, ActOff = 8, ActGear = 16, ActLeft = 32, ActRight = 64, ActLamps = 128, ActHorn = 256, ActBack = 512,
		ActTime = 1024, ActRain = 2048, ActPilot = 4096, ActReset = 8192, ActHud = 16384, ActHelp = 32768,
	};
	virtual void BuildCar();
	virtual uint32 Read(sim::CarInput& In, float Dt);
	virtual void Press(uint32 Edge);
	virtual void Drive(const sim::CarInput& In, float Dt);
	virtual void Struck(const UPrimitiveComponent* What, double Lost) {}        // the body ran into something and lost this much speed
	void PollPad(const APlayerController* PC);
	void Place(float Dt);
	void Ground(float Dt, bool bSnapNow);
	virtual void Lamps(float Dt);
	void ShowMeter();
	virtual void Camera(float Dt);
	void Teleport(double X, double Y, double Yaw);
	virtual double GroundZ(double X, double Y, double From) const;

	FCarShape Shape;                                                    // set before BeginPlay of this class
	sim::Car Car;
	sim::Meter Meter;
	FDualSensePad Pad;
	sim::Pad PadNow;
	bool bNoPad = false;                                                       // leave a connected controller alone: the checks press the buttons themselves
	bool bPad = false, bPilot = false, bDrivenByKeys = true;
	uint32 Held = 0;

	int32 View = 1;
	double LookYaw = 0, LookPitch = 0, IdleLook = 0, ChaseYaw = 0;
	bool bSnap = true;
	FVector HeadShift = FVector::ZeroVector;

	double Wheels[4] = {}, Body = 0, BodyPitch = 0, BodyRoll = 0;        // ground heights and slope, metres and radians
	float DoorNow = 0, DoorWant = 0, Bump = 0;
	int32 Blinker = 0;                                                  // -1 right, 1 left
	bool bHazard = false, bBlinkOn = false, bLampsAuto = true, bLampsOn = false, bLampsShown = false, bFirstLamps = true;
	double BlinkClock = 0, BlinkTurned = 0, FadeClock = -1;
	int32 ShownFare = -1;
	int32 ShownFlag = -1;

	UPROPERTY() TObjectPtr<UBoxComponent> Hull;
	UPROPERTY() TObjectPtr<USceneComponent> Axles;                      // on the road, turns with the car
	UPROPERTY() TObjectPtr<USceneComponent> Chassis;                    // on the springs
	UPROPERTY() TObjectPtr<UCameraComponent> Eye;
	UPROPERTY() TObjectPtr<UTaxiSynth> Sound;
	UPROPERTY() TObjectPtr<USpotLightComponent> Beam[2];
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Wheel[4];
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Steering;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Digits[5];
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> DigitMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flags[4];
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TailLamp;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeadLamp;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Andon;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AmberLeft;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AmberRight;
	UPROPERTY() TObjectPtr<ACityDirector> City;
};
