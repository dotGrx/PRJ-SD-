// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Wrestler/SD2Wrestler.h"

void USD2RumbleFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bOverTheTop = true;                                        // (SD2's row has CC too, which B8 clears at the match start)
}

void USD2RumbleFeature::CompleteLineUp(ASD2MatchGameMode& Match)
{
	const USD2MatchTypeData* Type = Match.MatchSetup.Type;
	const UGameInstance* Game = Match.GetGameInstance();
	const USD2MatchSetupSubsystem* Setup = Game ? Game->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
	if (Setup && Setup->Rumble.IsFor(Type))
	{
		Draw = Setup->Rumble;                                        // (the men on the places come from it already)
	}
	else
	{
		// the match does not come from the menus: whoever is on a place starts there
		for (int32 i = 0; i < Match.Entrants.Num(); ++i)
		{
			Match.Entrants[i].EntryNumber = i + 1;
		}
		Draw.Draw(*Type, Match.Entrants, Match.GetRng());
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: royal rumble: %s"), *Draw.Describe());
}

void USD2RumbleFeature::SetUp(FSD2Fighter& F) const
{
	F.CpuProfile = CpuProfile ? CpuProfile.Get() : F.CpuProfile;     // FUN_8001611C under B8: W+0x478 = the shared one, which FUN_80014368 then takes from MSG/GAME entry 0x66
}

void USD2RumbleFeature::WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler)
{
	SetUp(Wrestler.Fighter);
}

void USD2RumbleFeature::MenReady(ASD2MatchGameMode& Match)
{
	const int32 Starters = Match.Entrants.Num();
	Rumble.Begin(Starters, Draw.Order.Num() - Starters);
	Rumble.OnSound = [&Match](int32 Id, int32 Volume) { Match.PlayMatchSound(Id, Volume); };
	// (in SD2 the match's track comes back for a moment, then the next man's cuts it off. Here it waits until he is there)
	Rumble.OnFadeMusic = [this, &Match] { Match.FadeMusic(SD2::HasOriginalFaults() ? MusicStaysOff : 2 * MusicFadesAt); };
	ExpectNext(Match);
}

void USD2RumbleFeature::ExpectNext(ASD2MatchGameMode& Match)
{
	Match.Referee.bMoreToCome = Rumble.IsMoreToCome();
	Match.LoadAhead(GetEntrant(Rumble.Starters + Rumble.CameIn));
}

void USD2RumbleFeature::AfterFrame(ASD2MatchGameMode& Match)
{
	const TArray<FSD2Fighter*> Men = Match.FightersBySlot();
	Rumble.TickPlayers(Men, Match.GetPads(), Match.GetPadOfPlace());
	if (Rumble.TickCountdown(*this, Match.Referee.ThrownOut, Match.GetRng()))
	{
		SendIn(Match, Men);
	}
}

FString USD2RumbleFeature::GetDebugState() const
{
	return FString::Printf(TEXT("rumble man %d of %d count %d place %d cursors %d %d %d %d next %s"), Rumble.Starters + Rumble.CameIn, Rumble.Starters + Rumble.ToCome, Rumble.Countdown,
		Rumble.Place, Rumble.Cursors[0], Rumble.Cursors[1], Rumble.Cursors[2], Rumble.Cursors[3], *GetNameSafe(GetEntrant(Rumble.Starters + Rumble.CameIn)));
}

void USD2RumbleFeature::SendIn(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Men)
{
	const USD2MatchTypeData* Type = Match.MatchSetup.Type;
	const USD2WrestlerData* Who = GetEntrant(Rumble.Starters + Rumble.CameIn - 1);
	Match.BringIn(Rumble.Place, Who, Arrival, Type->StartSpecials, Type->MaxSpecials);
	const int32 Pad = Match.bCpuVsCpu ? INDEX_NONE : Draw.PadOf(Who);
	if (Pad != INDEX_NONE)
	{
		FSD2Rumble::GiveToPlayer(Men, Match.GetPadOfPlace(), Rumble.Place, Pad);
	}
	ExpectNext(Match);
}
