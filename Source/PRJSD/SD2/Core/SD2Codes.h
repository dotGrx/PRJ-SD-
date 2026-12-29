// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

// The small numbers SD2 keeps about a man, by name. They are the original's own: recordings of it are compared with them.

/** Where a man or a thing is (W+0xA5, item+0x19) */
namespace SD2Location
{
	enum : uint8
	{
		Ring		= 0,	// the apron is part of it
		Ringside	= 1,
		Backstage	= 2,
		Pit			= 3,	// backstage, the lower part of the floor
		CellRoof	= 10,
	};
}

/** Whether a man is in the match (W+0xA6) */
namespace SD2Role
{
	enum : uint8
	{
		Legal		= 0,
		NotLegal	= 1,	// a partner on the apron, a manager, a helper, a referee
		Beaten		= 4,	// but still around
		Out			= 5,
	};
}

/** How a man was beaten (W+0xA7) */
namespace SD2Defeat
{
	enum : uint8
	{
		None		= 0,
		KnockedOut	= 1,
		GaveUp		= 2,
		Pinned		= 3,
		Escape		= 4,	// his opponent is out of the cage
		OverTheTop	= 5,
		Prize		= 6,	// his opponent has taken the title down
	};
}

/** What a man has done that the rules forbid. SmackDown! 2 has no fouls: they are there for matches with disqualifications. */
enum class ESD2Foul : uint8
{
	None,
	/** He hit his opponent with a thing. */
	WithAThing,
	/** A manager has hurt the opponent of his man. (Friends who run in may: the match has INTERFERENCE on then.) */
	Interference,
	/** He went for the referee. */
	AttackOnTheReferee,
};

/** What the referee does (R+0x18) */
namespace SD2RefereeState
{
	enum : int32
	{
		Watches		= 0,
		CountsAPin	= 1,
		CountsOut	= 4,
	};
}

/** Variants that mean the same in every motion (W+0x218) */
namespace SD2Variant
{
	enum : int32
	{
		HeGivesUp	= 100,	// the end of a hold in which he says so...
		HeDoesNot	= 101,	// ...or gets out of it
		TakeOff		= 110,	// thrown into the air
		Flies		= 111,
		Lands		= 112,
		OtherTake	= 200,	// the same hold in another way, by chance
	};
}

/** The motions are numbered by kind */
namespace SD2MotionNumber
{
	enum : int32
	{
		FirstMove	= 800,	// below: standing, running, lying, being hit
		FirstShow	= 7000,	// entrances and victories
	};
}
