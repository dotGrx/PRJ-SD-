// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Season/SD2SeasonState.h"

class USD2TitleData;
class USD2WrestlerData;
struct FSD2Rankings;
struct FSD2Teams;

/**
 *  How a season goes: who its stories are about, what happens on which show, who stands on the card, what a match changes. It works on
 *  what it is given (a season, a show, the rankings, what is unlocked) and draws its random numbers in SD2's order, so the same numbers
 *  bring the same season. SD2's program EXE/0002 (RE/season_findings.md); the data is DA_SD2_Season.
 *
 *  SD2SeasonPeople.cpp: people, their roles and places; SD2SeasonStory.cpp: conditions, commands, scenes, shows;
 *  SD2SeasonCard.cpp: the card; SD2SeasonResults.cpp: matches that are over, or skipped. What comes after what on the way through a
 *  show: FSD2SeasonShow.
 */
class PRJSD_API FSD2SeasonRules
{
public:

	/** what they say about somebody they were asked for, besides his number. SD2 tells these three apart, so do the stories */
	static constexpr int32 Nobody = -1;
	/** a place nobody stands at */
	static constexpr int32 EmptyPlace = 0xFF;
	/** the story needs somebody there is not */
	static constexpr int32 NoSuchPerson = -10;

	FSD2SeasonState& State;
	FSD2SeasonCard& Card;
	FSD2SeasonScene& Scene;
	FSD2Rankings& Rankings;
	/** the stables, and who is whose manager */
	FSD2Teams& Teams;
	FSD2Unlocks& Unlocks;
	FSD2Rng& Rng;

	/** the created superstars, by their places in the memory. There are none yet */
	TArray<FSD2SeasonCreated> Created;

	/** among so many tracks the music of a match is drawn; 0 = it is not drawn, the OPTIONS name one */
	int32 RandomTracks = 0;

	/** the OPTIONS let friends run in (INTERFERENCE) */
	bool bRunIns = false;

	/** these two, as the OPTIONS have them (FUN_800cb218) */
	void TakeOptions();

	const USD2SeasonData& Data;

	FSD2SeasonRules(const USD2SeasonData& InData, FSD2SeasonState& InState, FSD2SeasonCard& InCard, FSD2SeasonScene& InScene,
		FSD2Rankings& InRankings, FSD2Teams& InTeams, FSD2Unlocks& InUnlocks, FSD2Rng& InRng);

	// ------------------------------------------------------------------------------------------------ people (SD2SeasonPeople.cpp)

	/** the men a season draws from, in the order of their numbers */
	int32 NumMen() const { return Men.Num(); }
	int32 NumberOf(int32 Index) const { return Men.IsValidIndex(Index) ? Men[Index].Number : Nobody; }
	int32 IndexOf(int32 Man) const;
	/** created superstar n has the number FirstCreated + n */
	bool IsCreated(int32 Man) const { return Man >= FirstCreated && Man < FirstCreated + NumCreated; }

	/** what needs this is there (USD2SeasonData::Extras) */
	bool IsOpen(FName Needed) const;
	/** FUN_800c55b4: he can be in a season */
	bool IsUnlocked(int32 Man) const;
	/** FUN_800aecdc: there is such a man; a created one also has to take part */
	bool IsThere(int32 Man) const;
	bool IsFemale(int32 Man) const { return SexOf(Man) != 0; }
	/** the season never deals him in (Michael Cole) */
	bool NeverWrestles(int32 Man) const;

	/** FUN_800ccd2c: his manager */
	int32 PartnerOf(int32 Man) const;
	/** EXE/0005 0x800bdf74: he is somebody's manager */
	bool IsManager(int32 Man) const;
	/** FUN_800ccb84: they are in one stable */
	bool AreInOneStable(int32 A, int32 B) const;
	/** FUN_800ccc80: how many men his biggest stable has, 0 = he is in none */
	int32 StableSize(int32 Man) const;
	/** FUN_800cca1c: the ready-made stables that wait for somebody who is unlocked now */
	void LearnTeams();
	/** Mick Foley under the name he goes by at the moment */
	int32 Foley() const;
	/** whom the players can choose (State4_ChooseMen 0x800aa45c), in no order */
	TArray<int32> MenToChoose() const;

	/** FUN_800c21c8: where he stands in the pool, 0 = he is the best */
	int32 PlaceInPool(int32 Man) const;
	/** FUN_800b21e0: he has won (or lost, below 0) so many times more */
	void MoveInPool(int32 Man, int32 Wins);

	/** FUN_800bec54: somebody who stands by him */
	int32 PickHelper(int32 Man, TConstArrayView<int32> Busy = {});
	/** FUN_800c11cc: somebody who is after him */
	int32 PickRival(int32 Man);
	/** FUN_800b1124, FUN_800b10a0: the same, tried a few times */
	int32 HelperOf(int32 Man);
	int32 RivalOf(int32 Man);

