// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CWSceneSetupSubsystem.generated.h"

class ACWGameModeBase;
class UCWSceneDefinitionDataAsset;

/** @brief 关卡沙盒场景装配世界子系统 */
UCLASS()
class THECOVERTWEB_API UCWSceneSetupSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	void SetupTownSandbox(ACWGameModeBase* GM);
	void SetupCombatArena(ACWGameModeBase* GM);
	bool SetupContentPackScene(ACWGameModeBase* GM, const FString& PackRelativePath);

	/**
	 * @brief 通用数据驱动装配：任意关卡只需提供一份 UCWSceneDefinitionDataAsset
	 *        （编辑器 .uasset 或 Content/Data/SceneDefs/*.json 瞬态定义），无需新增 C++ SceneBuilder。
	 * @return 成功装配返回 true；定义为空或世界无效返回 false
	 */
	bool SetupFromDefinition(ACWGameModeBase* GM, const UCWSceneDefinitionDataAsset* Definition);

private:
	/** @brief 切换内容包时清理上一包由本子系统生成的运行时 Actor，避免跨包场景污染。 */
	void ClearSpawnedContentPackActors();

	FName ActiveContentPackID = NAME_None;
	TArray<TWeakObjectPtr<AActor>> SpawnedContentPackActors;
};
