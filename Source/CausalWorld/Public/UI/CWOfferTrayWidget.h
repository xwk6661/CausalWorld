// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "Core/CWTypes.h"
#include "CWOfferTrayWidget.generated.h"

class ACWNPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnOfferTrayFeedbackReceived, const FCWPostGateVerdict&, Verdict, const FString&, DialogueLine);

/**
 * @class UCWOfferTrayWidget
 * @brief Step 2 通用筹码组合盘 UMG 控件 ([意图 Intent] + [0..2 筹码 Chips] + [可选目标 Target])
 *
 * 严格遵循《04_Step2_黑盐修道院与7Slot规约.md》：
 * - 零自由输入框 (严禁 SEditableTextBox / UEditableText)
 * - 异步提交期间触发 Beat 0 思索表现并支持 Esc / CancelRequest 安全中止
 */
UCLASS(BlueprintType, Blueprintable)
class CAUSALWORLD_API UCWOfferTrayWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWOfferTrayWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintReadOnly, Category = "CW|OfferTray")
	TWeakObjectPtr<ACWNPCCharacter> TargetNPC;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|OfferTray")
	ECWSocialIntent SelectedIntent = ECWSocialIntent::PersuadeOrNegotiate;

	/** @brief 当前点选的筹码 ID 列表 (上限 2 个) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|OfferTray")
	TArray<FName> SelectedChipIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|OfferTray")
	FName OptionalTargetID = FName(TEXT("None"));

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|OfferTray")
	bool bAwaitingSemanticResponse = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|OfferTray")
	FString LatestControlledFeedback;

	UPROPERTY(BlueprintAssignable, Category = "CW|OfferTray")
	FOnOfferTrayFeedbackReceived OnFeedbackReceived;

	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	void InitializeForNPC(ACWNPCCharacter* InNPC);

	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	void SelectIntent(ECWSocialIntent NewIntent);

	/** @brief 切换点选筹码（最多允许同时挂载 2 个筹码） */
	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	bool ToggleChip(FName ChipID);

	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	void SelectOptionalTarget(FName NewTargetID);

	/** @brief 获取当前玩家可用物理道具与已知事实筹码 ID */
	UFUNCTION(BlueprintPure, Category = "CW|OfferTray")
	TArray<FName> GetAvailableChipIDs() const;

	/** @brief 按【随身物证/道具】与【掌握情报/线索】分类并按当前 NPC 相关性排序，过滤干粮伤药等无关消耗品 */
	static void CollectCategorizedChips(
		const class UCWWorldState* WS,
		FName TargetNPCID,
		TArray<FName>& OutItemChips,
		TArray<FName>& OutClueChips);

	/** @brief 判断筹码对当前对话 NPC 是否具有较高情景相关性（用于优先排序与视觉高亮） */
	static int32 GetChipRelevanceScore(FName TargetNPCID, FName ChipID);

	/** @brief 获取当前允许点选的可选目标实体 ID */
	UFUNCTION(BlueprintPure, Category = "CW|OfferTray")
	TArray<FName> GetAvailableTargetIDs() const;

	/** @brief 异步提交组合盘至 ICWSemanticProvider（自动进入 Beat 0 沉吟） */
	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	bool SubmitOffer();

	/** @brief 取消正在等待中的异步语义路由请求并解除 Beat 0 沉吟 */
	UFUNCTION(BlueprintCallable, Category = "CW|OfferTray")
	void CancelOffer();
};
