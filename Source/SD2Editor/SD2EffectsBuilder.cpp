// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2EffectsBuilder.h"
#include "Dom/JsonObject.h"
#include "NiagaraEmitter.h"
#include "NiagaraExternalSystemEditorUtilities.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraScript.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using FEdit = UNiagaraExternalEditUtilities;
	using FRef = FNiagaraExt_StackItemReference;
	using FJson = TSharedPtr<FJsonObject>;

	const TCHAR* Stacks[] = { TEXT("EmitterSpawnScript"), TEXT("EmitterUpdateScript"), TEXT("ParticleSpawnScript"), TEXT("ParticleUpdateScript") };

	FString WholePath(const FString& Path)
	{
		return Path.Contains(TEXT(".")) ? Path : Path + TEXT(".") + FPackageName::GetShortName(Path);
	}

	bool FindType(const FString& Name, FNiagaraTypeDefinition& Out)
	{
		static const TMap<FString, FNiagaraTypeDefinition> Types = {
			{ TEXT("float"), FNiagaraTypeDefinition::GetFloatDef() }, { TEXT("int"), FNiagaraTypeDefinition::GetIntDef() },
			{ TEXT("bool"), FNiagaraTypeDefinition::GetBoolDef() }, { TEXT("vec2"), FNiagaraTypeDefinition::GetVec2Def() },
			{ TEXT("vec3"), FNiagaraTypeDefinition::GetVec3Def() }, { TEXT("vec4"), FNiagaraTypeDefinition::GetVec4Def() },
			{ TEXT("color"), FNiagaraTypeDefinition::GetColorDef() }, { TEXT("position"), FNiagaraTypeDefinition::GetPositionDef() },
			{ TEXT("quat"), FNiagaraTypeDefinition::GetQuatDef() }, { TEXT("matrix"), FNiagaraTypeDefinition::GetMatrix4Def() } };
		const FNiagaraTypeDefinition* T = Types.Find(Name);
		if (T)
		{
			Out = *T;
		}
		return T != nullptr;
	}

	/** a number, a truth, a list of numbers as the value of a type */
	template <typename TValue>
	bool Plain(const FNiagaraTypeDefinition& Type, const TSharedPtr<FJsonValue>& V, TValue& Out)
	{
		TArray<float, TAlignedHeapAllocator<16>> N;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (V->TryGetArray(List))
		{
			for (const TSharedPtr<FJsonValue>& E : *List)
			{
				N.Add((float)E->AsNumber());
			}
		}
		const FNiagaraTypeDefinition T = Type.RemoveStaticDef();
		double Number = 0;
		bool bTruth = false;
		if (T == FNiagaraTypeDefinition::GetBoolDef() && V->TryGetBool(bTruth))
		{
			Out.template InitializeAs<FNiagaraBool>().SetValue(bTruth);
		}
		else if (T == FNiagaraTypeDefinition::GetFloatDef() && V->TryGetNumber(Number))
		{
			Out.template InitializeAs<FNiagaraFloat>().Value = (float)Number;
		}
		else if (T == FNiagaraTypeDefinition::GetIntDef() && V->TryGetNumber(Number))
		{
			Out.template InitializeAs<FNiagaraInt32>().Value = (int32)Number;
		}
		else if (N.Num() > 1 && T.GetScriptStruct() && T.GetSize() == N.Num() * (int32)sizeof(float)
			&& (T == FNiagaraTypeDefinition::GetVec2Def() || T == FNiagaraTypeDefinition::GetVec3Def() || T == FNiagaraTypeDefinition::GetPositionDef()
				|| T == FNiagaraTypeDefinition::GetVec4Def() || T == FNiagaraTypeDefinition::GetColorDef() || T == FNiagaraTypeDefinition::GetQuatDef()
				|| T == FNiagaraTypeDefinition::GetMatrix4Def()))
		{
			Out.InitializeAs(T.GetScriptStruct(), reinterpret_cast<const uint8*>(N.GetData()));
		}
		else
		{
			return false;
		}
		return true;
	}

	struct FBuilder
	{
		FNiagaraExternalEditContext& Ctx;
		TArray<FString>& Problems;

		void Problem(const FString& What) { Problems.Add(What); }

		/** what the edit functions complained about since the last time */
		void Collect(const FString& Where)
		{
			for (const FText& E : Ctx.Errors)
			{
				Problems.Add(Where + TEXT(": ") + E.ToString());
			}
			Ctx.Errors.Reset();
		}

		/** a value: a plain one, {"Link": parameter}, {"Hlsl": expression}, {"Input": dynamic input, "Inputs": {...}}, {"Data": properties of a
		 *  data interface}, a text for the entry of an enum */
		void SetInput(const FRef& Module, const TArray<FName>& Path, const TSharedPtr<FJsonValue>& V, const FString& Where)
		{
			FRef Ref = Module;
			Ref.InputNameStack = Path;
			FNiagaraExt_StackInputTopology Topology;
			FEdit::GetStackInputTopology(Ref, Topology, Ctx);
			Collect(Where);
			FNiagaraExt_StackInputValue Value;
			const FJson* Object = nullptr;
			const FJson* Children = nullptr;
			FString Text;
			if (V->TryGetObject(Object))
			{
				if ((*Object)->TryGetStringField(TEXT("Link"), Text))
				{
					FNiagaraExt_StackInputData_Linked& L = Value.InitializeAs<FNiagaraExt_StackInputData_Linked>();
					L.LinkedVariable.Name = FName(*Text);
					L.LinkedVariable.Type = Topology.Type;
				}
				else if ((*Object)->TryGetStringField(TEXT("Hlsl"), Text))
				{
					Value.InitializeAs<FNiagaraExt_StackInputData_HlslExpression>().HlslExpression = Text;
				}
				else if ((*Object)->TryGetStringField(TEXT("Input"), Text))
				{
					UNiagaraScript* Script = LoadObject<UNiagaraScript>(nullptr, *WholePath(Text));
					if (!Script)
					{
						Problem(Where + TEXT(": there is no ") + Text);
						return;
					}
					Value.InitializeAs<FNiagaraExt_StackInputData_DynamicInput>().DynamicInputAsset = Script;
					(*Object)->TryGetObjectField(TEXT("Inputs"), Children);
				}
				else if ((*Object)->TryGetObjectField(TEXT("Data"), Children))
				{
					FString Properties;
					FJsonSerializer::Serialize((*Children).ToSharedRef(), TJsonWriterFactory<>::Create(&Properties));
					Value.InitializeAs<FNiagaraExt_StackInputData_DataInterface>().PropertyValues = Properties;
					Children = nullptr;
				}
			}
			else if (UEnum* Enum = Topology.Type.GetEnum())
			{
				if (V->TryGetString(Text))
				{
					for (int32 i = 0; i < Enum->NumEnums(); ++i)
					{
						if (Enum->GetDisplayNameTextByIndex(i).ToString() == Text)
						{
							FNiagaraExt_StackInputData_Enum& E = Value.InitializeAs<FNiagaraExt_StackInputData_Enum>();
							E.Enum = Enum;
							E.EnumName = Enum->GetNameByIndex(i);
							break;
						}
					}
				}
			}
			else
			{
				Plain(Topology.Type, V, Value);
			}
			if (!Value.IsValid())
			{
				Problem(FString::Printf(TEXT("%s: not a value for a %s"), *Where, *Topology.Type.GetName()));
				return;
			}
			FEdit::SetStackInputData(Ref, Value, Ctx);
			Collect(Where);
			if (Children)
			{
				for (const auto& C : (*Children)->Values)
				{
					TArray<FName> Down = Path;
					Down.Add(FName(*FString(C.Key)));
					SetInput(Module, Down, C.Value, Where + TEXT(" > ") + FString(C.Key));
				}
			}
		}

		/** a module of a stack: {"Module": script, "Inputs": {...}}, {"Existing": name, "Inputs": {...}} or {"Set": [[parameter, type, value] ...]} */
		void AddModule(const FRef& Stack, const FJsonObject& M, const FString& Where)
		{
			FNiagaraExt_ModuleTopology Made;
			FString Text;
			const TArray<TSharedPtr<FJsonValue>>* Set = nullptr;
			FRef Module = Stack;
			if (M.TryGetArrayField(TEXT("Set"), Set))
			{
				TArray<FNiagaraExt_SetParameterEntry> Entries;
				for (const TSharedPtr<FJsonValue>& E : *Set)
				{
					FNiagaraExt_SetParameterEntry& P = Entries.AddDefaulted_GetRef();
					P.Variable.Name = FName(*E->AsArray()[0]->AsString());
					if (!FindType(E->AsArray()[1]->AsString(), P.Variable.Type))
					{
						Problem(Where + TEXT(": no type ") + E->AsArray()[1]->AsString());
						return;
					}
				}
				FEdit::AddSetParametersModule(Stack, Entries, Made, Ctx);
				Collect(Where);
				Module.ModuleName = Made.ModuleName;
				for (const TSharedPtr<FJsonValue>& E : *Set)
				{
					const FString Name = E->AsArray()[0]->AsString();
					SetInput(Module, { FName(*Name) }, E->AsArray()[2], Where + TEXT(" ") + Name);
				}
				return;
			}
			if (M.TryGetStringField(TEXT("Existing"), Text))
			{
				Module.ModuleName = FName(*Text);
			}
			else
			{
				const UNiagaraScript* Script = M.TryGetStringField(TEXT("Module"), Text) ? LoadObject<UNiagaraScript>(nullptr, *WholePath(Text)) : nullptr;
				if (!Script)
				{
					Problem(Where + TEXT(": there is no module ") + Text);
					return;
				}
				FEdit::AddModule(Stack, Script, Made, Ctx);
				Collect(Where + TEXT(" ") + Text);
				Module.ModuleName = Made.ModuleName;
			}
			const FJson* Inputs = nullptr;
			if (M.TryGetObjectField(TEXT("Inputs"), Inputs))
			{
				for (const auto& I : (*Inputs)->Values)
				{
					SetInput(Module, { FName(*FString(I.Key)) }, I.Value, Where + TEXT(" ") + Module.ModuleName.ToString() + TEXT(" ") + FString(I.Key));
				}
			}
		}

		void AddStack(const FRef& Stack, const FJsonObject& In, const TCHAR* Field, const FString& Where)
		{
			const TArray<TSharedPtr<FJsonValue>>* Modules = nullptr;
			if (In.TryGetArrayField(Field, Modules))
			{
				for (int32 i = 0; i < Modules->Num(); ++i)
				{
					AddModule(Stack, *(*Modules)[i]->AsObject(), FString::Printf(TEXT("%s %s[%d]"), *Where, Field, i));
				}
			}
		}

		void AddEmitter(UNiagaraSystem& System, const FJsonObject& E)
		{
			const FString Name = E.GetStringField(TEXT("Name"));
			UNiagaraEmitter* Template = nullptr;
			FString Path = E.GetStringField(TEXT("Template"));
			Template = LoadObject<UNiagaraEmitter>(nullptr, *WholePath(Path));
			if (!Template)
			{
				Problem(Name + TEXT(": there is no emitter ") + Path);
				return;
			}
			FNiagaraExt_EmitterTopology Made;
			FEdit::AddEmitter(Template, FName(*Name), Made, Ctx);
			Collect(Name);
			FRef Ref(&System, FName(*Name));
			// nothing of the template stays but its settings
			const FNiagaraExt_ScriptStackTopology* Old[] = { &Made.EmitterSpawnScript, &Made.EmitterUpdateScript, &Made.ParticleSpawnScript, &Made.ParticleUpdateScript };
			for (int32 s = 0; s < 4; ++s)
			{
				for (const FNiagaraExt_ModuleTopology& M : Old[s]->Modules)
				{
					FEdit::RemoveModule(FRef(&System, FName(*Name), Stacks[s], M.ModuleName), Ctx);
				}
			}
			for (int32 r = Made.Renderers.Num() - 1; r >= 0; --r)
			{
				FRef Renderer = Ref;
				Renderer.RendererIndex = r;
				FEdit::RemoveRenderer(Renderer, Ctx);
			}
			Collect(Name + TEXT(" (emptying the template)"));
			const FJson* Properties = nullptr;
			if (E.TryGetObjectField(TEXT("Properties"), Properties))
			{
				FNiagaraExt_EmitterData Data;
				FJsonSerializer::Serialize((*Properties).ToSharedRef(), TJsonWriterFactory<>::Create(&Data.PropertyValues));
				FEdit::SetEmitterData(Ref, Data, Ctx);
				Collect(Name + TEXT(" Properties"));
			}
			for (int32 s = 0; s < 4; ++s)
			{
				AddStack(FRef(&System, FName(*Name), Stacks[s]), E, Stacks[s], Name);
			}
			for (const TSharedPtr<FJsonValue>& V : E.GetArrayField(TEXT("Renderers")))
			{
				const FJson R = V->AsObject();
				const FString ClassName = R->GetStringField(TEXT("Class"));
				UClass* Class = FindFirstObject<UClass>(*ClassName, EFindFirstObjectOptions::NativeFirst);
				if (!Class || !Class->IsChildOf<UNiagaraRendererProperties>())
				{
					Problem(Name + TEXT(": there is no renderer ") + ClassName);
					continue;
				}
				FNiagaraExt_RendererRef Added;
				FEdit::AddRenderer(Ref, Class, Added, Ctx);
				Collect(Name + TEXT(" ") + ClassName);
				if (R->TryGetObjectField(TEXT("Properties"), Properties))
				{
					FNiagaraExt_RendererData Data;
					FJsonSerializer::Serialize((*Properties).ToSharedRef(), TJsonWriterFactory<>::Create(&Data.PropertyValues));
					FRef Renderer = Ref;
					Renderer.RendererIndex = Added.RendererIndex;
					FEdit::SetRendererData(Renderer, Data, Ctx);
					Collect(Name + TEXT(" ") + ClassName + TEXT(" Properties"));
				}
			}
		}
	};

	FString ValueText(const FNiagaraExt_StackInputValue& V)
	{
		if (const FNiagaraExt_StackInputData_Linked* L = V.GetPtr<FNiagaraExt_StackInputData_Linked>())
		{
			return TEXT("-> ") + L->LinkedVariable.Name.ToString();
		}
		if (const FNiagaraExt_StackInputData_DynamicInput* D = V.GetPtr<FNiagaraExt_StackInputData_DynamicInput>())
		{
			return TEXT("dynamic ") + GetPathNameSafe(D->DynamicInputAsset);
		}
		if (const FNiagaraExt_StackInputData_Enum* E = V.GetPtr<FNiagaraExt_StackInputData_Enum>())
		{
			return TEXT("\"") + E->DisplayName.ToString() + TEXT("\"");
		}
		FString Text;
		if (V.IsValid())
		{
			V.GetScriptStruct()->ExportText(Text, V.GetMemory(), nullptr, nullptr, PPF_None, nullptr);
		}
		return Text.Left(400);
	}

	void DescribeStack(const FRef& Stack, FNiagaraExternalEditContext& Ctx, FString& Out)
	{
		FNiagaraExt_ScriptStackTopology Topology;
		FEdit::GetScriptStackTopology(Stack, Topology, Ctx);
		Out += FString::Printf(TEXT("  %s\n"), *Stack.ScriptName.ToString());
		for (const FNiagaraExt_ModuleTopology& M : Topology.Modules)
		{
			Out += FString::Printf(TEXT("    %s%s  (%s)\n"), *M.ModuleName.ToString(), M.Enabled ? TEXT("") : TEXT(" OFF"), *GetPathNameSafe(M.ModuleScript));
			for (const FNiagaraExt_StackInputTopology& I : M.Inputs)
			{
				FRef Ref = Stack;
				Ref.ModuleName = M.ModuleName;
				Ref.InputNameStack = { I.Name };
				FNiagaraExt_StackInputValue V;
				FEdit::GetStackInputData(Ref, V, Ctx);
				Out += FString::Printf(TEXT("      %s%s [%s%s] = %s\n"), I.bIsVisible ? TEXT("") : TEXT("(hidden) "), *I.Name.ToString(), *I.Type.GetName(),
					I.bIsStaticSwitch ? TEXT(", switch") : TEXT(""), *ValueText(V));
			}
		}
	}
}

