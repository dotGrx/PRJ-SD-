// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2Rng.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

const uint8 FSD2Rng::Table[256] =
{
#include "SD2/Core/SD2RandTable.inl"
};

bool FSD2Rng::Begin()
{
	int32 First = 0;
	const bool bPinned = FParse::Value(FCommandLine::Get(), TEXT("SD2RandIndex="), First);
	Index = uint8(bPinned ? First : FMath::Rand());
	Lcg = bPinned ? 0 : (uint32)FMath::Rand() << 16 | (uint32)FMath::Rand();
	return bPinned;
}
