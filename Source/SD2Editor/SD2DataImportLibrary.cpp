// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2DataImportLibrary.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MotionData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Curves/CurveFloat.h"
#include "Dom/JsonObject.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "JsonObjectConverter.h"
#include "Misc/DataValidation.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/PropertyPortFlags.h"
#include "UObject/StructOnScope.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

namespace
{
	bool IsData(const FProperty* P)
	{
		return P->HasAnyPropertyFlags(CPF_Edit) && !P->HasAnyPropertyFlags(CPF_EditConst | CPF_Transient | CPF_Deprecated);
	}

	/** every key has a property and every property a key, all the way down; an object with the note "_only" may leave some out */
	void CheckKeys(const UStruct* Type, const FJsonObject& Json, const FString& Where, TArray<FString>& Problems)
	{
		const bool bSome = Json.HasField(TEXT("_only"));
		TSet<FString> Known;
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			const FProperty* P = *It;
			if (!IsData(P))
			{
				continue;
			}
			const FString Name = P->GetAuthoredName();
			Known.Add(Name);
			const TSharedPtr<FJsonValue> V = Json.TryGetField(Name);
			if (!V.IsValid() || V->IsNull())
			{
				if (!bSome)
				{
					Problems.Add(FString::Printf(TEXT("%s%s: not in the JSON"), *Where, *Name));
				}
				continue;
			}
			auto Inner = [&](const FProperty* Q, const TSharedPtr<FJsonValue>& W, const FString& At)
			{
				const TSharedPtr<FJsonObject>* O = nullptr;
				if (!W.IsValid() || !W->TryGetObject(O))
				{
					return;
				}
				if (const FStructProperty* S = CastField<FStructProperty>(Q))
				{
					CheckKeys(S->Struct, **O, At + TEXT("."), Problems);
				}
				else if (const FObjectProperty* Obj = CastField<FObjectProperty>(Q))
				{
					// an instanced object: "_ClassName" names its class
					FString ClassName;
					const UClass* C = (*O)->TryGetStringField(TEXT("_ClassName"), ClassName) ? FindObject<UClass>(nullptr, *ClassName) : nullptr;
					if (!C || !C->IsChildOf(Obj->PropertyClass))
					{
						Problems.Add(FString::Printf(TEXT("%s: %s is not a kind of %s"), *At, *ClassName, *Obj->PropertyClass->GetName()));
						return;
					}
					CheckKeys(C, **O, At + TEXT("."), Problems);
				}
			};
			if (const FArrayProperty* A = CastField<FArrayProperty>(P))
			{
				const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
				if (!V->TryGetArray(L))
				{
					Problems.Add(FString::Printf(TEXT("%s%s: must be a list"), *Where, *Name));
					continue;
				}
				for (int32 i = 0; i < L->Num(); ++i)
				{
					Inner(A->Inner, (*L)[i], FString::Printf(TEXT("%s%s[%d]"), *Where, *Name, i));
				}
			}
			else if (const FMapProperty* M = CastField<FMapProperty>(P))
			{
				const TSharedPtr<FJsonObject>* O = nullptr;
				if (V->TryGetObject(O))
				{
					for (const auto& E : (*O)->Values)
					{
						Inner(M->ValueProp, E.Value, FString::Printf(TEXT("%s%s[%s]"), *Where, *Name, *FString(E.Key)));
					}
				}
			}
			else
			{
				Inner(P, V, Where + Name);
			}
		}
		for (const auto& E : Json.Values)
		{
			const FString Key(E.Key);
			if (!Key.StartsWith(TEXT("_")) && !Known.Contains(Key))
			{
				Problems.Add(FString::Printf(TEXT("%s%s: %s has no such property"), *Where, *Key, *Type->GetName()));
			}
		}
	}

	/** every reference the JSON names leads to an asset */
	void CheckReference(const FProperty* P, const void* Value, const TSharedPtr<FJsonValue>& V, const FString& Where, TArray<FString>& Problems);

	void CheckReferences(const UStruct* Type, const void* Data, const FJsonObject& Json, const FString& Where, TArray<FString>& Problems)
	{
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			if (IsData(*It))
			{
				CheckReference(*It, It->ContainerPtrToValuePtr<void>(Data), Json.TryGetField(It->GetAuthoredName()), Where + It->GetAuthoredName(), Problems);
			}
		}
	}

	void CheckReference(const FProperty* P, const void* Value, const TSharedPtr<FJsonValue>& V, const FString& Where, TArray<FString>& Problems)
	{
		if (!V.IsValid())
		{
			return;
		}
		FString Path;
		const TSharedPtr<FJsonObject>* O = nullptr;
		if (const FArrayProperty* A = CastField<FArrayProperty>(P))
		{
			const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
			FScriptArrayHelper Helper(A, Value);
			for (int32 i = 0; V->TryGetArray(L) && i < L->Num() && i < Helper.Num(); ++i)
			{
				CheckReference(A->Inner, Helper.GetRawPtr(i), (*L)[i], FString::Printf(TEXT("%s[%d]"), *Where, i), Problems);
			}
		}
		else if (const FMapProperty* M = CastField<FMapProperty>(P))
		{
			FScriptMapHelper Helper(M, Value);
			for (FScriptMapHelper::FIterator It(Helper); V->TryGetObject(O) && It; ++It)
			{
				FString Key;
				M->KeyProp->ExportTextItem_Direct(Key, Helper.GetKeyPtr(It), nullptr, nullptr, PPF_None);
				CheckReference(M->ValueProp, Helper.GetValuePtr(It), (*O)->TryGetField(Key), FString::Printf(TEXT("%s[%s]"), *Where, *Key), Problems);
			}
		}
		else if (const FStructProperty* S = CastField<FStructProperty>(P))
		{
			if (V->TryGetObject(O))
			{
				CheckReferences(S->Struct, Value, **O, Where + TEXT("."), Problems);
			}
		}
		else if (const FSoftObjectProperty* Soft = CastField<FSoftObjectProperty>(P))
		{
			// (one that was just made is only in memory so far)
			if (V->TryGetString(Path) && !Path.IsEmpty() && !FSoftObjectPath(Path).ResolveObject()
				&& !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))
			{
				Problems.Add(FString::Printf(TEXT("%s: %s does not exist"), *Where, *Path));
			}
		}
		else if (const FObjectProperty* Hard = CastField<FObjectProperty>(P))
		{
			const UObject* Found = Hard->GetObjectPropertyValue(Value);
			if (V->TryGetString(Path) && !Path.IsEmpty() && !Found)
			{
				Problems.Add(FString::Printf(TEXT("%s: %s does not exist or is not a %s"), *Where, *Path, *Hard->PropertyClass->GetName()));
			}
			else if (Found && V->TryGetObject(O))
			{
				CheckReferences(Found->GetClass(), Found, **O, Where + TEXT("."), Problems);
			}
		}
	}
}

