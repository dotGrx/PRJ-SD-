// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2ModelLight.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DataValidation.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Match/SD2MatchRules.h"

namespace
{
	TArray<FSD2Boundary> BoundariesOf(const TArray<FSD2ArenaBoundary>& Records)
	{
		TArray<FSD2Boundary> Out;
		Out.Reserve(Records.Num());
		for (const FSD2ArenaBoundary& R : Records)
		{
			Out.Add(R.ToBoundary());
		}
		return Out;
	}
}

FSD2Boundary FSD2ArenaBoundary::ToBoundary() const
{
	FSD2Boundary B;
	B.Kind = Kind;
	B.X0 = X0; B.Z0 = Z0; B.X1 = X1; B.Z1 = Z1;
	B.Angle = Angle;
	B.Id = (uint8)Id;
	B.bApronFlag = bApronFlag;
	return B;
}

bool USD2ArenaData::IsBarricadeStraight(const FSD2MatchRules& Rules)
{
	return Rules.bTag;                                           // FUN_80034454: record 1 of EMD 0x5A under C1
}

FSD2Arena USD2ArenaData::MakeArena(const FSD2MatchRules& Rules) const
{
	const bool bStraight = bHasRing && IsBarricadeStraight(Rules);
	FSD2Arena A;
	A.bHasRing = bHasRing;
	A.TablePlace = bStraight ? -1 : TablePlace;
	A.AislePlace = AislePlace;
	A.Raised = RaisedFloor;
	A.Floor = BoundariesOf(Boundaries);
	for (FSD2Boundary& B : A.Floor)
	{
		if (bStraight && B.Kind == ESD2BoundaryKind::KeepInside)
		{
			B.Z0 = StraightFloorEnd;                             // FUN_800368D0
		}
	}
	if (bHasRing)
	{
		A.Apron = Apron.ToBoundary();
	}
	A.Apron.Kind = ESD2BoundaryKind::Apron;
	if (bHasLowerLevel)
	{
		FSD2LowerLevel& L = A.Lower.Emplace();
		L.FromX = LowerLevel.FromX;
		L.BeforeZ = LowerLevel.BeforeZ;
		L.Depth = LowerLevel.Depth;
		L.LedgeX = LowerLevel.LedgeX;
		L.LedgeZ = LowerLevel.LedgeZ;
		L.OverTheEdge = BoundariesOf(LowerLevel.OverTheEdge);
		for (int32 i = 0; i < 2; ++i)
		{
			const FSD2ArenaLowerSide& Side = i == 0 ? LowerLevel.Left : LowerLevel.Right;
			L.Sides[i] = BoundariesOf(Side.Boundaries);
			L.SidesInTheAir[i] = BoundariesOf(Side.InTheAir);
		}
		for (const FSD2ArenaClimbRegion& R : LowerLevel.WaysUp)
		{
			FSD2ClimbRegion& C = L.WaysUp.AddDefaulted_GetRef();
			C.X = R.X; C.Z = R.Z; C.W = R.W; C.D = R.D; C.Facing = R.Facing;
		}
	}
	return A;
}

const FSD2ArenaItemType* USD2ArenaData::FindItemType(int32 Type) const
{
	return ItemTypes.FindByPredicate([Type](const FSD2ArenaItemType& T) { return T.Type == Type; });
}

TSoftObjectPtr<UStaticMesh> USD2ArenaData::FindPropMesh(int32 Type, int32 Record) const
{
	const FSD2ArenaPropMesh* Found = PropMeshes.FindByPredicate([&](const FSD2ArenaPropMesh& P) { return P.Type == Type && P.Record == Record; });
	return Found ? Found->Mesh : nullptr;
}

int32 USD2ArenaData::RegionOf(int32 X, int32 Z) const
{
	return CpuMap.IndexOfByPredicate([&](const FSD2ArenaRegion& R) { return R.Contains(X, Z); });
}

const USD2ArenaCatalog* USD2ArenaCatalog::Get()
{
	const USD2GameData* Data = USD2GameData::Get();
	return Data ? Data->Arenas.Get() : nullptr;
}

bool USD2ArenaCatalog::HasRing(int32 Number) const
{
	const USD2ArenaData* D = FindArena(Number);
	return D && D->bHasRing;
}

bool USD2ArenaCatalog::IsOffered(int32 Number) const
{
	const USD2ArenaData* D = FindArena(Number);
	return D && D->bOffered && (D->bUnlocked || IsUnlocked());
}

bool USD2ArenaCatalog::IsUnlocked() const
{
	return USD2GameData::IsUnlocked(UnlockedBy);
}

