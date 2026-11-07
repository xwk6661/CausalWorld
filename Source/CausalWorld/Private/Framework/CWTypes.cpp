// Copyright CausalWorld Project. All Rights Reserved.

#include "Framework/CWTypes.h"

FText FCWItemUtils::GetItemDisplayName(FName ItemID)
{
	const FString IDStr = ItemID.ToString();

	if (ItemID == FName(TEXT("Item_Silver_Candlestick")) || IDStr.Equals(TEXT("Item_Silver_Candlestick"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("领主银质烛台"));
	}
	if (ItemID == FName(TEXT("Item_PassagePermit")) || IDStr.Equals(TEXT("Item_PassagePermit"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("北门通行手谕"));
	}
	if (ItemID == FName(TEXT("Item_Bronze_Dagger")) || IDStr.Equals(TEXT("Item_Bronze_Dagger"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("古铜短剑"));
	}
	if (ItemID == FName(TEXT("Item_Woodcutter_Axe")) || IDStr.Equals(TEXT("Item_Woodcutter_Axe"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("木工伐木斧"));
	}
	if (ItemID == FName(TEXT("Item_GoldCoin")) || IDStr.Equals(TEXT("item_gold_coin"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("流通金币"));
	}
	if (ItemID == FName(TEXT("Item_Potion_Health")) || IDStr.Equals(TEXT("item_potion_health"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("金创药水"));
	}
	if (ItemID == FName(TEXT("Item_Ration")) || IDStr.Equals(TEXT("item_ration"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("干粮便当"));
	}
	if (ItemID == FName(TEXT("Item_GateKey")) || IDStr.Equals(TEXT("Item_NorthGateKey"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("北门哨卡钥匙"));
	}
	if (ItemID == FName(TEXT("Item_ChestKey")) || IDStr.Equals(TEXT("item_chest_key"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("木箱铜质钥匙"));
	}
	if (ItemID == FName(TEXT("Item_Lockpick")) || IDStr.Equals(TEXT("Item_Lockpick"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("黑市精工开锁器"));
	}
	if (ItemID == FName(TEXT("Item_DebtNote")) || IDStr.Equals(TEXT("Item_DebtNote"), ESearchCase::IgnoreCase))
	{
		return FText::FromString(TEXT("领主府催债借据"));
	}

	// Fallback to cleaned readable name
	FString Cleaned = IDStr;
	Cleaned.RemoveFromStart(TEXT("Item_"));
	Cleaned.RemoveFromStart(TEXT("item_"));
	return FText::FromString(Cleaned);
}
