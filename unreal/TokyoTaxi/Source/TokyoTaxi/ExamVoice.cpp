#include "ExamVoice.h"
#include "GinzaUnits.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

UExamVoice::UExamVoice(const FObjectInitializer& Initializer) : Super(Initializer)
{
	NumChannels = 1;
	bAllowSpatialization = false;
}

FString UExamVoice::Folder() { return FPaths::ProjectContentDir() / TEXT("Exam/Voice"); }

int32 UExamVoice::Load(const TArray<FString>& Keys)
{
	Files.Reset();
	for (const FString& K : Keys)
	{
		const FString Path = Folder() / (K + TEXT(".wav"));
		TArray<uint8> Bytes;
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path)) continue;
		auto W = std::make_shared<sim::Wave>();
		std::string Error;
		if (W->Read(Bytes.GetData(), (size_t)Bytes.Num(), Error)) Files.Add(K, W);
		else UE_LOG(LogGinza, Error, TEXT("exam: %s: %s"), *Path, UTF8_TO_TCHAR(Error.c_str()));
	}
	if (Files.Num() == Keys.Num()) { UE_LOG(LogGinza, Display, TEXT("exam: the examiner has a voice, %d sentences"), Files.Num()); }
	else UE_LOG(LogGinza, Display, TEXT("exam: %d of %d sentences have a voice; unreal/voice.ps1 makes them"), Files.Num(), Keys.Num());
	return Files.Num();
}

double UExamVoice::Speak(const FString& Key)
{
	const auto* W = Files.Find(Key);
	if (!W) return 0;
	Coming.Enqueue({*W, Stops});
	return (*W)->Seconds();
}

bool UExamVoice::Init(int32& SampleRate)
{
	NumChannels = 1;
	Speaker.Rate = SampleRate;
	return true;
}

int32 UExamVoice::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	const int32 Now = Stops;
	if (Now != Stopped) { Stopped = Now; Speaker.Stop(); }
	for (FNext N; Coming.Dequeue(N);) if (N.Stop == Now) Speaker.Add(N.Wave);
	const float V = Loud;
	const bool bQuiet = bHeld;
	int32 Heard = 0;
	for (int32 I = 0; I < NumSamples; ++I) { const float S = bQuiet ? 0.f : Speaker.Next(); Heard += S != 0; OutAudio[I] = S * V; }
	Spoken += Heard;
	return NumSamples;
}
