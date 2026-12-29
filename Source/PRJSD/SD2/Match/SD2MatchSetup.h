// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Match/Types/Rumble/SD2Rumble.h"
#include "SD2/Match/Types/Tournament/SD2Tournament.h"
#include "SD2/Teams/SD2Teams.h"
#include "SD2MatchSetup.generated.h"

class USD2WrestlerData;

/** One place of the next match (SD2's setup slot 0x80096314 + 0xC i): who has it and who drives him. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchEntrant
{
	GENERATED_BODY()

	/** nobody: the place stays empty (SD2 leaves the second one empty in a one on two) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	/** the pad that drives him (0 = player 1, 1 = player 2), -1 = the computer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 PadSlot = -1;

	/** character select START / MAX (0..5): stored specials at the bell and the most he can store; -1 = as the match type says */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 StartStock = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 MaxStock = -1;

	/** setup slot +1 -> W+0x47C */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;

	/** setup slot +2 -> W+0x482; -1 = a team of his own (his place) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Team = -1;

	/** setup slot +11: bit t - 1 = he holds title t and it is on the line (TITLE SELECT, FUN_800afb84; the TIME LIMIT TITLE
	 *  puts it on its champion) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 TitleFlags = 0;

	/** ROYAL RUMBLE: the number he comes in with (0x800F731C + 4 i); 0 = a random one, -1 = he takes part by chance like everybody
	 *  else. Each select screen gives its men numbers, whatever the match is, and they are kept until the next one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 EntryNumber = -1;

	/** setup slot +7..+10: so much of his health is gone at the bell, in every part of his body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2", meta=(ClampMin=0))
	int32 Hurt = 0;

	bool IsFilled() const { return !Wrestler.IsNull(); }
};

/**
 *  One match as it will be played: its type (MT_*) and what the players can change about it. SD2 keeps the same in the bytes
 *  0x80096368.. and 0x80096344..0x80096367, written when the character select is left (FUN_800b0644 / FUN_800bd43c), changed
 *  on the RULES screens (FUN_800beea4 / FUN_800c130c) and copied into the match at its start. Rules.ToBlock() gives SD2's 27
 *  bytes for comparisons.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchRuleSetup
{
	GENERATED_BODY()

	/** none: nothing chosen yet (the match level then holds the game's default match) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TObjectPtr<const USD2MatchTypeData> Type;

	/** the type's rules with what the players chose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	FSD2MatchRules Rules;

	/** ENTRANCES (0x80096366) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	bool bEntrances = true;

	/** INTERFERENCE (0x8010D9A4) RANDOM: friends of the wrestlers may run in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	bool bRunIns = false;

	/** CHARGE SPEED (0x80096367 -> 0x80080923): 0 NORMAL, 1 FAST, 2 FASTEST */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 ChargeSpeed = 0;

	/** ARENAS (0x80096344 -> 0x80080900): its place in DA_SD2_Arenas; one past the last = RANDOM */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Arena = 0;

	/** the arena the match belongs to (0x80096345 -> 0x80080901): where its winner is shown when it ends backstage. -1 = the arena itself, or
	 *  the one its area belongs to; a match of the SEASON belongs to the arena of its show */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 HomeArena = -1;

	/** MATS (0x80096346 -> 0x80080902): its place in DA_SD2_Arenas; one past the last = RANDOM */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Mat = 0;

	/** the track of the match (0x80096347 -> 0x80080903): 1 = the first one of the sound bank, 0 = a random one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 MusicTrack = 0;

	/** the titles on the line (0x8009611A: bit t - 1 = title t) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 TitleMask = 0;

	/** a match of this type as the menus offer it: FUN_800b0644 (the type's own rules), FUN_800bd43c (the OPTIONS for
	 *  everything the type leaves to the players), FUN_800bd3c8 (the music) */
	static FSD2MatchRuleSetup For(const USD2MatchTypeData* Type);

	/** a match of a tournament (FUN_800BD43C with 0x800962FF): somebody has to win, so there is no time limit and nobody is counted out */
	void AskForAWinner();

	FString Describe() const;
};

/** How a match ended: the result and the places of the men who won and lost it (0x80096384, 0x800963B0, 0x800963B1). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchOutcome
{
	GENERATED_BODY()

	/** none: it was never decided */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	ESD2MatchResult Result = ESD2MatchResult::None;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 Winner = -1;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 Loser = -1;

	/** who stood at the winner's place at the end: in a royal rumble somebody else than at its beginning (0x800963B0 has his number then) */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<USD2WrestlerData> WinningMan;

	/** how long it was, in whole minutes (0x800963B2), and what every man has done, by his place (0x80096388) */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 Minutes = 0;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	TArray<FSD2MatchDeeds> Deeds;
};

/**
 *  The next match, carried from the front end (character select) into the match level. Lives on the game instance, so it
 *  survives the level change; the match game mode reads it at StartPlay. Without a choice (the match level opened on its
 *  own) it is the game's default match (DA_SD2_Game) with the roster's first picks.
 *
 *  Probes choose it on the command line: -SD2MatchType=<asset name, title or SD2's number> -SD2MatchSub=<variation>,
 *  -SD2Wrestlers=TheRock,Edge (names or numbers, USD2RosterData::FindByName, onto the places of the type's line-up; the
 *  first one is player 1's), -SD2RefereePad=0 (player 1 is the referee), -SD2Arena=, -SD2Mat=.
 */
