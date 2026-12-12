// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDDialogueOverlay.h"

#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"
#include "Core/CWHUD.h"
#include "Dialogue/CWDialogueSession.h"
#include "Character/CWCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Dialogue/CWTextAssembler.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "EngineUtils.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

namespace
{
	struct FCWOrderedChoiceEntry
	{
		int32 SessionIndex = INDEX_NONE;
		FCWDialogueChoice Choice;
		int32 Tier = 1; // 0=新解锁行动/条件线索, 1=未问过的常规询问, 2=曾谈过但尚有下文, 3=自由议事入口, 4=折返主枢纽, 5=告别离开
		bool bVisitedTopic = false;
	};

	void BuildOrderedExecutableChoices(
		UCWDialogueSession* Session,
		TArray<FCWDialogueChoice>& OutChoices,
		TArray<int32>& OutSessionIndices,
		TArray<int32>& OutTiers,
		TArray<bool>& OutVisitedTopics)
	{
		OutChoices.Reset();
		OutSessionIndices.Reset();
		OutTiers.Reset();
		OutVisitedTopics.Reset();
		if (!Session || Session->bIsEnded)
		{
			return;
		}

		TArray<FCWDialogueChoice> RawChoices = Session->GetAvailableChoices();
		TArray<FCWOrderedChoiceEntry> Entries;
		FString UnusedReason;

		for (int32 i = 0; i < RawChoices.Num(); ++i)
		{
			const FCWDialogueChoice& C = RawChoices[i];
			if (!Session->CanChooseOption(C, UnusedReason))
			{
				continue;
			}

			FCWOrderedChoiceEntry Entry;
			Entry.SessionIndex = i;
			Entry.Choice = C;

			const FString ChoiceStr = C.ChoiceID.ToString();
			const bool bIsExit = C.bIsExit;
			const bool bVisited = Session->ChoicesTaken.Contains(C.ChoiceID);
			const bool bIsPriorityHook = ChoiceStr.StartsWith(TEXT("Hook_"))
				|| ChoiceStr.StartsWith(TEXT("Anchor_"))
				|| !C.RequiredStatName.IsNone()
				|| C.Channel == ECWInteractionChannel::Channel2_AttributeCheck
				|| C.Channel == ECWInteractionChannel::Channel3_EvidenceLeverage;

			Entry.bVisitedTopic = bVisited;
			if (bIsExit)
			{
				Entry.Tier = 5;
			}
			else if (bVisited)
			{
				Entry.Tier = 2;
			}
			else if (bIsPriorityHook)
			{
				Entry.Tier = 0;
			}
			else
			{
				Entry.Tier = 1;
			}

			Entries.Add(MoveTemp(Entry));
		}

		// 统一语境会话排序：保持高优先级钩子/锚点置前，告别选项收拢至末位
		Entries.StableSort([](const FCWOrderedChoiceEntry& A, const FCWOrderedChoiceEntry& B)
		{
			auto GroupRank = [](int32 Tier) -> int32 { return (Tier >= 4) ? Tier : ((Tier == 0) ? 0 : 1); };
			return GroupRank(A.Tier) < GroupRank(B.Tier);
		});

		for (const FCWOrderedChoiceEntry& E : Entries)
		{
			OutChoices.Add(E.Choice);
			OutSessionIndices.Add(E.SessionIndex);
			OutTiers.Add(E.Tier);
			OutVisitedTopics.Add(E.bVisitedTopic);
		}
	}
}

namespace CWHUDDialogueOverlayDetail
{
	/**
	 * @brief [R4] 运行期模板填充：内容包文案含 %d / %s 占位，UE 5.6 的 FString::Printf
	 *        对运行期格式串启用格式串校验（要求编译期字面量），故改用显式替换。
	 */
	static FString FillTemplate(const FString& Template, const FString& Arg)
	{
		FString Out = Template;
		Out.ReplaceInline(TEXT("%d"), *Arg);
		Out.ReplaceInline(TEXT("%s"), *Arg);
		return Out;
	}
}

void UCWHUDDialogueOverlay::RebuildSceneInteractableOptions(ACWHUD* HUD)
{
	if (!HUD)
	{
		return;
	}
	HUD->SceneDialogueActionIDs.Empty();
	HUD->SceneDialogueActionLabels.Empty();
	HUD->SceneDialogueActionTags.Empty();

	ACWInteractableActor* Target = HUD->CurrentDialogueInteractable;
	if (!Target)
	{
		return;
	}

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWWorldState* WS = GM ? GM->WorldState : nullptr;

	if (!Target->bHasBeenInvestigated && !Target->InvestigationResultText.IsEmpty())
	{
		HUD->SceneDialogueActionIDs.Add(FName(TEXT("Investigate")));
		// [R4] 动作标签/分类标签走内容包（HUD.Dialogue.Action.*）
		HUD->SceneDialogueActionLabels.Add(Target->InvestigationPromptText.IsEmpty()
			? UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Action.Investigate")), TEXT("Inspect surroundings"))
			: Target->InvestigationPromptText.ToString());
		HUD->SceneDialogueActionTags.Add(UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, FName(TEXT("HUD.Dialogue.Tag.Investigate")), TEXT("Investigation")));
	}

	if (Target->IsContainerLikeType())
	{
		const int32 RemCount = Target->GetRemainingContainerItemCount(WS);
		if (RemCount > 0)
		{
			HUD->SceneDialogueActionIDs.Add(FName(TEXT("OpenContainer")));
			if (Target->InteractableType == ECWInteractableType::Corpse)
			{
				HUD->SceneDialogueActionLabels.Add(CWHUDDialogueOverlayDetail::FillTemplate(
					UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Dialogue.Action.OpenContainer.Remain")),
						TEXT("Search remains and pack (%d left)")),
					FString::FromInt(RemCount)));
			}
			else
			{
				HUD->SceneDialogueActionLabels.Add(CWHUDDialogueOverlayDetail::FillTemplate(
					UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Dialogue.Action.OpenContainer.Box")),
						TEXT("Open the box (%d left)")),
					FString::FromInt(RemCount)));
			}
			HUD->SceneDialogueActionTags.Add(UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Tag.OpenContainer")), TEXT("Container")));
		}
	}
	else if (Target->InteractableType == ECWInteractableType::Fireplace && WS)
	{
		const FName PlayerInv(TEXT("Player_Inventory"));
		const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD);
		TArray<FName> Candidates = Target->BurnableItems;
		if (Candidates.Num() == 0 && Registry)
		{
			if (const FCWItemStackContainer* InvCont = WS->FindContainer(PlayerInv))
			{
				for (const FCWItemStack& Stk : InvCont->Stacks)
				{
					if (const FCWContentItemSpec* ItemSpec = Registry->FindItemSpec(Stk.ItemID))
					{
						if (!ItemSpec->OnDestroyTruthKey.IsNone()) { Candidates.AddUnique(Stk.ItemID); }
					}
				}
			}
		}
		for (const FName& BurnItemID : Candidates)
		{
			if (WS->HasItem(PlayerInv, BurnItemID, 1))
			{
				HUD->SceneDialogueActionIDs.Add(FName(*FString::Printf(TEXT("Burn_%s"), *BurnItemID.ToString())));
				HUD->SceneDialogueActionLabels.Add(CWHUDDialogueOverlayDetail::FillTemplate(
					UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Dialogue.Action.Burn")),
						TEXT("Burn [%s] in the fire")),
					FCWItemUtils::GetItemDisplayName(BurnItemID).ToString()));
				HUD->SceneDialogueActionTags.Add(UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Tag.Burn")), TEXT("DestroyEvidence")));
			}
		}
	}

	HUD->SceneDialogueActionIDs.Add(FName(TEXT("Leave")));
	HUD->SceneDialogueActionLabels.Add(UCWContentRegistrySubsystem::ResolveMetadataString(
		HUD, FName(TEXT("HUD.Dialogue.Action.Leave")), TEXT("Leave")));
	HUD->SceneDialogueActionTags.Add(TEXT(""));
}