	/** FUN_800ae584, FUN_800ae008: somebody new for some of the roles */
	void DealRole(ESD2SeasonRole Role);
	/** all the guests of a show: the star, the lady, two others */
	void DealGuests();
	/** a hero and his rival if there are none */
	void DealMissingRoles();
	/** FUN_800aea6c, FUN_800aebc4: he takes a role, and whoever is in the way gets out of it */
	void SetRole(ESD2SeasonRole Role, int32 Man);

	/** FUN_800b08e0, FUN_800b11ac: who is meant */
	int32 WhoIs(const FSD2SeasonPerson& Person, int32 Place = 0);

	/** a wrestler, or a title, of the data by his number; the one he stands for if he is only another look of somebody */
	static int32 NumberOf(const TSoftObjectPtr<USD2WrestlerData>& Wrestler);
	static int32 NumberOf(const TSoftObjectPtr<USD2TitleData>& Title);
	int32 HimselfOf(int32 Man) const;

	/** the same as a place of the card, or of a scene, holds it: nobody is an empty place there */
	static int32 At(int32 Man) { return Man < 0 ? EmptyPlace : Man; }

	// ------------------------------------------------------------------------------------------------ the story (SD2SeasonStory.cpp)

	/** FUN_800b3670: a new season; whoever takes part stays */
	void Begin();

	/** the pool as a new season has it */
	void MakePool();
	/** who takes part from now on: whom the players play with (Nobody = there is no such player), and which created superstars */
	void Enter(TConstArrayView<int32> Players, TConstArrayView<int32> CreatedMen);
	/** FUN_800afcf8, FUN_800b0300. Random: a number up to 255 for conditions that hold only sometimes */
	bool Holds(const FSD2SeasonCondition& Condition, int32 Random);
	/** FUN_800b26dc, FUN_800b2e60 */
	void Run(const FSD2SeasonCommand& Command);
	/** FUN_800b38c4: the season's menu is left. Some things come into the game by themselves, with the years */
	void LeaveMenu();
	/** FUN_800b196c: is there a scene at this point of the show? True: it is in Scene */
	bool FindScene(ESD2SeasonMoment Moment, int32 Match = 0);
	/** it is over: what it changes */
	void RunScene();
	/** FUN_800af7b0: the show is over; which one is next, and what happens on it */
	void NextShow();
	/** FUN_800af364, FUN_800aed50: the show begins: its guests and its card */
	void StartShow();
	/** FUN_800af56c: a match of the event goes on the card while the show is on */
	void BookMatch(int32 EventMatch);

	const USD2SeasonEventData* GetEvent() const { return Data.FindEvent(State.Event); }
	const FSD2ShowKind* GetShow() const { return Data.FindShow(State.Show); }
	const FSD2SeasonSceneRow* GetScene() const;
	const FSD2StagingRow* GetStaging() const;

	// ------------------------------------------------------------------------------------------------ the card (SD2SeasonCard.cpp)

	/** what kind of match it is, null = there is none on this place of the card */
	const FSD2SeasonMatchKind* KindOf(const FSD2CardMatch& Match) const { return Data.Matches.IsValidIndex(Match.Kind) ? &Data.Matches[Match.Kind] : nullptr; }
	/** a show without matches */
	void ClearCard();

	/** a card of its own for the show (EXE/0003 0x800af988): only matches that are drawn, none of a story */
	void MakeCardWithoutAStory(TConstArrayView<FSD2SeasonKindWeights> OtherWeights);

	/** FUN_800c1a6c: how much he would like to be in such a match, out of 100 */
	int32 LikesMatch(int32 Man, int32 Kind) const;
	/** what the season calls a match of this type about this title (0: about none). For some titles it is a kind of its own */
	int32 KindFor(const USD2MatchTypeData& Type, int32 Title) const;
	/** FUN_800c3a00, FUN_800b2c8c: which of its men are played by players */
	void SetPlayers(FSD2CardMatch& Match) const;

	// ------------------------------------------------------------------------------------------------ results (SD2SeasonResults.cpp)

	/** FUN_800adf04: who has won a match of the card, and who has lost it (Card.Winner, Card.Loser; Nobody = there is no winner) */
	void Load(int32 Match);
	/** FUN_800b084c: 1 = he has won the first match of the card he was in, -1 = lost, 0 = neither */
	int32 WonOrLost(int32 Man) const;
	/** FUN_800b307c: the winner and the loser of the match change places */
	void SwapWinner(int32 Apart);
	/** FUN_800d4fa4: the next match is set up, before its bell or before somebody decides it: its music (FUN_800cb218) */
	void SetUp();
	/** FUN_800d536c: nobody wants to see the match: who wins it (Card.Result and the places after it) */
	void Decide();
	/** FUN_800d4aa8: the match is over: how it ended goes on the card */
	void PutResult();
	/** FUN_800b2454, FUN_800b25bc: a match is over: the pool, the event's commands */
	void AfterMatch(int32 Match);
	/** the fight out of a scene is over (Card.Result and the places after it). In the ring it counts for the rankings */
	void AfterFight();
	/** FUN_800d1398: the show is over: the rankings */
	void AfterShow();
	/** FUN_800d5f08: the room a match without a ring begins in, by its place in the list of arenas */
	int32 DrawRoom();
	/** FUN_800befec: who would run in for the two men of the match that begins now, if the OPTIONS let him (Card.Helpers) */
	void DrawHelpers();

private:

