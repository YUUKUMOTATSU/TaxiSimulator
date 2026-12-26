#pragma once
// A small JSON reader, so that the game and the tests read the files under Content/Exam in the same way. No engine types.
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace sim
{
struct Json
{
	enum class Kind { Null, Bool, Number, Text, List, Object };
	Kind Is = Kind::Null;
	double N = 0;                               // also 1 for true
	std::string S;
	std::vector<Json> A;
	std::vector<std::pair<std::string, Json>> O;

	const Json& operator[](const char* Key) const { for (const auto& P : O) if (P.first == Key) return P.second; return Nothing(); }      // what is missing is null
	const Json& At(size_t I) const { return I < A.size() ? A[I] : Nothing(); }
	bool Has(const char* Key) const { return (*this)[Key].Is != Kind::Null; }
	double Num(double Or = 0) const { return Is == Kind::Number || Is == Kind::Bool ? N : Or; }
	const std::string& Text(const std::string& Or = "") const { return Is == Kind::Text ? S : (Or.empty() ? Nothing().S : Or); }

	// False when the text is not JSON; Error then says where.
	static bool Parse(const std::string& Text, Json& Out, std::string& Error)
	{
		Reader R{Text};
		if (Text.compare(0, 3, "\xEF\xBB\xBF") == 0) R.P = 3;
		if (R.Value(Out, 0) && (R.Blank(), R.P == Text.size())) return true;
		size_t Line = 1;
		for (size_t I = 0; I < R.P && I < Text.size(); ++I) Line += Text[I] == '\n';
		Error = "line " + std::to_string(Line) + ": " + (R.Why.empty() ? "unexpected text" : R.Why);
		return false;
	}

private:
	static const Json& Nothing() { static const Json Null; return Null; }
	struct Reader
	{
		const std::string& T;
		size_t P = 0;
		std::string Why = {};
		void Blank() { while (P < T.size() && (T[P] == ' ' || T[P] == '\t' || T[P] == '\n' || T[P] == '\r')) ++P; }
		bool Fail(const char* W) { if (Why.empty()) Why = W; return false; }
		bool Take(char C) { Blank(); if (P >= T.size() || T[P] != C) return false; ++P; return true; }
		bool Word(const char* W) { const std::string Q = W; if (T.compare(P, Q.size(), Q)) return Fail("unknown word"); P += Q.size(); return true; }
		static void Utf8(std::string& S, unsigned C)
		{
			if (C < 0x80) S += (char)C;
			else if (C < 0x800) { S += (char)(0xC0 | C >> 6); S += (char)(0x80 | (C & 63)); }
			else { S += (char)(0xE0 | C >> 12); S += (char)(0x80 | (C >> 6 & 63)); S += (char)(0x80 | (C & 63)); }
		}
		bool String(std::string& S)
		{
			if (!Take('"')) return Fail("a name or text in quotes is missing");
			while (P < T.size() && T[P] != '"')
			{
				if (T[P] != '\\') { S += T[P++]; continue; }
				if (++P >= T.size()) break;
				const char C = T[P++];
				if (C == 'u') { if (P + 4 > T.size()) break; Utf8(S, (unsigned)std::strtoul(T.substr(P, 4).c_str(), nullptr, 16)); P += 4; }
				else S += C == 'n' ? '\n' : C == 't' ? '\t' : C == 'r' ? '\r' : C == 'b' ? '\b' : C == 'f' ? '\f' : C;
			}
			return P < T.size() ? (++P, true) : Fail("a text does not end");
		}
		bool Value(Json& V, int Deep)
		{
			Blank();
			if (P >= T.size()) return Fail("the file ends too early");
			if (Deep > 60) return Fail("nested too deeply");
			const char C = T[P];
			if (C == '{')
			{
				V.Is = Kind::Object; ++P;
				if (Take('}')) return true;
				do
				{
					V.O.emplace_back();
					if (!String(V.O.back().first)) return false;
					if (!Take(':')) return Fail("a colon is missing");
					if (!Value(V.O.back().second, Deep + 1)) return false;
				} while (Take(','));
				return Take('}') || Fail("a comma or } is missing");
			}
			if (C == '[')
			{
				V.Is = Kind::List; ++P;
				if (Take(']')) return true;
				do { V.A.emplace_back(); if (!Value(V.A.back(), Deep + 1)) return false; } while (Take(','));
				return Take(']') || Fail("a comma or ] is missing");
			}
			if (C == '"') { V.Is = Kind::Text; return String(V.S); }
			if (C == 't') { V.Is = Kind::Bool; V.N = 1; return Word("true"); }
			if (C == 'f') { V.Is = Kind::Bool; return Word("false"); }
			if (C == 'n') return Word("null");
			const size_t From = P;
			while (P < T.size() && ((T[P] >= '0' && T[P] <= '9') || T[P] == '-' || T[P] == '+' || T[P] == '.' || T[P] == 'e' || T[P] == 'E')) ++P;
			if (From == P) return Fail("a value is missing");
			V.Is = Kind::Number; V.N = std::strtod(T.substr(From, P - From).c_str(), nullptr);
			return true;
		}
	};
};
}
