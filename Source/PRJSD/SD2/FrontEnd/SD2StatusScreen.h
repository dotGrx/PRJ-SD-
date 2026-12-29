// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"

/** STATUS (StatusList_* 0x800bb7d4): everybody who is in the game, in the order of the roster. Whoever is something has another colour. */
class PRJSD_API FSD2StatusList : public FSD2SeasonScreen
{
public:
	explicit FSD2StatusList(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8 { Opens, Waits, Closes };
	EPhase Phase = EPhase::Opens;
	int32 PhaseFrame = 0;

	struct FMan
	{
		int32 Number = INDEX_NONE;
		FString Name;
		uint32 Colour = 0;
	};
	TArray<FMan> Men;
	/** the first name that can be seen, and how many further down the cursor is */
	int32 Top = 0, Row = 0;
	/** the names are so far from their places, and go on by so much a frame */
	int32 Offset = 0, Speed = 0;
	/** they fly: so many frames from there to their places; 0 = they are there */
	int32 Open = 0;
	int32 Frame = 0;
	bool bBack = false;
	TSharedPtr<FSD2MenuSprite> Glow;

	int32 LastTop() const;
	void Draw(FSD2MenuCanvas& C);
	void Input();
	void Go(int32 By);
};

/** The card of a man (Status_* 0x800bab80): two lines for everything he is. */
class PRJSD_API FSD2StatusCard : public FSD2SeasonScreen
{
public:
	explicit FSD2StatusCard(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

	struct FPair
	{
		FString First, Second;
	};
	/** Status_Collect 0x800bafa0: what somebody is; bWithPlayer: also whose man he is */
	static TArray<FPair> Collect(const FSD2SeasonContext& Ctx, int32 Man, bool bWithPlayer);

private:
	enum class EPhase : uint8 { Opens, Waits, Closes };
	EPhase Phase = EPhase::Opens;
	FString Name;
	TArray<FPair> Pairs;
	/** the first pair that can be seen */
	int32 Top = 0;
	int32 Offset = 0, Speed = 0;

	void Draw(FSD2MenuCanvas& C);
};