	/** what the season knows of a man, by the place of his number */
	struct FMan
	{
		int32 Number = -1;
		int32 Class = 0;
		bool bNever = false;
		bool bUnlocked = false;
		const USD2WrestlerData* Wrestler = nullptr;
		/** by the places of the kinds of match */
		TArray<int32> Likes;
	};
	TArray<FMan> Men;
	int32 FirstCreated = 0;
	int32 NumCreated = 0;
	/** the titles the kinds of match are for, or whose first contender wants them, by numbers (0 = none) */
	struct FKind
	{
		int32 Title = 0;
		int32 ForContenderOf = 0;
	};
	TArray<FKind> Kinds;
	/** the titles only hardcore matches are about */
	TArray<int32> HardcoreTitles;
	/** who is where nobody was found */
	int32 StandIn = 0;
	/** the number after those of the wrestlers: nobody has it, but SD2's pool has a place for it */
	int32 NobodysNumber = 0;

	/** puts the card of a show together (SD2SeasonCard.cpp) */
	class FCardMaker;
	friend class FCardMaker;

	const FMan* FindMan(int32 Man) const { const int32 i = IndexOf(Man); return Men.IsValidIndex(i) ? &Men[i] : nullptr; }
	const FSD2SeasonCreated* FindCreated(int32 Man) const;
	/** he is not one of those who are in no ranking */
	bool IsRanked(int32 Man) const;
	/** 0 a man, 1 a woman, 2 a woman who fights the men */
	int32 SexOf(int32 Man) const;
	bool IsLight(int32 Man) const;
	bool IsFriendOf(int32 Man, int32 CreatedMan) const;
	bool IsFoeOf(int32 Man, int32 CreatedMan) const;
	/** whoever of Foley's other names stays away for the one he goes by */
	bool GivesWayToFoley(int32 Man) const;
	/** he goes by another name now: the rankings and the pool know him by it, and so do the stories. (Where all of
	 *  his names are there from the start: in SmackDown! 2 he gets the next one when it is unlocked) */
	void NameFoley();
	bool IsFoley(int32 Man) const;
	int32 ClassOf(int32 Man) const;

	/** the points of one man for something (FSD2PersonPoints); everything SD2 looks at */
	int32 PointsOf(const FSD2PersonPoints& Points, int32 Man, int32 He, bool bInverse, bool bAnywhere) const;
	/** FUN_800bf3bc: one of them by their points, -1 = nobody has any, or none was found */
	int32 DrawByPoints(TConstArrayView<int32> Points);
	/** FUN_800bea30: the same for helpers */
	int32 DrawHelper(TConstArrayView<int32> Points);

	/** FUN_800aea1c, FUN_800ae480: he can be in this role besides the others */
	bool CanBe(ESD2SeasonRole Role, int32 Man) const;
	void DealHero();
	void DealRival();
	void DealBoss();
	void DealContender();
	void DealStar();
	void DealLady();
	void DealOther();
	void DealOthersRival();

	/** FUN_800af268 */
	static bool AllDifferent(TConstArrayView<int32> Who);
	/** FUN_800b1efc: whom the event sends into the scene; Sent: nobody for the places it says nothing about. False = there is no such person */
	bool FillFromEvent(const FSD2SeasonEventScene& Row, TArrayView<int32> Sent);
	/** FUN_800b2090: the scene's own people for the places that are left */
	bool FillFromStaging(const FSD2StagingRow& Row, TArrayView<int32> Sent);
	/** Man is a person of a scene, or of a match: is somebody else he already? */
	static bool IsTwice(TConstArrayView<int32> Who, int32 Place);
	bool Fits(const FSD2SceneFit& Fit, int32 Man) const;
	/** somebody comes into the game */
	void Unlock(int32 Man);
	/** the people of one of the event's matches; Draft: the card's match they are noted in on the way. True = they are complete */
	bool FillMatch(const FSD2SeasonEventMatch& Match, TArrayView<int32> Who, FSD2CardMatch* Draft);
	/** FUN_800aed50: the card of the show */
	void MakeCard();
	/** the event that follows, or happens now */
	void SetEvent(const TSoftObjectPtr<USD2SeasonEventData>& Event, const FSD2SeasonCondition& Reason);
	/** FUN_800d5d44: what a skipped match is decided by */
	int32 StrengthOf(int32 Man);
	/** FUN_800d5954, FUN_800d59f4: of two places of the match */
	int32 Stronger(int32 PlaceA, int32 PlaceB);
	int32 Weaker(int32 PlaceA, int32 PlaceB);
	/** FUN_800d5a94, FUN_800d5b78: one man against two or three: who wins */
	int32 OneAgainst(int32 Alone, TConstArrayView<int32> Others);
	/** FUN_800b1868 */
	template <typename T> const T& OneOf(const TArray<T>& List) { return List[Rng.Next() % List.Num()]; }
};
