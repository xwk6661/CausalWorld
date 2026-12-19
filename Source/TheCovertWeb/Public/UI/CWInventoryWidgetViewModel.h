// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWCharacterSheetViewModel.h"
#include "UI/CWInventoryViewModel.h"
#include "CWInventoryWidgetViewModel.generated.h"

USTRUCT(BlueprintType)
struct FCWInventoryItemUIData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	int32 SlotIndex = -1;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FName ItemID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	int32 Count = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	float UnitWeight = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	float TotalWeight = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	int32 UnitValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	bool bIsStolen = false;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FName OriginalOwnerID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	bool bCanUse = false;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	bool bReadable = false;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	bool bCanDrop = true;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FText CategoryLabel;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	ECWInventoryRarityTone RarityTone = ECWInventoryRarityTone::Common;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FName IconAssetId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FText DescriptionText;
};

USTRUCT(BlueprintType)
struct FCWInventoryWidgetViewModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	TArray<FCWInventoryItemUIData> Items;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory")
	FCWCharacterSheetViewModel CharacterSheet;
};
