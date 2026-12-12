// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWActionValidator.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "AI/CWHTNTypes.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Core/CWLog.h"

bool UCWActionValidator::ValidateMoveItem(
	const UCWWorldState* State,
	FName SourceContainerID,
	FName DestContainerID,
	FName ItemID,
	int32 Quantity,
	FString& OutReason)
{
	// 1. 世界状态单一真理源判空
	if (!State)
	{
		OutReason = TEXT("WorldState 为空");
		return false;
	}

	// 2. 数量合法性检验
	if (Quantity <= 0)
	{
		OutReason = TEXT("转移数量必须大于 0");
		return false;
	}

	// 3. 容器自转移死锁规避
	if (SourceContainerID == DestContainerID)
	{
		OutReason = TEXT("源容器与目标容器相同，无需转移");
		return false;
	}

	// 4. 源容器保有量充足性核对
	const int32 Available = State->GetItemCount(SourceContainerID, ItemID);
	if (Available < Quantity)
	{
		OutReason = FString::Printf(TEXT("源容器 %s 中物品存量不足 (需 %d, 当前仅有 %d)"),
			*SourceContainerID.ToString(), Quantity, Available);
		return false;
	}

	OutReason = TEXT("合法有效");
	return true;
}

bool UCWActionValidator::CheckTheft(
	const UCWWorldState* State,
	FName ActorID,
	FName SourceContainerID,
	FName ItemID,
	bool bWitnessPresent,
	FString& OutCrimeReason)
{
	if (!State)
	{
		return false;
	}

	// 若源容器归属于他人（非玩家自身且非公共地面）
	if (SourceContainerID != ActorID && SourceContainerID != FName(TEXT("Ground")))
	{
		// 现场存在目击者（在 135° 视锥或 3.5m 听觉圈内且无遮挡）
		if (bWitnessPresent)
		{
			OutCrimeReason = FString::Printf(TEXT("目击到角色 %s 从 %s 的所属容器中非法盗取了 %s"),
				*ActorID.ToString(), *SourceContainerID.ToString(), *ItemID.ToString());
			return true;
		}
	}

	return false;
}
