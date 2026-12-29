// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2MotionData.h"
#include "SD2/Motion/SD2MotionPlayer.h"

bool USD2MotionPack::SetBytes(TArray<uint8>&& InBytes, const FString& InSource)
{
	FSD2MotionPack Pack;
	if (!Pack.Parse(TArray<uint8>(InBytes)))
	{
		return false;
	}
	TSet<uint32> Motions;
	for (const TPair<uint32, TPair<int32, int32>>& E : Pack.Entries)
	{
		Motions.Add(E.Key >> 16);
	}
	Bytes = MoveTemp(InBytes);
	Source = InSource;
	NumMotions = Motions.Num();
	NumTracks = Pack.Entries.Num();
	Touch();
	return true;
}
