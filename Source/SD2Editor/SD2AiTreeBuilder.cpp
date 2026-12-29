// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2AiTreeBuilder.h"
#include "SD2/AI/SD2BTNodes.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/AI/SD2CpuViewKeys.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "BehaviorTree/Tasks/BTTask_RunBehavior.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_BehaviorTree.h"
#include "Engine/DataTable.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/MetaData.h"
#include "UObject/Package.h"
#include "UObject/UObjectHash.h"

namespace
{
	/** what a tree was made from and what came out, noted in its package: another import knows whether somebody has edited it since */
	const TCHAR* const MadeFrom = TEXT("SD2MadeFrom");
	const TCHAR* const MadeInto = TEXT("SD2MadeInto");
	/** goes up when this file makes something else of the same description */
	constexpr int32 BuilderVersion = 3;

	template <class TProperty, class TValue>
	bool Set(UObject* Object, const TCHAR* Name, const TValue& Value)
	{
		const TProperty* Property = FindFProperty<TProperty>(Object->GetClass(), Name);
		if (Property)
		{
			Property->SetPropertyValue_InContainer(Object, Value);
		}
		return Property != nullptr;
	}

	template <class E>
	bool Read(const FJsonObject& Json, const TCHAR* Field, E& Out)
	{
		FString Name;
		const int64 Value = Json.TryGetStringField(Field, Name) ? StaticEnum<E>()->GetValueByNameString(Name) : INDEX_NONE;
		Out = (E)Value;
		return Value != INDEX_NONE;
	}

	bool ReadChance(const FJsonObject& Json, FSD2AiChance& Out)
	{
		return Json.TryGetNumberField(TEXT("Fresh"), Out.Fresh) && Json.TryGetNumberField(TEXT("Hurt"), Out.Hurt)
			&& Json.TryGetNumberField(TEXT("BadlyHurt"), Out.BadlyHurt) && Json.TryGetNumberField(TEXT("NearlyBeaten"), Out.NearlyBeaten);
	}

	/** SelfOnATable -> Self on a Table */
	FString InWords(const FString& Name)
	{
		FString Out = FName::NameToDisplayString(Name, false);
		for (int32 i = Out.Len() - 3; i >= 0; --i)
		{
			if (Out[i] == TEXT('A') && (i == 0 || Out[i - 1] == TEXT(' ')) && FChar::IsUpper(Out[i + 1]) && FChar::IsLower(Out[i + 2]))
			{
				Out = Out.Left(i) + (i ? TEXT("a ") : TEXT("A ")) + Out.Mid(i + 1);
			}
		}
		return Out;
	}

	/** makes the nodes of one tree */
	struct FNodeMaker
	{
		UBehaviorTree& Tree;
		TArray<FString>& Problems;

		void Problem(const FString& Where, const FString& What) { Problems.Add(Where + TEXT(": ") + What); }

		template <class T>
		T* New(const FString& Name = FString())
		{
			T* Node = NewObject<T>(&Tree, NAME_None, RF_Transactional);
			if (!Name.IsEmpty())
			{
				Node->NodeName = Name;
			}
			return Node;
		}

