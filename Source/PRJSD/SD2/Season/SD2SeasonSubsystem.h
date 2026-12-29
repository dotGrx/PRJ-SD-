// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Season/SD2SeasonShow.h"
#include "SD2/Season/SD2SeasonState.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SD2SeasonSubsystem.generated.h"

class USD2MatchSetupSubsystem;
class USD2GameSave;

/**
 *  The season of the game: what is kept of it from one show to the next, the show that is on, and the rules that work on both. It lives on
 *  the game instance, because a season leads out of the front end into matches and scenes and back again. The rankings and the titles
 *  belong to every match, not only to the season's: USD2MatchSetupSubsystem has them.
 */
UCLASS()
class PRJSD_API USD2SeasonSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** loads what a season is made of (DA_SD2_Season) if that has not been done; false: the game has no season */
	bool Open();
	bool IsOpen() const { return Rules.IsValid(); }

	FSD2SeasonRules& GetRules() { return *Rules; }
	const FSD2SeasonRules& GetRules() const { return *Rules; }
	FSD2SeasonShow& GetShow() { return *Show; }
	const FSD2SeasonShow& GetShow() const { return *Show; }
	const USD2SeasonData* GetData() const { return Data; }

	UPROPERTY(Transient)
	FSD2SeasonState State;

	UPROPERTY(Transient)
	FSD2SeasonCard Card;

	UPROPERTY(Transient)
	FSD2SeasonScene Scene;

	/** what the seasons have brought into the game (USD2DataSubsystem has it, for whoever offers wrestlers, arenas and matches) */
	FSD2Unlocks& EditUnlocks();

	/** whatever is drawn by chance in a season and on its screens */
	FSD2Rng Rng;

	/** NEW GAME: the season begins when its menu opens, with whoever has been entered until then (0x8010A4A8 = 99). Whoever turns round
	 *  before keeps the old one */
	bool bBeginsAnew = false;

	/** the word of the season's menu that was chosen last (0x80093884) */
	int32 MenuCursor = 0;

	/** all this as it is saved, with the titles and the rankings (USD2SaveSubsystem). false: this is no moment for that, a scene is played or a match is
	 *  held */
	bool Put(USD2GameSave& Save) const;
	/** and as it was saved; null: a new game */
	void Take(const USD2GameSave* Saved);

	/** a show is on, and its card is what comes next: also one that was saved, before Open */
	bool IsShowOn() const;

	/** To the level in which the show goes on now: a scene is shown, a match is held, or back to the card or the menu in the front end. The picture is
	 *  black by now (FSD2SceneGate::Leave) */
	void GoOn(const UObject& From);
	/** the front end has been loaded for the season: is it the card or the menu that it goes on with? None: it has not */
	enum class EReturn : uint8 { None, Card, Menu };
	EReturn TakeReturn();
	/** ...and the film with the credits comes before that (FSD2StagingRow::bCreditsFollow) */
	bool TakeCredits();

	/** the scene that was shown is over. Answer: what a player has said (1 to 3), 0 = nobody was asked */
	void SceneIsOver(const UObject& From, int32 Answer);

	/** the match that is held now belongs to a show, or it is a fight that a scene has led to */
	bool HoldsMatch() const { return bHoldsMatch; }
	/** it is over, or it was broken off (USD2MatchSetupSubsystem::Outcome): the show goes on */
	void MatchIsOver(const UObject& From);

	/** tests, probes (-SD2PassOver): scenes, fights and matches are not shown, they are over at once, somebody wins by chance */
	bool bPassesOver = false;
	void PassOver();
	/** the next one of them only; false: the show is at none */
	bool PassOverOne();

	/** probes: this scene is shown now, by SD2's number (DT_SD2_Stagings), with these people (255: nobody); those that are missing are the usual ones or
	 *  anybody. false: there is no such scene */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	bool DebugShowScene(int32 Number, const TArray<int32>& People, bool bSecondCamera, int32 InShow);

	/** the season's menu opens: a new season begins if one was wanted */
	void BeginIfWanted();

	/** the week of the show that comes, from 1 on (its month: State.Month) */
	int32 GetWeek() const;

	/** who holds the rankings and starts the matches */
	USD2MatchSetupSubsystem& GetSetup() const;

	/** tests / probes: a season as text, {"State": {...}, "Card": {...}, "Scene": {...}, "Unlocks": {...}, "Rankings": {...}, "Teams": {...}, "MenuCursor": n,
	 *  "bBeginsAnew": b}; what is not named stays. "bNewCard": b = this card has just begun, or it goes on */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	bool DebugSet(const FString& Json);

	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString DebugGet();

private:

	EReturn Return = EReturn::None;
	bool bHoldsMatch = false;
	/** a show was on when the game was saved; it goes on as soon as the season is open */
	bool bShowWaits = false;
	bool bShowIsNew = false;

	/** the match level holds the next match of the show, or the fight */
	void HoldMatch(const UObject& From);

	UPROPERTY(Transient)
	TObjectPtr<const USD2SeasonData> Data;

	TUniquePtr<FSD2SeasonRules> Rules;
	TUniquePtr<FSD2SeasonShow> Show;
};
