// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2CombatTuning.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult USD2CombatTuning::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&](bool bHas, const TCHAR* Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	Need(StickRules.Num() == 9, TEXT("The stick rules need nine rows: no direction, then the eight ways it can point."));
	for (int32 i = 0; i < StickRules.Num(); ++i)
	{
		Need(StickRules[i].Stick == (ESD2Stick)i, TEXT("The stick rules must stand in the order of the directions."));
	}
	Need(HoldRules.Num() == 5, TEXT("The hold rules need five rows: no direction, down, left, up, right."));
	for (int32 i = 0; i < HoldRules.Num(); ++i)
	{
		Need(HoldRules[i].Stick == (i == 0 ? ESD2Stick::None : (ESD2Stick)(2 * i - 1)), TEXT("The hold rules must stand in the order none, down, left, up, right."));
	}
	bOk &= HasListsLike(FSD2FightRules::StaticStruct(), &Rules, &GetDefault<USD2CombatTuning>()->Rules, Context);
	Need(WalkRules.Num() == 4, TEXT("The walk needs its four ways: forward, right, back, left."));
	for (int32 i = 0; i < WalkRules.Num(); ++i)
	{
		Need(WalkRules[i].Way == (ESD2WalkWay)i, TEXT("The walk rules must stand in the order forward, right, back, left."));
	}
	Need(RunStep > 0, TEXT("A run needs a speed."));
	Need(HeadTurn.Rate > 0, TEXT("A head needs a speed to turn at (HeadTurn)."));
	Need(LongWeaponSwings.Num() == 5, TEXT("There must be five swings of a long weapon: no direction, down, left, up, right."));
	Need(HurtShapes.Num() > 0 && AttackShapes.Num() > 0, TEXT("The hurt or attack shapes are missing."));
	Need(GrabReaches.Num() == 3, TEXT("There must be three grab reaches: standing, ground, running."));
	Need(DamageByAbility.Num() == 5, TEXT("The damage table needs a row for each offence from 1 to 5."));
	for (const FSD2DamageRow& R : DamageByAbility)
	{
		Need(R.Percent.Num() == 5, TEXT("Every damage row needs a value for each defence from 1 to 5."));
	}
	Need(WhipStun.Num() == 6, TEXT("The whip stun needs six steps."));
	Need(SideHitMotions.Num() == 4 && FrontHitMotions.Num() == 4 && KnockdownMotions.Num() == 3,
		TEXT("SD2 draws from 4 side hits, 4 front hits and 3 knockdowns: other counts change its random draws."));
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
