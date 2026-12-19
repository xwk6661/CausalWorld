// Copyright TheCovertWeb Project. All Rights Reserved.

#include "AI/CWNPCAIDataAsset.h"

UCWNPCAIDataAsset::UCWNPCAIDataAsset()
{
	ProfileDisplayName = FText::FromString(TEXT("通用 NPC 行为配置"));
	DefaultRoleName = FName(TEXT("Faction.Civilian"));

	SightDistance = 850.0f;
	SightFieldOfViewDegrees = 135.0f;
	HearingRadius = 350.0f;
	StealthHearingRadius = 75.0f;
	PlayerLookAtRadius = 450.0f;
	GreetingRadius = 250.0f;
	GreetingCooldown = 15.0f;
	SuspiciousInvestigateRadius = 650.0f;

	// 默认保底问候台词
	GreetingBarks.Add(FText::FromString(TEXT("日安，旅人。")));
	GreetingBarks.Add(FText::FromString(TEXT("愿圣灵护佑你。")));

	// 默认起疑台词
	SuspiciousBarks.Add(FText::FromString(TEXT("谁在那儿？出来！")));
	SuspiciousBarks.Add(FText::FromString(TEXT("刚才是什么声音……阴影里有人吗？")));

	// 默认战斗台词
	HostileCombatBarks.Add(FText::FromString(TEXT("狂妄之徒！束手就擒！")));
	HostileCombatBarks.Add(FText::FromString(TEXT("以领主法律之名，拔出你的剑！")));

	// 默认逃跑台词
	FleeBarks.Add(FText::FromString(TEXT("救命啊！有杀人犯！守卫快来！")));
	FleeBarks.Add(FText::FromString(TEXT("别杀我！我什么都不知道！")));

	// 默认目击偷窃台词
	TheftWitnessBarks.Add(FText::FromString(TEXT("小偷！有人在顺手牵羊！")));
	TheftWitnessBarks.Add(FText::FromString(TEXT("把你的脏手从别人的袋子里拿开！")));
}

FText UCWNPCAIDataAsset::GetRandomGreetingBark() const
{
	if (GreetingBarks.Num() == 0) return FText::GetEmpty();
	int32 Index = FMath::RandRange(0, GreetingBarks.Num() - 1);
	return GreetingBarks[Index];
}

FText UCWNPCAIDataAsset::GetRandomSuspiciousBark() const
{
	if (SuspiciousBarks.Num() == 0) return FText::GetEmpty();
	int32 Index = FMath::RandRange(0, SuspiciousBarks.Num() - 1);
	return SuspiciousBarks[Index];
}

FText UCWNPCAIDataAsset::GetRandomCombatBark() const
{
	if (HostileCombatBarks.Num() == 0) return FText::GetEmpty();
	int32 Index = FMath::RandRange(0, HostileCombatBarks.Num() - 1);
	return HostileCombatBarks[Index];
}

FText UCWNPCAIDataAsset::GetRandomFleeBark() const
{
	if (FleeBarks.Num() == 0) return FText::GetEmpty();
	int32 Index = FMath::RandRange(0, FleeBarks.Num() - 1);
	return FleeBarks[Index];
}

FText UCWNPCAIDataAsset::GetRandomTheftWitnessBark() const
{
	if (TheftWitnessBarks.Num() == 0) return FText::GetEmpty();
	int32 Index = FMath::RandRange(0, TheftWitnessBarks.Num() - 1);
	return TheftWitnessBarks[Index];
}
