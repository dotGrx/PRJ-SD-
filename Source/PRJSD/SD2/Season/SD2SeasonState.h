// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2Unlocks.h"
#include "SD2SeasonState.generated.h"

/** What a season has to know of a created superstar. */
USTRUCT()
struct PRJSD_API FSD2SeasonCreated
{
	GENERATED_BODY()

	/** there is one in this place */
	UPROPERTY(SaveGame)
	bool bExists = false;

	UPROPERTY(SaveGame)
	bool bFemale = false;

	UPROPERTY(SaveGame)
	bool bLightHeavyweight = false;

	/** whom he likes and whom he doesn't, by their numbers */
	UPROPERTY(SaveGame)
	TArray<int32> Friends;

	UPROPERTY(SaveGame)
	TArray<int32> Foes;

	UPROPERTY(SaveGame)
	bool bFriendOfAll = false;

	UPROPERTY(SaveGame)
	bool bFoeOfAll = false;

	/** what he has said about kinds of match (FSD2SeasonMatchKind::Question): that he likes them, or something else */
	UPROPERTY(SaveGame)
	TArray<int32> LikedMatches;

	UPROPERTY(SaveGame)
	TArray<int32> OtherMatches;

	/** he likes every match more (1) or less (-1) */
	UPROPERTY(SaveGame)
	int32 LikesAll = 0;

	/** he likes to be in a team (ESD2MatchFans::TeamPlayers) */
	UPROPERTY(SaveGame)
	bool bTeamPlayer = false;
};

/** A place in the pool: everybody stands there from the best to the worst. */
USTRUCT()
struct PRJSD_API FSD2SeasonStanding
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int32 Man = -1;

	/** wins and losses since he last went up or down */
	UPROPERTY(SaveGame)
	int32 Wins = 0;

	UPROPERTY(SaveGame)
	int32 Losses = 0;

	bool operator==(const FSD2SeasonStanding& O) const { return Man == O.Man && Wins == O.Wins && Losses == O.Losses; }
};

/** A season between two shows. Men stand here by their numbers, -1 = nobody. */
USTRUCT()
struct PRJSD_API FSD2SeasonState
{
	GENERATED_BODY()

	static constexpr int32 MaxPlayers = 4;
	static constexpr int32 NumRoles = 8;
	static constexpr int32 FirstYear = 1;

	FSD2SeasonState()
	{
		Players.Init(-1, MaxPlayers);
		Roles.Init(-1, NumRoles);
	}

	/** a season has been begun */
	UPROPERTY(SaveGame)
	bool bBegun = false;

	UPROPERTY(SaveGame)
	int32 Year = 1;

	/** 1 = January */
	UPROPERTY(SaveGame)
	int32 Month = 1;

	/** the next show, counted from the first one of the calendar */
	UPROPERTY(SaveGame)
	int32 Show = 0;

	/** what happens on it (USD2SeasonEventData::Number), and what for it was chosen */
	UPROPERTY(SaveGame)
	int32 Event = 0;

	UPROPERTY(SaveGame)
	FSD2SeasonCondition Reason;

	/** what a player said when he was last asked: 1 to 3 */
	UPROPERTY(SaveGame)
	int32 Answer = 0;

	/** the big story that runs (1 to 3), 0 = none */
	UPROPERTY(SaveGame)
	int32 Story = 0;

	/** whom the players play with */
	UPROPERTY(SaveGame)
	TArray<int32> Players;

	/** by ESD2SeasonRole */
	UPROPERTY(SaveGame)
	TArray<int32> Roles;

	/** the created superstars who take part, by their places */
	UPROPERTY(SaveGame)
	TArray<int32> Created;

	UPROPERTY(SaveGame)
	TArray<FSD2SeasonStanding> Pool;

	UPROPERTY(SaveGame)
	int32 KingOfTheRing = -1;

	UPROPERTY(SaveGame)
	int32 RumbleWinner = -1;

	int32& Role(ESD2SeasonRole R) { return Roles[int32(R)]; }
	int32 Role(ESD2SeasonRole R) const { return Roles[int32(R)]; }
	bool IsPlayers(int32 Man) const { return Man >= 0 && Players.Contains(Man); }
	/** the player whose man he is, -1 = nobody's */
	int32 PlayerOf(int32 Man) const { return Man >= 0 ? Players.Find(Man) : INDEX_NONE; }
	bool PlayersTakePart() const { return Players.ContainsByPredicate([](int32 P) { return P >= 0; }); }
};

/** What a match on the card has brought a man. */
UENUM()
enum class ESD2CardResult : uint8
{
	None,
	Won,
	Lost,
	Draw,
	/** beaten, but not the one who was pinned */
	AlsoLost
};

/** One of the four places of a match on the card. */
USTRUCT()
struct PRJSD_API FSD2CardMan
{
	GENERATED_BODY()

	/** a tournament's place nobody has reached yet */
	static constexpr int32 StillOpen = 199;