void UCWHUDDialogueOverlay::ExecuteSceneInteractableOption(ACWHUD* HUD, int32 OptionIndex)
{
	if (!HUD || !HUD->CurrentDialogueInteractable)
	{
		return;
	}

	RebuildSceneInteractableOptions(HUD);
	const int32 VisibleIdx = HUD->DialogueScrollOffset + (OptionIndex - 1);
	if (!HUD->SceneDialogueActionIDs.IsValidIndex(VisibleIdx))
	{
		return;
	}

	const FName ActionID = HUD->SceneDialogueActionIDs[VisibleIdx];
	ACWInteractableActor* Target = HUD->CurrentDialogueInteractable;
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

		if (ActionID == FName(TEXT("Investigate")))
		{
			FString ResultText;
			const bool bFirstTime = Target->ExecuteInvestigation(PlayerChar, ResultText);
			HUD->SceneDialogueBodyText = ResultText;
			HUD->SceneDialogueCueText = (Target->InteractableType == ECWInteractableType::Corpse)
				? TEXT("你拨开衣襟与泥污，逐寸审视着死者留下的蛛丝马迹。")
				: TEXT("你俯身凑近仔细察看，捕捉到了此前容易忽略的细节。");
			HUD->FallbackDialogueHistory.Add({ TEXT("旁白"), ResultText, ECWEmotion::Calm, false });
			if (bFirstTime && !Target->InvestigationFactID.IsNone())
		{
			HUD->ShowNotification(
				FString::Printf(TEXT("【现场勘验】记下新线索：【%s】！"),
					*FCWItemUtils::GetItemDisplayName(Target->InvestigationFactID).ToString()),
				FLinearColor(0.35f, 0.95f, 1.0f), 3.5f);
		}
		HUD->DialogueScrollOffset = 0;
		HUD->HoveredOptionIndex = -1;
		RebuildSceneInteractableOptions(HUD);
		return;
	}

	if (ActionID == FName(TEXT("OpenContainer")))
	{
		HUD->OpenInteractableLooting(Target);
		return;
	}

	const FString ActionStr = ActionID.ToString();
	if (ActionStr.StartsWith(TEXT("Burn_")))
	{
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			const FName PlayerInv(TEXT("Player_Inventory"));
			const FName ItemID(*ActionStr.RightChop(5));
			FName TruthKey = NAME_None;
			if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD))
			{
				if (const FCWContentItemSpec* ItemSpec = Registry->FindItemSpec(ItemID))
				{
					TruthKey = ItemSpec->OnDestroyTruthKey;
				}
			}
			if (TruthKey.IsNone())
			{
				TruthKey = FName(*FString::Printf(TEXT("Truth.Destroyed.%s"), *ItemID.ToString()));
			}

			if (GM->WorldSimulation->DestroyItemWithTruth(PlayerInv, ItemID, 1, TruthKey))
			{
				if (PlayerChar && PlayerChar->SpecialStats)
				{
					if (const FCWItemStackContainer* InvCont = GM->WorldState->FindContainer(PlayerInv))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(InvCont->Stacks);
						PlayerChar->UpdateMovementConstraints();
					}
					PlayerChar->SpecialStats->OnSpecialStatsChanged.Broadcast();
				}

				const FString ItemName = FCWItemUtils::GetItemDisplayName(ItemID).ToString();
				HUD->SceneDialogueCueText = TEXT("炽烈火舌瞬间吞没了投进去的物件，黑烟顺着烟道滚滚散去。");
				HUD->SceneDialogueBodyText = FString::Printf(
					TEXT("【%s】已在火炉中化为灰烬，再无复原可能。众人围绕这件证物的盘算恐怕要彻底改写了。"),
					*ItemName);
				HUD->ShowNotification(
					FString::Printf(TEXT("【物理销毁】已将【%s】投入火炉焚毁，世界真相已永久变更！"), *ItemName),
					FLinearColor(1.0f, 0.45f, 0.15f), 4.0f);
			}
		}
		HUD->DialogueScrollOffset = 0;
		HUD->HoveredOptionIndex = -1;
		RebuildSceneInteractableOptions(HUD);
		return;
	}

	HUD->CloseDialogue();
}

