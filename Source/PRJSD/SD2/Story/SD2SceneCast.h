// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2StoryData.h"

class FSD2SeasonRules;
class USD2SeasonData;
class USD2WrestlerData;
struct FSD2StagingRow;

/** Everything that a scene is made of: what the season says about it, and what chance has decided. */
struct PRJSD_API FSD2SceneCast
{
	static constexpr int32 NumPeople = 4;
	static constexpr int32 NumParts = 6;

	const FSD2StagingRow* Staging = nullptr;
	/** nobody: null */
	const USD2WrestlerData* People[NumPeople] = {};
	/** the finished text of each part (names marked, SD2SceneText), and what is heard with it (USD2StoryData::Sounds) */
	FString Lines[NumParts];
	FName Says[NumParts];
	/** its stage is a ring: the men stand on the mat */
	bool bInTheRing = false;
	TSoftObjectPtr<USoundBase> SongOfTheShow;
	bool bSecondCamera = false;
	/** the far camera is missing in a part: the second one takes over, not the first */
	bool bSecondInsteadOfFar = false;
	ESD2SceneWipe Opening = ESD2SceneWipe::FromTheCorner;

	/** what is heard: the sound itself, the theme of one of the people or the show's song */
	TSoftObjectPtr<USoundBase> WaveOf(const FSD2SceneSound& Sound) const;

	/** the scene that the season wants to show now (FSD2SeasonRules::Scene). Its stage is still to be settled (bInTheRing). false: there is none */
	bool TakeFrom(FSD2SeasonRules& Rules);

	/** 800ca740: a line of the season's texts (USD2SeasonData::Texts) with everything put in that is in {}. WhoIs: the name that one of
	 *  USD2SeasonData::Words stands for, Show: the show Ahead shows from now */
	static FString Finish(const USD2SeasonData& Data, FName Line, TConstArrayView<const USD2WrestlerData*> InPeople,
		TFunctionRef<const USD2WrestlerData*(FName Word)> WhoIs, TFunctionRef<FString(int32 Ahead)> Show);

	/** how a scene calls somebody; a blank: nobody knows him. Name marked */
	static FString NameOf(const USD2WrestlerData* Who);
};