		UBTDecorator* Condition(const FJsonObject& Json, const FString& Where)
		{
			const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
			if (Json.TryGetArrayField(TEXT("Near"), Pair) && Pair->Num() == 2)
			{
				UBTDecorator_SD2Near* Near = New<UBTDecorator_SD2Near>();
				Near->Within = (int32)(*Pair)[0]->AsNumber();
				Near->WithinWithAThing = (int32)(*Pair)[1]->AsNumber();
				Near->InitializeFromAsset(Tree);
				return Near;
			}
			FString Key, Is;
			bool bIs = false, bNot = false;
			int32 Number = 0;
			Json.TryGetStringField(TEXT("Key"), Key);
			Json.TryGetBoolField(TEXT("Not"), bNot);
			const UBlackboardData* Board = Tree.BlackboardAsset;
			const FBlackboard::FKey Id = Board->GetKeyID(FName(*Key));
			const FBlackboardEntry* Entry = Id != FBlackboard::InvalidKey ? Board->GetKey(Id) : nullptr;
			if (!Entry || !Entry->KeyType)
			{
				Problem(Where, FString::Printf(TEXT("the blackboard has no key %s"), *Key));
				return nullptr;
			}
			UBTDecorator_Blackboard* Test = New<UBTDecorator_Blackboard>();
			const FStructProperty* Selector = FindFProperty<FStructProperty>(Test->GetClass(), TEXT("BlackboardKey"));
			Selector->ContainerPtrToValuePtr<FBlackboardKeySelector>(Test)->SelectedKeyName = Entry->EntryName;
			bool bOk = false;
			const FString Words = InWords(Key);
			if (Entry->KeyType->IsA<UBlackboardKeyType_Bool>() && Json.TryGetBoolField(TEXT("Is"), bIs))
			{
				Test->NodeName = (bIs != bNot ? TEXT("If ") : TEXT("Unless ")) + Words;
				const uint8 Op = bIs != bNot ? EBasicKeyOperation::Set : EBasicKeyOperation::NotSet;
				bOk = Set<FByteProperty>(Test, TEXT("OperationType"), Op) && Set<FByteProperty>(Test, TEXT("BasicOperation"), Op);
			}
			else if (const UBlackboardKeyType_Enum* Enum = Cast<UBlackboardKeyType_Enum>(Entry->KeyType))
			{
				const int64 Value = Enum->EnumType && Json.TryGetStringField(TEXT("Is"), Is) ? Enum->EnumType->GetValueByNameString(Is) : INDEX_NONE;
				const uint8 Op = bNot ? EArithmeticKeyOperation::NotEqual : EArithmeticKeyOperation::Equal;
				Test->NodeName = FString::Printf(TEXT("%s %s: %s"), bNot ? TEXT("Unless") : TEXT("If"), *Words, *InWords(Is));
				bOk = Value != INDEX_NONE && Set<FByteProperty>(Test, TEXT("OperationType"), Op) && Set<FByteProperty>(Test, TEXT("ArithmeticOperation"), Op)
					&& Set<FIntProperty>(Test, TEXT("IntValue"), (int32)Value) && Set<FStrProperty>(Test, TEXT("StringValue"), Enum->EnumType->GetNameByValue(Value).ToString());
			}
			else if (Entry->KeyType->IsA<UBlackboardKeyType_Int>())
			{
				const bool bBelow = Json.TryGetNumberField(TEXT("Below"), Number);
				const uint8 Op = bBelow ? EArithmeticKeyOperation::Less : EArithmeticKeyOperation::Greater;
				Test->NodeName = FString::Printf(TEXT("If %s %s"), *Words, bBelow ? TEXT("Below ") : TEXT("Above "));
				bOk = (bBelow || Json.TryGetNumberField(TEXT("Above"), Number)) && Set<FByteProperty>(Test, TEXT("OperationType"), Op)
					&& Set<FByteProperty>(Test, TEXT("ArithmeticOperation"), Op) && Set<FIntProperty>(Test, TEXT("IntValue"), Number);
			}
			if (!bOk)
			{
				Problem(Where, FString::Printf(TEXT("the condition on %s cannot be made"), *Key));
			}
			if (Entry->KeyType->IsA<UBlackboardKeyType_Int>())
			{
				Test->NodeName.AppendInt(Number);
			}
			static_cast<UBTNode*>(Test)->InitializeFromAsset(Tree);
			return Test;
		}

