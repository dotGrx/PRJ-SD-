// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Ppv/SD2PpvRules.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Season/SD2SeasonShow.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SD2PpvSubsystem.generated.h"

class USD2GameSave;
class USD2MatchSetupSubsystem;
class USD2MatchTypeData;
struct FSD2MatchEntrant;

/**
 *  CREATE A P.P.V.: the P.P.V. that is made or that is on, and the best ones there have been. Its card, its rules and the way through the show are the
 *  season's (FSD2SeasonRules, FSD2SeasonShow), but there is no story in it and it belongs to no calendar. It lives on the game instance, because its
 *  matches are held in another level. Only the best P.P.V.s and matches are saved, and what the matches have changed in the rankings; a P.P.V.
 *  that somebody leaves is gone.
 */
UCLASS()
class PRJSD_API USD2PpvSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** loads what it is made of (DA_SD2_Ppv, DA_SD2_Season); false: the game has none */
	bool Open();

	FSD2SeasonRules& GetRules() { return *Rules; }
	const FSD2SeasonRules& GetRules() const { return *Rules; }
	FSD2SeasonShow& GetShow() { return *Show; }
	const FSD2SeasonShow& GetShow() const { return *Show; }
	const USD2PpvData* GetData() const { return Data; }
	const USD2SeasonData* GetSeason() const { return Season; }

	UPROPERTY(Transient)
	FSD2SeasonState State;

	UPROPERTY(Transient)
	FSD2SeasonCard Card;

	/** (there are none, but the rules ask) */
	UPROPERTY(Transient)
	FSD2SeasonScene Scene;

	UPROPERTY(Transient)
	FSD2PpvState Ppv;

	UPROPERTY(Transient)
	FSD2PpvRecords Records;

	FSD2Rng Rng;

	// ------------------------------------------------------------------------------------------------ it is made

	/** a new one, its matches drawn (0x800af988) */
	void Create();

	/** CLEAR ALL: matches without men, and the usual name */
	void Clear();

	/** nobody is missing in any match: it can begin */
	bool IsComplete() const;

	/** the match that is made in the menus of the exhibition, INDEX_NONE = none */
	int32 Making = INDEX_NONE;

	/** 0x800a993c: who can't be in it, because he is in another one, also under another name of his */
	TArray<int32> GetBooked() const;

	/** such a match can be made for it now */
	bool CanHave(const USD2MatchTypeData& Type) const;

	/** S_0d4e70: it has been made */
	void PutMatch(const USD2MatchTypeData& Type, TConstArrayView<FSD2MatchEntrant> Men, int32 TitleMask);

	// ------------------------------------------------------------------------------------------------ it is held

	/** the next match has been skipped, and the show has gone on: what the audience says to that */
	void RateSkipped(int32 Match);

	/** all matches are over: into the best lists and the rankings, and it is gone */
	void Finish();

	/** it is broken off */
	void Forget();

	/** into the match level, or back to the card in the front end */
	void GoOn(const UObject& From);

	/** the match that is held now belongs to it */
	bool HoldsMatch() const { return bHoldsMatch; }
	void MatchIsOver(const UObject& From);

	/** the front end has been loaded for it: it goes on with its card */
	bool TakeReturn();

	// ------------------------------------------------------------------------------------------------ what is saved

	void Put(USD2GameSave& Save) const;
	void Take(const USD2GameSave* Saved);

	/** tests, probes: {"State": {...}, "Card": {...}, "Ppv": {...}, "Records": {...}, "RandomPlace": n, "Making": n, "bShow": b}; what is not named stays */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	bool DebugSet(const FString& Json);

	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString DebugGet();

private:

	bool bHoldsMatch = false;
	bool bReturns = false;

	USD2MatchSetupSubsystem& GetSetup() const;

	UPROPERTY(Transient)
	TObjectPtr<const USD2PpvData> Data;

	UPROPERTY(Transient)
	TObjectPtr<const USD2SeasonData> Season;

	TUniquePtr<FSD2SeasonRules> Rules;
	TUniquePtr<FSD2SeasonShow> Show;
};
