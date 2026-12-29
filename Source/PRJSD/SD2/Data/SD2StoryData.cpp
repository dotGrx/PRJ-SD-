// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2StoryData.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DataValidation.h"
#include "Sound/SoundBase.h"

const USD2StoryData* USD2StoryData::Get()
{
	return USD2GameData::GetStory();
}

TOptional<FLinearColor> FSD2SceneFade::At(int32 Clock) const
{
	if (Clock < Begins)
	{
		return {};
	}
	const float A = Takes > 0 ? FMath::Min(1.0f, float(Clock - Begins) / Takes) : 1.0f;
	return FMath::Lerp(From.ReinterpretAsLinear(), To.ReinterpretAsLinear(), A);
}

#if WITH_EDITOR
EDataValidationResult USD2StoryData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = HasAllAssets(Context);
	auto Need = [&](bool bHas, const FString& What)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(What));
			bOk = false;
		}
	};
	for (const TPair<FName, FSD2SceneSound>& S : Sounds)
	{
		const int32 Ways = (S.Value.Sound.IsNull() ? 0 : 1) + (S.Value.ThemeOf >= 0 ? 1 : 0) + (S.Value.bSongOfTheShow ? 1 : 0);
		Need(Ways == 1, FString::Printf(TEXT("%s: it is either a sound, somebody's theme or the song of the show (Sounds)."), *S.Key.ToString()));
	}
	for (const TPair<int32, FName>& V : Voices)
	{
		Need(Sounds.Contains(V.Value), FString::Printf(TEXT("Voice %d is %s, but there is no such sound (Voices)."), V.Key, *V.Value.ToString()));
	}
	for (const ESD2SceneWipe W : TEnumRange<ESD2SceneWipe>())
	{
		Need(Wipes.Contains(W), FString::Printf(TEXT("Nobody says what the wipe %s does (Wipes)."), *UEnum::GetDisplayValueAsText(W).ToString()));
	}
	Need(Openings.Num() > 0, TEXT("Nothing opens a scene (Openings)."));
	Need(Text.Font != nullptr && Question.PlayerFont != nullptr, TEXT("The text box needs its fonts (Text, Question)."));
	Need(Question.PlayerColours.Num() == 4, TEXT("Each of the four pads needs a colour (Question.PlayerColours)."));
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
