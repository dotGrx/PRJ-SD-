// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2ObjectPass.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Arena/SD2Prop.h"

FSD2ObjectPass::FContact::FContact(FSD2Fighter* InMan, FSD2Prop* InProp, bool bInAttack)
	: Man(InMan), Prop(InProp), bAttack(bInAttack), Made(InMan ? InMan->Made : InProp ? InProp->Made : 0)
{
}

const void* FSD2ObjectPass::FContact::Owner() const
{
	// a man's slot; an item's is its holder's, and stays so after a throw; else 5, nobody
	return Man ? (const void*)Man : (bAttack && Prop) ? (const void*)Prop->Holder : nullptr;
}

void FSD2ObjectPass::SetFighters(const TArray<FSD2Fighter*>& InSlotOrder)
{
	Fighters = InSlotOrder;
	Order.RemoveAll([this](const FSD2Fighter* F) { return !Fighters.Contains(F) || F->Made > Newest; });
	for (FSD2Fighter* F : Fighters)
	{
		F->Pass = this;
		if (!Order.Contains(F))
		{
			// (two who come in the same frame: the first who was made first)
			const int32 After = Order.IndexOfByPredicate([this, F](const FSD2Fighter* O) { return O->Made > Newest && O->Made > F->Made; });
			Order.Insert(F, After == INDEX_NONE ? Order.Num() : After);
		}
	}
	for (const FSD2Fighter* F : Fighters)
	{
		Newest = FMath::Max(Newest, F->Made);
	}
}

void FSD2ObjectPass::SetOrder(const TArray<FSD2Fighter*>& InOrder)
{
	Order = InOrder;
	for (const FSD2Fighter* F : Order)
	{
		Newest = FMath::Max(Newest, F->Made);
	}
}

TArray<FSD2Prop*> FSD2ObjectPass::Things() const
{
	TArray<FSD2Prop*> R = Fighters.Num() && Fighters[0]->Props ? *Fighters[0]->Props : TArray<FSD2Prop*>();
	R.Remove(nullptr);
	R.StableSort([](const FSD2Prop& A, const FSD2Prop& B) { return A.Made < B.Made; });
	return R;
}

void FSD2ObjectPass::TickThings()
{
	for (FSD2Prop* P : Things())
	{
		P->GameFrame(Fighters);
	}
}

void FSD2ObjectPass::Think(TFunctionRef<void(FSD2Fighter&)> StepMan)
{
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		StepMan(*Order[i]);
	}
}

void FSD2ObjectPass::PairStarted(const FSD2Fighter& Attacker, const FSD2Fighter& Victim)
{
	const int32 A = Order.IndexOfByPredicate([&Attacker](const FSD2Fighter* F) { return F == &Attacker; });
	const int32 V = Order.IndexOfByPredicate([&Victim](const FSD2Fighter* F) { return F == &Victim; });
	if (A != INDEX_NONE && V != INDEX_NONE && V < A)
	{
		Order.Swap(A, V);
	}
}

void FSD2ObjectPass::Finish(TFunctionRef<void()> Stage)
{
	if (Fighters.Num() == 0)
	{
		return;
	}
	const TArray<FSD2Prop*> All = Things();
	FSD2Fighter::ResolveCollisions(Fighters, Fighters[0]->Props ? *Fighters[0]->Props : All);
	for (FSD2Fighter* F : Fighters)
	{
		F->TickAlignTask();
		F->TickDivers();
	}
	// the last steps, everything in the order it was made: the stage, what stands in the arena, the men, the weapons they brought, then
	// whatever and whoever came during the match
	TArray<FContact> Late;
	Late.AddDefaulted_GetRef().Made = StageMade;
	for (FSD2Prop* P : All)
	{
		Late.Add({ nullptr, P, false });
	}
	for (FSD2Fighter* F : Fighters)
	{
		Late.Add({ F, nullptr, false });
	}
	Late.StableSort([](const FContact& A, const FContact& B) { return A.Made < B.Made; });
	TMap<const FSD2Prop*, int32> Seen;
	for (const FContact& C : Late)
	{
		if (C.Man)
		{
			C.Man->LateStep();
		}
		else if (!C.Prop)
		{
			Stage();
		}
		else if (C.Prop->Made == C.Made)
		{
			Seen.Add(C.Prop, C.Made);
			C.Prop->LateStep();
		}
	}
	// what somebody has made meanwhile (a crash shook it off the wall) is behind them all and has its turn too
	for (FSD2Prop* P : Things())
	{
		const int32* Turn = Seen.Find(P);
		if (!Turn || *Turn != P->Made)
		{
			P->LateStep();
		}
	}
	for (FSD2Prop* P : All)
	{
		P->LastStep();
	}
	for (FSD2Fighter* F : Fighters)
	{
		F->bPadShakes = false;                                   // 0x8008BDCC: from the contacts until here
	}
	Contacts(All);
}

