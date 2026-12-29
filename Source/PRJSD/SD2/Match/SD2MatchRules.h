// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2MatchRules.generated.h"

/** What a man does in the match. The order is SD2's (setup slot +1, wrestler +0x47C). */
UENUM(BlueprintType)
enum class ESD2MatchRole : uint8
{
	Wrestler,
	/** Referee of the match: counts, cannot be beaten. */
	Referee,
	/** Stands at the ringside for his man. */
	Manager,
	/** Not there at the bell: runs in during the match. */
	ComesLater,
};

/** What a match has counted about a man when it is over (0x80096388, ten bytes for each). The audience of a P.P.V. looks at it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchDeeds
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 HitsTaken = 0;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 SpecialsUsed = 0;

	/** He was beaten while his own special was still fresh. */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 BeatenWithASpecial = 0;

	/** He has beaten somebody while his was. (SmackDown! 2 meant to count this one, RE/original_bugs.md) */
	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 WonWithASpecial = 0;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 PinsLetGo = 0;

	UPROPERTY(BlueprintReadWrite, Category="SD2")
	int32 ThingsPickedUp = 0;
};

/** Where a pin counts. */
UENUM(BlueprintType)
enum class ESD2FallRule : uint8
{
	/** There are no pins. */
	None,
	InTheRing,
	Anywhere,
};

/** A corner of the ring as the camera sees it. The order is SD2's: a corner lies between the side with its number and the next one. */
UENUM(BlueprintType)
enum class ESD2RingCorner : uint8
{
	NearLeft,
	FarLeft,
	FarRight,
	NearRight,
};

/** Partners on the apron: where they wait, how far they reach, how long a player keeps the man he tagged out (USD2TagFeature). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TagRules
{
	GENERATED_BODY()

	/** The corner the first team's partner waits at. He stands at the side of the ring that has the corner's number: left, or right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners")
	ESD2RingCorner FirstTeam = ESD2RingCorner::FarLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners")
	ESD2RingCorner SecondTeam = ESD2RingCorner::NearRight;

	/** From here on along the ropes a man is at a corner (PS1 units from the middle of that side; the posts stand at 2880). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners", meta=(ClampMin=0))
	int32 CornerFrom = 1800;

	/** The man on the apron holds out his hand: he touches a partner who is nearer than this (PS1 units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 Reach = 1000;

	/** Somebody sits in a corner and is grabbed for a move: a partner on the apron who is nearer than this comes in and helps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 DoubleTeamReach = 2500;

	/** So many game frames (30 a second) a player keeps the man he has tagged out, to walk him back to the apron. Then the
	 *  computer has him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 PlayerKeepsHim = 300;

	/** The same for the partner who has to leave the ring at the bell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 PlayerKeepsHimAtTheBell = 10;

	/** the number of a team's corner */
	int32 CornerOf(int32 Team) const { return int32(Team == 0 ? FirstTeam : SecondTeam); }

	/** the corner a man at a side of the ring is at, -1 = he is somewhere along it */
	int32 CornerAt(int32 Side, int32 X, int32 Z) const;
};

/**
 *  The rules of a match. The simulation, the referee, the CPU players and the HUD read them and nothing else, so a new kind
 *  of match is a new combination of rules: a match type asset holds the ones below that can be edited, its features (a cage,
 *  a ladder, tag teams) add theirs when the match is set up.
 *
 *  SD2 keeps the same rules as 27 bytes at 0x800808B4 (one row per match type in a table of the menus); ToBlock and FromBlock
 *  translate, for the tests and for comparing with the real game.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchRules
{
	GENERATED_BODY()

	/** Where a pin counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	ESD2FallRule Falls = ESD2FallRule::Anywhere;

	/** A man can be knocked out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bKnockOuts = true;

	/** A man can give up in a hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bSubmissions = true;

	/** A hold or a pin is broken at the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bRopeBreaks = true;

	/** The referee counts a man out who stays outside the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bRingOutCount = true;

	/** Who hits his opponent with a thing or goes for the referee loses, and so does he whose manager lays hands on the opponent. Not a rule
	 *  of SmackDown! 2: it has no byte in its block. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bDisqualification = false;

	/** Nobody can leave the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bNoExits = false;

	/** With more than two men the first decision ends the match. Off: a beaten man is out and the others go on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bFirstFallWins = false;

	/** Length of the match, 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules", meta=(ClampMin=0, Units="min"))
	int32 Minutes = 0;

	// ---- the rules that come with a feature of the match (SD2MatchFeature.h)

	/** Teams take turns: the partner waits on the apron. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bTag = false;

	/** ...and how that goes. */
	UPROPERTY(BlueprintReadOnly, Category="Rules", meta=(ScriptName="TagRules"))
	FSD2TagRules Tag;

	/** One against several. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bHandicap = false;

	/** A beaten man is out of the match but stays at the ringside. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bElimination = false;

	/** Whoever goes over the top rope is out. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bOverTheTop = false;

	/** There is a cage or a cell around the ring: other rope moves, no ring steps. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bCage = false;

	/** Hell in a Cell: doors, climbing, the roof. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bCell = false;

	/** The man whose casket is closed loses. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bCasket = false;

	/** The man who says "I quit" into the microphone loses. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bIQuit = false;

	/** The man who goes through a table loses. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bTables = false;

	/** The title hangs over the ring: whoever takes it down wins. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bLadder = false;

	/** Tables, ladders and chairs. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bTlc = false;

	/** Everybody brings his own weapon, more lie under the ring, no ring steps. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bHardcore = false;

	/** The doors to the backstage areas are open. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bExits = false;

	/** A decision does not end the match, time does. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bContinuous = false;

	/** Every fall counts for the man who won it. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bFallsScore = false;

	/** Only the holder of the title can lose a fall, whoever beats him holds it, the holder at the end wins. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bTitleHolder = false;

	/** One man against one opponent after another. */
	UPROPERTY(BlueprintReadOnly, Category="Rules")
	bool bSlobber = false;

	/** the stage the match is on now (0x80080900) */
	int32 Stage = 0;

	static const FSD2MatchRules& Default();

	/** SD2's 27 bytes. Two of them have no reader in the match and are not kept: 9 and 26 come out as 0 */
	static constexpr int32 BlockSize = 27;
	static bool IsBlockByteUsed(int32 Index) { return Index != 9 && Index != 26; }
	TArray<uint8> ToBlock() const;
	static FSD2MatchRules FromBlock(TConstArrayView<uint8> Block);

	/** the corrections of the match start: a cell keeps everybody inside (FUN_80013A60), the over-the-top rule wins over
	 *  SLOBBER KNOCKER (FUN_80013770) */
	void Resolve();

	FString Describe() const;
};
