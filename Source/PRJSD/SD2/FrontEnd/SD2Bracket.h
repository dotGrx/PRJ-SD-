// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"

struct FSD2BracketNode;
struct FSD2Tournament;
class USD2TournamentData;

/**
 *  The tree of a tournament (KING OF THE RING; FUN_800BB928 .. FUN_800BD00C, RE/kotr_findings.md): who meets whom, how far
 *  everybody has come, and what to do next: MATCH, SKIP or EXIT. When a match has just been decided its winner's tag moves on
 *  and the loser goes dark. What it looks like is in the tournament's asset (USD2TournamentData).
 */
class PRJSD_API FSD2BracketScreen
{
public:
	/** Moves: a winner's tag is on its way (without news the same frames pass) */
	enum class EPhase : uint8 { FlyIn, Moves, Main, Question, FlyOut, Finished };
	/** Back: to where the tournament was entered, only from a new one */
	enum class EResult : uint8 { None, Match, Skip, Exit, Back };

	EPhase Phase = EPhase::Finished;
	EResult Result = EResult::None;
	int32 PhaseFrame = 0;
	TArray<ESD2MenuSound> Sounds;
	FSD2MenuWorld World;
	FSD2MenuPad Pad;
	FSD2BallMenu Menu;
	FSD2MenuBox Box;

	/** News: who has just won and who has lost, by their places in the tournament (-1: nobody); bNew: it was drawn just now */
	void Begin(const FSD2MenuArt& InArt, const FSD2Tournament& Tournament, FIntPoint InNews, bool bInNew, FSD2MenuBackground& Bg);
	/** the same without a menu, for the tournament of a season (0x800cabcc): Cross goes on, and the players have the season's tags */
	void BeginToLookAt(const FSD2MenuArt& InArt, const FSD2Tournament& Tournament, FIntPoint InNews, TConstArrayView<TSoftObjectPtr<UTexture2D>> InPlayerTags,
		FSD2MenuBackground& Bg);
	/** one menu frame; false when nothing was drawn */
	bool Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	FString DebugState() const;

private:
	struct FMan
	{
		TSharedPtr<FSD2MenuText> Name;
		TSharedPtr<FSD2MenuBar> Underline;
		TSharedPtr<FSD2MenuSprite> Tag;
	};
	/** what lies above what */
	enum EDepth : int32 { DepthNames = 0x14, DepthTags = 0x14, DepthUnderlines = 0x1E, DepthTitle = 0x28, DepthMenu = 0x28, DepthLine = 0x32 };

	const FSD2MenuArt* Art = nullptr;
	const USD2TournamentData* Data = nullptr;
	TArray<FMan> Men;
	TArray<TSharedPtr<FSD2MenuSprite>> Plates;       // one for every node of the tree
	TSharedPtr<FSD2MenuText> Title;
	TSharedPtr<FSD2MenuBar> Line;
	TArray<EResult> Items;                           // what the items of the menu do
	FIntPoint News = FIntPoint(-1, -1);
	FIntPoint WinnersNextPlace = FIntPoint::ZeroValue;
	TArray<TSharedPtr<FSD2MenuSprite>> LosersPlates;
	bool bNew = false;
	bool bPlayersMatch = false;                      // SKIP asks first
	bool bOnlyToLookAt = false;
	TArray<TSoftObjectPtr<UTexture2D>> PlayerTags;

	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }
	void Leave(EResult With) { Result = With; Go(EPhase::FlyOut); }
	void Build(const FSD2MenuArt& InArt, const FSD2Tournament& Tournament, FIntPoint InNews);
	void FlyIn();
	void FlyOut();
	void MoveOn();
	void Input();
};
