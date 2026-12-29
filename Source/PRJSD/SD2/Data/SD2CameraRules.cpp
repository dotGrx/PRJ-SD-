// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2CameraRules.h"
#include "SD2/Data/SD2GameData.h"

const USD2CameraRules& USD2CameraRules::Get()
{
	const USD2CameraRules* Rules = USD2GameData::GetCamera();
	return Rules ? *Rules : *GetDefault<USD2CameraRules>();
}

#if WITH_EDITOR
EDataValidationResult USD2CameraRules::IsDataValid(FDataValidationContext& Context) const
{
	const bool bLists = HasListsLike(GetClass(), this, GetDefault<USD2CameraRules>(), Context);
	return bLists ? Super::IsDataValid(Context) : EDataValidationResult::Invalid;
}
#endif
