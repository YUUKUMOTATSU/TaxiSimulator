#pragma once
#include "CoreMinimal.h"
#include "Sim/Gauges.h"
#include "Sim/Sheet.h"

/** Colours and small words of the driving school's screens. */
namespace ExamInk
{
inline const FLinearColor White(0.95f, 0.96f, 0.98f), Dim(0.62f, 0.66f, 0.72f), Red(1.f, 0.10f, 0.05f), Amber(1.f, 0.62f, 0.05f), Green(0.2f, 0.95f, 0.45f), Blue(0.35f, 0.68f, 1.f), Back(0.01f, 0.012f, 0.018f, 0.72f), Chosen(0.10f, 0.28f, 0.85f, 0.85f), Paper(0.012f, 0.015f, 0.022f, 0.93f);
using ERule = sim::Rule::Kind;
/** Points in red, what is only counted so far in amber, advice in blue. */
inline const FLinearColor& Tone(const sim::Sheet& S, size_t I) { const ERule K = S.List[I].R->Is; return K == ERule::Hint ? Blue : S.Held(I) ? Amber : Red; }
inline const FLinearColor& Tone(sim::Contact C) { return C == sim::Contact::Up ? Red : C == sim::Contact::Touch ? Amber : Green; }
inline FString Clock(double T) { return FString::Printf(TEXT("%d:%02d"), (int32)T / 60, (int32)T % 60); }
/** How wide a text is, in letters of full width. */
inline double Letters(const FString& Text) { double N = 0; for (const TCHAR C : Text) N += C < 0x2000 ? 0.56 : 1.0; return N; }
constexpr double Em = 1.36;                                                   // width of a full letter for each unit of size
}
