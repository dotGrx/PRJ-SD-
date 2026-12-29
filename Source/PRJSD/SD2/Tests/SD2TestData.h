// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/HellInACell/SD2CageFeature.h"
#include "SD2/Wrestler/SD2Fighter.h"

/** What was recorded from the original game, or worked out by its own code (Project Settings > Game > SmackDown 2 > Recordings). The project can be
 *  had without it: then there is nothing to compare with, and a test that has asked for a recording can't fail. */
struct FSD2Recordings
{
	static FString Path(const FString& File)
	{
		FString Out = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / GetDefault<USD2Settings>()->Recordings / File);
		FPaths::CollapseRelativeDirectories(Out);
		return Out;
	}

	static bool AreHere()
	{
		static const bool bHere = !GetDefault<USD2Settings>()->Recordings.IsEmpty() && IFileManager::Get().DirectoryExists(*Path(TEXT("work/replay")));
		return bHere;
	}

	/** the test that is running has asked for one that isn't here */
	static inline bool bMissed = false;
};

inline FString SD2RecordedFile(const FString& File)
{
	FSD2Recordings::bMissed |= !FSD2Recordings::AreHere();
	return FSD2Recordings::Path(File);
}

/** a wrestler of the roster by name or number, null if there is none */
inline const USD2WrestlerData* SD2FindWrestler(const FString& Who)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	return Roster ? Roster->FindByName(Who) : nullptr;
}

/** makes a fighter that wrestler (before Init); false if he is not in the roster */
inline bool SD2LoadWrestler(FSD2Fighter& F, const FString& Who)
{
	const USD2WrestlerData* W = SD2FindWrestler(Who);
	if (W)
	{
		F.SetCharacter(*W);
	}
	return W != nullptr;
}

/** every wrestler of the roster who can be put into a match */
inline TArray<const USD2WrestlerData*> SD2PlayableWrestlers()
{
	TArray<const USD2WrestlerData*> Out;
	if (const USD2RosterData* Roster = USD2GameData::GetRoster())
	{
		for (const FSD2RosterEntry& E : Roster->Wrestlers)
		{
			if (E.Wrestler && E.Wrestler->IsPlayable())
			{
				Out.Add(E.Wrestler);
			}
		}
	}
	return Out;
}

/** a menu shows him: not one of the two wrestlers SD2 cut but left on the disc */
inline bool SD2IsOffered(const USD2WrestlerData* W)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	const FSD2RosterEntry* Entry = Roster ? Roster->Wrestlers.FindByPredicate([W](const FSD2RosterEntry& E) { return E.Wrestler == W; }) : nullptr;
	return Entry && !Entry->bHidden;
}

/** a match of the project by its asset's name, as the menus offer it with the OPTIONS as they are at the start */
inline FSD2MatchRuleSetup SD2MenuMatch(const TCHAR* Type)
{
	return FSD2MatchRuleSetup::For(USD2MatchTypeData::FindByName(Type));
}

/** the rules as SD2's 27 bytes, in hex */
inline FString SD2RuleBytes(const FSD2MatchRules& Rules)
{
	return FString::JoinBy(Rules.ToBlock(), TEXT(""), [](uint8 V) { return FString::Printf(TEXT("%02X"), V); });
}

/** the rules are the bytes read from the real game's memory (0x800808B4, hex); the two bytes nobody reads are not compared */
inline bool SD2SameRules(const FSD2MatchRules& Rules, const FString& Live)
{
	const TArray<uint8> B = Rules.ToBlock();
	bool bSame = Live.Len() == 2 * B.Num();
	for (int32 i = 0; bSame && i < B.Num(); ++i)
	{
		bSame = !FSD2MatchRules::IsBlockByteUsed(i) || FParse::HexNumber(*Live.Mid(2 * i, 2)) == B[i];
	}
	return bSame;
}

/** the moves a match with a cage around the ring gives everybody (the match load, FUN_8001611C under rule BB) */
inline bool SD2SwapCageMoves(FSD2Fighter& F, const TCHAR* Type)
{
	const USD2MatchTypeData* Match = USD2MatchTypeData::FindByName(Type);
	const USD2CageFeature* Cage = Match ? Match->FindFeature<USD2CageFeature>() : nullptr;
	if (Cage)
	{
		Cage->SwapMoves(F);
	}
	return Cage != nullptr;
}

/** the project's tables of chances by their numbers in SD2 (COM/nnnn): CPU_nnn_... */
inline const TMap<int32, const UDataTable*>& SD2CpuProfiles()
{
	static TMap<int32, const UDataTable*> Tables;
	if (Tables.IsEmpty())
	{
		const FName Folder(TEXT("/Game/SD2/AI/Profiles"));
		TArray<FAssetData> Found;
		IAssetRegistry::GetChecked().ScanPathsSynchronous({ Folder.ToString() });
		IAssetRegistry::GetChecked().GetAssetsByPath(Folder, Found);
		for (const FAssetData& A : Found)
		{
			UDataTable* Table = Cast<UDataTable>(A.GetAsset());
			if (Table && Table->GetRowStruct() == FSD2AiChance::StaticStruct())
			{
				Table->AddToRoot();                                  // (nobody else holds those no wrestler has)
				Tables.Add(FCString::Atoi(*A.AssetName.ToString().Mid(4, 3)), Table);
			}
		}
	}
	return Tables;
}

inline const UDataTable* SD2CpuProfile(int32 Number)
{
	return SD2CpuProfiles().FindRef(Number);
}

/** a chance as SD2's weight, 0xFFFF if the table has no such row */
inline uint16 SD2ChanceOf(const UDataTable* Table, const TCHAR* Name)
{
	const uint8* Row = Table ? Table->FindRowUnchecked(Name) : nullptr;
	return Row ? reinterpret_cast<const FSD2AiChance*>(Row)->GetWeight() : 0xFFFF;
}
