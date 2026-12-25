#pragma once
#include "CoreMinimal.h"
#include "Sim/Controls.h"
#include "Sim/Gauges.h"
#include "TaxiPawn.h"
#include "ExamPawn.generated.h"

class AExamYard;

/** The same car driven the way the driving school wants it: selector and handbrake by hand, creeping against the brake, every wheel watched. */
UCLASS()
class AExamPawn : public ATaxiPawn
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;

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
	void SetHandBrake(bool bOn) { bHand = bOn; }
	void SetTopView(bool bOn) { bTop = bOn; bSnap = true; }

	/** Drives instead of the player while it is set (AExamCheck). */
	TFunction<void(sim::CarInput&)> Script;

protected:
	virtual uint32 Read(sim::CarInput& In, float Dt) override;
	virtual void Press(uint32 Edge) override;
	virtual void Drive(const sim::CarInput& In, float Dt) override;
	virtual double GroundZ(double X, double Y, double From) const override;
	virtual void Camera(float Dt) override;

private:
	enum EExamAct : uint32 { ExUp = 1u << 16, ExDown = 1u << 17, ExP = 1u << 18, ExR = 1u << 19, ExN = 1u << 20, ExD = 1u << 21, ExHand = 1u << 22, ExNext = 1u << 23, ExBack = 1u << 24 };
	void Note(const FString& Text, int32 Level = 0);

	sim::Gauges Gauges;
	sim::SteeringWheel Hands;
	sim::CarInput Pedals;                                                    // what the car got this frame, for the display
	TArray<FNote> Notes;
	bool bHand = true, bTop = false, bBothFeet = false;
	int32 Spot = 0;
	UPROPERTY() TObjectPtr<AExamYard> Yard;
};
