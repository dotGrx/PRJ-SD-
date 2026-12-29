// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2MoveData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "SD2MoveData"

FSD2MoveAttr FSD2MoveCombat::ToAttr(int32 Motion) const
{
	// attr0 bits 16..31: 0-1 style, 2 knock-out, 3 hard reaction, 4-6 full stun, 7 submission, 8 set on exactly the
	// submissions, 9-14 stun power; attr1: 0-5 spark, then 6 bits each head / body / arms / legs
	FSD2MoveAttr A;
	A.Id = Motion;
	A.Flags = uint16((int32(Style) & 3) | (bCanKnockOut ? 0x4 : 0) | (bHardReaction ? 0x8 : 0) | ((FullStun & 7) << 4)
		| (bSubmission ? 0x180 : 0) | ((StunPower & 0x3F) << 9));
	A.Extra = uint32(HitSpark & 0x3F) | (uint32(HeadDamage & 0x3F) << 6) | (uint32(BodyDamage & 0x3F) << 12)
		| (uint32(ArmDamage & 0x3F) << 18) | (uint32(LegDamage & 0x3F) << 24);
	A.HitSound = uint8(HitSound);
	A.Damage = uint8(Rating);
	return A;
}

FSD2MoveCombat FSD2MoveCombat::FromAttr(const FSD2MoveAttr& A)
{
	FSD2MoveCombat C;
	C.Style = ESD2MoveStyle(A.Category());
	C.bCanKnockOut = A.IsKOCapable();
	C.bHardReaction = A.IsHeavy();
	C.FullStun = (A.Flags >> 4) & 7;
	C.bSubmission = A.IsSubmission();
	C.StunPower = A.StunPower();
	C.HitSpark = A.Spark();
	C.HeadDamage = A.PartDamage(0);
	C.BodyDamage = A.PartDamage(1);
	C.ArmDamage = A.PartDamage(2);
	C.LegDamage = A.PartDamage(3);
	C.HitSound = A.HitSound;
	C.Rating = A.Damage;
	return C;
}

const USD2MoveData* USD2MoveLibrary::FindMove(int32 Motion) const
{
	const TObjectPtr<USD2MoveData>* Found = Moves.FindByPredicate([Motion](const USD2MoveData* M) { return M && M->Motion == Motion; });
	return Found ? Found->Get() : nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2MoveData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	if (Motion <= 0 || Motion >= 0x4000)
	{
		Context.AddError(LOCTEXT("NoMotion", "The move has no motion."));
		bOk = false;
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoName", "The move has no name."));
		bOk = false;
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}

EDataValidationResult USD2MoveLibrary::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	TMap<int32, FString> Seen;
	auto Add = [&](int32 Motion, const FString& Name)
	{
		if (const FString* Other = Seen.Find(Motion))
		{
			Context.AddError(FText::Format(LOCTEXT("Twice", "{0} and {1} have a combat record for the same motion ({2})."),
				FText::FromString(*Other), FText::FromString(Name), FText::AsNumber(Motion)));
			bOk = false;
			return;
		}
		Seen.Add(Motion, Name);
	};
	for (int32 i = 0; i < Moves.Num(); ++i)
	{
		if (!Moves[i])
		{
			Context.AddError(FText::Format(LOCTEXT("Empty", "Entry {0} of the move list is empty."), FText::AsNumber(i)));
			bOk = false;
			continue;
		}
		Add(Moves[i]->Motion, Moves[i]->GetName());
	}
	for (const FSD2MotionCombat& R : OtherMotions)
	{
		Add(R.Motion, R.Note);
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif

#undef LOCTEXT_NAMESPACE
