// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

class UBinkMediaTexture;

/** What a film is drawn into. The entrances and the films over the whole window share one texture. */
struct PRJSD_API FSD2FilmTexture
{
	/** makes it one of 8 bits a colour that is sampled with exactly the film's colours (where a screen can do more, Bink would take 10 bits) */
	static void Prepare(UBinkMediaTexture* Texture);

	/** Black, until the next film has a picture for it. Never use Bink's own Clear(): it takes the picture as the game thread knows it, and
	 *  crashes as long as the render thread has not made that yet (just loaded, just prepared, or a film of another size was opened) */
	static void Clear(UBinkMediaTexture* Texture);
};
