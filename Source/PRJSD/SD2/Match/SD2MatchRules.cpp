// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchRules.h"

namespace
{
	/** the yes / no rules and their byte of SD2's block (0x800808B4 + byte) */
	struct FFlag
	{
		int32 Byte;
		bool FSD2MatchRules::* Rule;
		const TCHAR* Name;
	};
	const FFlag Flags[] =
	{
		{ 1, &FSD2MatchRules::bKnockOuts, TEXT("KO") },
		{ 2, &FSD2MatchRules::bRopeBreaks, TEXT("rope breaks") },
		{ 3, &FSD2MatchRules::bRingOutCount, TEXT("ring-out count") },
		{ 4, &FSD2MatchRules::bOverTheTop, TEXT("over the top") },
		{ 5, &FSD2MatchRules::bSubmissions, TEXT("submissions") },
		{ 7, &FSD2MatchRules::bCage, TEXT("cage") },
		{ 8, &FSD2MatchRules::bNoExits, TEXT("nobody leaves the ring") },
		{ 10, &FSD2MatchRules::bFirstFallWins, TEXT("first fall wins") },
		{ 11, &FSD2MatchRules::bFallsScore, TEXT("falls score") },
		{ 12, &FSD2MatchRules::bExits, TEXT("backstage") },
		{ 13, &FSD2MatchRules::bTag, TEXT("tag") },
		{ 14, &FSD2MatchRules::bIQuit, TEXT("I quit") },
		{ 15, &FSD2MatchRules::bHandicap, TEXT("handicap") },
		{ 16, &FSD2MatchRules::bElimination, TEXT("elimination") },
		{ 17, &FSD2MatchRules::bHardcore, TEXT("hardcore") },
		{ 18, &FSD2MatchRules::bTables, TEXT("tables") },
		{ 19, &FSD2MatchRules::bLadder, TEXT("title over the ring") },
		{ 20, &FSD2MatchRules::bCasket, TEXT("casket") },
		{ 21, &FSD2MatchRules::bCell, TEXT("cell") },
		{ 22, &FSD2MatchRules::bTitleHolder, TEXT("title holder") },
		{ 23, &FSD2MatchRules::bContinuous, TEXT("continuous") },
		{ 24, &FSD2MatchRules::bSlobber, TEXT("slobber knocker") },
		{ 25, &FSD2MatchRules::bTlc, TEXT("TLC") },
	};
}

int32 FSD2TagRules::CornerAt(int32 Side, int32 X, int32 Z) const
{
	static constexpr int32 Low[4] = { 0, 0, 1, 3 }, High[4] = { 3, 1, 2, 2 };   // the ends of the sides near, left, far, right
	const int32 Along = (Side & 1) ? Z : X;
	return Along > CornerFrom ? High[Side & 3] : Along < -CornerFrom ? Low[Side & 3] : -1;
}

const FSD2MatchRules& FSD2MatchRules::Default()
{
	static const FSD2MatchRules R;
	return R;
}

TArray<uint8> FSD2MatchRules::ToBlock() const
{
	TArray<uint8> B;
	B.SetNumZeroed(BlockSize);
	B[0] = uint8(Falls);
	B[6] = uint8(Minutes);
	for (const FFlag& F : Flags)
	{
		B[F.Byte] = this->*F.Rule ? 1 : 0;
	}
	return B;
}

FSD2MatchRules FSD2MatchRules::FromBlock(TConstArrayView<uint8> Block)
{
	auto At = [&Block](int32 i) { return Block.IsValidIndex(i) ? Block[i] : uint8(0); };
	FSD2MatchRules R;
	R.Falls = ESD2FallRule(FMath::Min<uint8>(At(0), uint8(ESD2FallRule::Anywhere)));
	R.Minutes = At(6);
	for (const FFlag& F : Flags)
	{
		R.*F.Rule = At(F.Byte) != 0;
	}
	return R;
}

void FSD2MatchRules::Resolve()
{
	bNoExits |= bCell;
	bSlobber &= !bOverTheTop;
}

FString FSD2MatchRules::Describe() const
{
	TArray<FString> On;
	On.Add(FString::Printf(TEXT("falls %s"), Falls == ESD2FallRule::None ? TEXT("none") : Falls == ESD2FallRule::InTheRing ? TEXT("in the ring") : TEXT("anywhere")));
	for (const FFlag& F : Flags)
	{
		if (this->*F.Rule)
		{
			On.Add(F.Name);
		}
	}
	if (bDisqualification)
	{
		On.Add(TEXT("disqualification"));
	}
	On.Add(Minutes > 0 ? FString::Printf(TEXT("%d minutes"), Minutes) : FString(TEXT("no time limit")));
	return FString::Printf(TEXT("%s [%s]"), *FString::Join(On, TEXT(", ")), *BytesToHex(ToBlock().GetData(), BlockSize));
}
