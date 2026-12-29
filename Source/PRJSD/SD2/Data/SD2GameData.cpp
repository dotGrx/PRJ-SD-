// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2GameData.h"
#include "SD2/Audio/SD2SoundMix.h"
#include "SD2/Core/SD2NamedNumbers.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Data/SD2CameraRules.h"
#include "SD2/Data/SD2CombatTuning.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2MotionData.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Data/SD2PauseData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2PpvData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Data/SD2StoryData.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2TitleData.h"
#include "Engine/Engine.h"

// ---------------------------------------------------------------------------------------------- the options

TArray<FName> FSD2GameOptions::GetNames()
{
	return FSD2NamedNumbers::GetNames(StaticStruct());
}

TArray<FName> FSD2GameOptions::GetSwitches()
{
	return FSD2NamedNumbers::GetSwitches(StaticStruct());
}

bool FSD2GameOptions::GetSwitch(FName Name) const
{
	return GetSwitches().Contains(Name) && GetNumber(Name) != 0;
}

void FSD2GameOptions::SetSwitch(FName Name, bool bOn)
{
	if (GetSwitches().Contains(Name))
	{
		SetNumber(Name, bOn ? 1 : 0);
	}
}

int32 FSD2GameOptions::GetNumber(FName Name) const
{
	return FSD2NamedNumbers::Get(StaticStruct(), this, Name);
}

void FSD2GameOptions::SetNumber(FName Name, int32 Number)
{
	FSD2NamedNumbers::Set(StaticStruct(), this, Name, Number);
}

bool FSD2GameOptions::operator==(const FSD2GameOptions& Other) const
{
	return StaticStruct()->CompareScriptStruct(this, &Other, PPF_None);
}

const FSD2GameOptions& USD2DataSubsystem::GetOptions()
{
	GetGameData();
	if (!bOptionsKnown || OptionsRevision != USD2DataAsset::GetRevision())
	{
		bOptionsKnown = true;
		OptionsRevision = USD2DataAsset::GetRevision();
		Options = NewOptions();
		for (const TPair<FName, int32>& Change : Changes)
		{
			Options.SetNumber(Change.Key, Change.Value);
		}
	}
	return Options;
}

void USD2DataSubsystem::SetOptions(const FSD2GameOptions& New)
{
	if (GetOptions() == New)
	{
		return;
	}
	const FSD2GameOptions Start = NewOptions();
	for (const FName Option : FSD2GameOptions::GetNames())
	{
		const int32 Was = Options.GetNumber(Option), Number = New.GetNumber(Option);
		if (Was != Number)
		{
			UE_LOG(LogTemp, Display, TEXT("SD2 option %s: %d -> %d"), *Option.ToString(), Was, Number);
			Changes.Remove(Option);
			if (Number != Start.GetNumber(Option))
			{
				Changes.Add(Option, Number);
			}
		}
	}
	Options = New;
	OnOptionsChanged.Broadcast();
}

void USD2DataSubsystem::SetOption(FName Switch, bool bOn)
{
	FSD2GameOptions New = GetOptions();
	New.SetSwitch(Switch, bOn);
	SetOptions(New);
}

