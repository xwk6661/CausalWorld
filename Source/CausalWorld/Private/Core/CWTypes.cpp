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

	// Step 2 《黑盐修道院》物品与货币
	if (ItemID == FName(TEXT("Item_PlayerCoins")))
	{
		return FText::FromString(TEXT("随身银币"));
	}
	if (ItemID == FName(TEXT("Item_CaravanGold")))
	{
		return FText::FromString(TEXT("商队银币"));
	}
	if (ItemID == FName(TEXT("Item_SedativeVial")))
	{
		return FText::FromString(TEXT("残余毒药瓶"));
	}
	if (ItemID == FName(TEXT("Item_CipherBox")))
	{
		return FText::FromString(TEXT("王室加密铁匣"));
	}
	if (ItemID == FName(TEXT("Item_BlankDecoyBox")))
	{
		return FText::FromString(TEXT("同款空木匣"));
	}
	if (ItemID == FName(TEXT("Item_CellarLedger")))
	{
		return FText::FromString(TEXT("地窖私酒账本"));
	}
	if (ItemID == FName(TEXT("Item_AconiteResidue")))
	{
		return FText::FromString(TEXT("乌头碱残粉"));
	}
	if (ItemID == FName(TEXT("Item_ApothecaryNote")))
	{
		return FText::FromString(TEXT("药房出库单"));
	}
	if (ItemID == FName(TEXT("Item_FakePlagueNote")))
	{
		return FText::FromString(TEXT("伪造疫病诊断书"));
	}
	if (ItemID == FName(TEXT("Item_LockpickSet")))
	{
		return FText::FromString(TEXT("万能开锁工具"));
	}
	if (ItemID == FName(TEXT("Item_RoyalPass")))
	{
		return FText::FromString(TEXT("王室特许路条"));
	}
	if (ItemID == FName(TEXT("Item_BellTowerKey")))
	{
		return FText::FromString(TEXT("钟楼暗道铜匙"));
	}
	if (ItemID == FName(TEXT("Item_StudyKey")))
	{
		return FText::FromString(TEXT("院长偏殿钥匙"));
	}
	if (ItemID == FName(TEXT("Item_StableKey")))
	{
		return FText::FromString(TEXT("马厩撤离门钥匙"));
	}
	if (ItemID == FName(TEXT("Item_MessengerPouchNote")))
	{
		return FText::FromString(TEXT("圣座驿站封条"));
	}
	if (ItemID == FName(TEXT("Item_OldVintageWine")))
	{
		return FText::FromString(TEXT("私酿黑麦陈酿"));
	}
	if (ItemID == FName(TEXT("Item_CaravanManifest")))
	{
		return FText::FromString(TEXT("商队货单残页"));
	}
	if (ItemID == FName(TEXT("Item_AbbotDiaryPage")))
	{
		return FText::FromString(TEXT("科沃斯的忏悔手札"));
	}
	if (ItemID == FName(TEXT("Currency_Coin")))
	{
		return FText::FromString(TEXT("随身银币"));
	}
	if (ItemID == FName(TEXT("Fact_Board_QuarantineDecree_Read")))
	{
		return FText::FromString(TEXT("疫病封锁令情报"));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_CorpseExamined")))
	{
		return FText::FromString(TEXT("信使尸检线索"));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_DornCrateExamined")))
	{
		return FText::FromString(TEXT("商队药箱异味线索"));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_CellarExamined")))
	{
		return FText::FromString(TEXT("地窖暗箱线索"));
	}
	if (ItemID == FName(TEXT("Fact_Notice_Read")))
	{
		return FText::FromString(TEXT("修道院告示情报"));
	}
	if (ItemID == FName(TEXT("Belief.Player.PoisonIsAconite")))
	{
		return FText::FromString(TEXT("乌头碱毒理实锤"));
	}
	if (ItemID == FName(TEXT("Truth.CipherBox.Destroyed")))
	{
		return FText::FromString(TEXT("密匣已销毁实情"));
	}

	// Fallback to cleaned readable name
	FString Cleaned = IDStr;
	Cleaned.RemoveFromStart(TEXT("Item_"));
	Cleaned.RemoveFromStart(TEXT("item_"));
	return FText::FromString(Cleaned);
}
