#include "DumperTestAuthoring.h"

#include "Engine/Blueprint.h"

#if WITH_EDITOR
#include "EdGraphSchema_K2.h"
#include "Kismet2/BlueprintEditorUtils.h"
#endif

bool UDumperTestAuthoring::AddVariable(UBlueprint* Blueprint, FName Name, const FString& Type, const FString& Default, UScriptStruct* Struct)
{
#if WITH_EDITOR
	if (!Blueprint) return false;
	if (FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, Name) != INDEX_NONE) return true;
	FEdGraphPinType Pin;
	if (Type == TEXT("int"))         Pin.PinCategory = UEdGraphSchema_K2::PC_Int;
	else if (Type == TEXT("bool"))   Pin.PinCategory = UEdGraphSchema_K2::PC_Boolean;
	else if (Type == TEXT("string")) Pin.PinCategory = UEdGraphSchema_K2::PC_String;
	else if (Type == TEXT("float"))
	{
		Pin.PinCategory = UEdGraphSchema_K2::PC_Real;
		Pin.PinSubCategory = UEdGraphSchema_K2::PC_Float;
	}
	else if (Type == TEXT("struct") && Struct)
	{
		Pin.PinCategory = UEdGraphSchema_K2::PC_Struct;
		Pin.PinSubCategoryObject = Struct;
	}
	else return false;
	return FBlueprintEditorUtils::AddMemberVariable(Blueprint, Name, Pin, Default);
#else
	return false;
#endif
}
