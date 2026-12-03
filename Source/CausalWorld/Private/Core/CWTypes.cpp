// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWTypes.h"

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

	if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
	{
		return MakeMeta(TEXT("领主银质烛台"),
			TEXT("纯银铸造的三头枝形烛台，底座刻有斯卡利茨领主府徽记。造价不菲，若来源不明容易招致守卫盘查。"),
			ECWItemCategory::Evidence, ECWItemRarity::Rare, TEXT("器"), FLinearColor(0.75f, 0.85f, 0.98f));
	}
	if (ItemID == FName(TEXT("Item_PassagePermit")) || ItemID == FName(TEXT("Item_TownClearance")))
	{
		return MakeMeta(TEXT("北门通行手谕"),
			TEXT("治安官拉迪姆亲笔签署并加盖公堂金印的特别通行令，可出示给哨卡守卫直接放行，点击即可阅读全文。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("令"), FLinearColor(0.96f, 0.78f, 0.25f), true, true);
	}
	if (ItemID == FName(TEXT("Item_Bronze_Dagger")))
	{
		return MakeMeta(TEXT("古铜短剑"),
			TEXT("刃口磨得锋利的旧制防身短剑，护手缠着防滑粗麻绳，适合近身贴战防身。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("刃"), FLinearColor(0.82f, 0.56f, 0.30f));
	}
	if (ItemID == FName(TEXT("Item_Woodcutter_Axe")))
	{
		return MakeMeta(TEXT("木工伐木斧"),
			TEXT("沉重结实的山林伐木短斧，木柄留有长期劳作磨出的油亮包浆。"),
			ECWItemCategory::Misc, ECWItemRarity::Common, TEXT("斧"), FLinearColor(0.68f, 0.58f, 0.45f));
	}
	if (ItemID == FName(TEXT("Item_IronSword")) || ItemID == FName(TEXT("item_iron_sword")))
	{
		return MakeMeta(TEXT("精钢直剑"),
			TEXT("行省制式双刃佩剑，剑身笔直均衡，护手铸有防刺横档，颇具威慑力。"),
			ECWItemCategory::Misc, ECWItemRarity::Rare, TEXT("剑"), FLinearColor(0.62f, 0.78f, 0.96f));
	}
	if (ItemID == FName(TEXT("Item_GoldCoin")) || ItemID == FName(TEXT("item_gold_coin")))
	{
		return MakeMeta(TEXT("流通金币"),
			TEXT("各镇商铺通用的足重金铸货币，可用于购置紧俏工具或私下打点门路。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("币"), FLinearColor(0.96f, 0.80f, 0.22f));
	}
	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")) || ItemID == FName(TEXT("Item_HealthPotion")))
	{
		return MakeMeta(TEXT("金创药水"),
			TEXT("由止血草与苦艾浓缩煎制的红陶药瓶，饮用后可迅速平复外伤、恢复 50 点生命值。"),
			ECWItemCategory::Consumable, ECWItemRarity::Uncommon, TEXT("药"), FLinearColor(0.92f, 0.32f, 0.36f), true, false);
	}
	if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		return MakeMeta(TEXT("干粮便当"),
			TEXT("耐存放的黑麦硬饼、盐渍肉脯与奶酪包，随时充饥可恢复 40 点行动力（AP）。"),
			ECWItemCategory::Consumable, ECWItemRarity::Common, TEXT("粮"), FLinearColor(0.82f, 0.68f, 0.38f), true, false);
	}
	if (ItemID == FName(TEXT("Item_GateKey")) || ItemID == FName(TEXT("Item_NorthGateKey")))
	{
		return MakeMeta(TEXT("北门哨卡钥匙"),
			TEXT("沉甸甸的熟铁哨卡门钥，匙齿打磨精致，可开启通往郊外的北侧铁门。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("钥"), FLinearColor(0.95f, 0.78f, 0.28f));
	}
	if (ItemID == FName(TEXT("Item_ChestKey")) || ItemID == FName(TEXT("item_chest_key")))
	{
		return MakeMeta(TEXT("木箱铜质钥匙"),
			TEXT("略带铜绿的储物箱小钥匙，适合开启工坊或杂物室里的加锁木箱。"),
			ECWItemCategory::Evidence, ECWItemRarity::Uncommon, TEXT("钥"), FLinearColor(0.84f, 0.64f, 0.32f));
	}
	if (ItemID == FName(TEXT("Item_Lockpick")))
	{
		return MakeMeta(TEXT("黑市精工开锁器"),
			TEXT("暗巷流出的弹片钢钩套件，携带者潜行接近门锁时可尝试无声撬锁，但属违禁工具。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("撬"), FLinearColor(0.58f, 0.70f, 0.85f));
	}
	if (ItemID == FName(TEXT("Item_DebtNote")) || ItemID == FName(TEXT("Item_DebtContract")) || ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Clue_Secret_Ledger")))
	{
		const TCHAR* Name = (ItemID == FName(TEXT("Item_DebtNote"))) ? TEXT("领主府催债借据") : TEXT("隐秘欠据账本");
		return MakeMeta(Name,
			TEXT("字迹潦草却摁着鲜红指印的押契单据，详载债务违约与哨卡铜匙抵押细节，可在交涉中充当致命把柄。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("契"), FLinearColor(0.94f, 0.72f, 0.32f), true, true);
	}

	// Step 2 《黑盐修道院》物品与货币
	if (ItemID == FName(TEXT("Item_PlayerCoins")) || ItemID == FName(TEXT("Currency_Coin")))
	{
		return MakeMeta(TEXT("随身银币"),
			TEXT("圣座行省通行的银铸先令，正面铸有天平纹章。交涉时可作为交易筹码打点药商或收购密器。"),
			ECWItemCategory::Misc, ECWItemRarity::Common, TEXT("银"), FLinearColor(0.78f, 0.84f, 0.92f));
	}
	if (ItemID == FName(TEXT("Item_CaravanGold")))
	{
		return MakeMeta(TEXT("商队银币"),
			TEXT("多恩商队随身携带的混铸银币袋，成色偏杂，但份量颇足。"),
			ECWItemCategory::Misc, ECWItemRarity::Uncommon, TEXT("币"), FLinearColor(0.88f, 0.76f, 0.36f));
	}
	if (ItemID == FName(TEXT("Item_SedativeVial")))
	{
		return MakeMeta(TEXT("残余毒药瓶"),
			TEXT("从遇害王室信使怀中起获的小口玻璃瓶，瓶底残留灰白结晶并散发刺鼻苦杏仁气味。高智力或高侦测者可直接在背包内自主化验成分，或携往地窖请涅拉当面鉴毒。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("毒"), FLinearColor(0.36f, 0.92f, 0.56f), true, false);
	}
	if (ItemID == FName(TEXT("Item_CipherBox")))
	{
		return MakeMeta(TEXT("王室加密铁匣"),
			TEXT("压着王室火漆与圣座双印的乌铁密匣，沉重异常。归还裁判官可洗清封锁并获通行路条，亦可用来与院长或走私商队交易暗道出路，甚至投入壁炉彻底销毁。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("匣"), FLinearColor(0.98f, 0.76f, 0.24f));
	}
	if (ItemID == FName(TEXT("Item_BlankDecoyBox")))
	{
		return MakeMeta(TEXT("同款空木匣"),
			TEXT("雕工、铜扣与体积都与王室密匣酷似的空置乌木假匣，内部毫无文件。或许能蒙骗急于脱身的走私商队头目。"),
			ECWItemCategory::Evidence, ECWItemRarity::Rare, TEXT("匣"), FLinearColor(0.68f, 0.58f, 0.44f));
	}
	if (ItemID == FName(TEXT("Item_CellarLedger")))
	{
		return MakeMeta(TEXT("地窖私酒账本"),
			TEXT("包着油皮纸的修道院密账，记满三年来科沃斯私酿免税烈酒的流水。可作为勒索院长的把柄，或呈交维尔将裁判官引赴南侧地窖。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("册"), FLinearColor(0.95f, 0.72f, 0.28f), true, true);
	}
	if (ItemID == FName(TEXT("Item_AconiteResidue")))
	{
		return MakeMeta(TEXT("乌头碱残粉"),
			TEXT("从马厩商队药箱夹缝中扫出的淡灰毒粉样本，苦味刺鼻。本身极具定罪指向性，也可在潜行时设法栽赃塞入嫌犯随身口袋。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("毒"), FLinearColor(0.55f, 0.95f, 0.45f));
	}
	if (ItemID == FName(TEXT("Item_ApothecaryNote")))
	{
		return MakeMeta(TEXT("药房出库单"),
			TEXT("药商涅拉亲笔涂改过的药料去向单，记有信使购置安神水与多恩打听乌头碱遮味的记录。点击可详读内文。"),
			ECWItemCategory::Document, ECWItemRarity::Rare, TEXT("函"), FLinearColor(0.45f, 0.82f, 0.96f), true, true);
	}
	if (ItemID == FName(TEXT("Item_FakePlagueNote")))
	{
		return MakeMeta(TEXT("伪造疫病诊断书"),
			TEXT("盖有草药房火漆的伪造急症病历，声称信使死于寒雾突发瘴疠。可在维尔尚未彻底坐实投毒前试探蒙混过关。"),
			ECWItemCategory::Document, ECWItemRarity::Rare, TEXT("函"), FLinearColor(0.86f, 0.52f, 0.92f), true, true);
	}
	if (ItemID == FName(TEXT("Item_LockpickSet")))
	{
		return MakeMeta(TEXT("万能开锁工具"),
			TEXT("精钢锻造的多齿开锁工具组，足够撬开修道院书房铜锁或地窖暗栅栏；守卫极忌惮此类器具，勿在明目张胆下被搜身。"),
			ECWItemCategory::Misc, ECWItemRarity::Rare, TEXT("撬"), FLinearColor(0.55f, 0.78f, 0.96f));
	}
	if (ItemID == FName(TEXT("Item_RoyalPass")))
	{
		return MakeMeta(TEXT("王室特许路条"),
			TEXT("宗教裁判官维尔亲笔签署的【双绶火漆通行令】，凭此可在正门哨卡与马厩撤离点大摇大摆离院。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("令"), FLinearColor(1.0f, 0.84f, 0.25f), true, true);
	}
	if (ItemID == FName(TEXT("Item_BellTowerKey")))
	{
		return MakeMeta(TEXT("钟楼暗道铜匙"),
			TEXT("科沃斯贴身保管的青铜长匙，可开启礼拜堂东侧通往黑盐谷底的隐秘钟楼暗门。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("钥"), FLinearColor(0.95f, 0.78f, 0.28f));
	}
	if (ItemID == FName(TEXT("Item_StudyKey")))
	{
		return MakeMeta(TEXT("院长偏殿钥匙"),
			TEXT("打磨得发亮的黄铜小钥，专用于开启院长反锁的偏殿书房木门。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("钥"), FLinearColor(0.90f, 0.72f, 0.34f));
	}
	if (ItemID == FName(TEXT("Item_StableKey")))
	{
		return MakeMeta(TEXT("马厩撤离门钥匙"),
			TEXT("马厩后院木门沉重的铁挂锁钥匙，开启后可直接沿着后山林道撤离黑盐修道院。"),
			ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("钥"), FLinearColor(0.90f, 0.72f, 0.34f));
	}
	if (ItemID == FName(TEXT("Item_MessengerPouchNote")))
	{
		return MakeMeta(TEXT("圣座驿站封条"),
			TEXT("沾染泥点的羊皮封条，记明了王室密匣编号与途中服药禁忌，有助于对照验毒。"),
			ECWItemCategory::Document, ECWItemRarity::Uncommon, TEXT("函"), FLinearColor(0.75f, 0.82f, 0.92f), true, true);
	}
	if (ItemID == FName(TEXT("Item_OldVintageWine")))
	{
		return MakeMeta(TEXT("私酿黑麦陈酿"),
			TEXT("地窖盗酿的高烈度琥珀陈酒，饮下一口能立刻恢复 25 点行动力（AP），本身也证明院内确有私酒交易。"),
			ECWItemCategory::Consumable, ECWItemRarity::Uncommon, TEXT("酒"), FLinearColor(0.92f, 0.62f, 0.22f), true, false);
	}
	if (ItemID == FName(TEXT("Item_CaravanManifest")))
	{
		return MakeMeta(TEXT("商队货单残页"),
			TEXT("被撕去半边却仍保留关键批注的黑盐行商清单，提及密封黑箱与“勿交涅拉经手”的乌头根茎。"),
			ECWItemCategory::Document, ECWItemRarity::Rare, TEXT("函"), FLinearColor(0.62f, 0.85f, 0.96f), true, true);
	}
	if (ItemID == FName(TEXT("Item_AbbotDiaryPage")))
	{
		return MakeMeta(TEXT("科沃斯的忏悔手札"),
			TEXT("院长藏在偏殿内的私密日记残页，亲笔承认将染血铁匣锁进了书房铁柜，并动过焚毁或转手的心思。"),
			ECWItemCategory::Document, ECWItemRarity::KeyItem, TEXT("札"), FLinearColor(0.95f, 0.68f, 0.32f), true, true);
	}

	// 线索 / 事实筹码友好显示（供 OfferTray 与检视共用）
	if (ItemID == FName(TEXT("Fact_Board_QuarantineDecree_Read")))
	{
		return MakeMeta(TEXT("疫病封锁令情报"), TEXT("记载着修道院大雾封山令的细节。"), ECWItemCategory::Document, ECWItemRarity::Uncommon, TEXT("情"), FLinearColor(0.45f, 0.85f, 0.95f));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_CorpseExamined")))
	{
		return MakeMeta(TEXT("信使尸检线索"), TEXT("大堂信使口唇青紫、衣领带苦杏仁与马厩干草气息的现场勘验实录。"), ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("情"), FLinearColor(0.45f, 0.90f, 0.98f));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_DornCrateExamined")))
	{
		return MakeMeta(TEXT("商队药箱异味线索"), TEXT("在多恩商队马车夹层嗅到乌头碱异味并留存的勘验记录。"), ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("情"), FLinearColor(0.45f, 0.90f, 0.98f));
	}
	if (ItemID == FName(TEXT("Fact_Mirehaven_CellarExamined")))
	{
		return MakeMeta(TEXT("地窖暗箱线索"), TEXT("南侧草药地窖暗处藏有走私酒桶与密账的现场线索。"), ECWItemCategory::Evidence, ECWItemRarity::Rare, TEXT("情"), FLinearColor(0.45f, 0.90f, 0.98f));
	}
	if (ItemID == FName(TEXT("Fact_Notice_Read")))
	{
		return MakeMeta(TEXT("修道院告示情报"), TEXT("布告栏上的封山盘查告示内容。"), ECWItemCategory::Document, ECWItemRarity::Common, TEXT("情"), FLinearColor(0.65f, 0.78f, 0.88f));
	}
	if (ItemID == FName(TEXT("Belief.Player.PoisonIsAconite")))
	{
		return MakeMeta(TEXT("乌头碱毒理实锤"), TEXT("经毒理检验确认信使实死于高纯度乌头碱而非急症。"), ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("证"), FLinearColor(0.35f, 0.95f, 0.62f));
	}
	if (ItemID == FName(TEXT("Truth.CipherBox.Destroyed")))
	{
		return MakeMeta(TEXT("密匣已销毁实情"), TEXT("王室加密铁匣已被投入烈火化为灰烬的既成事实。"), ECWItemCategory::Evidence, ECWItemRarity::KeyItem, TEXT("证"), FLinearColor(1.0f, 0.55f, 0.25f));
	}

	FString Cleaned = ItemID.ToString();
	Cleaned.RemoveFromStart(TEXT("Item_"));
	Cleaned.RemoveFromStart(TEXT("item_"));
	return MakeMeta(*Cleaned, TEXT("随身携行的一件普通物件，可在交涉中视场合酌情出示或丢弃减重。"), ECWItemCategory::Misc, ECWItemRarity::Common, TEXT("物"), FLinearColor(0.62f, 0.68f, 0.76f));
}

FText FCWItemUtils::GetItemDisplayName(FName ItemID)
{
	return GetItemMetadata(ItemID).DisplayName;
}

FText FCWItemUtils::GetItemDescription(FName ItemID)
{
	return GetItemMetadata(ItemID).Description;
}
