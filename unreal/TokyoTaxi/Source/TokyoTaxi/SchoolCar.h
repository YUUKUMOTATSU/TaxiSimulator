#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Sim/Dash.h"
#include "TaxiPawn.h"
#include "SchoolCar.generated.h"

class FJsonObject;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/** What the driver has done, for everything in the cabin that moves or lights up. */
struct FCabin
{
	double Wheel = 0;                                                         // steering wheel, radians, left positive
	double Throttle = 0, Brake = 0, Helper = 0;                               // pedals 0..1; Helper: the instructor's brake
	int32 Stalk = 0;                                                          // turn signal lever: 1 left, -1 right
	bool bFlashLeft = false, bFlashRight = false, bHazard = false, bHand = true, bLamps = false, bWipe = false;
	sim::Gear Gear = sim::Gear::P;
	double Door = 0;                                                          // metres the driver's door stands open at its edge
	bool bWindow = false;                                                     // their window is down
	double Tilt = 0;                                                          // of the steering wheel, -1 low .. 1 high
	double Askew[3] = {};                                                     // degrees the mirrors are out of place: room, left, right
};

/** The driving school's car: body and cabin with wheel, levers, pedals, instruments, warning lamps, the instructor's panel and three mirrors that show what is behind.
	Sizes and driving numbers: Content/Exam/school_car.json. Meshes and the place of every moving part: tools/school, Content/Data/school.json. */
UCLASS()
class USchoolCar : public UActorComponent
{
	GENERATED_BODY()
public:
	/** Reads both files. False, with a line in the log, when one is missing: then build.ps1 -Area exam has to run. */
	bool Load(FCarShape& Shape, sim::CarSpec& Spec);
	double TyreWidth = 0.175, Idle = 750;                                     // metres; engine speed
	double Nose = 0.84, Long = 4.40, Wide = 1.695;                            // front axle to bumper, length, width
	void Build(USceneComponent* Chassis);
	/** Moves levers and needles, switches lamps and figures. */
	void Show(const FCabin& Cabin, const sim::Dash& Dash, const sim::Car& Car, float Dt);
	/** How light it is outside: the soft light in the cabin (1 = a clear day) and the exposure of the mirrors' pictures (EV100). */
	void SetDaylight(double Share, double Ev);
	double WiperAngle() const { return WiperNow; }
	/** Takes the next picture for a mirror. Eye: where the driver's eye is, in the car; Forward: where it looks, in the car. */
	void Mirrors(const FVector& Eye, const FVector& Forward);

	UStaticMeshComponent* GetShell() const { return Shell; }
	UStaticMeshComponent* GetGlass() const { return Glass; }
	/** For the self check: how far the lever is up 0..1, degrees of the selector, whether a lamp is lit. */
	double HandAngle() const { return HandNow; }
	double SelectorAngle() const { return SelectorNow; }
	double StalkAngle() const { return StalkNow; }
	double DoorAngle() const { return DoorNow; }
	double PaneDown() const { return PaneNow; }
	UStaticMeshComponent* GetDoor() const { return Door; }
	UStaticMeshComponent* GetDoorGlass() const { return Pane; }
	bool IsLit(FName Lamp) const { const bool* B = Lit.Find(Lamp); return B && *B; }
	int32 ShownSpeed() const { return SpeedShown; }
	int32 MirrorPictures() const { return Pictures; }
	/** Mean colour of a part of a mirror's picture (0 room, 1 left, 2 right), 0..1 from its left and upper edge; slow, only for the check. */
	FLinearColor MirrorColor(int32 Mirror, const FVector2D& From, const FVector2D& To) const;
	/** Where a point of the car's frame (cm) is in a mirror's picture, 0..1 as the driver sees it. False when it is not in it. */
	bool InMirror(int32 Mirror, const FVector& Eye, const FVector& Point, FVector2D& At) const;

private:
	struct FPart { FVector Axis = FVector::ForwardVector; double Move = 0; };
	struct FNeedle { FVector Axis; double Zero = 0, Per = 1, Top = 1; };
	struct FMirror
	{
		FVector At, Normal, Up; double Wide = 1, High = 1, Bend = 0; int32 Age = 1000;
		FVector Spot, Facing;                                                 // At and Normal as the driver should have them
		FVector From(const FVector& Eye) const;                               // where the picture is taken from
	};

	UStaticMeshComponent* Part(const TCHAR* Name, const TCHAR* Key = nullptr);
	void Turn(const TCHAR* Name, double Degrees);
	void Light(FName Lamp, bool bOn, float Level = 1);
	static FVector Spot(const TArray<TSharedPtr<FJsonValue>>& A);

	TSharedPtr<FJsonObject> Data;
	TMap<FString, FPart> Moving;
	FNeedle Needles[3];
	FMirror Glasses[3];
	double Selector[4] = {};
	double HandNow = 1, SelectorNow = 0, StalkNow = 0, ThrottleNow = 0, BrakeNow = 0, HelperNow = 0, DoorNow = 0, PaneNow = 0, Reach = 1.1, WiperNow = 0, WiperClock = 0, WiperLever = 0;
	double Shown[3] = {0, 0, 0}, ShownDoor = 0;                               // how the mirrors stand
	void Wipe();                                                              // tells the windscreen where it is clean
	void Aim(const FCabin& Cabin);                                            // mirrors by hand, and the right one with its door
	FVector Hinge = FVector::ZeroVector, Column = FVector::ZeroVector;
	int32 SpeedShown = -1, TripShown = -1, GearShown = -1, Pictures = 0;
	TMap<FName, bool> Lit;

	UPROPERTY() TObjectPtr<USceneComponent> Base;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Soft;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Screen;                   // the windscreen's glass
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Door;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pane;                         // of the driver's door
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Faces[3];                     // the mirrors' glass
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BeltOn;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BeltOff;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> GearLetter;
	UPROPERTY() TMap<FString, TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Lamps;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hands[3];                     // speed, engine, fuel
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SpeedDigits;          // from the right
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> TripDigits;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Segments;                      // figures of the instructor's speedometer
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Inks;                          // figures of the display in the instruments
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Letters;                       // P R N D
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Views[3];
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Targets[3];
};
