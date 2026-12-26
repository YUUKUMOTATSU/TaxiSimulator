#pragma once
#include <atomic>
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Sim/Synth.h"
#include "TaxiSynth.generated.h"

/** Engine, tyres, rain, indicator, horn and meter tone, generated on the audio thread. */
UCLASS()
class UTaxiSynth : public USynthComponent
{
	GENERATED_BODY()
public:
	UTaxiSynth(const FObjectInitializer& Initializer);

	// written by the game thread, read by the audio thread
	std::atomic<float> Speed{0}, Pull{0}, Rain{0}, Wet{0}, Inside{1}, Slip{0}, Bell{0}, Thud{0};      // Thud is taken away by the audio thread
	std::atomic<bool> bBlink{false}, bHorn{false};
	std::atomic<float> Rpm{-1};                                         // below 0: the hybrid of the taxi
	std::atomic<int32> Beeps{0}, Knocks{0};                             // counted up; Knocks: clicks of levers

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	sim::Synth S;
	int32 Done = 0, Knocked = 0;
};
