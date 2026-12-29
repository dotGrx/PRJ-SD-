// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2Arrival.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Wrestler/SD2Fighter.h"

void FSD2Arrival::Start(FSD2Fighter& Man, const FSD2AisleEnd& From) const
{
	// what FUN_80018BAC (somebody runs in) and FUN_80019734 (the next opponent, the next man of the rumble) have in common
	using namespace SD2Flags;
	Man.Location = SD2Location::Ringside;
	Man.Loco.X = From.X;
	Man.Loco.Z = From.Z;
	Man.Loco.Facing = (int16)From.GetFacing();
	Man.AnchorY = 0;
	Man.Loco.RunLock = RunsFor;
	Man.PressLatch = 0;
	Man.bWhipped = false;
	Man.EntryTimer = ProtectedFor;
	++Man.Placements;
	if (bProtectedAllAlong || !SD2::HasOriginalFaults())
	{
		Man.BaseFlags |= Solid | Grappled | NoBoundary | Immovable;
	}
	Man.StartPlain(Motion);
	Man.BaseFlags |= Solid | NoBoundary;
	Man.Flags |= Solid | NoBoundary;
}

void FSD2Arrival::StartAtADoor(FSD2Fighter& Man, const FIntVector& At, int32 Facing, uint8 Location) const
{
	Man.PressLatch = 0;
	Man.bWhipped = false;
	Man.PutAt(At, Facing);                                       // (that takes away whoever is not in the match himself)
	Man.BaseFlags |= SD2Flags::Solid;
	Man.Location = Location;
	Man.StartPlain(Man.IdleMotion());
	Man.Flags |= SD2Flags::Solid;                                // from now on he is there
}

void FSD2Arrival::BringIn(FSD2Fighter& Man, const FSD2AisleEnd& From, int32 StartSpecials, int32 MaxSpecials, const FSD2Fighter& Before) const
{
	// FUN_80019734 once the new man is loaded (FUN_8001611C)
	Man.ControlType = ESD2MatchRole::Wrestler;
	Man.bHuman = false;
	Man.MatchRole = SD2Role::Legal;
	Man.Decided = SD2Defeat::None;
	Man.SpecialMaxStock = MaxSpecials;
	Man.SpecialStock = StartSpecials;
	Man.Enter();                                                 // his body is the last of all from now on
	Man.DropPose();
	Man.InheritFrom(Before);
	Start(Man, From);
}
