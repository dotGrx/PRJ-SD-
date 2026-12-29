// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2SoundData.h"
#include "SD2/Core/SD2Codes.h"
#include "SD2/Data/SD2GameData.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const USD2SoundBank& USD2SoundBank::Get()
{
	const USD2SoundBank* Bank = USD2GameData::GetSounds();
	return Bank ? *Bank : *GetDefault<USD2SoundBank>();
}

FSD2SoundCue USD2SoundBank::OfMotion(int32 Number, int32 Location) const
{
	const int32* Instead = Location == SD2Location::Ring ? nullptr : (Location == SD2Location::CellRoof ? OnTheCell : OnTheFloor).Find(Number);
	const int32 Heard = Instead ? *Instead : Number;
	const FSD2SoundEntry* E = FindMatchSound(Heard);
	return FSD2SoundCue(Heard, E && E->bCrowd ? MotionCrowdVolume : MotionVolume);
}

#if WITH_EDITOR
EDataValidationResult USD2SoundBank::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Fail = [&](const FString& Text)
	{
		Context.AddError(FText::FromString(Text));
		bOk = false;
	};
	TSet<int32> Numbers;
	for (const FSD2SoundEntry& E : Match)
	{
		bool bTwice = false;
		Numbers.Add(E.Number, &bTwice);
		if (bTwice || E.Sound.IsNull())
		{
			Fail(FString::Printf(TEXT("the sound %d %s"), E.Number, bTwice ? TEXT("is there twice") : TEXT("is empty")));
		}
	}
	auto Known = [&](const TCHAR* What, int32 Number)
	{
		if (!Numbers.Contains(Number))
		{
			Fail(FString::Printf(TEXT("%s: there is no sound %d"), What, Number));
		}
	};
	Known(TEXT("Bell"), Bell.Sound);
	Known(TEXT("PinSlap"), PinSlap.Sound);
	Known(TEXT("RopeBreak"), RopeBreak.Sound);
	Known(TEXT("KickOut"), KickOut.Sound);
	Known(TEXT("ShovedOff"), ShovedOff.Sound);
	for (const FSD2SoundCue& Count : Counts)
	{
		Known(TEXT("Counts"), Count.Sound);
	}
	for (const TMap<int32, int32>* Instead : { &OnTheFloor, &OnTheCell })
	{
		for (const TPair<int32, int32>& One : *Instead)
		{
			Known(TEXT("Motions"), One.Key);
			Known(TEXT("Motions"), One.Value);
		}
	}
	if (Counts.Num() < 10)
	{
		Fail(TEXT("the referee counts to ten"));
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
