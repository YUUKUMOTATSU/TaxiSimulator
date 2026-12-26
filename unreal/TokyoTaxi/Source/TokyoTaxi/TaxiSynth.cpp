#include "TaxiSynth.h"

UTaxiSynth::UTaxiSynth(const FObjectInitializer& Initializer) : Super(Initializer)
{
	NumChannels = 1;
	bAllowSpatialization = false;
}

bool UTaxiSynth::Init(int32& SampleRate)
{
	NumChannels = 1;
	S.Rate = SampleRate;
	return true;
}

int32 UTaxiSynth::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	S.Speed = Speed; S.Pull = Pull; S.Rain = Rain; S.Wet = Wet; S.Inside = Inside; S.Slip = Slip; S.Bell = Bell;
	S.Thud = FMath::Max(S.Thud, (double)Thud.exchange(0));
	S.Blink = bBlink; S.Horn = bHorn; S.Rpm = Rpm;
	const int32 B = Beeps;
	if (B != Done) { Done = B; S.Beep = 0.12; }
	const int32 K = Knocks;
	S.Knocks += K - Knocked;
	Knocked = K;
	for (int32 I = 0; I < NumSamples; ++I) OutAudio[I] = (float)S.Next();
	return NumSamples;
}