		UBTTaskNode* Task(const FString& Kind, const FString& Name, const FJsonObject& Json, const FString& Where)
		{
			if (Kind == TEXT("GoOn"))
			{
				UBTTask_SD2GoOn* GoOn = New<UBTTask_SD2GoOn>(Name);
				if (!Read(Json, TEXT("With"), GoOn->With))
				{
					Problem(Where, TEXT("go on with what?"));
				}
				GoOn->InitializeFromAsset(Tree);
				return GoOn;
			}
			if (Kind == TEXT("RunTree"))
			{
				FString Path;
				UBTTask_RunBehavior* Run = New<UBTTask_RunBehavior>(Name);
				UBehaviorTree* Other = Json.TryGetStringField(TEXT("Tree"), Path) ? LoadObject<UBehaviorTree>(nullptr, *Path) : nullptr;
				if (!Other || !Set<FObjectProperty>(Run, TEXT("BehaviorAsset"), TObjectPtr<UObject>(Other)))
				{
					Problem(Where, FString::Printf(TEXT("there is no tree %s"), *Path));
				}
				else if (Other->BlackboardAsset != Tree.BlackboardAsset)
				{
					Problem(Where, FString::Printf(TEXT("%s has to be made first"), *Path));
				}
				Run->InitializeFromAsset(Tree);
				return Run;
			}
			if (Kind != TEXT("Choose"))
			{
				Problem(Where, FString::Printf(TEXT("%s is no kind of node"), *Kind));
				return nullptr;
			}
			UBTTask_SD2Choose* Choose = New<UBTTask_SD2Choose>(Name);
			const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
			Json.TryGetBoolField(TEXT("OnlyToReverse"), Choose->bOnlyToReverse);
			if (!Json.TryGetArrayField(TEXT("Options"), List) || List->IsEmpty())
			{
				Problem(Where, TEXT("there is nothing to choose from"));
				return Choose;
			}
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				const FJsonObject& O = *V->AsObject();
				FSD2CpuOption& Option = Choose->Options.AddDefaulted_GetRef();
				FString Chance, OnlyIf;
				const TSharedPtr<FJsonObject>* ForAll = nullptr;
				const bool bChance = O.TryGetStringField(TEXT("Chance"), Chance) || (O.TryGetObjectField(TEXT("ForAll"), ForAll) && ReadChance(**ForAll, Option.ForAll));
				const bool bRest = Read(O, TEXT("Action"), Option.Action) && Read(O, TEXT("Buttons"), Option.Buttons) && O.TryGetBoolField(TEXT("EmptyHands"), Option.bEmptyHands)
					&& O.TryGetStringField(TEXT("OnlyIf"), OnlyIf);
				if (!bChance || !bRest || (!OnlyIf.IsEmpty() && Tree.BlackboardAsset->GetKeyType(Tree.BlackboardAsset->GetKeyID(FName(*OnlyIf))) != UBlackboardKeyType_Bool::StaticClass()))
				{
					Problem(Where, FString::Printf(TEXT("option %d cannot be made"), Choose->Options.Num()));
				}
				Option.Chance = Chance.IsEmpty() ? NAME_None : FName(*Chance);
				Option.OnlyIf.SelectedKeyName = OnlyIf.IsEmpty() ? NAME_None : FName(*OnlyIf);
			}
			Choose->InitializeFromAsset(Tree);
			return Choose;
		}