FString USD2DataImportLibrary::ToJson(const UObject* Asset)
{
	FString Text;
	if (Asset)
	{
		FJsonObjectConverter::UStructToJsonObjectString(Asset->GetClass(), Asset, Text, CPF_Edit, CPF_EditConst | CPF_Transient | CPF_Deprecated);
	}
	return Text;
}

UObject* USD2DataImportLibrary::MakeAsset(UClass* Class, const FString& Path)
{
	if (!Class || Class->HasAnyClassFlags(CLASS_Abstract) || !FPackageName::IsValidLongPackageName(Path) || FPackageName::DoesPackageExist(Path))
	{
		return nullptr;
	}
	UObject* Asset = NewObject<UObject>(CreatePackage(*Path), Class, *FPackageName::GetShortName(Path), RF_Public | RF_Standalone | RF_Transactional);
	FAssetRegistryModule::AssetCreated(Asset);
	Asset->MarkPackageDirty();
	return Asset;
}

FString USD2DataImportLibrary::FillFromJson(UObject* Asset, const FString& Json)
{
	if (!Asset)
	{
		return TEXT("no asset");
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return FString::Printf(TEXT("%s: the JSON does not parse (%s)"), *Asset->GetName(), *Reader->GetErrorMessage());
	}
	TArray<FString> Problems;
	CheckKeys(Asset->GetClass(), *Root, FString(), Problems);

	// into a copy first: the asset only changes when everything is right
	UObject* Copy = nullptr;
	if (Problems.Num() == 0)
	{
		Copy = DuplicateObject<UObject>(Asset, GetTransientPackage());
		FText Fail;
		if (!FJsonObjectConverter::JsonObjectToUStruct(Root.ToSharedRef(), Copy->GetClass(), Copy, CPF_Edit,
			CPF_EditConst | CPF_Transient | CPF_Deprecated, false, &Fail))
		{
			Problems.Add(Fail.ToString());
		}
		else
		{
			CheckReferences(Copy->GetClass(), Copy, *Root, FString(), Problems);
		}
	}
	if (Problems.Num() > 0)
	{
		return FString::Printf(TEXT("%s:\n  %s"), *Asset->GetName(), *FString::Join(Problems, TEXT("\n  ")));
	}
	if (ToJson(Copy) == ToJson(Asset))
	{
		return TEXT("SAME");
	}
	// read again: while it works the converter takes the class names of the instanced objects out of what it is given
	TSharedPtr<FJsonObject> Again;
	FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Again);
	Asset->Modify();
	FJsonObjectConverter::JsonObjectToUStruct(Again.ToSharedRef(), Asset->GetClass(), Asset, CPF_Edit, CPF_EditConst | CPF_Transient | CPF_Deprecated);
	ForEachObjectWithOuter(Asset, [](UObject* Part) { Part->SetFlags(RF_Transactional); });
	Asset->PostEditChange();
	Asset->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2DataImportLibrary::FillMotionPack(UObject* Pack, const FString& File, const FString& Source)
{
	USD2MotionPack* P = Cast<USD2MotionPack>(Pack);
	TArray<uint8> Bytes;
	if (!P)
	{
		return TEXT("not a motion pack asset");
	}
	if (!FFileHelper::LoadFileToArray(Bytes, *File))
	{
		return FString::Printf(TEXT("%s: cannot read %s"), *P->GetName(), *File);
	}
	if (P->Bytes == Bytes && P->Source == Source)
	{
		return TEXT("SAME");
	}
	P->Modify();
	if (!P->SetBytes(MoveTemp(Bytes), Source))
	{
		return FString::Printf(TEXT("%s: %s is not a motion pack"), *P->GetName(), *File);
	}
	P->PostEditChange();
	P->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2DataImportLibrary::FillCurve(UCurveFloat* Curve, const TArray<float>& Keys, bool bSteps)
{
	if (!Curve || Keys.Num() < 2 || Keys.Num() % 2 != 0)
	{
		return FString::Printf(TEXT("%s: not a curve, or its keys are not pairs of time and value"), *GetNameSafe(Curve));
	}
	FRichCurve New;
	for (int32 i = 0; i < Keys.Num(); i += 2)
	{
		New.SetKeyInterpMode(New.AddKey(Keys[i], Keys[i + 1]), bSteps ? RCIM_Constant : RCIM_Linear);
	}
	if (New == Curve->FloatCurve)
	{
		return TEXT("SAME");
	}
	Curve->Modify();
	Curve->FloatCurve = New;
	Curve->PostEditChange();
	Curve->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2DataImportLibrary::FillTable(UDataTable* Table, const FString& Json)
{
	const UScriptStruct* Type = Table ? Table->GetRowStruct() : nullptr;
	TSharedPtr<FJsonObject> Root;
	const TSharedPtr<FJsonObject>* Rows = nullptr;
	if (!Type || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid() || !Root->TryGetObjectField(TEXT("Rows"), Rows))
	{
		return FString::Printf(TEXT("%s: not a table, or the JSON has no rows"), *GetNameSafe(Table));
	}
	TArray<FString> Problems;
	TArray<TPair<FName, TSharedPtr<FStructOnScope>>> New;
	for (const auto& E : (*Rows)->Values)
	{
		const FString Name(E.Key);
		const TSharedPtr<FJsonObject>* Row = nullptr;
		if (!E.Value->TryGetObject(Row))
		{
			Problems.Add(Name + TEXT(": must be an object"));
			continue;
		}
		CheckKeys(Type, **Row, Name + TEXT("."), Problems);
		const TSharedPtr<FStructOnScope> Data = MakeShared<FStructOnScope>(Type);
		FText Fail;
		if (!FJsonObjectConverter::JsonObjectToUStruct(Row->ToSharedRef(), Type, Data->GetStructMemory(), CPF_Edit, CPF_EditConst | CPF_Transient | CPF_Deprecated, false, &Fail))
		{
			Problems.Add(FString::Printf(TEXT("%s: %s"), *Name, *Fail.ToString()));
			continue;
		}
		CheckReferences(Type, Data->GetStructMemory(), **Row, Name + TEXT("."), Problems);
		New.Emplace(FName(*Name), Data);
	}
	if (Problems.Num() > 0)
	{
		constexpr int32 MostShown = 40;                                    // (one mistake can be in every row)
		Problems.SetNum(FMath::Min(Problems.Num(), MostShown));
		return FString::Printf(TEXT("%s:\n  %s"), *Table->GetName(), *FString::Join(Problems, TEXT("\n  ")));
	}
	bool bSame = Table->GetRowMap().Num() == New.Num();
	int32 i = 0;
	for (const TPair<FName, uint8*>& Now : Table->GetRowMap())
	{
		if (!bSame)
		{
			break;
		}
		bSame = Now.Key == New[i].Key && Type->CompareScriptStruct(Now.Value, New[i].Value->GetStructMemory(), PPF_None);
		++i;
	}
	if (bSame)
	{
		return TEXT("SAME");
	}
	Table->Modify();
	Table->EmptyTable();
	for (const TPair<FName, TSharedPtr<FStructOnScope>>& Row : New)
	{
		Table->AddRow(Row.Key, Row.Value->GetStructMemory(), Type);
	}
	Table->HandleDataTableChanged();
	Table->PostEditChange();
	Table->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2DataImportLibrary::FillStrings(UStringTable* Table, const FString& Json)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedPtr<FJsonObject>* Texts = nullptr;
	if (!Table || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid() || !Root->TryGetObjectField(TEXT("_strings"), Texts))
	{
		return FString::Printf(TEXT("%s: not a table of texts, or the JSON has none"), *GetNameSafe(Table));
	}
	TMap<FString, FString> New, Now;
	for (const auto& E : (*Texts)->Values)
	{
		New.Add(FString(E.Key), E.Value->AsString());
	}
	Table->GetStringTable()->EnumerateSourceStrings([&Now](const FString& Key, const FString& Text)
	{
		Now.Add(Key, Text);
		return true;
	});
	if (Now.OrderIndependentCompareEqual(New))
	{
		return TEXT("SAME");
	}
	Table->Modify();
	FStringTable& Strings = *Table->GetMutableStringTable();
	Strings.SetNamespace(Table->GetName());
	Strings.ClearSourceStrings(New.Num());
	for (const TPair<FString, FString>& Text : New)
	{
		Strings.SetSourceString(Text.Key, Text.Value, FString());
	}
	Table->PostEditChange();
	Table->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2DataImportLibrary::Validate(const UObject* Asset)
{
	if (!Asset)
	{
		return TEXT("no asset");
	}
	FDataValidationContext Context;
	Asset->IsDataValid(Context);
	TArray<FText> Warnings, Errors;
	Context.SplitIssues(Warnings, Errors);
	return FString::JoinBy(Errors, TEXT("\n"), [](const FText& T) { return T.ToString(); });
}
