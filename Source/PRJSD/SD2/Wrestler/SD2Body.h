// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Codes.h"

struct FSD2Fighter;
struct FSD2Prop;

/** The flag bits of a wrestler (+0xAC) or a thing (+0x20) */
namespace SD2Flags
{
	constexpr uint32 Solid = 0x1;               // takes part in body collision; a thing without it is not drawn either
	constexpr uint32 StrikesOn = 0x2;           // still strikes, but no longer with a volume of its own (event 6D)
	constexpr uint32 Grappled = 0x4;
	constexpr uint32 FromAHeight = 0x8;         // dives off something else than the turnbuckle: no rope tracks (FUN_800472D4), no snap to the corner
	constexpr uint32 Attacking = 0x10;          // attack window / running: smaller body
	constexpr uint32 Corner = 0x20;             // no body push
	constexpr uint32 RopePass = 0x80;           // passing rope RopeSide: no boundary across it
	constexpr uint32 RopeIsX = 0x100;           // that rope runs along z (sides 1 / 3)
	constexpr uint32 StunFrozen = 0x200;        // stun counter paused
	constexpr uint32 SubHold = 0x400;           // holding a submission (set at the move start)
	constexpr uint32 PinHold = 0x800;           // holding a pin (event 51 0b); the referee counts it
	constexpr uint32 HoldEnded = 0xC00;         // the referee ended the pin: the pinner lets go
	constexpr uint32 NoBoundary = 0x1000;       // no ring boundary at all
	constexpr uint32 LiesStill = 0x2000;        // on his way up from the floor, still as good as lying
	constexpr uint32 NotToBeGrabbed = 0x8000;   // no hold on him
	constexpr uint32 Homing = 0x40000;          // a dive that turns after his target
	constexpr uint32 OffTheTop = 0x100000;      // on the top rope: a hold brings him down from there
	constexpr uint32 Immovable = 0x400000;      // nothing pushes it
	constexpr uint32 HeldDown = 0x800000;       // (base flags) a finisher off the top is coming down on him: he stays where he is
	constexpr uint32 NoCollide = 0x1000000;     // pushes nobody
	constexpr uint32 SmallBody = 0x8000000;
	constexpr uint32 Unreversible = 0x20000;      // dives / rope moves cannot be countered
	constexpr uint32 FreeToMove = 0x80000;        // counts as standing: he can walk out of the motion
	constexpr uint32 TurnToTarget = 0x20000000;   // turns to his target at the head of the next frame
	constexpr uint32 Reversible = 0x200000;       // this motion can counter a grapple (Square in time)
	constexpr uint32 Ballistic = 0x40000000;      // airborne variant 111: falling under gravity
	constexpr uint32 SpecialBurned = 0x10000000;  // the victim spent a special: this move's damage events do nothing
}

/**
 *  What a wrestler and a thing have in common: the body the game pushes about (the collision object at W+0x12C and item+0xA0, and its
 *  manager *0x8008BD10, FUN_8001E1F8). Up to four balls and a centre; walls, ropes and other bodies move it. Two bodies can be linked
 *  (a hold, a man on a table, a chair in his hands): they don't push each other, and what pushes one moves the other.
 */
struct PRJSD_API FSD2Body
{
	FSD2Body() = default;
	/** a copy is linked to nobody */
	FSD2Body(const FSD2Body& Other) { CopyBody(Other); }
	FSD2Body& operator=(const FSD2Body& Other)
	{
		if (this != &Other)
		{
			Unlink();
			CopyBody(Other);
		}
		return *this;
	}
	virtual ~FSD2Body() { Unlink(); }

	virtual FSD2Fighter* AsMan() { return nullptr; }
	virtual FSD2Prop* AsThing() { return nullptr; }

	/** SD2Flags */
	uint32 Flags = SD2Flags::Solid;
	/** SD2Location */
	uint8 Location = SD2Location::Ring;
	/** The match area's floor boundaries and apron (null = the game's stage 0 list) */
	const struct FSD2Arena* Arena = nullptr;
	/** HELL IN A CELL (rule C9): the cell's doors / roof (SD2Cell.h); null in any other match */
	struct FSD2Cell* Cell = nullptr;

	/** the body centre: a man's first ball, the place of a thing's model */
	FVector Centre = FVector::ZeroVector;
	FVector Spheres[4];
	int32 SphereR[4] = {};
	int32 NumSpheres = 0;
	int32 BodyRadius = 0;

	/** Its turn: the match goes through everything in the order it was made. 0 = there when it began */
	int32 Entered = 0;                     // in the push: the things before the men
	int32 Made = 0;                        // in the handlers, the late steps and the contacts
	void Enter() { Entered = Made = NextTurn(); }
	/** behind everything that is there */
	static int32 NextTurn()
	{
		static int32 Newest = 0;
		return ++Newest;
	}

	// ---- what the last push did (cleared at its start)
	bool bRopeContact = false;             // +0x163: the ring's ropes held him
	bool bApronContact = false;            // +0x160: the solid apron
	bool bRoofHoleContact = false;         // +0x164: the edge of the hole in the cell roof
	uint8 WallId = 0;                      // +0x161: a wall (1 on the ring stages; the backstage ledges 3..7)
	bool bSlantedWall = false;             // a wall that SD2 does not say anything about: the corners of the arena
	FVector2D PushAccum = FVector2D::ZeroVector;   // +0x150 / +0x154: every push together (x, z)

	// ---- links (FUN_8001DAA8 / FUN_8001DB3C / FUN_8001DBA0 / FUN_8001DC44), oldest first. The same two can be linked twice: then
	//      a push is passed on twice, as in the game
	TArray<FSD2Body*, TInlineAllocator<4>> Links;
	void Link(FSD2Body& Other)
	{
		Links.Add(&Other);
		Other.Links.Add(this);
	}
	bool IsLinked() const { return Links.Num() > 0; }
	bool IsLinkedTo(const FSD2Body* Other) const { return Links.ContainsByPredicate([Other](const FSD2Body* B) { return B == Other; }); }
	/** from everything */
	void Unlink();

	/** the arena has a lower level: only there a body moves although what it hangs on is bolted */
	bool HasPit() const;

	/** the height of a location's floor: the mat, an area's lower level, the cell's roof (in SD2 a thing that is let go up there falls
	 *  through it), else 0 */
	int32 FloorAt(uint8 InLocation) const;

	/** FUN_8001DDB8: it moves, and so does everything it is linked to (bShare). Nothing does when it is bolted */
	void Push(const FIntVector& V, bool bShare = true);

	/** FUN_8001E1F8: the push of a frame. Bodies against bodies, then everybody back between the walls */
	static void Resolve(const TArray<FSD2Body*>& Bodies);

protected:
	/** the anchor moves with the body */
	virtual void MoveAnchor(const FIntVector& V) {}
	/** the side of the ring whose rope he is passing */
	virtual int32 PassingSide() const { return 0; }

private:
	void CopyBody(const FSD2Body& O);
	/** FUN_8001DF94: another body's push */
	void PushOff(int32 X, int32 Z);
	/** the stage's walls against one of its balls (FUN_800368D0 / FUN_800366C8 / FUN_80036A84 / FUN_80036B58) */
	FIntVector BoundaryPush(int32 Ball);
};