	UPROPERTY()
	int32 Man = -1;

	UPROPERTY()
	int32 Side = 0;

	UPROPERTY()
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;

	/** who plays him (a place of FSD2SeasonState::Players), -1 = the computer */
	UPROPERTY()
	int32 Player = -1;

	UPROPERTY()
	ESD2CardResult Result = ESD2CardResult::None;

	/** special moves he has in stock at the bell, and how many he can store */
	UPROPERTY()
	int32 StartStock = 0;

	UPROPERTY()
	int32 MaxStock = 0;

	/** the titles he brings along (bit number - 1) */
	UPROPERTY()
	int32 Titles = 0;

	/** what every part of his body has got already */
	UPROPERTY()
	int32 Hurt = 0;

	bool IsSomebody() const { return Man >= 0 && Man != StillOpen; }
};

/** A match on the card of a show. */
USTRUCT()
struct PRJSD_API FSD2CardMatch
{
	GENERATED_BODY()

	static constexpr int32 NumPlaces = 4;

	/** the place of its kind in USD2SeasonData::Matches, -1 = there is no match yet */
	UPROPERTY()
	int32 Kind = -1;

	/** the title that is at stake (its number), 0 = none */
	UPROPERTY()
	int32 Title = 0;

	/** and others with it (bit number - 1): only whoever makes a match himself can have that */
	UPROPERTY()
	int32 OtherTitles = 0;

	UPROPERTY()
	FSD2CardMan Men[NumPlaces];

	/** how it ended */
	UPROPERTY()
	ESD2MatchResult Result = ESD2MatchResult(0);

	/** all that are at stake (bit number - 1) */
	int32 GetTitles() const { return OtherTitles | (Title > 0 ? 1 << (Title - 1) : 0); }
	void SetTitles(int32 Mask)
	{
		Title = Mask != 0 ? FMath::CountTrailingZeros(uint32(Mask)) + 1 : 0;
		OtherTitles = Mask & (Mask - 1);
	}
};

/** The show that is on. */
USTRUCT()
struct PRJSD_API FSD2SeasonCard
{
	GENERATED_BODY()

	static constexpr int32 NumMatches = 8;
	/** the Royal Rumble's men after the first four */
	static constexpr int32 RumbleMen = 26;

	UPROPERTY()
	FSD2CardMatch Matches[NumMatches];

	/** the match that is next, runs or has just been held; -1 = the show has not begun, NumMatches = it is over */
	UPROPERTY()
	int32 Match = -1;

	/** the scene before this match has been shown */
	UPROPERTY()
	bool bSceneShown = false;

	/** how the last match ended, and the places of its winner and its loser. The winner of a Royal Rumble has no place: his number */
	UPROPERTY()
	ESD2MatchResult Result = ESD2MatchResult(0);

	UPROPERTY()
	int32 WinnersPlace = 0;

	UPROPERTY()
	int32 LosersPlace = 0;

	/** the men who have won and lost the match that was looked at last (FSD2SeasonRules::Load) */
	UPROPERTY()
	int32 Winner = -1;

	UPROPERTY()
	int32 Loser = -1;

	/** the match (of the event, and of the card) whose men a story asks for while it is booked (ESD2SeasonPerson::HelperOfBooked) */
	UPROPERTY()
	int32 Booking = 0;

	/** who comes into the Royal Rumble after the first four */
	UPROPERTY()
	TArray<int32> Rumble;

	/** who would run in for the first and for the second man of the match that begins, -1 = nobody */
	UPROPERTY()
	int32 Helpers[2] = { -1, -1 };

	/** the music of the next match, 1 = the first of the tracks; 0 = the one the OPTIONS name */
	UPROPERTY()
	int32 Music = 0;

	/** no matches any more; how the last one ended is not forgotten */
	void Clear()
	{
		FSD2SeasonCard Empty;
		Empty.bSceneShown = bSceneShown;
		Empty.Result = Result;
		Empty.WinnersPlace = WinnersPlace;
		Empty.LosersPlace = LosersPlace;
		Empty.Winner = Winner;
		Empty.Loser = Loser;
		Empty.Booking = Booking;
		*this = MoveTemp(Empty);
	}

	FSD2CardMatch* Now() { return Match >= 0 && Match < NumMatches ? &Matches[Match] : nullptr; }
	const FSD2CardMatch* Now() const { return Match >= 0 && Match < NumMatches ? &Matches[Match] : nullptr; }
};

/** The scene that is shown. */
USTRUCT()
struct PRJSD_API FSD2SeasonScene
{
	GENERATED_BODY()

	static constexpr int32 NumPeople = 4;

	/** a row of USD2SeasonData::Scenes: the last one that was found. It stays until its commands have run */
	UPROPERTY()
	FName Scene;

	UPROPERTY()
	int32 People[NumPeople] = { -1, -1, -1, -1 };

	/** it is seen by the second camera */
	UPROPERTY()
	bool bSecondCamera = false;
};
