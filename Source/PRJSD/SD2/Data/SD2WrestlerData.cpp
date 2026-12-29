// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2MovesetData.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FSD2Costume* USD2WrestlerData::FindCostume(bool bReferee, int32 Index) const
{
	if (bReferee && RefereeCostume.IsSet())
	{
		return &RefereeCostume;
	}
	const int32 i = Costumes.IsValidIndex(Index) ? Index : MatchCostume;
	return Costumes.IsValidIndex(i) ? &Costumes[i] : nullptr;
}

void USD2WrestlerData::GetMatchAssets(TArray<FSoftObjectPath>& Out) const
{
	Out.Add(VictoryTheme.ToSoftObjectPath());
	Out.Add(CrowdSigns.ToSoftObjectPath());
	if (const FSD2Costume* C = FindCostume(false))
	{
		Out.Add(C->FullBody.ToSoftObjectPath());
		Out.Add(C->Body.ToSoftObjectPath());
		for (const FSD2BodyPartMesh& P : C->Parts)
		{
			Out.Add(P.Mesh.ToSoftObjectPath());
		}
	}
	Out.Add(GetThrownOff().ToSoftObjectPath());
	Out.RemoveAll([](const FSoftObjectPath& P) { return P.IsNull(); });
}

TSoftObjectPtr<UStaticMesh> USD2WrestlerData::GetThrownOff() const
{
	const FSD2Costume* C = FindCostume(false);
	const USD2MoveData* Finisher = Moveset ? Moveset->Finisher.Move : nullptr;
	const bool bThrows = C && Finisher && C->Extra != ESD2BodyExtra::None && Finisher->ThrowsOff.Wears == C->Extra;
	return bThrows ? Finisher->ThrowsOff.Mesh : nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2WrestlerData::IsDataValid(FDataValidationContext& Context) const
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
	Need(!DisplayName.IsEmpty() && DisplayName.Len() <= 18, TEXT("The name must have 1 to 18 characters."));
	Need(Costumes.IsValidIndex(MatchCostume), TEXT("The match costume is not in the costume list."));
	Need(Moveset != nullptr, TEXT("He has no moveset."));
	for (const UDataTable* T : { CpuProfile.Get(), CpuProfileAsReferee.Get() })
	{
		Need(!T || T->GetRowStruct() == FSD2AiChance::StaticStruct(), TEXT("A CPU profile must be a table of chances (SD2AiChance)."));
	}
	auto Look = [&](const FSD2Costume& C, const FString& What)
	{
		Need(!C.FullBody.IsNull() && !C.Body.IsNull(), What + TEXT(": a body mesh is missing."));
		Need(C.BoneOffsets.Num() == FSD2Costume::NumBones, What + TEXT(": the skeleton needs 31 bone offsets."));
		bool bFace = false, bLeft = false, bArm = false, bRight = false;
		for (const FSD2BodyPartMesh& P : C.Parts)
		{
			Need(!P.Mesh.IsNull(), What + TEXT(": a part has no mesh."));
			bFace |= P.Part == ESD2BodyPart::Face && P.Shape == 0;
			bLeft |= P.Part == ESD2BodyPart::LeftHand && P.Shape == 0;
			bArm |= P.Part == ESD2BodyPart::RightArm && P.Shape == 0;
			bRight |= P.Part == ESD2BodyPart::RightHand && P.Shape == 0;
		}
		Need(bFace && bLeft && bArm && bRight, What + TEXT(": the normal shape (0) of the face, a hand or the right arm is missing."));
		Need(!C.Hair.bSwings || C.Hair.Joints.Num() == 3, What + TEXT(": swinging hair needs three joints."));
	};
	for (const FSD2Costume& C : Costumes)
	{
		Look(C, C.Name.IsEmpty() ? TEXT("A costume") : C.Name);
	}
	if (RefereeCostume.IsSet())
	{
		Look(RefereeCostume, TEXT("The referee costume"));
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