		UBTCompositeNode* Composite(const FString& Kind, const FString& Name, const FJsonObject& Json, const FString& Where)
		{
			UBTCompositeNode* Node = Kind == TEXT("Selector") ? (UBTCompositeNode*)New<UBTComposite_Selector>(Name) : New<UBTComposite_SD2FirstThatFits>(Name);
			Node->InitializeFromAsset(Tree);
			bool bLooks = false;
			if (Json.TryGetBoolField(TEXT("LookAround"), bLooks) && bLooks)
			{
				Node->Services.Add(New<UBTService_SD2Perception>());
				Node->Services.Last()->InitializeFromAsset(Tree);
			}
			for (const TSharedPtr<FJsonValue>& V : Json.GetArrayField(TEXT("Children")))
			{
				const FJsonObject& Child = *V->AsObject();
				FString ChildKind, ChildName;
				Child.TryGetStringField(TEXT("Node"), ChildKind);
				Child.TryGetStringField(TEXT("Name"), ChildName);
				const FString At = Where + TEXT(" > ") + ChildName;
				FBTCompositeChild& C = Node->Children.AddDefaulted_GetRef();
				for (const TSharedPtr<FJsonValue>& If : Child.GetArrayField(TEXT("If")))
				{
					if (UBTDecorator* D = Condition(*If->AsObject(), At))
					{
						C.Decorators.Add(D);
					}
				}
				if (Child.HasField(TEXT("Children")))
				{
					UBTCompositeNode* Made = Composite(ChildKind, ChildName, Child, At);
					Node->Children.Last().ChildComposite = Made;
				}
				else
				{
					Node->Children.Last().ChildTask = Task(ChildKind, ChildName, Child, At);
				}
			}
			return Node;
		}
	};

	/** a tree as text: every node with what it says about itself, in order */
	void Describe(const UBTCompositeNode* Node, int32 Depth, TArray<FString>& Out)
	{
		auto Line = [&Out](int32 At, const UBTNode* N, const TCHAR* What)
		{
			Out.Add(FString::Printf(TEXT("%d%s %s '%s' %s"), At, What, N ? *N->GetClass()->GetName() : TEXT("-"), N ? *N->NodeName : TEXT(""), N ? *N->GetStaticDescription() : TEXT("")));
		};
		Line(Depth, Node, TEXT(""));
		for (const UBTService* S : Node->Services)
		{
			Line(Depth, S, TEXT(" service"));
		}
		for (const FBTCompositeChild& C : Node->Children)
		{
			for (const UBTDecorator* D : C.Decorators)
			{
				Line(Depth + 1, D, TEXT(" if"));
			}
			if (C.ChildComposite)
			{
				Describe(C.ChildComposite, Depth + 1, Out);
			}
			else
			{
				Line(Depth + 1, C.ChildTask, TEXT(""));
				for (const UBTService* S : C.ChildTask ? C.ChildTask->Services : TArray<TObjectPtr<UBTService>>())
				{
					Line(Depth + 1, S, TEXT(" service"));
				}
			}
		}
	}

	TArray<FString> Describe(const UBehaviorTree& Tree)
	{
		TArray<FString> Out;
		Out.Add(GetPathNameSafe(Tree.BlackboardAsset));
		if (Tree.RootNode)
		{
			Describe(Tree.RootNode, 0, Out);
		}
		return Out;
	}

	// -------------------------------------------------------------------------------------- the graph the Behavior Tree editor shows

	int32 LongestLine(const FString& Text)
	{
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines, false);
		int32 Longest = 0;
		for (const FString& L : Lines)
		{
			Longest = FMath::Max(Longest, L.Len());
		}
		return Longest;
	}

	int32 NumLines(const FString& Text)
	{
		int32 N = 1;
		for (const TCHAR C : Text)
		{
			N += C == TEXT('\n') ? 1 : 0;
		}
		return N;
	}

	/** how big a node is about on the screen */
	FVector2D SizeOf(const UBehaviorTreeGraphNode* Node)
	{
		float Width = 180.0f, Height = 34.0f;
		TArray<const UBehaviorTreeGraphNode*> Parts = { Node };
		Parts.Append(Node->Decorators);
		Parts.Append(Node->Services);
		for (const UBehaviorTreeGraphNode* Part : Parts)
		{
			if (const UBTNode* N = Part ? Cast<UBTNode>(Part->NodeInstance) : nullptr)
			{
				Width = FMath::Max3(Width, 6.4f * LongestLine(N->GetStaticDescription()), 40.0f + 10.0f * N->GetNodeName().Len());
				Height += 32.0f + 15.0f * NumLines(N->GetStaticDescription());
			}
		}
		return FVector2D(Width + 24.0f, Height);
	}

	TArray<UBehaviorTreeGraphNode*> ChildrenOf(const UBehaviorTreeGraphNode* Node)
	{
		TArray<UBehaviorTreeGraphNode*> Out;
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			for (const UEdGraphPin* Other : Pin && Pin->Direction == EGPD_Output ? Pin->LinkedTo : TArray<UEdGraphPin*>())
			{
				if (UBehaviorTreeGraphNode* Child = Other ? Cast<UBehaviorTreeGraphNode>(Other->GetOwningNode()) : nullptr)
				{
					Out.Add(Child);
				}
			}
		}
		return Out;
	}

	constexpr float GapAcross = 40.0f, GapDown = 90.0f;

	/** how wide a node is with everything below it */
	float WidthOf(UBehaviorTreeGraphNode* Node, TMap<UBehaviorTreeGraphNode*, float>& Widths)
	{
		float Below = -GapAcross;
		for (UBehaviorTreeGraphNode* Child : ChildrenOf(Node))
		{
			Below += WidthOf(Child, Widths) + GapAcross;
		}
		return Widths.Add(Node, FMath::Max((float)SizeOf(Node).X, Below));
	}

	void Place(UBehaviorTreeGraphNode* Node, float X, float Y, const TMap<UBehaviorTreeGraphNode*, float>& Widths)
	{
		const FVector2D Size = SizeOf(Node);
		const TArray<UBehaviorTreeGraphNode*> Children = ChildrenOf(Node);
		const float Width = Widths.FindRef(Node);
		Node->NodePosX = (int32)(X + (Width - Size.X) / 2);
		Node->NodePosY = (int32)Y;
		float Below = -GapAcross;
		for (UBehaviorTreeGraphNode* Child : Children)
		{
			Below += Widths.FindRef(Child) + GapAcross;
		}
		float At = X + (Width - Below) / 2;
		for (UBehaviorTreeGraphNode* Child : Children)
		{
			Place(Child, At, Y + Size.Y + GapDown, Widths);
			At += Widths.FindRef(Child) + GapAcross;
		}
	}

	/** the graph from the nodes; whatever goes wrong with it is a problem */
	void MakeGraph(UBehaviorTree& Tree, TArray<FString>& Problems)
	{
		const TArray<FString> Before = Describe(Tree);
		UBehaviorTreeGraph* Graph = CastChecked<UBehaviorTreeGraph>(FBlueprintEditorUtils::CreateNewGraph(&Tree, TEXT("Behavior Tree"),
			UBehaviorTreeGraph::StaticClass(), UEdGraphSchema_BehaviorTree::StaticClass()));
		Tree.BTGraph = Graph;
		Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
		Graph->OnCreated();
		Graph->Initialize();                                         // the editor makes its nodes from the tree's
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (UBehaviorTreeGraphNode_Root* Root = Cast<UBehaviorTreeGraphNode_Root>(Node))
			{
				TMap<UBehaviorTreeGraphNode*, float> Widths;
				WidthOf(Root, Widths);
				Place(Root, 0.0f, 0.0f, Widths);
				break;
			}
		}
		Graph->UpdateAsset(UBehaviorTreeGraph::ClearDebuggerFlags | UBehaviorTreeGraph::KeepRebuildCounter);
		// while the graph is made the editor takes some nodes for orphans; they belong to the tree, as after a paste
		int32 Empty = 0;
		Graph->UpdateClassData();                                    // (also has every node look for its own mistakes)
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UAIGraphNode* Own = Cast<UAIGraphNode>(Node);
			TArray<UAIGraphNode*> All;
			if (Own)
			{
				All.Add(Own);
				All.Append(Own->SubNodes);
			}
			for (UAIGraphNode* Part : All)
			{
				UObject* Instance = Part ? Part->NodeInstance.Get() : nullptr;
				if (!Instance)
				{
					Empty += Part && Part->IsA<UBehaviorTreeGraphNode_Root>() ? 0 : 1;
					continue;
				}
				if (Instance->GetOuter() != &Tree)
				{
					Instance->Rename(nullptr, &Tree, REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
				}
				Instance->ClearFlags(RF_Transient);
				if (!Part->ErrorMessage.IsEmpty())
				{
					Problems.Add(FString::Printf(TEXT("%s: %s"), *CastChecked<UBTNode>(Instance)->GetNodeName(), *Part->ErrorMessage));
				}
			}
		}
		if (Empty > 0)
		{
			Problems.Add(FString::Printf(TEXT("%d nodes of the graph have no node of the tree"), Empty));
		}
		const TArray<FString> After = Describe(Tree);
		for (int32 i = 0; i < FMath::Max(Before.Num(), After.Num()); ++i)
		{
			if (!Before.IsValidIndex(i) || !After.IsValidIndex(i) || Before[i] != After[i])
			{
				Problems.Add(FString::Printf(TEXT("the editor changed the tree: '%s' is now '%s'"), Before.IsValidIndex(i) ? *Before[i] : TEXT("-"), After.IsValidIndex(i) ? *After[i] : TEXT("-")));
				break;
			}
		}
	}

	void Clear(UBehaviorTree& Tree)
	{
		TArray<UObject*> Inner;
		GetObjectsWithOuter(&Tree, Inner, EGetObjectsFlags::None);
		for (UObject* Old : Inner)
		{
			Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			Old->MarkAsGarbage();
		}
		Tree.RootNode = nullptr;
		Tree.RootDecorators.Empty();
		Tree.RootDecoratorOps.Empty();
		Tree.BTGraph = nullptr;
	}
}

