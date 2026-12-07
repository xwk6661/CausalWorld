// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Core/CWContentPackTypes.h"
#include "Core/Scene/CWSceneDefinitionDataAsset.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "CWContentRegistrySubsystem.generated.h"

/**
 * @class UCWContentRegistrySubsystem
 * @brief 运行期数据驱动世界内容注册表（替代各模块内场景硬编码）
 *
 * 挂载于 UWorld 生命周期，由 UCWSceneSetupSubsystem::SetupFromDefinition 自动填充，
 * 向因果本体库、交互规则、对话组装、知识传播、任务中枢与 AI 规划器提供零硬编码只读查询。
 */
UCLASS()
class CAUSALWORLD_API UCWContentRegistrySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** @brief 获取当前世界注册表（WorldContext 为空时回退至最近激活的活动注册表） */
	static UCWContentRegistrySubsystem* Get(const UObject* WorldContext = nullptr);

	/** @brief 清空并重新装载一份场景/内容包定义 */
	void RegisterContentPack(const UCWSceneDefinitionDataAsset* Definition);

	/** @brief 清空已加载内容包数据 */
	void ClearRegistry();

	FName GetActivePackID() const { return ActivePackID; }
	FString GetActiveSceneName() const { return ActiveSceneName; }
	bool HasLoadedContentPack() const { return bHasLoadedPack; }

	const FCWContentItemSpec* FindItemSpec(FName ItemID) const { return ItemSpecs.Find(ItemID); }
	const TMap<FName, FCWContentItemSpec>& GetItemSpecMap() const { return ItemSpecs; }
	const FCWSceneNPCSpec* FindNPCSpec(FName NPCID) const { return NPCSpecs.Find(NPCID); }
	const TMap<FName, FCWSceneNPCSpec>& GetNPCSpecMap() const { return NPCSpecs; }
	const FCWContentZoneSpec* FindZoneSpec(FName ZoneID) const { return ZoneSpecs.Find(ZoneID); }
	const FCWScenePropSpec* FindPropSpec(FName PropID) const { return PropSpecs.Find(PropID); }
	const TMap<FName, FCWScenePropSpec>& GetPropSpecMap() const { return PropSpecs; }
	const FCWContentFactionSpec* FindFactionSpec(FName FactionID) const { return FactionSpecs.Find(FactionID); }

	TArray<ECWCausalProperty> GetEntityProperties(FName EntityID) const;
	bool ItemHasCausalTag(FName ItemID, const FString& TagName) const;
	TArray<ECWNPCCapability> GetNPCCapabilities(FName NPCID) const;
	bool CanPlantItem(FName ItemID) const;
	bool IsContrabandItem(FName ItemID) const;
	bool IsNPCAuthority(FName NPCID, FName RoleTag, const TArray<FName>& ExtraCapabilities) const;

	FString ResolveEntityDisplayName(FName EntityID) const;
	bool TryFindZoneArchwayWaypoint(FName ZoneID, const FVector& ActorLocation, FVector& OutWaypoint) const;
	bool IsPropagatableEventTag(const FGameplayTag& EventTag) const;

	const FCWContentInteractionRule* FindInteractionRule(
		FName TriggerAction,
		FName ActorNPCID = NAME_None,
		FName TargetID = NAME_None,
		FName RequiredItemOrFactID = NAME_None) const;

	const TArray<FCWContentInteractionRule>& GetAllInteractionRules() const { return InteractionRules; }
	const TArray<FCWContentDialogueRule>& GetDialogueRules() const { return DialogueRules; }
	const TArray<FCWContentEvidenceWeightRule>& GetEvidenceWeightRules() const { return EvidenceWeightRules; }
	const TArray<FCWContentQuestFrameSpec>& GetQuestFrames() const { return QuestFrames; }
	const TArray<FCWContentFactionSpec>& GetAllFactions() const { return FactionList; }
	const TArray<FCWContentZoneSpec>& GetAllZones() const { return ZoneList; }
	const TArray<FCWContentCompassPOI>& GetCompassPOIs() const { return CompassPOIs; }
	const TArray<FName>& GetExposedWorldTruthKeys() const { return ExposedWorldTruthKeys; }

	FString GetLLMPrompt(const FString& Key, const FString& DefaultValue = TEXT("")) const;
	FString GetMetadataString(FName Key, const FString& DefaultValue = TEXT("")) const;

	static bool ParseCausalPropertyName(FName PropName, ECWCausalProperty& OutProp);
	static bool ParseNPCCapabilityName(FName CapName, ECWNPCCapability& OutCap);

private:
	static TWeakObjectPtr<UCWContentRegistrySubsystem> ActiveRegistryWeak;

	bool bHasLoadedPack = false;
	FName ActivePackID = NAME_None;
	FString ActiveSceneName;

	TMap<FName, FCWContentItemSpec> ItemSpecs;
	TMap<FName, FCWSceneNPCSpec> NPCSpecs;
	TMap<FName, FCWContentZoneSpec> ZoneSpecs;
	TMap<FName, FCWScenePropSpec> PropSpecs;
	TMap<FName, FCWContentFactionSpec> FactionSpecs;
	TMap<FName, FString> EntityDisplayNames;

	TArray<FCWContentFactionSpec> FactionList;
	TArray<FCWContentZoneSpec> ZoneList;
	TArray<FCWContentInteractionRule> InteractionRules;
	TArray<FCWContentDialogueRule> DialogueRules;
	TArray<FCWContentEvidenceWeightRule> EvidenceWeightRules;
	TArray<FCWContentQuestFrameSpec> QuestFrames;
	TArray<FCWContentCompassPOI> CompassPOIs;
	TArray<FName> ExposedWorldTruthKeys;
	TArray<FString> PropagatableEventTagPrefixes;
	TArray<FName> AuthorityRoleTags;

	TMap<FString, FString> LLMSystemPrompts;
	TMap<FName, FString> MetadataStrings;
};