int32 USD2ArenaCatalog::PickRandom(bool bOnlyWithRing) const
{
	TArray<int32> Choice;
	for (int32 i = 0; i < Arenas.Num(); ++i)
	{
		if (HasArena(i) && (!bOnlyWithRing || HasRing(i)))
		{
			Choice.Add(i);
		}
	}
	int32 k = Choice.Num() > 0 ? FMath::RandRange(0, Choice.Num() - 1) : -1;
	while (k > 0 && !IsOffered(Choice[k]))
	{
		--k;
	}
	return k >= 0 ? Choice[k] : 0;
}

int32 USD2ArenaCatalog::PickRandomMat() const
{
	TArray<int32> Offered;
	for (int32 i = 0; i < Mats.Num(); ++i)
	{
		if (IsMatOffered(i))
		{
			Offered.Add(i);
		}
	}
	return Offered.Num() > 0 ? Offered[FMath::RandHelper(Offered.Num())] : 0;
}

int32 USD2ArenaCatalog::HomeOf(int32 Number) const
{
	const USD2ArenaData* D = FindArena(Number);
	const int32 Home = D ? NumberOf(D->HomeArena) : INDEX_NONE;
	return Home != INDEX_NONE ? Home : D && D->bHasRing ? Number : 0;
}

USD2ArenaData* USD2ArenaCatalog::LoadArena(int32 Number) const
{
	if (HasArena(Number))
	{
		if (USD2ArenaData* D = Arenas[Number].LoadSynchronous())
		{
			return D;
		}
	}
	return HasArena(0) ? Arenas[0].LoadSynchronous() : nullptr;
}

void USD2ArenaCatalog::GetMatchAssets(TArray<FSoftObjectPath>& Out) const
{
	for (const FSoftObjectPath& Path : { Ring.Posts.ToSoftObjectPath(), Ring.Mat.ToSoftObjectPath(), Ring.Turnbuckle.ToSoftObjectPath(), Ring.Ropes.ToSoftObjectPath(),
		Ring.Skirt.ToSoftObjectPath(), Materials.Screens.ToSoftObjectPath(), Materials.Unlit.ToSoftObjectPath(), Materials.Tonemap.ToSoftObjectPath(),
		Materials.SeeThrough.ToSoftObjectPath(), Materials.Light.ToSoftObjectPath(),
		ExitRules.Open.Material.ToSoftObjectPath(), ExitRules.Closed.Material.ToSoftObjectPath() })
	{
		if (!Path.IsNull())
		{
			Out.AddUnique(Path);
		}
	}
}