FString USD2EffectsBuilder::Build(const FString& Json)
{
	FJson Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root)
	{
		return TEXT("not JSON");
	}
	const FString Path = Root->GetStringField(TEXT("_asset"));
	UNiagaraSystem* System = FPackageName::DoesPackageExist(Path) || FindPackage(nullptr, *Path) ? LoadObject<UNiagaraSystem>(nullptr, *WholePath(Path)) : nullptr;
	TArray<FString> Problems;
	if (!System)
	{
		FNiagaraExternalEditContext Nothing;
		System = FEdit::CreateNiagaraSystem(FPackageName::GetShortName(Path), FPackageName::GetLongPackagePath(Path), nullptr, Nothing);
		for (const FText& E : Nothing.Errors)
		{
			Problems.Add(E.ToString());
		}
		if (!System)
		{
			return Path + TEXT(": ") + FString::Join(Problems, TEXT("\n"));
		}
	}
	else
	{
		FNiagaraExternalEditContext Ctx(System);
		TArray<FName> Names;
		for (const FNiagaraEmitterHandle& H : System->GetEmitterHandles())
		{
			Names.Add(H.GetName());
		}
		for (const FName& N : Names)
		{
			FEdit::RemoveEmitter(FRef(System, N), Ctx);
		}
		FNiagaraExt_UserVariables Old;
		FEdit::GetUserVariables(System, Old, Ctx);
		for (const FNiagaraExt_UserVariable& U : Old.UserVariables)
		{
			FEdit::RemoveUserVariable(System, U, Ctx);
		}
	}
	{
		FNiagaraExternalEditContext Ctx(System);
		FBuilder B{ Ctx, Problems };
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Root->TryGetArrayField(TEXT("User"), List))
		{
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				const FJson U = V->AsObject();
				FNiagaraExt_UserVariable P;
				P.Name = FName(*(TEXT("User.") + U->GetStringField(TEXT("Name"))));
				P.Description = FText::FromString(U->GetStringField(TEXT("Note")));
				if (!FindType(U->GetStringField(TEXT("Type")), P.Type) || !Plain(P.Type, U->TryGetField(TEXT("Value")), P.DefaultValue))
				{
					B.Problem(P.Name.ToString() + TEXT(": wrong type or value"));
					continue;
				}
				FEdit::AddUserVariable(System, P, Ctx);
				B.Collect(P.Name.ToString());
			}
		}
		B.AddStack(FRef(System, NAME_None, TEXT("SystemSpawnScript")), *Root, TEXT("SystemSpawnScript"), TEXT("System"));
		B.AddStack(FRef(System, NAME_None, TEXT("SystemUpdateScript")), *Root, TEXT("SystemUpdateScript"), TEXT("System"));
		for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("Emitters")))
		{
			B.AddEmitter(*System, *V->AsObject());
		}
		const FJson* Properties = nullptr;
		if (Root->TryGetObjectField(TEXT("Properties"), Properties))
		{
			FNiagaraExt_SystemData Data;
			FJsonSerializer::Serialize((*Properties).ToSharedRef(), TJsonWriterFactory<>::Create(&Data.PropertyValues));
			FEdit::SetSystemData(System, Data, Ctx);
			B.Collect(TEXT("Properties"));
		}
	}
	System->RequestCompile(true);
	System->WaitForCompilationComplete(true, false);
	FNiagaraExternalEditContext Ctx(System);
	FNiagaraExt_SystemCompileState State;
	FEdit::GetSystemCompileState(System, State, Ctx);
	for (const FNiagaraExt_ScriptCompileInfo& S : State.Scripts)
	{
		for (const FNiagaraExt_CompileEvent& E : S.CompileEvents)
		{
			if (E.Severity == ENiagaraExt_CompileEventSeverity::Error || E.Severity == ENiagaraExt_CompileEventSeverity::Warning)
			{
				Problems.Add(FString::Printf(TEXT("%s %s: %s"), *S.EmitterName.ToString(), *S.ScriptName.ToString(), *E.Message));
			}
		}
	}
	if (State.bHasErrors && Problems.IsEmpty())
	{
		Problems.Add(TEXT("does not compile"));
	}
	System->MarkPackageDirty();
	return Problems.IsEmpty() ? TEXT("OK") : Path + TEXT(": ") + FString::Join(Problems, TEXT("\n"));
}

