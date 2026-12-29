// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2EntranceData.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "SD2/Data/SD2FontData.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

const FSD2LightScript* USD2EntranceLibrary::FindLightScript(int32 Number) const
{
	return LightScripts.FindByPredicate([Number](const FSD2LightScript& S) { return S.Number == Number; });
}