void UCWHUDDialogueOverlay::OpenDialogue(ACWHUD* HUD, ACWNPCCharacter* InNPC)
{
	if (!HUD) { return; }

	HUD->CloseAllModalStates();
	HUD->bIsDialogueActive = true;
	HUD->CurrentDialogueNPC = InNPC;
	if (HUD->CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = HUD->CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueStarted(HUD->GetOwningPlayerController() ? HUD->GetOwningPlayerController()->GetPawn() : nullptr);
		}
	}
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	HUD->DialogueTypewriterFullText.Empty();
	HUD->DialogueTypewriterVisibleCount = 0;
	HUD->DialogueTypewriterLastTickTime = FPlatformTime::Seconds();
	HUD->bDialogueTypewriterComplete = true;
	HUD->bShowDialogueHistory = false;
	HUD->DialogueHistoryScrollOffset = 0;
	HUD->FallbackDialogueHistory.Reset();

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

	if (HUD->CurrentDialogueNPC)
	{
		if (!HUD->CurrentDialogueNPC->DialogueSession)
		{
			HUD->CurrentDialogueNPC->InitializeDialogue();
		}

		if (HUD->CurrentDialogueNPC->DialogueSession)
		{
			HUD->CurrentDialogueNPC->DialogueSession->StartSession(
				HUD->CurrentDialogueNPC,
				PlayerPawn
			);
			HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Talking")), 1.0f);
		}
	}

	// Seamless UI modal - world ticks smoothly without hard pause stutter

	// 过肩特写运镜：收拢弹簧臂至 165cm，微调越肩偏移，强制视口聚焦 NPC 头部/胸膛
	if (HUD->CurrentDialogueNPC && PlayerPawn)
	{
		HUD->CurrentDialogueNPC->SetupDialogueCameraForPlayer(PlayerPawn);

		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
		{
			if (PlayerChar->CameraBoom)
			{
				PlayerChar->CameraBoom->TargetArmLength = 165.0f;
				PlayerChar->CameraBoom->SocketOffset = FVector(0.f, 48.f, 32.f);
			}

			const FVector NPCFace = HUD->CurrentDialogueNPC->GetActorLocation() + FVector(0.f, 0.f, 145.f);
			const FVector CamStart = PlayerChar->GetActorLocation() + FVector(0.f, 0.f, 155.f);
			FRotator AimRot = (NPCFace - CamStart).Rotation();
			AimRot.Yaw += 12.0f;
			if (PC)
			{
				PC->SetControlRotation(AimRot);
			}
		}
	}

	// Show mouse cursor and enable UI inputs
	if (PC)
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDDialogueOverlay::OpenInteractableDialogue(ACWHUD* HUD, ACWInteractableActor* InInteractable)
{
	if (!HUD || !InInteractable)
	{
		return;
	}

	HUD->CloseAllModalStates();
	HUD->bIsDialogueActive = true;
	HUD->CurrentDialogueInteractable = InInteractable;
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;
	HUD->DialogueTypewriterFullText.Empty();
	HUD->DialogueTypewriterVisibleCount = 0;
	HUD->DialogueTypewriterLastTickTime = FPlatformTime::Seconds();
	HUD->bDialogueTypewriterComplete = true;
	HUD->bShowDialogueHistory = false;
	HUD->DialogueHistoryScrollOffset = 0;
	HUD->FallbackDialogueHistory.Reset();

	HUD->SceneDialogueBodyText = InInteractable->GetSceneDescriptionText();
	HUD->FallbackDialogueHistory.Add({ TEXT("旁白"), HUD->SceneDialogueBodyText, ECWEmotion::Calm, false });
	if (InInteractable->InteractableType == ECWInteractableType::Corpse)
	{
		HUD->SceneDialogueCueText = TEXT("你停步蹲在信使身旁，借着大堂微弱烛火审视现场。");
	}
	else if (InInteractable->InteractableType == ECWInteractableType::Fireplace)
	{
		HUD->SceneDialogueCueText = TEXT("炉膛内木炭噼啪作响，炽热火光映照着石壁。");
	}
	else
	{
		HUD->SceneDialogueCueText = TEXT("你走近仔细打量着眼前的箱体与锁扣。");
	}
	RebuildSceneInteractableOptions(HUD);

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDDialogueOverlay::CloseDialogue(ACWHUD* HUD)
{
	if (!HUD) { return; }

	const bool bHadNPCDialogue = (HUD->CurrentDialogueNPC != nullptr);

	HUD->bIsDialogueActive = false;
	HUD->bShowDialogueHistory = false;
	HUD->DialogueTypewriterFullText.Empty();
	HUD->bDialogueTypewriterComplete = true;
	if (HUD->CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = HUD->CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	HUD->CurrentDialogueNPC = nullptr;
	HUD->CurrentDialogueInteractable = nullptr;
	HUD->SceneDialogueBodyText.Empty();
	HUD->SceneDialogueCueText.Empty();
	HUD->SceneDialogueActionIDs.Empty();
	HUD->SceneDialogueActionLabels.Empty();
	HUD->SceneDialogueActionTags.Empty();
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	HUD->DynamicOptionRects.Empty();
	HUD->DynamicOptionEnabled.Empty();
	HUD->DynamicOptionDisabledReasons.Empty();
	HUD->DialogueScrollUpRect = FBox2D();
	HUD->DialogueScrollDownRect = FBox2D();

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
			if (bHadNPCDialogue && PlayerChar->CameraBoom)
			{
				PlayerChar->CameraBoom->TargetArmLength = 350.0f;
				PlayerChar->CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f);
			}
		}
	}

	// Restore mouse lock for over-the-shoulder gameplay
	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		// 仅 NPC 过肩特写对话才需平滑切回第三人称跟随视口
		if (bHadNPCDialogue)
		{
			if (APawn* PlayerPawn = PC->GetPawn())
			{
				PC->SetViewTargetWithBlend(PlayerPawn, 0.35f, EViewTargetBlendFunction::VTBlend_Cubic);
			}
		}

		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDDialogueOverlay::ScrollDialogueOptions(ACWHUD* HUD, int32 Delta)
{
	if (!HUD) { return; }

	if (!HUD->bIsDialogueActive || (!HUD->CurrentDialogueNPC && !HUD->CurrentDialogueInteractable))
	{
		return;
	}

	if (HUD->bShowDialogueHistory)
	{
		HUD->DialogueHistoryScrollOffset = FMath::Max(0, HUD->DialogueHistoryScrollOffset + Delta);
		return;
	}

	int32 TotalChoices = 0;
	if (HUD->CurrentDialogueInteractable)
	{
		RebuildSceneInteractableOptions(HUD);
		TotalChoices = HUD->SceneDialogueActionIDs.Num();
	}
	else if (HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FCWDialogueChoice> OrderedChoices;
		TArray<int32> SessionIndices;
		TArray<int32> Tiers;
		TArray<bool> VisitedFlags;
		BuildOrderedExecutableChoices(HUD->CurrentDialogueNPC->DialogueSession, OrderedChoices, SessionIndices, Tiers, VisitedFlags);
		TotalChoices = OrderedChoices.Num();
	}

	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	if (TotalChoices <= MaxVisible)
	{
		HUD->DialogueScrollOffset = 0;
		return;
	}

	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset + Delta, 0, MaxScrollOffset);
}


void UCWHUDDialogueOverlay::ExecuteChannelOption(ACWHUD* HUD, int32 OptionIndex)
{
	if (!HUD) { return; }

	if (!HUD->bIsDialogueActive)
	{
		return;
	}

	if (HUD->CurrentDialogueInteractable)
	{
		ExecuteSceneInteractableOption(HUD, OptionIndex);
		return;
	}

	if (!HUD->CurrentDialogueNPC)
	{
		return;
	}

	// 1. Check if NPC has an active DialogueSession
	if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FCWDialogueChoice> OrderedChoices;
		TArray<int32> ExecutableIndices;
		TArray<int32> Tiers;
		TArray<bool> VisitedFlags;
		BuildOrderedExecutableChoices(HUD->CurrentDialogueNPC->DialogueSession, OrderedChoices, ExecutableIndices, Tiers, VisitedFlags);

		const int32 VisibleIdx = HUD->DialogueScrollOffset + (OptionIndex - 1);
		if (!ExecutableIndices.IsValidIndex(VisibleIdx) || !OrderedChoices.IsValidIndex(VisibleIdx))
		{
			return;
		}
		const int32 ChoiceIdx = ExecutableIndices[VisibleIdx];
		const FCWDialogueChoice ChosenCopy = OrderedChoices[VisibleIdx];
		bool bOk = HUD->CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
			HUD->DialogueScrollOffset = 0;
			const ECWEmotion CurEmo = HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicEmotion;
			const FString ChoiceIDStr = ChosenCopy.ChoiceID.ToString().ToLower();
			if (CurEmo == ECWEmotion::Panic || CurEmo == ECWEmotion::Fearful)
			{
				HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pain_Gesture")), 1.2f);
			}
			else if (ChoiceIDStr.Contains(TEXT("gate")) || ChoiceIDStr.Contains(TEXT("pass")) || ChoiceIDStr.Contains(TEXT("grant")))
			{
				HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pointing_Gesture")), 1.1f);
			}
			else if (CurEmo == ECWEmotion::Rage || CurEmo == ECWEmotion::Suspicious || CurEmo == ECWEmotion::Hostile)
			{
				HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Dismissing_Gesture")), 1.0f);
			}
			else
			{
				HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Head_Nod_Yes")), 1.1f);
			}

			if (HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
			{
				HUD->CloseDialogue();
				return;
			}
			// Automatically refreshed in next DrawHUD!
			HUD->HoveredOptionIndex = -1;
			return;
		}
	}
}

