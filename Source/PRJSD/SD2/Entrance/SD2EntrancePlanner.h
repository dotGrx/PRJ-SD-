// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2EntrancePlanner.generated.h"

class USD2TitleData;
class USD2TitleLibrary;
class USD2WrestlerData;
struct FSD2PsxPrim;
struct FSD2Teams;

/** One place of the match, as far as the entrances care. */
struct FSD2EntrancePlace
{
	/** null: nobody is there, or nobody knows yet who it will be */
	const USD2WrestlerData* Wrestler = nullptr;
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;
	int32 Team = 0;
	/** the titles at stake that he holds (USD2TitleData::GetBit) */
	uint8 Titles = 0;
};

/** Somebody who comes out. */
USTRUCT()
struct PRJSD_API FSD2EntranceMember
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const USD2WrestlerData> Wrestler;

	/** his place in the match; none: a manager who only comes along */
	UPROPERTY()
	int32 Place = INDEX_NONE;

	UPROPERTY()
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;

	/** the track of the entrance's motions that is his */
	UPROPERTY()
	int32 Track = 0;

	/** a manager's own motion behind his man, all the way through; 0: he plays the entrance's */
	UPROPERTY()
	int32 OwnMotion = 0;
};

/** The lines of a name plate, from the top. */
struct FSD2EntrancePlate
{
	/** small letters, centred */
	FString Title;
	/** big letters */
	FString First;
	/** what stands before the second line, a little apart from a short name */
	FString SecondPrefix;
	FString Second;
	bool bSmallSecond = false;
	/** the lines are centred, but for this */
	FIntPoint Offset = FIntPoint::ZeroValue;

	/** what is seen of it Ticks after it began to unfold (SD2EntrancePlate.cpp) */
	void Draw(const FSD2NamePlateLook& Look, int32 Ticks, TArray<FSD2PsxPrim>& Out) const;
};

/** One entrance of the show: who comes out together, and how. */
USTRUCT()
struct PRJSD_API FSD2EntranceAct
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Team = 0;

	UPROPERTY()
	TArray<FSD2EntranceMember> Members;

	/** the motions, and whether everybody keeps his size */
	UPROPERTY()
	TObjectPtr<const USD2EntranceData> Entrance;

	UPROPERTY()
	int32 LightScript = 0;

	UPROPERTY()
	TObjectPtr<const USD2MovieData> Movie;

	/** the title that is at stake for them */
	UPROPERTY()
	TObjectPtr<const USD2TitleData> Title;

	/** the stable they come out as, if they do */
	UPROPERTY()
	FSD2Stable KnownAs;

	/** what they bring, the belt of the title among it: Member is one of Members, Track what moves it */
	UPROPERTY()
	TArray<FSD2EntrancePropData> Props;

	FSD2EntrancePlate GetPlate() const;
	/** "team 1: Kane + PaulBearer (manager), 3006 3007 3008, light 6001, movie 29" */
	FString Describe() const;
};

/**
 *  Decides who comes out with whom, in which order and with which entrance (EXE/0000 FUN_800B005C and FUN_800B04D8,
 *  RE/entrance_findings.md 2, RE/tag_match_findings.md 3.4). Only a decision: USD2EntranceShow plays the acts.
 */
struct PRJSD_API FSD2EntrancePlanner
{
	const USD2EntranceLibrary* Entrances = nullptr;
	/** who belongs together, and who is whose manager */
	const FSD2Teams& Teams;
	const USD2TitleLibrary* Titles = nullptr;

	/** with the game's own data (USD2GameData) */
	explicit FSD2EntrancePlanner(const FSD2Teams& InTeams);

	/** Places: the match's, in their order */
	TArray<FSD2EntranceAct> Plan(TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules) const;

private:

	using FGroup = TArray<int32, TInlineAllocator<4>>;

	TArray<FGroup> GroupThem(TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules) const;
	const USD2TitleData* TitleOf(uint8 First, uint8 Second) const;
	const FSD2Stable* TeamOf(TConstArrayView<FSD2EntranceMember> Members) const;
	/** false: there is no entrance for them */
	bool MakeAct(const FGroup& Group, TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules, FSD2EntranceAct& Act) const;
};
