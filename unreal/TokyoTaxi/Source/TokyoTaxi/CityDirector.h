#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Meter.h"
#include "Sim/Traffic.h"
#include "CityDirector.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
class UMaterialParameterCollection;
class ADirectionalLight;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyLight;
class FJsonObject;

UENUM()
enum class EGinzaTime : uint8 { Day, Dusk, Night };

/** Runs everything in the street that is not the player: signals, traffic, time of day, rain, street lighting. */
UCLASS()
class ACityDirector : public AActor
{
	GENERATED_BODY()
public:
	ACityDirector();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	static ACityDirector* Get(const UWorld* World);

	void SetTime(EGinzaTime T);
	void NextTime() { SetTime((EGinzaTime)(((int32)Time + 1) % 3)); }
	void ToggleRain() { bRain = !bRain; Look(); }
	void SetRain(bool bOn) { bRain = bOn; Look(); }
	EGinzaTime GetTime() const { return Time; }
	double Hour() const;
	const FString& GetTitle() const { return Title; }
	bool IsRaining() const { return bRain; }
	bool Touring() const { return bTour; }
	bool LampsOn() const { return Time != EGinzaTime::Day || bRain; }
	float Wetness() const { return Wet; }
	float RainNow() const { return Rain; }

	/** Velocity (slice frame, m/s) of the traffic car that owns this collision box. */
	bool TrafficVelocity(const UPrimitiveComponent* Box, double& Vx, double& Vy) const;
	/** Start of the lane that leads back into the street when the car has reached the end of its lane. */
	bool TurnBack(double X, double Y, double Yaw, double& NewX, double& NewY, double& NewYaw) const;
	/** Nearest free place on a lane that fits the heading. */
	void Nearest(double X, double Y, double Yaw, double& NewX, double& NewY, double& NewYaw) const;

	sim::Tariff Tariff;                                     // what the taxi meter charges in this area
	sim::Signals Signals;
	sim::Traffic Traffic;
	std::vector<sim::Blocker> Blockers;                     // filled by the player's car

private:
	struct FHead { UMaterialInstanceDynamic* Lamp[3] = {}; std::string Phase; bool bPed = false; int32 Shown = -1; };
	struct FRig
	{
		UBoxComponent* Box = nullptr;
		USceneComponent* Chassis = nullptr;
		UStaticMeshComponent* Wheel[4] = {};
		UMaterialInstanceDynamic *Tail = nullptr, *Head = nullptr;
		USpotLightComponent* Beam = nullptr;
		double Tyre = 0.32;
		float TailNow = -1;
		bool bHidden = false;                                // the camera is inside this car
	};

	void Load();
	void AddHeads(const FJsonObject& Root);
	void AddTraffic(const FJsonObject& Root);
	void PlaceTraffic(double Dt);
	void ShowSignals();
	void Look();
	void Weather(float Dt);
	void Tour(float Dt);
	FRotator SunRotation(double Clock) const;

	TArray<FHead> Heads;
	TArray<FRig> Rigs;
	FString Area = TEXT("Ginza"), Title = TEXT("银座中央通");
	double North = 40.91, Latitude = 35.671224;
	TArray<double> Night;                                    // from level.json, where a street is darker than Ginza: EV100 limits, bias, haze factor
	EGinzaTime Time = EGinzaTime::Day;
	bool bRain = false;
	float Rain = 0, Wet = 0;

	// automatic picture tour (-GinzaTour)
	struct FSight { FString Name; FVector Eye, At; EGinzaTime Light; float Fov; };
	void Show(const FSight& S);
	TArray<FSight> Sights;                                   // fixed views at the end of the tour, from level.json
	UPROPERTY() TObjectPtr<class ACameraActor> TourCamera;
	bool bTour = false, bTourShot = false;
	int32 TourStep = -1, TourFrames = 0;
	double TourClock = 0;

	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Collection;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RainMesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RainMaterial;
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> Fog;
	UPROPERTY() TObjectPtr<APostProcessVolume> Grade;
	UPROPERTY() TObjectPtr<ASkyLight> Sky;
	UPROPERTY() TArray<TObjectPtr<AActor>> NightLights;
};
