// Authoring help for tools/ue-sample/make_blueprint_fields.py. A Blueprint variable is the one property whose name may
// hold any character (UHT takes ASCII only) and whose bool is a whole byte on a Blueprint class, and UE 5.4's editor
// scripting has no call that adds one. In a package the functions exist and do nothing.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DumperTestAuthoring.generated.h"

UCLASS()
class DUMPERTEST_API UDumperTestAuthoring : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/// Add the variable `Name` to `Blueprint`, unless it has one. `Type` is int, bool, float, string or struct (then
	/// `Struct` is its type). Returns whether the Blueprint has the variable afterwards.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Authoring")
	static bool AddVariable(UBlueprint* Blueprint, FName Name, const FString& Type, const FString& Default, UScriptStruct* Struct);
};