TArray<int32> FSD2ObjectPass::GetContacts(const TArray<FSD2Prop*>& Things) const
{
	TArray<int32> R;
	for (const FContact& C : List)
	{
		const int32 Base = C.IdleOne ? Idle : C.Man ? Fighters.IndexOfByKey(C.Man) : 0x100 * (Things.IndexOfByKey(C.Prop) + 1);
		R.Add(Base | (C.bAttack ? 0x10 : 0));
	}
	return R;
}

void FSD2ObjectPass::SetContacts(const TArray<int32>& Numbers, const TArray<FSD2Prop*>& Things)
{
	List.Reset();
	const TArray<FSD2Prop*> All = this->Things();
	FSD2Prop* const* Stand = All.FindByPredicate([](const FSD2Prop* P) { return P->NumIdleContacts() > 0; });
	int32 Idles = 0;
	for (const int32 N : Numbers)
	{
		if (N == Idle)
		{
			if (Stand)
			{
				List.Add_GetRef({ nullptr, *Stand, false }).IdleOne = ++Idles;
			}
			continue;
		}
		const int32 k = N >= 0x100 ? (N >> 8) - 1 : N & 0xF;
		const FContact C(N < 0x100 && Fighters.IsValidIndex(k) ? Fighters[k] : nullptr, N >= 0x100 && Things.IsValidIndex(k) ? Things[k] : nullptr, (N & 0x10) != 0);
		if (C.Man || C.Prop)
		{
			List.Add(C);
		}
	}
}

void FSD2ObjectPass::ForgetThings()
{
	List.RemoveAll([](const FContact& C) { return !C.Man; });
}

TArray<FSD2ObjectPass::FContact> FSD2ObjectPass::Gather(const TArray<FSD2Prop*>& Things)
{
	// the list keeps its shuffled order; what is new comes at the end, in the order it was made: each man's attack, then his body; the items
	TArray<FContact> Want;
	for (FSD2Fighter* F : Fighters)
	{
		Want.Add({ F, nullptr, true });
		Want.Add({ F, nullptr, false });
	}
	for (FSD2Prop* P : Things)
	{
		for (int32 i = 1; P && i <= P->NumIdleContacts(); ++i)
		{
			Want.Add_GetRef({ nullptr, P, false }).IdleOne = i;
		}
		if (P && P->HasContact())
		{
			Want.Add({ nullptr, P, true });
			if (P->HasContactBody())
			{
				Want.Add({ nullptr, P, false });
			}
		}
	}
	Want.StableSort([](const FContact& A, const FContact& B) { return A.Made < B.Made; });
	for (const FContact& C : Want)
	{
		List.AddUnique(C);
	}
	return Want;
}

void FSD2ObjectPass::Contacts(const TArray<FSD2Prop*>& Things)
{
	const TArray<FContact> Want = Gather(Things);
	const int32 N = List.Num();
	if (N > 1)
	{
		FSD2Rng& Rng = Fighters[0]->SharedRng ? *Fighters[0]->SharedRng : OwnRng;
		const int32 A = Rng.Next() % N;
		const int32 B = Rng.Next() % N;
		List.Swap(A, B);
	}
	// what is gone since the last frame has still been shuffled with the others (FUN_8001B158 comes after it)
	List.RemoveAll([&Want](const FContact& C) { return !Want.Contains(C); });

	const TArray<FContact> Now = List;
	for (int32 i = 0; i < Now.Num(); ++i)
	{
		for (int32 j = i + 1; j < Now.Num(); ++j)
		{
			if (!Now[i].IdleOne && !Now[j].IdleOne && Now[i].bAttack != Now[j].bAttack && Now[i].Owner() != Now[j].Owner())
			{
				Touch(Now[i].bAttack ? Now[j] : Now[i], Now[i].bAttack ? Now[i] : Now[j]);
			}
		}
	}
}

void FSD2ObjectPass::Touch(const FContact& Body, const FContact& Attack)
{
	const TArray<FSD2Sphere>& Hurt = Body.Man ? Body.Man->HurtVolumes : Body.Prop->BodyVolume;
	const TArray<FSD2Sphere>& Atk = Attack.Man ? Attack.Man->AttackVolumes : Attack.Prop->AttackVolume;
	if (Hurt.Num() == 0 || Atk.Num() == 0)
	{
		return;
	}
	FVector Contact = FVector::ZeroVector;
	const int32 Part = FSD2Fighter::TouchParts(Hurt, Atk, Contact);
	if (Part < 0)
	{
		return;
	}
	// he is on the list before the callback looks at him: whatever it decides, this window does not touch him again
	FSD2TouchList& Seen = Attack.Man ? Attack.Man->Touched : Attack.Prop->TouchedMen;
	if (!Seen.Add(Body.Man ? (const void*)Body.Man : (const void*)Body.Prop))
	{
		return;
	}
	if (!Body.Man)
	{
		if (FSD2Fighter* By = Attack.Man ? Attack.Man : Attack.Prop->Holder)
		{
			Body.Prop->OnTouched(*By, Fighters);
		}
	}
	else if (Attack.Man)
	{
		Attack.Man->OnTouch(*Body.Man, Contact, (uint8)(1 << Part));
	}
	else
	{
		Attack.Prop->OnTouchedMan(*Body.Man, Contact, (uint8)(1 << Part));
	}
}