FString USD2AiTreeBuilder::FillBlackboard(UBlackboardData* Board)
{
	if (!Board)
	{
		return TEXT("not a blackboard");
	}
	TArray<FBlackboardEntry> Keys = Board->Keys;
	bool bSame = true;
	for (TFieldIterator<FProperty> It(FSD2CpuView::StaticStruct()); It; ++It)
	{
		FBlackboardEntry Want;
		Want.EntryName = FSD2CpuViewKeys::KeyName(**It);
		Want.EntryDescription = It->GetMetaData(TEXT("ToolTip"));
		Want.EntryCategory = FName(*It->GetMetaData(TEXT("Category")));
		Want.KeyType = FSD2CpuViewKeys::MakeKeyType(**It, Board);
		if (!Want.KeyType)
		{
			return FString::Printf(TEXT("%s: a blackboard cannot hold %s"), *Board->GetName(), *It->GetName());
		}
		FBlackboardEntry* Now = Keys.FindByPredicate([&Want](const FBlackboardEntry& E) { return E.EntryName == Want.EntryName; });
		auto EnumOf = [](const FBlackboardEntry& E) { const UBlackboardKeyType_Enum* K = Cast<UBlackboardKeyType_Enum>(E.KeyType); return K ? K->EnumType.Get() : nullptr; };
		auto ClassOf = [](const FBlackboardEntry& E) { const UBlackboardKeyType_Object* K = Cast<UBlackboardKeyType_Object>(E.KeyType); return K ? K->BaseClass.Get() : nullptr; };
		if (Now && Now->KeyType && Now->KeyType->GetClass() == Want.KeyType->GetClass() && EnumOf(*Now) == EnumOf(Want) && ClassOf(*Now) == ClassOf(Want)
			&& Now->EntryDescription == Want.EntryDescription && Now->EntryCategory == Want.EntryCategory)
		{
			continue;
		}
		bSame = false;
		if (Now)
		{
			*Now = Want;
		}
		else
		{
			Keys.Add(Want);
		}
	}
	if (bSame)
	{
		return TEXT("SAME");
	}
	Board->Modify();
	Board->Keys = Keys;
	Board->UpdateParentKeys();
	Board->PostEditChange();
	Board->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2AiTreeBuilder::FillTree(UBehaviorTree* Tree, const FString& Json, bool bForce)
{
	if (!Tree)
	{
		return TEXT("not a behaviour tree");
	}
	const FString From = FMD5::HashAnsiString(*FString::Printf(TEXT("%d %s"), BuilderVersion, *Json));
	FMetaData& Notes = Tree->GetPackage()->GetMetaData();
	if (Tree->RootNode && !bForce)
	{
		const bool bUntouched = Notes.GetValue(Tree, MadeInto) == FMD5::HashAnsiString(*FString::Join(Describe(*Tree), TEXT("\n")));
		if (!bUntouched)
		{
			return TEXT("KEPT");
		}
		if (Notes.GetValue(Tree, MadeFrom) == From)
		{
			return TEXT("SAME");
		}
	}
	TSharedPtr<FJsonObject> Json0;
	const TSharedPtr<FJsonObject>* Root = nullptr;
	FString BoardPath, Kind, Name;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Json0) || !Json0.IsValid() || !Json0->TryGetObjectField(TEXT("Root"), Root)
		|| !Json0->TryGetStringField(TEXT("Blackboard"), BoardPath))
	{
		return FString::Printf(TEXT("%s: the JSON is not a tree"), *Tree->GetName());
	}
	UBlackboardData* Board = LoadObject<UBlackboardData>(nullptr, *BoardPath);
	if (!Board)
	{
		return FString::Printf(TEXT("%s: there is no blackboard %s"), *Tree->GetName(), *BoardPath);
	}
	(*Root)->TryGetStringField(TEXT("Node"), Kind);
	(*Root)->TryGetStringField(TEXT("Name"), Name);

	// first in a tree of its own: the asset only changes when everything is right
	TArray<FString> Problems;
	UBehaviorTree* Draft = NewObject<UBehaviorTree>(GetTransientPackage());
	Draft->BlackboardAsset = Board;
	FNodeMaker{ *Draft, Problems }.Composite(Kind, Name, **Root, Name);
	if (Problems.IsEmpty())
	{
		Tree->Modify();
		Clear(*Tree);
		Tree->BlackboardAsset = Board;
		Tree->RootNode = FNodeMaker{ *Tree, Problems }.Composite(Kind, Name, **Root, Name);
		MakeGraph(*Tree, Problems);
	}
	if (Problems.Num() > 0)
	{
		return FString::Printf(TEXT("%s:\n  %s"), *Tree->GetName(), *FString::Join(Problems, TEXT("\n  ")));
	}
	Notes.SetValue(Tree, MadeFrom, *From);
	Notes.SetValue(Tree, MadeInto, *FMD5::HashAnsiString(*FString::Join(Describe(*Tree), TEXT("\n"))));
	Tree->MarkPackageDirty();
	return TEXT("OK");
}

