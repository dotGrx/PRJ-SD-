// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/AI/SD2CpuViewKeys.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"

uint32 FSD2CpuEnds::GetBits() const
{
	uint32 Bits = 0;
	for (ESD2CpuEnd End : When)
	{
		Bits |= 1u << (uint8)End;
	}
	return Bits;
}

FName FSD2CpuViewKeys::KeyName(const FProperty& Property)
{
	FString Name = Property.GetName();
	if (CastField<FBoolProperty>(&Property))
	{
		Name.RemoveFromStart(TEXT("b"), ESearchCase::CaseSensitive);
	}
	return FName(*Name);
}

UBlackboardKeyType* FSD2CpuViewKeys::MakeKeyType(const FProperty& Property, UObject* Outer)
{
	if (CastField<FBoolProperty>(&Property))
	{
		return NewObject<UBlackboardKeyType_Bool>(Outer);
	}
	if (CastField<FIntProperty>(&Property))
	{
		return NewObject<UBlackboardKeyType_Int>(Outer);
	}
	if (const FEnumProperty* Enum = CastField<FEnumProperty>(&Property))
	{
		UBlackboardKeyType_Enum* Key = NewObject<UBlackboardKeyType_Enum>(Outer);
		Key->EnumType = Enum->GetEnum();
		Key->EnumName = Enum->GetEnum()->GetName();
		Key->bIsEnumNameValid = true;
		return Key;
	}
	if (const FObjectProperty* Object = CastField<FObjectProperty>(&Property))
	{
		UBlackboardKeyType_Object* Key = NewObject<UBlackboardKeyType_Object>(Outer);
		Key->BaseClass = Object->PropertyClass;
		return Key;
	}
	return nullptr;
}

TArray<FString> FSD2CpuViewKeys::Bind(const UBlackboardData* Board)
{
	Keys.Reset();
	TArray<FString> Missing;
	for (TFieldIterator<FProperty> It(FSD2CpuView::StaticStruct()); It; ++It)
	{
		const FName Name = KeyName(**It);
		const FBlackboard::FKey Id = Board ? Board->GetKeyID(Name) : FBlackboard::InvalidKey;
		const FBlackboardEntry* Entry = Id != FBlackboard::InvalidKey ? Board->GetKey(Id) : nullptr;
		const UBlackboardKeyType* Want = MakeKeyType(**It, GetTransientPackage());
		if (!Entry || !Entry->KeyType || !Want || Entry->KeyType->GetClass() != Want->GetClass())
		{
			Missing.Add(Name.ToString());
			continue;
		}
		Keys.Add({ *It, Id });
	}
	return Missing;
}

void FSD2CpuViewKeys::Write(const FSD2CpuView& View, UBlackboardComponent& Board) const
{
	for (const FKey& K : Keys)
	{
		const void* Value = K.Property->ContainerPtrToValuePtr<void>(&View);
		if (const FBoolProperty* Bool = CastField<FBoolProperty>(K.Property))
		{
			Board.SetValue<UBlackboardKeyType_Bool>(K.Id, Bool->GetPropertyValue(Value));
		}
		else if (const FIntProperty* Int = CastField<FIntProperty>(K.Property))
		{
			Board.SetValue<UBlackboardKeyType_Int>(K.Id, Int->GetPropertyValue(Value));
		}
		else if (CastField<FEnumProperty>(K.Property))
		{
			Board.SetValue<UBlackboardKeyType_Enum>(K.Id, *static_cast<const uint8*>(Value));
		}
		else if (const FObjectProperty* Object = CastField<FObjectProperty>(K.Property))
		{
			Board.SetValue<UBlackboardKeyType_Object>(K.Id, Object->GetObjectPropertyValue(Value));
		}
	}
}