void UCWHUDDialogueOverlay::GetOrderedExecutableChoices(
	UCWDialogueSession* Session,
	TArray<FCWDialogueChoice>& OutChoices,
	TArray<int32>& OutSessionIndices,
	TArray<int32>& OutTiers,
	TArray<bool>& OutVisitedTopics)
{
	BuildOrderedExecutableChoices(Session, OutChoices, OutSessionIndices, OutTiers, OutVisitedTopics);
}

void UCWHUDDialogueOverlay::RefreshSceneDialogueOptions(ACWHUD* HUD)
{
	RebuildSceneInteractableOptions(HUD);
}


void UCWHUDDialogueOverlay::DrawDialogueNegotiationModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const bool bIsSceneInteractableMode = (HUD->CurrentDialogueInteractable != nullptr);
	if (!bIsSceneInteractableMode && !HUD->CurrentDialogueNPC)
	{
		return;
	}

	// Bottom-anchored unified cinematic console: generous speech area for deep RPG dialogue
	const float ModalW = FMath::Min(980.0f, ScreenWidth - 72.0f);
	const float ModalH = 428.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 16.0f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;

	const float HeaderH = 44.0f;
	const FCWModalChromeLayout Layout = FCWModalChromeLayout::Build(ModalX, ModalY, ModalW, ModalH, HeaderH, 10.0f, 24.0f, 44.0f);

	// 1. 主模态窗框体
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// 2. 顶部标题横幅（落入安全区，左右不压角饰）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH, CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH);
		HUD->DrawLine(Layout.BannerX, Layout.BannerY + Layout.BannerH, Layout.BannerX + Layout.BannerW, Layout.BannerY + Layout.BannerH, GoldBorder, 1.5f);
	}

	FString BadgeChar = TEXT("民");
	FString DisplayTitle;
	FString SubtitleStr;

	if (bIsSceneInteractableMode)
	{
		ACWInteractableActor* Target = HUD->CurrentDialogueInteractable;
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		const int32 RemItems = Target->GetRemainingContainerItemCount(GM ? GM->WorldState : nullptr);

		DisplayTitle = Target->DisplayName.IsEmpty() ? Target->InteractableID.ToString() : Target->DisplayName.ToString();
		// [R4] 徽章字与容器/尸体字幕模板一并走内容包，避免同族残留
		if (Target->InteractableType == ECWInteractableType::Corpse)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Corpse")), TEXT("C"));
			SubtitleStr = RemItems > 0
				? CWHUDDialogueOverlayDetail::FillTemplate(
					UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Dialogue.Corpse.Remain")),
						TEXT("On-site inspection · %d item(s) to search")),
					FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Corpse.Empty")), TEXT("On-site inspection · empty"));
		}
		else if (Target->InteractableType == ECWInteractableType::Fireplace)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Fireplace")), TEXT("F"));
			// [P0-2] 字幕来自内容包（修道院/营地场景各自取值）
			SubtitleStr = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.FireplaceSubtitle")),
				TEXT("Facility · Evidence may be burned"));
		}
		else
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Container")), TEXT("B"));
			SubtitleStr = RemItems > 0
				? CWHUDDialogueOverlayDetail::FillTemplate(
					UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Dialogue.Container.Remain")),
						TEXT("Container search · %d item(s) inside")),
					FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Container.Empty")), TEXT("Container search · empty"));
		}
	}
	else
	{
		// Avatar Badge & Dynamic Identity Parsing
		FString FactionName = TEXT("平民");
		const ACWNPCCharacter* CurNPC = HUD->CurrentDialogueNPC;
		const FName FactionID = (CurNPC && CurNPC->SpecialStats) ? CurNPC->SpecialStats->RoleName : NAME_None;
		if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD))
		{
			if (const FCWContentFactionSpec* FSpec = Registry->FindFactionSpec(FactionID))
			{
				if (!FSpec->DisplayName.IsEmpty()) { FactionName = FSpec->DisplayName; }
			}
		}
		if (CurNPC && (CurNPC->RoleTags.Contains(FName(TEXT("Role.Authority"))) || FactionID == FName(TEXT("Faction.Guard"))))
		{
			BadgeChar = TEXT("执");
		}
		else if (CurNPC && (CurNPC->RoleTags.Contains(FName(TEXT("Role.Clergy"))) || FactionID == FName(TEXT("Faction.Clergy"))))
		{
			BadgeChar = TEXT("教");
		}
		else if (CurNPC && (CurNPC->RoleTags.Contains(FName(TEXT("Role.Merchant"))) || FactionID == FName(TEXT("Faction.Merchant"))))
		{
			BadgeChar = TEXT("商");
		}
		else if (CurNPC && (CurNPC->RoleTags.Contains(FName(TEXT("Role.Outlaw"))) || FactionID == FName(TEXT("Faction.Outlaw"))))
		{
			BadgeChar = TEXT("帮");
		}

		DisplayTitle = HUD->CurrentDialogueNPC->DisplayName.ToString();

		FString EmotionStr = TEXT("神色平静");
		if (HUD->CurrentDialogueNPC->DialogueSession && HUD->CurrentDialogueNPC->DialogueSession->bHasActiveTopicResponse)
		{
			switch (HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicEmotion)
			{
			case ECWEmotion::Rage: EmotionStr = TEXT("怒火中烧"); break;
			case ECWEmotion::Alert: EmotionStr = TEXT("严加戒备"); break;
			case ECWEmotion::Suspicious: EmotionStr = TEXT("心存疑虑"); break;
			case ECWEmotion::Panic: EmotionStr = TEXT("惊慌动摇"); break;
			case ECWEmotion::Greed: EmotionStr = TEXT("贪婪试探"); break;
			case ECWEmotion::Fearful: EmotionStr = TEXT("神情惶恐"); break;
			case ECWEmotion::Cooperative: EmotionStr = TEXT("愿意配合"); break;
			default: EmotionStr = TEXT("神色平静"); break;
			}
		}
		SubtitleStr = FString::Printf(TEXT("%s  ·  %s"), *FactionName, *EmotionStr);
	}

	// 3. 头像 + 阵营纹章：2D-04 按 NPCID 映射（场景实体走中立徽章），缺图回退单字方章
	FName CrestFactionId = NAME_None;
	if (!bIsSceneInteractableMode && HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->SpecialStats)
	{
		CrestFactionId = HUD->CurrentDialogueNPC->SpecialStats->RoleName;
	}
	FName CrestId = bIsSceneInteractableMode
		? CWUIKitMap::CrestForInteractable()
		: CWUIKitMap::CrestForFaction(CrestFactionId);
	if (!bIsSceneInteractableMode && CrestId == FName(TEXT("UI_Fac_Neutral")))
	{
		CrestId = CWUIKitMap::CrestForBadgeChar(BadgeChar);
	}

	// 头像垂直居中于顶栏横幅内，不压横幅底金线
	const float PortraitSize = 30.0f;
	const float PortraitX = Layout.HeaderLeftX;
	const float PortraitY = Layout.BannerY + (Layout.BannerH - PortraitSize) * 0.5f;
	bool bPortraitDrawn = false;
	if (!bIsSceneInteractableMode && HUD->CurrentDialogueNPC)
	{
		bPortraitDrawn = HUD->DrawUIKitIcon(CWUIKitMap::PortraitForNPC(HUD->CurrentDialogueNPC->NPCID),
			PortraitX, PortraitY, PortraitSize, PortraitSize);
	}

	float HeaderTextX = Layout.HeaderLeftX + 6.0f;
	if (bPortraitDrawn)
	{
		HUD->DrawUIKitIconSize(CrestId, PortraitX + PortraitSize + 4.0f, PortraitY + (PortraitSize - 18.0f) * 0.5f, 18.0f);
		HeaderTextX = PortraitX + PortraitSize + 28.0f;
	}
	else
	{
		const bool bCrestTex = HUD->DrawUIKitIconSize(CrestId, PortraitX, Layout.BannerY + (Layout.BannerH - 24.0f) * 0.5f, 24.0f);
		if (!bCrestTex)
		{
			HUD->DrawRect(FLinearColor(0.65f, 0.48f, 0.16f, 0.95f), PortraitX, Layout.BannerY + 9.0f, 24.0f, 24.0f);
			HUD->DrawText(BadgeChar, FLinearColor::White, PortraitX + 5.0f, Layout.BannerY + 12.0f, nullptr, 0.96f);
		}
		HeaderTextX = PortraitX + 34.0f;
	}

	HUD->DrawText(DisplayTitle, GoldTitle, HeaderTextX, Layout.BannerY + 11.0f, nullptr, 1.18f);

	// 情绪副标题：2D-08 情绪图标 + 文案
	float SubtitleX = ModalX + 305.0f;
	if (HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession && !bIsSceneInteractableMode)
	{
		const FName EmotionId = CWUIKitMap::EmotionIcon(HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicEmotion);
		if (HUD->DrawUIKitIconSize(EmotionId, SubtitleX - 2.0f, Layout.BannerY + 13.0f, 18.0f))
		{
			SubtitleX += 22.0f;
		}
	}
	HUD->DrawText(SubtitleStr, CWUITheme::TextSecondary, SubtitleX, Layout.BannerY + 13.0f, nullptr, 0.90f);

	const TArray<FCWDialogueHistoryEntry>& ActiveHistory = (!bIsSceneInteractableMode && HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession)
		? HUD->CurrentDialogueNPC->DialogueSession->ConversationHistory
		: HUD->FallbackDialogueHistory;

	// History Transcript Toggle Button [记录 (N)]（统一换皮 UI_Btn_Primary* 并对齐 HeaderRightX）
	const float HistW = 112.0f;
	const float BtnH = 26.0f;
	const float CloseW = 104.0f;
	const float BtnY = Layout.BannerY + (Layout.BannerH - BtnH) * 0.5f;
	const float CloseX = Layout.HeaderRightX - CloseW;
	const float HistX = CloseX - HistW - 8.0f;
	HUD->DialogueHistoryToggleRect = FBox2D(FVector2D(HistX, BtnY), FVector2D(HistX + HistW, BtnY + BtnH));
	const FName HistSkin = HUD->bShowDialogueHistory ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
	if (!HUD->DrawUIKitBrush(HistSkin, HistX, BtnY, HistW, BtnH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bShowDialogueHistory ? FLinearColor(0.24f, 0.40f, 0.56f, 0.95f) : FLinearColor(0.08f, 0.11f, 0.17f, 0.92f), HistX, BtnY, HistW, BtnH);
		HUD->DrawLine(HistX, BtnY, HistX + HistW, BtnY, GoldBorder, 1.0f);
		HUD->DrawLine(HistX, BtnY + BtnH, HistX + HistW, BtnY + BtnH, GoldBorder, 1.0f);
	}
	HUD->DrawText(FString::Printf(TEXT("记录 (%d)"), ActiveHistory.Num()), HUD->bShowDialogueHistory ? GoldTitle : CWUITheme::TextPrimary, HistX + 20.0f, BtnY + 4.0f, nullptr, 0.86f);

	// Interactive Close Button [✕ 离开 [Esc]]（统一换皮 UI_Btn_Danger*）
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, BtnY), FVector2D(CloseX + CloseW, BtnY + BtnH));
	const FName CloseSkin = HUD->bCloseButtonHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseSkin, CloseX, BtnY, CloseW, BtnH, HUD->bCloseButtonHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		const FLinearColor CloseBgCol = HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
		const FLinearColor CloseBorderCol = HUD->bCloseButtonHovered ? FLinearColor(1.0f, 0.45f, 0.45f, 1.0f) : GoldBorder;
		HUD->DrawRect(CloseBgCol, CloseX, BtnY, CloseW, BtnH);
		HUD->DrawLine(CloseX, BtnY, CloseX + CloseW, BtnY, CloseBorderCol, 1.0f);
		HUD->DrawLine(CloseX, BtnY + BtnH, CloseX + CloseW, BtnY + BtnH, CloseBorderCol, 1.0f);
	}
	HUD->DrawText(TEXT("✕ 离开 [Esc]"), CWUITheme::TextPrimary, CloseX + 12.0f, BtnY + 4.0f, nullptr, 0.88f);

	// ==============================================================
	// 3. Full-Width Speech Bubble (Expanded Height + Optional Narrative Cue)
	// ==============================================================
	const float ContentX = Layout.ContentX;
	const float ContentW = Layout.ContentW;

	const float SpeechBoxY = Layout.ContentY;
	const float SpeechBoxH = 140.0f;
	HUD->DialogueSpeechBoxRect = FBox2D(FVector2D(ContentX, SpeechBoxY), FVector2D(ContentX + ContentW, SpeechBoxY + SpeechBoxH));
	HUD->DialogueHistoryUpRect = FBox2D();
	HUD->DialogueHistoryDownRect = FBox2D();

	// 若处于【对话历史审阅模式】，接管对话气泡与选项区域展示可滚动发言时间线
	if (HUD->bShowDialogueHistory)
	{
		const float HistPanelH = (ModalY + ModalH - 32.0f) - SpeechBoxY;
		HUD->DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.96f), ContentX, SpeechBoxY, ContentW, HistPanelH);
		HUD->DrawLine(ContentX, SpeechBoxY, ContentX + ContentW, SpeechBoxY, GoldBorder, 1.2f);
		HUD->DrawText(TEXT("对话记录时间线（供回溯查证，再次点击右上角「记录」或按 [Esc] 返回）"), GoldTitle, ContentX + 14.0f, SpeechBoxY + 8.0f, nullptr, 0.92f);

		const float UpBtnW = 30.0f;
		const float UpBtnX = ContentX + ContentW - 72.0f;
		const float DownBtnX = ContentX + ContentW - 36.0f;
		const float NavY = SpeechBoxY + 6.0f;
		HUD->DialogueHistoryUpRect = FBox2D(FVector2D(UpBtnX, NavY), FVector2D(UpBtnX + UpBtnW, NavY + 24.0f));
		HUD->DialogueHistoryDownRect = FBox2D(FVector2D(DownBtnX, NavY), FVector2D(DownBtnX + UpBtnW, NavY + 24.0f));
		HUD->DrawRect(FLinearColor(0.12f, 0.16f, 0.24f, 0.95f), UpBtnX, NavY, UpBtnW, 24.0f);
		HUD->DrawText(TEXT("▲"), GoldTitle, UpBtnX + 8.0f, NavY + 2.0f, nullptr, 0.85f);
		HUD->DrawRect(FLinearColor(0.12f, 0.16f, 0.24f, 0.95f), DownBtnX, NavY, UpBtnW, 24.0f);
		HUD->DrawText(TEXT("▼"), GoldTitle, DownBtnX + 8.0f, NavY + 2.0f, nullptr, 0.85f);

		const int32 MaxHistShow = 6;
		const int32 MaxHistOffset = FMath::Max(0, ActiveHistory.Num() - MaxHistShow);
		HUD->DialogueHistoryScrollOffset = FMath::Clamp(HUD->DialogueHistoryScrollOffset, 0, MaxHistOffset);
		float EntryY = SpeechBoxY + 38.0f;
		const float MaxEntryY = SpeechBoxY + HistPanelH - 28.0f;
		if (ActiveHistory.Num() == 0)
		{
			HUD->DrawText(TEXT("本次交谈尚未留下文字记录。"), FLinearColor(0.62f, 0.68f, 0.78f), ContentX + 16.0f, EntryY + 12.0f, nullptr, 0.95f);
		}
		else
		{
			for (int32 idx = HUD->DialogueHistoryScrollOffset; idx < ActiveHistory.Num() && EntryY < MaxEntryY; ++idx)
			{
				const FCWDialogueHistoryEntry& E = ActiveHistory[idx];
				const FLinearColor SpeakerCol = E.bIsPlayerLine ? FLinearColor(0.98f, 0.84f, 0.38f) : FLinearColor(0.55f, 0.85f, 0.98f);
				const FLinearColor LineCol = E.bIsPlayerLine ? FLinearColor(0.96f, 0.93f, 0.84f) : FLinearColor(0.88f, 0.91f, 0.96f);
				HUD->DrawText(FString::Printf(TEXT("[%s]"), *E.SpeakerName), SpeakerCol, ContentX + 16.0f, EntryY, nullptr, 0.90f);
				const int32 UsedLines = HUD->DrawWrappedText(E.LineText, LineCol, ContentX + 128.0f, EntryY, ContentW - 148.0f, 22.0f, 0.94f);
				EntryY += FMath::Max(28.0f, UsedLines * 22.0f + 8.0f);
				HUD->DrawLine(ContentX + 16.0f, EntryY - 4.0f, ContentX + ContentW - 16.0f, EntryY - 4.0f, FLinearColor(0.22f, 0.26f, 0.34f, 0.6f), 1.0f);
			}
		}
		return;
	}

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), ContentX, SpeechBoxY, ContentW, SpeechBoxH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackSubBg, ContentX, SpeechBoxY, ContentW, SpeechBoxH);
	}

	FLinearColor AccentBarCol = GoldBorder;
	FLinearColor TextCol = FLinearColor(0.95f, 0.96f, 0.98f);
	FString NarrativeCue;
	FString BodyText;

	if (bIsSceneInteractableMode)
	{
		NarrativeCue = HUD->SceneDialogueCueText;
		BodyText = HUD->SceneDialogueBodyText;
		AccentBarCol = (HUD->CurrentDialogueInteractable->InteractableType == ECWInteractableType::Fireplace)
			? FLinearColor(1.0f, 0.48f, 0.18f)
			: FLinearColor(0.92f, 0.76f, 0.30f);
	}
	else if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		BodyText = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		const ECWEmotion CurEmo = HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicEmotion;
		if (CurEmo == ECWEmotion::Panic || CurEmo == ECWEmotion::Fearful)
		{
			AccentBarCol = FLinearColor(1.0f, 0.82f, 0.25f);
			TextCol = FLinearColor(1.0f, 0.94f, 0.72f);
		}
		else if (CurEmo == ECWEmotion::Rage || CurEmo == ECWEmotion::Hostile)
		{
			AccentBarCol = FLinearColor(0.95f, 0.30f, 0.30f);
			TextCol = FLinearColor(1.0f, 0.72f, 0.72f);
		}
		else if (CurEmo == ECWEmotion::Cooperative)
		{
			AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
			TextCol = FLinearColor(0.82f, 1.0f, 0.86f);
		}
	}
	else
	{
		BodyText = TEXT("对方正打量着你，等待你开口。");
	}

	// 逐字打字机动画状态更新与防抖快进（约 48 字/秒）
	if (BodyText != HUD->DialogueTypewriterFullText)
	{
		HUD->DialogueTypewriterFullText = BodyText;
		HUD->DialogueTypewriterVisibleCount = 0;
		HUD->DialogueTypewriterLastTickTime = FPlatformTime::Seconds();
		HUD->bDialogueTypewriterComplete = BodyText.IsEmpty();
	}
	else if (!HUD->bDialogueTypewriterComplete)
	{
		const double NowSec = FPlatformTime::Seconds();
		const int32 StepChars = FMath::FloorToInt((NowSec - HUD->DialogueTypewriterLastTickTime) * 48.0);
		if (StepChars > 0)
		{
			HUD->DialogueTypewriterVisibleCount = FMath::Min(BodyText.Len(), HUD->DialogueTypewriterVisibleCount + StepChars);
			HUD->DialogueTypewriterLastTickTime = NowSec;
			if (HUD->DialogueTypewriterVisibleCount >= BodyText.Len())
			{
				HUD->bDialogueTypewriterComplete = true;
			}
		}
	}

	const FString RenderedBodyText = HUD->bDialogueTypewriterComplete
		? BodyText
		: (BodyText.Left(HUD->DialogueTypewriterVisibleCount) + TEXT(" ▌"));

	HUD->DrawRect(AccentBarCol, ContentX, SpeechBoxY, 4.0f, SpeechBoxH);
	float BodyStartY = SpeechBoxY + 10.0f;
	if (!NarrativeCue.IsEmpty())
	{
		const int32 CueLines = HUD->DrawWrappedText(NarrativeCue, FLinearColor(0.76f, 0.72f, 0.56f, 0.95f), ContentX + 16.0f, BodyStartY, ContentW - 32.0f, 24.0f, 1.06f);
		BodyStartY += (CueLines * 24.0f) + 4.0f;
	}
	HUD->DrawWrappedText(RenderedBodyText, TextCol, ContentX + 16.0f, BodyStartY, ContentW - 32.0f, 27.0f, 1.17f);
	if (!HUD->bDialogueTypewriterComplete)
	{
		HUD->DrawText(TEXT("▸ 点击文本区域快进全文"), FLinearColor(0.75f, 0.78f, 0.85f, 0.75f), ContentX + ContentW - 180.0f, SpeechBoxY + SpeechBoxH - 22.0f, nullptr, 0.78f);
	}

	// ==============================================================
	// 4. Unified Contextual Choice Cards (Anchors + Hooks + Items + Claims + Actions)
	// ==============================================================
	HUD->DynamicOptionRects.Empty();
	HUD->DynamicOptionEnabled.Empty();
	HUD->DynamicOptionDisabledReasons.Empty();
	HUD->DialogueScrollUpRect = FBox2D();
	HUD->DialogueScrollDownRect = FBox2D();

	TArray<FCWDialogueChoice> Choices;
	TArray<FString> CustomRightTags;
	TArray<int32> ChoiceTiers;
	TArray<bool> VisitedFlags;
	if (bIsSceneInteractableMode)
	{
		RebuildSceneInteractableOptions(HUD);
		for (int32 i = 0; i < HUD->SceneDialogueActionLabels.Num(); ++i)
		{
			FCWDialogueChoice SceneChoice;
			SceneChoice.ChoiceID = HUD->SceneDialogueActionIDs.IsValidIndex(i) ? HUD->SceneDialogueActionIDs[i] : NAME_None;
			SceneChoice.ChoiceText = FText::FromString(HUD->SceneDialogueActionLabels[i]);
			Choices.Add(SceneChoice);
			CustomRightTags.Add(HUD->SceneDialogueActionTags.IsValidIndex(i) ? HUD->SceneDialogueActionTags[i] : TEXT(""));
			ChoiceTiers.Add(0);
			VisitedFlags.Add(false);
		}
	}
	else if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<int32> UnusedIndices;
		BuildOrderedExecutableChoices(HUD->CurrentDialogueNPC->DialogueSession, Choices, UnusedIndices, ChoiceTiers, VisitedFlags);
	}

	if (Choices.Num() == 0)
	{
		FCWDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("转身离开"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset, 0, MaxScrollOffset);

	const bool bNeedScrollBar = (TotalChoices > MaxVisible);
	const float ScrollBarW = 22.0f;
	const float CardW = bNeedScrollBar ? (ContentW - ScrollBarW - 8.0f) : ContentW;
	const float CardH = 44.0f;
	const float CardGap = 6.0f;
	const float CardsStartY = SpeechBoxY + SpeechBoxH + 10.0f;

	const int32 VisibleCount = FMath::Min(TotalChoices - HUD->DialogueScrollOffset, MaxVisible);

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->GetMousePosition(MouseX, MouseY);
	}

	for (int32 SlotIdx = 0; SlotIdx < VisibleCount; ++SlotIdx)
	{
		const int32 ChoiceIdx = HUD->DialogueScrollOffset + SlotIdx;
		if (!Choices.IsValidIndex(ChoiceIdx))
		{
			break;
		}

		const FCWDialogueChoice& Choice = Choices[ChoiceIdx];
		const float CardX = ContentX;
		const float CardY = CardsStartY + (SlotIdx * (CardH + CardGap));

		FBox2D CardBox(FVector2D(CardX, CardY), FVector2D(CardX + CardW, CardY + CardH));
		HUD->DynamicOptionRects.Add(CardBox);
		if (SlotIdx < 3)
		{
			HUD->OptionRects[SlotIdx] = CardBox;
		}

		HUD->DynamicOptionEnabled.Add(true);
		HUD->DynamicOptionDisabledReasons.Add(TEXT(""));

		const bool bHovered = (HUD->HoveredOptionIndex == (SlotIdx + 1));
		const FLinearColor CardBg = bHovered ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
		const FLinearColor CardBorder = bHovered ? GoldTitle : FLinearColor(0.45f, 0.40f, 0.24f, 0.55f);

		// 选项卡本体：必须传 SpriteNormal / SpriteHover，不可传入深色 CardBg 导致纹理压黑
		const FName CardAsset = bHovered ? FName(TEXT("UI_Card_DialogueHover")) : FName(TEXT("UI_Card_DialogueNormal"));
		if (!HUD->DrawUIKitBrush(CardAsset, CardX, CardY, CardW, CardH, bHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
		{
			HUD->DrawRect(CardBg, CardX, CardY, CardW, CardH);
			HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 1.8f : 1.0f);
			HUD->DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
			HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
			HUD->DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
			if (bHovered)
			{
				HUD->DrawRect(GoldTitle, CardX, CardY, 5.0f, CardH);
			}
		}

		// Hotkey badge [1/2/3/4]：2D-13 数字热键方章；缺图回退纯色方章
		const float BadgeW = 32.0f;
		const float BadgeH = 26.0f;
		const float BadgeX = CardX + 10.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		FLinearColor BadgeTint = bHovered ? FLinearColor(1.0f, 0.93f, 0.72f) : FLinearColor::White;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Badge_HotkeySquare"), BadgeX, BadgeY, BadgeW, BadgeH, BadgeTint))
		{
			HUD->DrawRect(bHovered ? FLinearColor(0.75f, 0.58f, 0.20f) : FLinearColor(0.10f, 0.13f, 0.19f), BadgeX, BadgeY, BadgeW, BadgeH);
		}
		HUD->DrawText(FString::Printf(TEXT("%d"), SlotIdx + 1), bHovered ? FLinearColor::Black : GoldTitle, BadgeX + 10.0f, BadgeY + 2.0f, nullptr, 1.15f);

		// Choice Text (极乐迪斯科语义分层着色：新发现亮青金 / 曾谈待续银蓝 / 退出灰蓝)
		const int32 Tier = ChoiceTiers.IsValidIndex(ChoiceIdx) ? ChoiceTiers[ChoiceIdx] : 1;
		const bool bVisitedTopic = VisitedFlags.IsValidIndex(ChoiceIdx) && VisitedFlags[ChoiceIdx];
		FLinearColor BaseTextCol = FLinearColor(0.95f, 0.96f, 0.98f);
		if (!bIsSceneInteractableMode)
		{
			if (Tier == 0)
			{
				BaseTextCol = FLinearColor(0.98f, 0.90f, 0.62f);
			}
			else if (Tier == 2)
			{
				BaseTextCol = FLinearColor(0.68f, 0.74f, 0.84f);
			}
			else if (Tier >= 4)
			{
				BaseTextCol = FLinearColor(0.62f, 0.68f, 0.78f);
			}
		}
		const FLinearColor TitleCol = bHovered ? GoldTitle : BaseTextCol;
		HUD->DrawText(Choice.ChoiceText.ToString(), TitleCol, CardX + 54.0f, CardY + (CardH - 24.0f) * 0.5f, nullptr, 1.20f);

		// Subtle RPG Tag on Right (only for attribute/evidence/scene/revisit options)
		FString TagStr;
		FLinearColor TagCol = FLinearColor(0.65f, 0.72f, 0.80f);
		if (bIsSceneInteractableMode && CustomRightTags.IsValidIndex(ChoiceIdx) && !CustomRightTags[ChoiceIdx].IsEmpty())
		{
			TagStr = CustomRightTags[ChoiceIdx];
			// [R4] 标签着色比较同样取内容包文案，避免与 JSON 值脱钩
			const FString TagOpenContainer = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Tag.OpenContainer")), TEXT("Container"));
			const FString TagBurn = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Tag.Burn")), TEXT("DestroyEvidence"));
			if (TagStr == TagOpenContainer)
			{
				TagCol = FLinearColor(1.0f, 0.85f, 0.28f);
			}
			else if (TagStr == TagBurn)
			{
				TagCol = FLinearColor(1.0f, 0.45f, 0.22f);
			}
			else
			{
				TagCol = FLinearColor(0.35f, 0.92f, 1.0f);
			}
		}
		else
		{
			const FString ChoiceStr = Choice.ChoiceID.ToString();
			if (ChoiceStr.StartsWith(TEXT("Hook_")) || ChoiceStr.StartsWith(TEXT("Anchor_")))
			{
				TagStr = Choice.RequiredStatName.IsNone()
					? (ChoiceStr.StartsWith(TEXT("Hook_")) ? TEXT("关键钩子") : TEXT("关键锚点"))
					: FString::Printf(TEXT("[%s≥%d]"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue);
				TagCol = Choice.RequiredStatName.IsNone() ? FLinearColor(0.38f, 0.92f, 0.82f) : FLinearColor(0.95f, 0.72f, 0.28f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Present_")))
			{
				TagStr = TEXT("出示物证");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Claim_")))
			{
				TagStr = TEXT("质询线索");
				TagCol = FLinearColor(0.95f, 0.56f, 0.34f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Action_")) || Choice.Channel == ECWInteractionChannel::Channel2_AttributeCheck)
			{
				TagStr = Choice.RequiredStatName.IsNone()
					? TEXT("直接行动")
					: FString::Printf(TEXT("[%s≥%d]"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue);
				TagCol = FLinearColor(0.95f, 0.72f, 0.28f);
			}
			else if (bVisitedTopic)
			{
				TagStr = TEXT("曾经谈过");
				TagCol = FLinearColor(0.56f, 0.64f, 0.76f);
			}
		}

		if (!TagStr.IsEmpty())
		{
			// 动态测宽胶囊标签：右对齐于卡片安全内沿，杜绝 [Perception≥30] 等长文本溢出
			HUD->DrawUIKitTagPill(TagStr, TagCol, CardX + CardW - 14.0f, CardY + CardH * 0.5f, 24.0f, 0.84f, 76.0f);
		}
	}

	// 4.1 Scrollbar & Navigation Arrows (if > 4 executable choices)
	if (bNeedScrollBar)
	{
		const float TrackX = ContentX + CardW + 8.0f;
		const float TrackY = CardsStartY;
		const float TrackW = ScrollBarW;
		const float TrackTotalH = MaxVisible * CardH + (MaxVisible - 1) * CardGap;

		const float ArrowH = 20.0f;
		const float UpY = TrackY;
		HUD->DialogueScrollUpRect = FBox2D(FVector2D(TrackX, UpY), FVector2D(TrackX + TrackW, UpY + ArrowH));
		const bool bUpHovered = HUD->DialogueScrollUpRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollUp = (HUD->DialogueScrollOffset > 0);
		HUD->DrawRect(bUpHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, UpY, TrackW, ArrowH);
		HUD->DrawText(TEXT("▲"), bCanScrollUp ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, UpY + 2.0f, nullptr, 0.85f);

		const float DownY = TrackY + TrackTotalH - ArrowH;
		HUD->DialogueScrollDownRect = FBox2D(FVector2D(TrackX, DownY), FVector2D(TrackX + TrackW, DownY + ArrowH));
		const bool bDownHovered = HUD->DialogueScrollDownRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollDown = (HUD->DialogueScrollOffset < MaxScrollOffset);
		HUD->DrawRect(bDownHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, DownY, TrackW, ArrowH);
		HUD->DrawText(TEXT("▼"), bCanScrollDown ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, DownY + 2.0f, nullptr, 0.85f);

		const float MidTrackY = UpY + ArrowH + 2.0f;
		const float MidTrackH = DownY - MidTrackY - 2.0f;
		if (MidTrackH > 10.0f)
		{
			HUD->DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.75f), TrackX, MidTrackY, TrackW, MidTrackH);
			const float ThumbH = FMath::Max(18.0f, (float)MaxVisible / (float)TotalChoices * MidTrackH);
			const float ThumbTravel = MidTrackH - ThumbH;
			const float ThumbOffsetRatio = MaxScrollOffset > 0 ? ((float)HUD->DialogueScrollOffset / (float)MaxScrollOffset) : 0.0f;
			const float ThumbY = MidTrackY + (ThumbOffsetRatio * ThumbTravel);
			HUD->DrawRect(GoldBorder, TrackX + 3.0f, ThumbY, TrackW - 6.0f, ThumbH);
		}

		HUD->DrawText(FString::Printf(TEXT("滚轮 / ▲▼ 查看更多 (%d/%d)"), HUD->DialogueScrollOffset + 1, MaxScrollOffset + 1),
			FLinearColor(0.72f, 0.78f, 0.86f, 0.90f), ModalX + ModalW - 220.0f, ModalY + ModalH - 20.0f, nullptr, 0.78f);
	}
}