void USD2DataSubsystem::SetChanges(const TMap<FName, int32>& Saved)
{
	const TArray<FName> Names = FSD2GameOptions::GetNames();
	Changes = Saved.FilterByPredicate([&Names](const TPair<FName, int32>& Change) { return Names.Contains(Change.Key); });      // (some day one is gone)
	bOptionsKnown = false;
	GetOptions();
	OnOptionsChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------- the data

const USD2GameData* USD2GameData::Get()
{
	USD2DataSubsystem* S = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
	return S ? S->GetGameData() : nullptr;
}

const USD2RosterData* USD2GameData::GetRoster()
{
	const USD2GameData* D = Get();
	return D ? D->Roster.Get() : nullptr;
}

const USD2TeamLibrary* USD2GameData::GetTeams()
{
	const USD2GameData* D = Get();
	return D ? D->Teams.Get() : nullptr;
}

const USD2TitleLibrary* USD2GameData::GetTitles()
{
	const USD2GameData* D = Get();
	return D ? D->Titles.Get() : nullptr;
}

const USD2EntranceLibrary* USD2GameData::GetEntrances()
{
	const USD2GameData* D = Get();
	return D ? D->Entrances.Get() : nullptr;
}

const USD2MoveLibrary* USD2GameData::GetMoves()
{
	const USD2GameData* D = Get();
	return D ? D->Moves.Get() : nullptr;
}

const USD2MotionBanks* USD2GameData::GetMotions()
{
	const USD2GameData* D = Get();
	return D ? D->Motions.Get() : nullptr;
}

const USD2CombatTuning* USD2GameData::GetCombat()
{
	const USD2GameData* D = Get();
	return D ? D->Combat.Get() : nullptr;
}

const USD2StateMotions* USD2GameData::GetStateMotions()
{
	const USD2GameData* D = Get();
	return D ? D->StateMotions.Get() : nullptr;
}

const USD2CameraRules* USD2GameData::GetCamera()
{
	const USD2GameData* D = Get();
	return D ? D->Camera.Get() : nullptr;
}

const USD2CrowdData* USD2GameData::GetCrowd()
{
	const USD2GameData* D = Get();
	return D ? D->Crowd.Get() : nullptr;
}

const USD2SoundBank* USD2GameData::GetSounds()
{
	const USD2GameData* D = Get();
	return D ? D->Sounds.Get() : nullptr;
}

const USD2SoundMixData* USD2GameData::GetSoundMix()
{
	const USD2GameData* D = Get();
	return D ? D->SoundMix.Get() : nullptr;
}

const USD2ItemLibrary* USD2GameData::GetItems()
{
	const USD2GameData* D = Get();
	return D ? D->Items.Get() : nullptr;
}

const USD2MatchEndData* USD2GameData::GetMatchEnd()
{
	const USD2GameData* D = Get();
	return D ? D->MatchEnd.Get() : nullptr;
}

const USD2HudData* USD2GameData::GetHud()
{
	const USD2GameData* D = Get();
	return D ? D->Hud.Get() : nullptr;
}

const USD2PauseData* USD2GameData::GetPause()
{
	const USD2GameData* D = Get();
	return D ? D->Pause.Get() : nullptr;
}

const USD2InputData* USD2GameData::GetInput()
{
	const USD2GameData* D = Get();
	return D ? D->Input.Get() : nullptr;
}

const USD2MatchTypeData* USD2GameData::GetDefaultMatch()
{
	const USD2GameData* D = Get();
	return D ? D->DefaultMatch.Get() : nullptr;
}

const USD2SeasonData* USD2GameData::GetSeason()
{
	const USD2GameData* D = Get();
	return D ? D->Season.LoadSynchronous() : nullptr;
}

const USD2PpvData* USD2GameData::GetPpv()
{
	const USD2GameData* D = Get();
	return D ? D->Ppv.LoadSynchronous() : nullptr;
}

const USD2StoryData* USD2GameData::GetStory()
{
	const USD2GameData* D = Get();
	return D ? D->Story.LoadSynchronous() : nullptr;
}

const FSD2GameOptions& USD2GameData::GetOptions()
{
	static const FSD2GameOptions Nothing;
	USD2DataSubsystem* S = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
	return S ? S->GetOptions() : Nothing;
}

const FSD2Unlocks& USD2GameData::GetUnlocks()
{
	static const FSD2Unlocks Nothing;
	const USD2DataSubsystem* S = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
	return S ? S->Unlocks : Nothing;
}

bool USD2GameData::IsEverythingUnlocked()
{
	const USD2GameData* Game = Get();
	return !Game || Game->bEverythingUnlocked;
}

bool USD2GameData::IsUnlocked(FName Needed)
{
	return Needed.IsNone() || IsEverythingUnlocked() || GetUnlocks().Has(Needed);
}

const USD2GameData* USD2DataSubsystem::GetGameData()
{
	if (!Data)
	{
		const TSoftObjectPtr<USD2GameData>& Asset = GetDefault<USD2Settings>()->GameData;
		Data = Asset.LoadSynchronous();
		if (!Data && !bWarned)
		{
			bWarned = true;
			UE_LOG(LogTemp, Error, TEXT("SD2: the game data %s is missing (Project Settings > Game > SmackDown 2; Scripts/sd2_import_data.py makes it)"),
				*Asset.ToString());
		}
		USD2DataAsset::Touch();
	}
	return Data;
}

void USD2DataSubsystem::SetGameData(USD2GameData* InData)
{
	Data = InData;
	USD2DataAsset::Touch();
}