#if WITH_EDITOR
EDataValidationResult USD2ArenaData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&](bool bHas, const FString& Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	Need(bOnlyForScenes || !MenuName.IsEmpty(), TEXT("It has no name for the menus (MenuName)."));
	Need(bOnlyForScenes || Boundaries.Num() > 0, TEXT("Nothing holds the men in (Boundaries)."));
	if (bOnlyForScenes)
	{
		Need(!bHasRing && HomeArena.IsNull(), TEXT("No match is held where only scenes are shown (bHasRing, HomeArena)."));
	}
	else if (bHasRing)
	{
		Need(Apron.X1 > Apron.X0 && Apron.Z1 > Apron.Z0, TEXT("The ring has no size (Apron)."));
		Need(HomeArena.IsNull(), TEXT("An arena with a ring has no other arena as its home (HomeArena)."));
	}
	else
	{
		Need(!HomeArena.IsNull(), TEXT("A match that starts here has no arena to go back to (HomeArena)."));
		Need(!bHasAisle, TEXT("Nobody can come into a match without a ring (bHasAisle)."));
	}
	const bool bBreaks = StageObjects.ContainsByPredicate([](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::WeakWall; });
	Need(!bBreaks || BreakablePoses.Num() == 2, TEXT("The weak wall needs two models: whole and broken through (BreakablePoses)."));
	for (int32 i = 0; i < Exits.Num(); ++i)
	{
		const FSD2ArenaExit& E = Exits[i];
		Need(!E.LeadsTo.IsNull(), FString::Printf(TEXT("Exit %d leads nowhere (LeadsTo)."), i));
		Need(E.Needs != ESD2ExitNeeds::BrokenWall || bBreaks, FString::Printf(TEXT("Exit %d waits for a wall that isn't there (Needs)."), i));
	}
	for (int32 i = 0; i < CpuMap.Num(); ++i)
	{
		Need(CpuMap[i].Ways.Num() == CpuMap.Num(), FString::Printf(TEXT("Part %d of the computer players' map needs a way to each of its %d parts (Ways)."), i, CpuMap.Num()));
	}
	Need(RefereeCorners.Num() == 0 || RefereeCorners.Num() == 4, TEXT("RefereeCorners needs a row for each of the four corners, or none at all."));
	TSet<int32> Taken;
	for (const FSD2ArenaPropSetup& S : PropSetups)
	{
		Need(FindItemType(S.Type) != nullptr, FString::Printf(TEXT("There is no item type %d for the thing at (%d, %d) (ItemTypes)."), S.Type, S.X, S.Z));
		Need(!Taken.Contains(S.Slot), FString::Printf(TEXT("Two things have the place %d (PropSetups)."), S.Slot));
		Taken.Add(S.Slot);
	}
	for (int32 i = 0; i < StageObjects.Num(); ++i)
	{
		const FSD2ArenaStageObject& O = StageObjects[i];
		auto Its = [&](bool bHas, const TCHAR* Text) { Need(bHas, FString::Printf(TEXT("Object %d %s"), i, Text)); };
		switch (O.Kind)
		{
		case ESD2StageObjectKind::Wall:
			Its(O.Items.Num() > 0 || O.bNextMusic || O.Slot >= 0, TEXT("is a wall from which nothing comes (Items, Slot or bNextMusic)."));
			Its(O.Slot < 0 || Taken.Contains(O.Slot), TEXT("breaks a thing that isn't there (Slot)."));
			break;
		case ESD2StageObjectKind::Oven:
			Its(O.Light.Num() > 0 && !O.Effect.IsNull(), TEXT("is an oven without light or flames (Light, Effect)."));
			Its(O.Flashes.Frames == 0 || !O.Flashes.Effect.IsNull(), TEXT("is an oven whose flashes cannot be seen (Flashes)."));
			break;
		case ESD2StageObjectKind::Steam:
			Its(!O.Effect.IsNull(), TEXT("is steam that cannot be seen (Effect)."));
			break;
		case ESD2StageObjectKind::Traffic:
			Its(O.Items.Num() > 0 && O.Slot >= 0 && !Taken.Contains(O.Slot), TEXT("is traffic without cars or without a free place for them (Items, Slot)."));
			break;
		case ESD2StageObjectKind::Fan:
			Its(O.Items.Num() == 1 && !FindPropMesh(O.Items[0]).IsNull(), TEXT("is a fan without a model (Items, PropMeshes)."));
			break;
		case ESD2StageObjectKind::Fountain:
		case ESD2StageObjectKind::Shower:
			Its(!O.Effect.IsNull() && O.Amount > 0 && O.Frames > 0, TEXT("is water that doesn't run (Effect, Amount, Frames)."));
			break;
		default:
			break;
		}
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}

EDataValidationResult USD2ArenaCatalog::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&](bool bHas, const FString& Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	Need(HasRing(0), TEXT("The first arena needs a ring: it stands in for one that isn't there (Arenas)."));
	Need(HasMat(0), TEXT("There is no mat (Mats)."));
	Need(!Ring.Posts.IsNull() && !Ring.Mat.IsNull() && !Ring.Turnbuckle.IsNull() && !Ring.Ropes.IsNull() && !Ring.Skirt.IsNull(), TEXT("The ring isn't complete (Ring)."));
	Need(!Materials.Screens.IsNull() && !Materials.Unlit.IsNull() && !Materials.Tonemap.IsNull()
		&& !Materials.SeeThrough.IsNull() && !Materials.Light.IsNull(), TEXT("A shared material is missing (Materials)."));
	Need(!ExitRules.Open.Material.IsNull() && !ExitRules.Closed.Material.IsNull(), TEXT("The arrows at the exits need their materials (ExitRules)."));
	Need(Lights.Num() <= USD2ModelLight::MaxLamps, FString::Printf(TEXT("The materials know no more than %d lamps (Lights)."), USD2ModelLight::MaxLamps));
	Need(Screens.OnAtMost >= Screens.OnAtLeast, TEXT("A TV set is on for no time at all (Screens)."));
	Need(ExitRules.Spots.Num() == 4, TEXT("Each of the four men needs his place when they come into another area (ExitRules.Spots)."));
	for (int32 i = 0; i < Arenas.Num(); ++i)
	{
		const USD2ArenaData* D = FindArena(i);
		if (!D)
		{
			Need(false, FString::Printf(TEXT("Arena %d is missing (Arenas)."), i));
			continue;
		}
		Need(D->bHasRing || HasRing(NumberOf(D->HomeArena)), FString::Printf(TEXT("%s: its home is no arena with a ring (HomeArena)."), *D->MenuName));
		Need(D->Lights.Num() <= USD2ModelLight::MaxLamps, FString::Printf(TEXT("%s: the materials know no more than %d lamps (Lights)."), *D->MenuName, USD2ModelLight::MaxLamps));
		for (const FSD2ArenaExit& E : D->Exits)
		{
			const USD2ArenaData* To = FindArena(NumberOf(E.LeadsTo));
			const bool bBack = To && To->Exits.ContainsByPredicate([&](const FSD2ArenaExit& B) { return B.LeadsTo == Arenas[i]; });
			Need(bBack, FString::Printf(TEXT("%s: an exit leads to %s, and none from there back."), *D->MenuName, To ? *To->MenuName : TEXT("no arena of the list")));
		}
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
