#pragma once
#include <atomic>
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Containers/Queue.h"
#include "Sim/Wave.h"
#include "ExamVoice.generated.h"

/** The examiner's voice: Content/Exam/Voice/<key>.wav for every sentence of words.csv, made by unreal/voice.ps1. Without these files he is silent, and only the subtitles are left. */
UCLASS()
class UExamVoice : public USynthComponent
{
	GENERATED_BODY()
public:
	UExamVoice(const FObjectInitializer& Initializer);
	/** Reads the files that are there; returns how many. */
	int32 Load(const TArray<FString>& Keys);
	/** Speaks after what is being said; returns for how long, 0 when there is no file. */
	double Speak(const FString& Key);
	void Hush() { ++Stops; }
	static FString Folder();
	bool Has(const FString& Key) const { return Files.Contains(Key); }
	double Seconds(const FString& Key) const { const auto* W = Files.Find(Key); return W ? (*W)->Seconds() : 0; }

	std::atomic<bool> bHeld{false};                                          // the game is paused
	std::atomic<float> Loud{1};
	std::atomic<int32> Spoken{0};                                            // samples that were heard, for the check

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	struct FNext { std::shared_ptr<const sim::Wave> Wave; int32 Stop = 0; };
	TMap<FString, std::shared_ptr<const sim::Wave>> Files;
	TQueue<FNext, EQueueMode::Spsc> Coming;
	std::atomic<int32> Stops{0};
	int32 Stopped = 0;                                                       // these two belong to the audio thread
	sim::Speaker Speaker;
};