FString USD2AiTreeBuilder::FillChances(UDataTable* Table, const FString& Json)
{
	if (!Table || Table->GetRowStruct() != FSD2AiChance::StaticStruct())
	{
		return FString::Printf(TEXT("%s: not a table of chances"), *GetNameSafe(Table));
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedPtr<FJsonObject>* Rows = nullptr;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid() || !Root->TryGetObjectField(TEXT("Rows"), Rows))
	{
		return FString::Printf(TEXT("%s: the JSON has no rows"), *Table->GetName());
	}
	TArray<TPair<FName, FSD2AiChance>> Want;
	for (const auto& Row : (*Rows)->Values)
	{
		const TSharedPtr<FJsonObject>* Values = nullptr;
		FSD2AiChance Chance;
		if (!Row.Value->TryGetObject(Values) || !ReadChance(**Values, Chance) || (*Values)->Values.Num() != 4)
		{
			return FString::Printf(TEXT("%s: %s is not a chance"), *Table->GetName(), *FString(Row.Key));
		}
		Want.Emplace(FName(*FString(Row.Key)), Chance);
	}
	bool bSame = Table->GetRowMap().Num() == Want.Num();
	int32 i = 0;
	for (const TPair<FName, uint8*>& Now : Table->GetRowMap())
	{
		bSame = bSame && Now.Key == Want[i].Key && FSD2AiChance::StaticStruct()->CompareScriptStruct(Now.Value, &Want[i].Value, PPF_None);
		++i;
		if (!bSame)
		{
			break;
		}
	}
	if (bSame)
	{
		return TEXT("SAME");
	}
	Table->Modify();
	Table->EmptyTable();
	for (const TPair<FName, FSD2AiChance>& Row : Want)
	{
		Table->AddRow(Row.Key, Row.Value);
	}
	Table->PostEditChange();
	Table->MarkPackageDirty();
	return TEXT("OK");
}
