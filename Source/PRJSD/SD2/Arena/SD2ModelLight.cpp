// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2ModelLight.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2Math.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace
{
	/** Lamp0, Lamp1 ... */
	TArray<FName> Numbered(const TCHAR* Name, int32 Num)
	{
		TArray<FName> Out;
		for (int32 i = 0; i < Num; ++i)
		{
			Out.Add(*FString::Printf(TEXT("%s%d"), Name, i));
		}
		return Out;
	}
}

USD2ModelLight* USD2ModelLight::Get(const UObject* InWorld)
{
	const UWorld* World = InWorld ? InWorld->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USD2ModelLight>() : nullptr;
}

void USD2ModelLight::Write(FName Name, const FLinearColor& Value)
{
	if (!Known.IsValid())
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const UMaterialParameterCollection* Set = Catalog ? Catalog->Materials.Light.LoadSynchronous() : nullptr;
		Known = Set && GetWorld() ? GetWorld()->GetParameterCollectionInstance(Set) : nullptr;
	}
	if (UMaterialParameterCollectionInstance* Now = Known.Get())
	{
		ensureMsgf(Now->SetVectorParameterValue(Name, Value), TEXT("SD2: the materials know no light %s (sd2_light.py)"), *Name.ToString());
	}
}

void USD2ModelLight::WriteLamp(FName Name, FName To, const FSD2ModelLamp& Lamp)
{
	Write(Name, FLinearColor(FMath::Max(0.0f, Lamp.Colour.R), FMath::Max(0.0f, Lamp.Colour.G), FMath::Max(0.0f, Lamp.Colour.B)));
	Write(To, FLinearColor(FVector3f(Lamp.To)));
}

void USD2ModelLight::SetKeys(const FSD2ModelLamp& KeyFront, const FSD2ModelLamp& KeyBack, const FSD2ModelLamp& Fill, const FLinearColor& Ambient)
{
	WriteLamp(TEXT("KeyFront"), TEXT("ToKeyFront"), KeyFront);
	WriteLamp(TEXT("KeyBack"), TEXT("ToKeyBack"), KeyBack);
	WriteLamp(TEXT("Fill"), TEXT("ToFill"), Fill);
	Write(TEXT("Ambient"), Ambient);
}

void USD2ModelLight::SetFlash(const FSD2ModelLamp& Flash)
{
	WriteLamp(TEXT("Flash"), TEXT("ToFlash"), Flash);
}

void USD2ModelLight::SetLamp(int32 Index, const FSD2ModelLamp& Lamp)
{
	static const TArray<FName> Names = Numbered(TEXT("Lamp"), MaxLamps), To = Numbered(TEXT("ToLamp"), MaxLamps);
	if (Names.IsValidIndex(Index))
	{
		WriteLamp(Names[Index], To[Index], Lamp);
	}
}

void USD2ModelLight::SetThinner(float Cm)
{
	Write(TEXT("Thinner"), FLinearColor(Cm, 0.0f, 0.0f));
}

void USD2ModelLight::SetGlows(const UObject* Owner, const TArray<FSD2Glow>& Glows)
{
	const FObjectKey Key(Owner);
	const int32 Old = Glowing.IndexOfByPredicate([&Key](const TPair<FObjectKey, TArray<FSD2Glow>>& G) { return G.Key == Key; });
	if (Glows.Num() == 0)
	{
		if (Old == INDEX_NONE)
		{
			return;
		}
		Glowing.RemoveAt(Old);
	}
	else if (Old == INDEX_NONE)
	{
		Glowing.Emplace(Key, Glows);
	}
	else
	{
		Glowing[Old].Value = Glows;
	}
	WriteGlows();
}

void USD2ModelLight::WriteGlows()
{
	static const TArray<FName> Places = Numbered(TEXT("Glow"), MaxGlows), Colours = Numbered(TEXT("GlowColour"), MaxGlows);
	int32 n = 0;
	for (const TPair<FObjectKey, TArray<FSD2Glow>>& Of : Glowing)
	{
		for (int32 i = 0; i < Of.Value.Num() && n < MaxGlows; ++i, ++n)
		{
			const FSD2Glow& G = Of.Value[i];
			Write(Places[n], FLinearColor(FVector3f(SD2::PsxToWorld(G.Place))));
			Write(Colours[n], FLinearColor(G.Colour.R / 128.0f, G.Colour.G / 128.0f, G.Colour.B / 128.0f));
		}
	}
	for (int32 i = n; i < ShownGlows; ++i)
	{
		Write(Places[i], FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	}
	ShownGlows = n;
	if (const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get())
	{
		Write(TEXT("GlowReach"), FLinearColor(Catalog->GlowReach * SD2::UnitToCm, Catalog->GlowFades * SD2::UnitToCm, 0.0f));
	}
}

// (custom primitive data of the materials: 0 = Thing, 1..3 = FirstBone; sd2_light.py)
void USD2ModelLight::LightAsThing(UPrimitiveComponent& Mesh, bool bThing)
{
	Mesh.SetCustomPrimitiveDataFloat(0, bThing ? 1.0f : 0.0f);
}

void USD2ModelLight::SetFirstBone(UPrimitiveComponent& Mesh, const FVector& Place) const
{
	if (Glowing.Num())
	{
		Mesh.SetCustomPrimitiveDataVector3(1, SD2::PsxToWorld(Place) - Mesh.GetComponentLocation());
	}
}
