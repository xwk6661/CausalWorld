// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWTypes.h"

FText FCWItemUtils::GetItemDisplayName(FName ItemID)
{
	const FString IDStr = ItemID.ToString();

	if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
	{
		return FText::FromString(TEXT("领主银质烛台"));
	}
	if (ItemID == FName(TEXT("Item_PassagePermit")))
	{
		return FText::FromString(TEXT("北门通行手谕"));
	}
	if (ItemID == FName(TEXT("Item_Bronze_Dagger")))
	{
		return FText::FromString(TEXT("古铜短剑"));
	}
	if (ItemID == FName(TEXT("Item_Woodcutter_Axe")))
	{
		return FText::FromString(TEXT("木工伐木斧"));
	}
	if (ItemID == FName(TEXT("Item_IronSword")) || ItemID == FName(TEXT("item_iron_sword")))
	{
		return FText::FromString(TEXT("精钢直剑"));
	}
	if (ItemID == FName(TEXT("Item_GoldCoin")) || ItemID == FName(TEXT("item_gold_coin")))
	{
		return FText::FromString(TEXT("流通金币"));
	}
	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")) || ItemID == FName(TEXT("Item_HealthPotion")))
	{
		return FText::FromString(TEXT("金创药水"));
	}
	if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		return FText::FromString(TEXT("干粮便当"));
	}
	if (ItemID == FName(TEXT("Item_GateKey")) || ItemID == FName(TEXT("Item_NorthGateKey")))
	{
		return FText::FromString(TEXT("北门哨卡钥匙"));
	}
	if (ItemID == FName(TEXT("Item_ChestKey")) || ItemID == FName(TEXT("item_chest_key")))
	{
		return FText::FromString(TEXT("木箱铜质钥匙"));
	}
	if (ItemID == FName(TEXT("Item_Lockpick")))
	{
		return FText::FromString(TEXT("黑市精工开锁器"));
	}
	if (ItemID == FName(TEXT("Item_DebtNote")))
	{
		return FText::FromString(TEXT("领主府催债借据"));
	}

	// Fallback to cleaned readable name
	FString Cleaned = IDStr;
	Cleaned.RemoveFromStart(TEXT("Item_"));
	Cleaned.RemoveFromStart(TEXT("item_"));
	return FText::FromString(Cleaned);
}
