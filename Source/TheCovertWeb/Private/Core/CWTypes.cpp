// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Core/CWTypes.h"
#include "Simulation/CWContentRegistrySubsystem.h"

FCWItemMetadata FCWItemUtils::GetItemMetadata(FName ItemID)
{
	auto MakeMeta = [](
		const TCHAR* Name,
		const TCHAR* Desc,
		ECWItemCategory Cat,
		ECWItemRarity Rarity,
		const TCHAR* Glyph,
		const FLinearColor& Col,
		bool bUsable = false,
		bool bReadable = false) -> FCWItemMetadata
	{
		FCWItemMetadata M;
		M.DisplayName = FText::FromString(Name);
		M.Description = FText::FromString(Desc);
		M.Category = Cat;
		M.Rarity = Rarity;
		M.IconGlyph = Glyph;
		M.IconColor = Col;
		M.bUsable = bUsable;
		M.bReadable = bReadable;
		return M;
	};

	// 1. 优先从运行期内容包注册表读取数据驱动物品定义（场景资产唯一来源）
	if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get())
	{
		if (const FCWContentItemSpec* Spec = Registry->FindItemSpec(ItemID))
		{
			return MakeMeta(
				Spec->DisplayName.IsEmpty() ? *ItemID.ToString() : *Spec->DisplayName,
				Spec->Description.IsEmpty() ? TEXT("随身携行的物件。") : *Spec->Description,
				Spec->Category,
				Spec->Rarity,
				Spec->IconGlyph.IsEmpty() ? TEXT("物") : *Spec->IconGlyph,
				Spec->IconColor,
				Spec->bUsable,
				Spec->bReadable);
		}
		const FString DisplayStr = Registry->ResolveEntityDisplayName(ItemID);
		if (!DisplayStr.IsEmpty() && DisplayStr != ItemID.ToString())
		{
			return MakeMeta(*DisplayStr, TEXT("已登记的线索或场景实体凭据。"),
				ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("情"), FLinearColor(0.45f, 0.85f, 0.96f));
		}
	}

	// 2. 跨场景通用基础物品保底（无具体关卡角色/地名依赖）
	if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
	{
		return MakeMeta(TEXT("银质烛台"),
			TEXT("纯银铸造的三头枝形烛台，造价不菲，若来源不明容易招致守卫盘查。"),
			ECWItemCategory::Evidence, ECWItemRarity::Rare, TEXT("器"), FLinearColor(0.75f, 0.85f, 0.98f));
	}
	if (ItemID == FName(TEXT("Item_PassagePermit")) || ItemID == FName(TEXT("Item_TownClearance")))
	{
		return MakeMeta(TEXT("特别通行手谕"),
			TEXT("治安官亲笔签署并加盖公堂金印的特别通行令，可出示给哨卡守卫直接放行。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("令"), FLinearColor(0.96f, 0.78f, 0.25f), true, true);
	}
	if (ItemID == FName(TEXT("Item_Bronze_Dagger")))
	{
		return MakeMeta(TEXT("古铜短剑"),
			TEXT("刃口磨得锋利的旧制防身短剑，适合近身贴战防身。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("刃"), FLinearColor(0.82f, 0.56f, 0.30f));
	}
	if (ItemID == FName(TEXT("Item_Woodcutter_Axe")))
	{
		return MakeMeta(TEXT("木工伐木斧"),
			TEXT("沉重结实的山林伐木短斧。"),
			ECWItemCategory::Misc, ECWItemRarity::Common, TEXT("斧"), FLinearColor(0.68f, 0.58f, 0.45f));
	}
	if (ItemID == FName(TEXT("Item_IronSword")) || ItemID == FName(TEXT("item_iron_sword")))
	{
		return MakeMeta(TEXT("精钢直剑"),
			TEXT("行省制式双刃佩剑，剑身笔直均衡。"),
			ECWItemCategory::Misc, ECWItemRarity::Rare, TEXT("剑"), FLinearColor(0.62f, 0.78f, 0.96f));
	}
	if (ItemID == FName(TEXT("Item_GoldCoin")) || ItemID == FName(TEXT("item_gold_coin")) || ItemID == FName(TEXT("Item_PlayerCoins")) || ItemID == FName(TEXT("Currency_Coin")))
	{
		return MakeMeta(TEXT("流通钱币"),
			TEXT("各镇商铺通用的足重货币，可用于购置工具或交涉打点。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("币"), FLinearColor(0.96f, 0.80f, 0.22f));
	}
	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")) || ItemID == FName(TEXT("Item_HealthPotion")))
	{
		return MakeMeta(TEXT("金创药水"),
			TEXT("由止血草与苦艾浓缩煎制的红陶药瓶，饮用后恢复 50 点生命值。"),
			ECWItemCategory::Consumable, ECWItemRarity::Uncommon, TEXT("药"), FLinearColor(0.92f, 0.32f, 0.36f), true, false);
	}
	if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		return MakeMeta(TEXT("干粮便当"),
			TEXT("耐存放的黑麦硬饼与肉脯包，充饥可恢复 40 点行动力。"),
			ECWItemCategory::Consumable, ECWItemRarity::Common, TEXT("粮"), FLinearColor(0.82f, 0.68f, 0.38f), true, false);
	}
	if (ItemID == FName(TEXT("Item_GateKey")) || ItemID == FName(TEXT("Item_ChestKey")) || ItemID == FName(TEXT("item_chest_key")))
	{
		return MakeMeta(TEXT("金属钥匙"),
			TEXT("用于开启对应上锁箱柜或通行门扉的钥匙。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("钥"), FLinearColor(0.95f, 0.78f, 0.28f));
	}
	if (ItemID == FName(TEXT("Item_Lockpick")))
	{
		return MakeMeta(TEXT("开锁器"),
			TEXT("弹片钢钩套件，可在潜行下尝试撬锁，属违禁工具。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("撬"), FLinearColor(0.58f, 0.70f, 0.85f));
	}
	if (ItemID == FName(TEXT("Item_DebtNote")) || ItemID == FName(TEXT("Item_DebtContract")) || ItemID == FName(TEXT("Clue_Secret_Ledger")))
	{
		return MakeMeta(TEXT("欠据账本"),
			TEXT("摁有指印的押契单据，可在交涉中充当把柄。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("契"), FLinearColor(0.94f, 0.72f, 0.32f), true, true);
	}
	if (ItemID == FName(TEXT("Fact_Notice_Read")))
	{
		return MakeMeta(TEXT("告示情报"), TEXT("布告栏上的盘查告示内容。"), ECWItemCategory::Document, ECWItemRarity::Common, TEXT("情"), FLinearColor(0.65f, 0.78f, 0.88f));
	}

	FString Cleaned = ItemID.ToString();
	Cleaned.RemoveFromStart(TEXT("Item_"));
	Cleaned.RemoveFromStart(TEXT("item_"));
	return MakeMeta(*Cleaned, TEXT("随身携行的物件，可在交涉或调查中视场合使用。"), ECWItemCategory::Misc, ECWItemRarity::Common, TEXT("物"), FLinearColor(0.62f, 0.68f, 0.76f));
}

FText FCWItemUtils::GetItemDisplayName(FName ItemID)
{
	return GetItemMetadata(ItemID).DisplayName;
}

FText FCWItemUtils::GetItemDescription(FName ItemID)
{
	return GetItemMetadata(ItemID).Description;
}