FString USD2EffectsBuilder::Describe(const FString& Path)
{
	FString Out;
	UObject* Asset = LoadObject<UObject>(nullptr, *WholePath(Path));
	if (const UNiagaraScript* Script = Cast<UNiagaraScript>(Asset))
	{
		FNiagaraExternalEditContext Ctx;
		FNiagaraExt_ModuleSchema Schema;
		FEdit::GetModuleSchema(Script, Schema, Ctx);
		for (const FNiagaraExt_StackInputSchema& I : Schema.Inputs)
		{
			Out += FString::Printf(TEXT("  %s [%s] %s\n"), *I.Name.ToString(), *I.Type.GetName(), *I.Category.ToString());
			if (const UEnum* Enum = I.Type.GetEnum())
			{
				for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
				{
					Out += TEXT("      \"") + Enum->GetDisplayNameTextByIndex(i).ToString() + TEXT("\"\n");
				}
			}
		}
		for (const FNiagaraExt_Variable& O : Schema.Outputs)
		{
			Out += FString::Printf(TEXT("  -> %s [%s]\n"), *O.Name.ToString(), *O.Type.GetName());
		}
		return Out;
	}
	UNiagaraSystem* System = Cast<UNiagaraSystem>(Asset);
	if (UNiagaraEmitter* Emitter = Cast<UNiagaraEmitter>(Asset))
	{
		// (an emitter is shown inside a system of its own)
		FNiagaraExternalEditContext Nothing;
		System = FEdit::CreateNiagaraSystem(TEXT("NS_Describe"), TEXT("/Temp/SD2Describe"), nullptr, Nothing);
		if (System)
		{
			FNiagaraExternalEditContext Ctx(System);
			FNiagaraExt_EmitterTopology Topology;
			FEdit::AddEmitter(Emitter, TEXT("Emitter"), Topology, Ctx);
		}
	}
	if (!System)
	{
		return TEXT("nothing to describe");
	}
	FNiagaraExternalEditContext Ctx(System);
	Out += TEXT("SYSTEM\n");
	DescribeStack(FRef(System, NAME_None, TEXT("SystemSpawnScript")), Ctx, Out);
	DescribeStack(FRef(System, NAME_None, TEXT("SystemUpdateScript")), Ctx, Out);
	for (const FNiagaraEmitterHandle& H : System->GetEmitterHandles())
	{
		Out += TEXT("EMITTER ") + H.GetName().ToString() + TEXT("\n");
		for (const TCHAR* S : Stacks)
		{
			DescribeStack(FRef(System, H.GetName(), S), Ctx, Out);
		}
		const FVersionedNiagaraEmitterData* Data = H.GetEmitterData();
		for (int32 r = 0; Data && r < Data->GetRenderers().Num(); ++r)
		{
			FRef Ref(System, H.GetName());
			Ref.RendererIndex = r;
			FNiagaraExt_RendererData Properties;
			FEdit::GetRendererData(Ref, Properties, Ctx);
			Out += TEXT("  ") + Data->GetRenderers()[r]->GetClass()->GetName() + TEXT(" ") + Properties.PropertyValues + TEXT("\n");
		}
	}
	for (const FText& E : Ctx.Errors)
	{
		Out += TEXT("ERROR ") + E.ToString() + TEXT("\n");
	}
	return Out;
}
