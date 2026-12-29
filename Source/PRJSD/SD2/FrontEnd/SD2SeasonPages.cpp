// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2SeasonPages.h"

using namespace SD2Menu;

FString SD2Menu::Ordinal(int32 Number, const TArray<FString>& Ends)
{
	const int32 Last = Number % 10, i = Number / 10 % 10 != 1 && Last >= 1 && Last < Ends.Num() ? Last - 1 : Ends.Num() - 1;
	return FString::FromInt(Number) + (Ends.IsValidIndex(i) ? Ends[i] : FString());
}

void FSD2MenuArrows::Start(const FSD2MenuArrowsLook& InLook)
{
	*this = FSD2MenuArrows();
	Look = &InLook;
}

void FSD2MenuArrows::Update()
{
	// once they are out of sight the pulse goes on until it is at its darkest. An arrow that isn't there keeps the colour it had
	if (bShown || Count != 0)
	{
		Count += uint8(Look->Speed);
	}
	const uint32 Now = Pulse(Look->Colour, Count), Darkest = Pulse(Look->Colour, 0);
	BackColour = bBack || Now == Darkest ? Now : BackColour;
	OnColour = bOn || Now == Darkest ? Now : OnColour;
	for (int32* Jumping : { &BackJump, &OnJump })
	{
		*Jumping += *Jumping != INDEX_NONE ? 1 : 0;
	}
}

void FSD2MenuArrows::DrawOne(FSD2MenuCanvas& C, const FSD2MenuPictureLook& Arrow, uint32 Colour, FIntPoint At) const
{
	if (C.Shows(Arrow.Place.Y + At.Y, SizeOf(Arrow.Picture).Y))
	{
		C.Sprite(Arrow.Picture, Arrow.Place.X + At.X, Arrow.Place.Y + At.Y, Colour | (Look->bGlow ? Semi : 0), Arrow.Depth);
	}
}

void FSD2MenuArrows::Draw(FSD2MenuCanvas& C, FIntPoint By) const
{
	if (!bShown)
	{
		return;
	}
	// they jump away from each other
	const FIntPoint Way((Look->On.Place - Look->Back.Place).X != 0 ? 1 : 0, (Look->On.Place - Look->Back.Place).Y != 0 ? 1 : 0);
	auto Jumped = [this](int32 Frame) { return Look->Jump.IsValidIndex(Frame - 1) ? Look->Jump[Frame - 1] : 0; };
	if (bBack)
	{
		DrawOne(C, Look->Back, BackColour, By - Way * Jumped(BackJump));
	}
	if (bOn)
	{
		DrawOne(C, Look->On, OnColour, By + Way * Jumped(OnJump));
	}
}

FColor FSD2MenuLineFade::Of(const FColor& Colour) const
{
	const int32 At = T - Frames - 1;
	const int32 Level = Frames == INDEX_NONE || At >= Frames ? 0x1000 : 0x1000 * At * 0x100 / Frames >> 8;
	return FColor(Colour.R * Level >> 12, Colour.G * Level >> 12, Colour.B * Level >> 12);
}
