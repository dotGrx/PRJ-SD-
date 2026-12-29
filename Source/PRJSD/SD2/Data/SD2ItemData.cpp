// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2ItemData.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2GameData.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const USD2ItemData* USD2ItemLibrary::Find(int32 Number) const
{
	const TObjectPtr<USD2ItemData>* Item = Items.FindByPredicate([Number](const TObjectPtr<USD2ItemData>& I) { return I && I->Number == Number; });
	return Item ? Item->Get() : nullptr;
}

const USD2ItemData* USD2ItemLibrary::FindItem(int32 Number)
{
	const USD2ItemLibrary* Items = USD2GameData::GetItems();
	return Items ? Items->Find(Number) : nullptr;
}

const FSD2ItemHitShape* USD2ItemLibrary::FindHitShape(int32 Number, int32 Handling) const
{
	const USD2ItemData* Item = Find(Number);
	if (Item && Item->HitShape.Points.Num() > 0)
	{
		return &Item->HitShape;
	}
	return HitShapes.IsValidIndex(Handling) ? &HitShapes[Handling] : nullptr;
}

bool USD2ItemLibrary::HasItem(int32 Stage, const USD2ItemData* Item) const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (Item && Catalog && Catalog->HasArena(Stage))
	{
		for (const FSD2ArenaItems& A : ArenaItems)
		{
			if (A.Arena == Catalog->Arenas[Stage])
			{
				return A.Items.Contains(Item);
			}
		}
	}
	return Item != nullptr;
}

const USD2ItemData* USD2ItemLibrary::PickRandom(FSD2Rng& Rng, int32 Stage, const USD2ItemData* Except) const
{
	auto CanBe = [&](const FSD2RandomItem& R) { return R.Item && !R.bDrawAgain && R.Item != Except && HasItem(Stage, R.Item); };
	if (!RandomItems.ContainsByPredicate(CanBe))
	{
		return nullptr;
	}
	for (;;)
	{
		const FSD2RandomItem& R = RandomItems[Rng.Next() % RandomItems.Num()];
		if (CanBe(R))
		{
			return R.Item;
		}
	}
}

#if WITH_EDITOR
EDataValidationResult USD2ItemLibrary::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<int32> Numbers;
	for (const TObjectPtr<USD2ItemData>& I : Items)
	{
		bool bTaken = false;
		if (I)
		{
			Numbers.Add(I->Number, &bTaken);
		}
		if (!I || bTaken || !I->ActorClass)
		{
			Context.AddError(FText::FromString(!I ? FString(TEXT("an empty entry among the items"))
				: bTaken ? FString::Printf(TEXT("%s: another item has its number %d"), *I->GetName(), I->Number)
				: FString::Printf(TEXT("%s has no actor class: it cannot be put into a match"), *I->GetName())));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif
