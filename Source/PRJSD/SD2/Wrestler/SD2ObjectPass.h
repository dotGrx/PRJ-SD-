// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Wrestler/SD2Body.h"

struct FSD2Fighter;
struct FSD2Prop;

/** One point of a hit shape in PS1 world space: a box of half size Radius around Center */
struct FSD2Sphere
{
	FVector Center = FVector::ZeroVector;
	float Radius = 0.0f;
	uint8 Part = 0;
};

/** Whom an attack has touched since its window opened: four places, of which SD2 clears only the first three; a fifth body is not
 *  noted (FUN_8001BE2C, FUN_8001BE5C, FUN_80041100) */
struct FSD2TouchList
{
	const void* Bodies[4] = {};

	/** false: he is on it already */
	bool Add(const void* Body)
	{
		for (const void* B : Bodies)
		{
			if (B == Body)
			{
				return false;
			}
		}
		for (const void*& B : Bodies)
		{
			if (!B)
			{
				B = Body;
				break;
			}
		}
		return true;
	}
	void Clear() { Bodies[0] = Bodies[1] = Bodies[2] = nullptr; }
	int32 Num() const
	{
		int32 N = 0;
		for (const void* B : Bodies)
		{
			N += B ? 1 : 0;
		}
		return N;
	}
};

/**
 *  One game frame of the match's objects in SD2's order (FUN_8001A5EC, FUN_8001B3BC). Whoever runs a match calls, every frame: the CPUs;
 *  SetFighters and Think (the wrestlers' handlers); the referee and the clock; the things' handlers; Finish: the body push FUN_8001E1F8,
 *  the pair alignments, then everything's last step in the order it was made (the stage with its ring, exits and walls, the things, the men
 *  with damage, volumes and location; after a change of area the men come first), then the contacts FUN_8001B20C / FUN_8001AE04.
 *  It keeps what the game keeps between frames: the order the handlers run in and the order contacts are tested in.
 */
struct PRJSD_API FSD2ObjectPass
{
	/** the wrestlers of this frame in slot order; one who is new (or has come anew: FSD2Body::Enter) goes to the end of the handler order */
	void SetFighters(const TArray<FSD2Fighter*>& InSlotOrder);

	/** every wrestler's handler, by live index: a pair that starts may swap two of them while this runs, as in the game */
	void Think(TFunctionRef<void(FSD2Fighter&)> StepMan);

	/** the things' handlers (FUN_8002D764): the wrestlers' FSD2Fighter::Props, in the order they were made */
	void TickThings();

	/** the rest of the frame, after the referee and the things. Stage: what stands around them has its turn (FUN_80035808: the ring's mat
	 *  and ropes, the cage's walls; the exits FUN_80031E10; the title over the ring) */
	void Finish(TFunctionRef<void()> Stage = [] {});

	/** a new stage stands around them: its turn comes after everything that is there. The one the match began in had the first */
	void StageComes() { StageMade = FSD2Body::NextTurn(); }

	/** the things are gone, all at once and between two frames (another area, FUN_8001AA58) */
	void ForgetThings();
	/** and others are there */
	void NoteThings() { Gather(Things()); }

	/** FUN_8001B2F8: from now on the attacker's handler runs before the victim's */
	void PairStarted(const FSD2Fighter& Attacker, const FSD2Fighter& Victim);

	/** Testing: the stage's turn */
	int32 GetStage() const { return StageMade; }
	void PutStage(int32 Made) { StageMade = Made; }

	/** Testing: the order the men are handled in */
	void SetOrder(const TArray<FSD2Fighter*>& InOrder);
	const TArray<FSD2Fighter*>& GetOrder() const { return Order; }

	/** Testing: the contact list as numbers: a man's body = his place among the fighters, his attack | 0x10; a thing's attack = 0x110 |
	 *  0x100 * its place, its body without the 0x10; what only takes up room = Idle */
	static constexpr int32 Idle = 0x2000;
	TArray<int32> GetContacts(const TArray<FSD2Prop*>& Things) const;
	void SetContacts(const TArray<int32>& Numbers, const TArray<FSD2Prop*>& Things);

	/** how many contact bodies there are (the shuffle draws RAND() % this, twice a frame) */
	int32 NumContactBodies() const { return List.Num(); }

private:
	/** an entry of the contact list: a man's body or attack, a thing's attack, the ladder's body, something of the arena that only takes
	 *  up room (FSD2Prop::NumIdleContacts) */
	struct FContact
	{
		FSD2Fighter* Man = nullptr;
		FSD2Prop* Prop = nullptr;
		bool bAttack = false;
		int32 Made = 0;                                          // since when it is there: whoever comes anew gets new ones
		int32 IdleOne = 0;                                       // which of those it is, from 1; 0 = none of them
		FContact() = default;
		FContact(FSD2Fighter* InMan, FSD2Prop* InProp, bool bInAttack);
		/** the low half of the kind byte (+0x22): whose it is, null = nobody's */
		const void* Owner() const;
		bool operator==(const FContact& O) const { return Man == O.Man && Prop == O.Prop && bAttack == O.bAttack && Made == O.Made && IdleOne == O.IdleOne; }
	};
	/** the things of the match in the order they were made */
	TArray<FSD2Prop*> Things() const;
	void Contacts(const TArray<FSD2Prop*>& Things);
	/** whoever is new comes to the end of the contact list; gives what there is now */
	TArray<FContact> Gather(const TArray<FSD2Prop*>& Things);
	void Touch(const FContact& Body, const FContact& Attack);

	TArray<FSD2Fighter*> Fighters;
	TArray<FSD2Fighter*> Order;
	int32 Newest = 0;                                            // the last who came into it
	int32 StageMade = 0;                                         // the stage's turn, as FSD2Body::Made
	TArray<FContact> List;
	FSD2Rng OwnRng;
};
