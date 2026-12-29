// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2CrowdData.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult USD2CrowdData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&](bool bHas, const TCHAR* Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	Need(Poses.Num() > 0 && Groups.Num() > 0, TEXT("The crowd stands still (Poses, Groups)."));
	Need(Moods.Num() > 0, TEXT("The crowd has no mood (Moods)."));
	Need(Waves.Num() == 4, TEXT("The noise needs its four waves (Waves)."));
	Need(Noises.Num() > 0, TEXT("Nothing is heard of the crowd (Noises)."));
	Need(!Noises.ContainsByPredicate([](const FSD2CrowdNoise& N) { return N.Sound <= 0; }), TEXT("One of the noises has no sound (Noises)."));
	Need(Swell.Sound > 0 && Shout.Sound > 0, TEXT("The swell or the shout has no sound (Swell, Shout)."));
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