UCLASS()
class PRJSD_API USD2MatchSetupSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** the places of the match (SD2 has four) */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	TArray<FSD2MatchEntrant> Entrants;

	/** the entry of the main menu that was chosen last: it opens there again after a match, OPTIONS, a season (SD2: always on the first one) */
	int32 MainMenuEntry = 0;

	UFUNCTION(BlueprintPure, Category="SD2")
	bool HasSetup() const { return Entrants.Num() > 0; }

	/** the places of a line of the type's line-up, with these men in the filled ones; a place without a name gets one of the
	 *  roster's first picks who is not in the match yet. The empty places of a match with entries (a rumble) take further names */
	static TArray<FSD2MatchEntrant> MakeEntrants(const USD2MatchTypeData& Type, const FSD2LineUp& Line, const TArray<const USD2WrestlerData*>& Men);

	/** the line of the type's line-up a probe means: as many men as names, one player at the most; RefereePad >= 0: the line
	 *  in which that pad has the referee */
	static const FSD2LineUp* FindLine(const USD2MatchTypeData& Type, int32 NumMen, int32 RefereePad = -1);

	/** what the command line's -SD2MatchType, -SD2MatchSub, -SD2Wrestlers and -SD2RefereePad do, for the next match; Type empty: the
	 *  game's default match */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	bool ChooseMatch(const FString& Type, int32 Variation, const FString& Wrestlers, int32 RefereePad = -1);

	/** what was not chosen gets the game's defaults (the match level opened on its own) */
	void CompleteSetup();

	/** the match was started from the front end: when it is over, go back there (else the match level restarts). EXIT GAME sets it too */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	bool bReturnToFrontEnd = false;

	/** the match and its rules (Type null = nothing chosen) */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	FSD2MatchRuleSetup Rules;

	/** how it ended: the match game mode notes it, the front end looks at it when it comes back */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	FSD2MatchOutcome Outcome;

	/** KING OF THE RING: the tournament the matches belong to, as long as one runs */
	UPROPERTY(Transient)
	FSD2Tournament Tournament;

	/** ROYAL RUMBLE: who comes in, and when */
	UPROPERTY(Transient)
	FSD2RumbleDraw Rumble;

	/** who holds the titles and who comes after them */
	const FSD2Rankings& GetRankings() { return EditRankings(); }
	/** for what changes them: a match that counts, RE-ENTER */
	FSD2Rankings& EditRankings();
	/** the stables and who is whose manager */
	const FSD2Teams& GetTeams() { return EditTeams(); }
	/** for what changes them: CREATE A STABLE, CREATE A MANAGER */
	FSD2Teams& EditTeams();
	/** those of the game From is in */
	static const FSD2Teams& TeamsOf(const UObject& From);
	/** the match that is over changes them (FUN_800a5888): one of the EXHIBITION or the KING OF THE RING. Those of a season count when the show
	 *  is over (FSD2SeasonRules::AfterShow) */
	void CountForRankings();

	/** the next match can come: nothing of the last one is left (how it ended, its arena, its record) */
	void ForgetLastMatch();

	/** the match's stage (0x80080900) and ring skin (0x80080902): -SD2Arena= / -SD2Mat= (probes), else the choice in Rules,
	 *  RANDOM resolved like FUN_800BD15C, once per match (ResetVenue() before the next) */
	void ResolveVenue(int32& OutStage, int32& OutMat) const;
	void ResetVenue() { ResolvedStage = ResolvedMat = -1; }

	/** -SD2Arena=<stage> / -SD2Mat=<mat> from the command line (-1 = none): places in DA_SD2_Arenas, one past the last =
	 *  RANDOM; each on its own (an arena without -SD2Mat keeps the chosen mat, like SD2's EXHIBITION) */
	int32 ArenaOverride = -1;
	int32 MatOverride = -1;

	/** a match whose results are kept is over: how many the player (place 0) has beaten (DAT_800963B3 = 0x800963B4 at the end,
	 *  LAB_8001A3A4); the match game mode sets it, the front end keeps it when it comes back; -1 = none */
	int32 NewRecord = -1;

	/** the best results in matches of this type (SD2: the SLOBBER KNOCKER's, 0x80093863, RE/ironman_slobberknocker_findings.md): the players', or
	 *  the type's own as long as there are none */
	const TArray<FSD2MatchRecord>& GetRecords(const USD2MatchTypeData& Type);
	/** NewRecord goes into the records of the match just played, and into the player's profile */
	void KeepRecord();
	/** FUN_800ad26c: the first place whose wins are not more than the new ones (99 at the most) takes them, the rest move down one
	 *  and the last drops out */
	static void InsertRecord(TArray<FSD2MatchRecord>& Records, const FSD2MatchRecord& New);

private:
	mutable int32 ResolvedStage = -1;
	mutable int32 ResolvedMat = -1;
	FSD2Rankings Rankings;
	FSD2Teams Teams;
};
