#pragma once
#include "CoreMinimal.h"
#include "ExamDesk.h"
#include "Sim/Controls.h"
#include "Sim/Dash.h"
#include "Sim/Gauges.h"
#include "Sim/Pupil.h"
#include "TaxiPawn.h"
#include "ExamPawn.generated.h"

class AExamYard;
class USchoolCar;

/** The driving school's car, driven the way the school wants it: selector and handbrake by hand, creeping against the brake, every wheel watched. */
UCLASS()
class AExamPawn : public ATaxiPawn
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	struct FNote { FString Text; int32 Level = 0; double At = 0; };          // 0 plain, 1 touched, 2 went up
	const sim::Gauges& GetGauges() const { return Gauges; }
	const TArray<FNote>& GetNotes() const { return Notes; }
	const AExamYard* GetYard() const { return Yard; }
	bool IsHandBrakeOn() const { return bHand; }
	bool IsTopView() const { return bTop; }
	double GetThrottle() const { return Pedals.Throttle; }
	double GetBrake() const { return Pedals.Brake; }
	int32 GetSpot() const { return Spot; }
	static const TCHAR* WheelName(int32 I);

	void GoTo(int32 Index);
	void NameSpot(int32 Index) { Spot = Index; }                              // only the caption
	/** Parked: P, handbrake on, nothing remembered. */
	void Park(double X, double Y, double Yaw);
	void SelectGear(sim::Gear G);
	void IgnorePad() { bNoPad = true; }
	void SetHandBrake(bool bOn);
	void SetBlinker(int32 Side);                                              // 1 left, -1 right, 0 off
	void SetHazard(bool bOn) { bHazard = bOn; }
	void SetBelt(bool bOn);
	void SetWindow(bool bDown);
	void SetDoor(bool bOpen);
	void PushStart();                                                         // the start button
	void Look(double Yaw, double Pitch) { LookYaw = Yaw; LookPitch = Pitch; } // degrees, right and up positive
	const sim::Dash& GetDash() const { return Dash; }
	const FExamDesk& GetDesk() const { return Desk; }
	FExamDesk& GetDesk() { return Desk; }
	const sim::Neck& GetNeck() const { return Neck; }
	bool IsSheetShown() const { return bSheet; }
	void ShowSheet(bool bOn) { bSheet = bOn; }
	/** A mock test from the start with the engine off, or practice again. */
	void SetTest(bool bOn);
	/** As a lesson of the checks begins: parked there, engine and belt as it says. */
	void Ready(const sim::Lesson& L, double X, double Y, double Yaw);
	/** A lever, switch or door touched by the learner of the checks. Unlike a player's hand it can do what the car's locks forbid. */
	void Touch(const sim::Act& A);
	const USchoolCar* GetSchoolCar() const { return School; }
	bool IsHazardOn() const { return bHazard; }
	/** Where a point of the course (Unreal, cm) is in one of the mirrors, for the check. */
	bool InMirror(int32 Mirror, const FVector& Point, FVector2D& At) const;
	void SetTopView(bool bOn) { bTop = bOn; bSnap = true; }
	/** Looks from a place of the course to another (metres), or with an angle of 0 through the player's eyes again; for the check. */
	void SetFreeView(const FVector& From, const FVector& To, float Angle) { FreeFrom = From; FreeTo = To; FreeAngle = Angle; bSnap = true; }
	/** What the body ran into since the car was parked. */
	const TArray<FString>& GetStruck() const { return Hits; }

	/** Drives instead of the player while it is set (AExamCheck). */
	TFunction<void(sim::CarInput&)> Script;

protected:
	virtual void BuildCar() override;
	virtual void Lamps(float Dt) override;
	virtual uint32 Read(sim::CarInput& In, float Dt) override;
	virtual void Press(uint32 Edge) override;
	virtual void Drive(const sim::CarInput& In, float Dt) override;
	virtual void Struck(const UPrimitiveComponent* What, double Lost) override;
	virtual double GroundZ(double X, double Y, double From) const override;
	virtual void Camera(float Dt) override;

private:
	enum EExamAct : uint32 { ExUp = 1u << 16, ExDown = 1u << 17, ExP = 1u << 18, ExR = 1u << 19, ExN = 1u << 20, ExD = 1u << 21, ExHand = 1u << 22, ExNext = 1u << 23, ExBack = 1u << 24, ExStart = 1u << 25, ExBelt = 1u << 26, ExHazard = 1u << 27,
		ExWindow = 1u << 28, ExDoor = 1u << 29, ExSheet = 1u << 30, ExTest = 1u << 31 };
	void Note(const FString& Text, int32 Level = 0);
	void Shift(sim::Gear G);                                                  // by the driver's hand: out of P only with the foot on the brake

	void Judge(const sim::CarInput& In, float Dt);
	void Turn(double X, double Y, sim::See Key, double MouseX, double MouseY, float Dt);      // the head

	FExamDesk Desk;
	sim::Neck Neck;
	double FreeYaw = 0, FreePitch = 0;                                       // where the mouse has left it
	int32 Judged = 0;                                                        // which build of the course the desk knows
	std::vector<sim::Knock> Knocks;                                          // of this frame
	double MenuHeld = 0, Traction = 0;
	bool bSheet = false, bSticky = false, bAlarm = false;                    // bSticky: the turn signal lever does not spring back; bAlarm: the level crossing rings
	sim::Dash Dash;
	sim::Gauges Gauges;
	sim::SteeringWheel Hands;
	sim::CarInput Pedals;                                                    // what the car got this frame, for the display
	TArray<FNote> Notes;
	TArray<FString> Hits;
	double LastHit = -9;
	FVector FreeFrom = FVector::ZeroVector, FreeTo = FVector::ZeroVector;
	float FreeAngle = 0;
	bool bHand = true, bTop = false, bBothFeet = false;
	int32 Spot = 0;
	double Driven = 0;                                                       // metres since the start; the help goes away by itself
	UPROPERTY() TObjectPtr<AExamYard> Yard;
	UPROPERTY() TObjectPtr<USchoolCar> School;
};
