// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Save/SD2SaveGames.h"

void USD2SaveGame::HandlePostSave(bool bSuccess)
{
	Super::HandlePostSave(bSuccess);
	if (OnWritten)
	{
		OnWritten(bSuccess);
	}
}

void USD2GameSave::HandlePreSave()
{
	Super::HandlePreSave();
	Summary.Time = FDateTime::Now();
}
