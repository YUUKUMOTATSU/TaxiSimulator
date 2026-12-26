#pragma once
// Recorded speech: reads a .wav file, and plays one after the other at the rate of the sound card.
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace sim
{
struct Wave
{
	std::vector<float> Data;
	double Rate = 0;

	double Seconds() const { return Rate > 0 ? (double)Data.size() / Rate : 0; }

	// 16 bit PCM, one channel or two. Quiet: what is silent at both ends goes, but for this many seconds.
	bool Read(const uint8_t* P, size_t N, std::string& Error, double Quiet = 0.08)
	{
		Data.clear(); Rate = 0;
		const auto U32 = [&](size_t I) { return (uint32_t)P[I] | (uint32_t)P[I + 1] << 8 | (uint32_t)P[I + 2] << 16 | (uint32_t)P[I + 3] << 24; };
		if (N < 12 || std::memcmp(P, "RIFF", 4) || std::memcmp(P + 8, "WAVE", 4)) { Error = "no wave file"; return false; }
		int Kind = 0, Channels = 0, Bits = 0;
		for (size_t I = 12; I + 8 <= N;)
		{
			const size_t Size = U32(I + 4), At = I + 8, End = Size > N - At ? N : At + Size;      // a file that was streamed does not know its size
			if (!std::memcmp(P + I, "fmt ", 4) && End - At >= 16) { Kind = P[At] | P[At + 1] << 8; Channels = P[At + 2] | P[At + 3] << 8; Rate = U32(At + 4); Bits = P[At + 14] | P[At + 15] << 8; }
			if (!std::memcmp(P + I, "data", 4))
			{
				if ((Kind != 1 && Kind != 0xFFFE) || Bits != 16 || Channels < 1 || Channels > 2 || Rate < 8000) { Error = "not 16 bit PCM"; return false; }
				for (size_t K = At; K + 2 * (size_t)Channels <= End; K += 2 * (size_t)Channels)
				{
					float V = 0;
					for (int C = 0; C < Channels; ++C) V += (float)(int16_t)(P[K + 2 * (size_t)C] | P[K + 2 * (size_t)C + 1] << 8) / 32768.f / (float)Channels;
					Data.push_back(V);
				}
				break;
			}
			I = End + (Size & 1);
		}
		size_t A = 0, B = Data.size();
		const auto Loud = [this](size_t I) { return Data[I] > 0.01f || Data[I] < -0.01f; };
		while (A < B && !Loud(A)) ++A;
		while (B > A && !Loud(B - 1)) --B;
		if (A == B) { Error = "nothing to hear"; Data.clear(); return false; }
		const size_t Rim = (size_t)(Quiet * Rate);
		A = A > Rim ? A - Rim : 0; B = B + Rim < Data.size() ? B + Rim : Data.size();
		Data = std::vector<float>(Data.begin() + (std::ptrdiff_t)A, Data.begin() + (std::ptrdiff_t)B);
		return true;
	}
};

struct Speaker                                  // belongs to the audio thread
{
	double Rate = 48000, Gap = 0.25;            // seconds between two sentences
	std::deque<std::shared_ptr<const Wave>> Queue;
	double At = 0;                              // in the one that is spoken, in its own samples; below 0: the gap before it

	void Add(std::shared_ptr<const Wave> W) { if (Queue.empty()) At = 0; Queue.push_back(std::move(W)); }
	void Stop() { Queue.clear(); At = 0; }
	float Next()
	{
		if (Queue.empty()) return 0;
		const Wave& W = *Queue.front();
		float V = 0;
		if (At >= 0)
		{
			const size_t I = (size_t)At;
			const float F = (float)(At - (double)I);
			if (I + 1 < W.Data.size()) V = W.Data[I] * (1 - F) + W.Data[I + 1] * F;
		}
		At += W.Rate / Rate;
		if (At + 1 >= (double)W.Data.size()) { Queue.pop_front(); At = Queue.empty() ? 0 : -Gap * Queue.front()->Rate; }
		return V;
	}
};
}
