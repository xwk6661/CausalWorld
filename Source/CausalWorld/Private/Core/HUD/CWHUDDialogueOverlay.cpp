// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/CWHUD.h"
#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueScriptAsset.h"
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
#include "EngineUtils.h"
#include "UI/CWOfferTrayWidget.h"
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

			const FString TargetStr = C.TargetNodeID.ToString();
			const bool bIsTray = (TargetStr.StartsWith(TEXT("Open")) && TargetStr.EndsWith(TEXT("Tray")));
			const bool bIsExit = (C.bIsExit || C.TargetNodeID == FName(TEXT("end")));
			const bool bIsReturn = (!bIsExit && ((C.ChoiceID == FName(TEXT("Topic_ReturnHub"))) || (C.TargetNodeID == FName(TEXT("Greeting")) && Session->CurrentNodeID != FName(TEXT("Greeting")))));
			const bool bVisited = Session->IsUsingFlatTopicCards()
				? Session->ChoicesTaken.Contains(C.ChoiceID)
				: (!bIsExit && !bIsReturn && !bIsTray && !C.TargetNodeID.IsNone() && Session->VisitedNodes.Contains(C.TargetNodeID));
			const bool bHasPriorityHook = Session->IsUsingFlatTopicCards()
				? (!C.EventOnSelect.IsNone() || C.Channel == ECWInteractionChannel::Channel2_AttributeCheck || C.Channel == ECWInteractionChannel::Channel3_EvidenceLeverage)
				: (!C.RequiredItemID.IsNone() || !C.RequiredFactID.IsNone() ||
				!C.RequiredBeliefKey.IsNone() || !C.RequiredTruthKey.IsNone() ||
				!C.EventOnSelect.IsNone() || C.Channel == ECWInteractionChannel::Channel2_AttributeCheck);

			Entry.bVisitedTopic = bVisited;
			if (bIsExit)
			{
				Entry.Tier = 5;
			}
			else if (bIsReturn)
			{
				Entry.Tier = 4;
			}
			else if (bIsTray)
			{
				Entry.Tier = 3;
			}
			else if (bVisited)
			{
				Entry.Tier = 2;
			}
			else if (bHasPriorityHook)
			{
				Entry.Tier = 0;
			}
			else
			{
				Entry.Tier = 1;
			}

			Entries.Add(MoveTemp(Entry));
		}

		// 极乐迪斯科排布规则：扁平黑板模式保留卡面权重序同时收拢 Tray/退出；传统节点树按 0~5 语义层级排序
		if (Session->IsUsingFlatTopicCards())
		{
			Entries.StableSort([](const FCWOrderedChoiceEntry& A, const FCWOrderedChoiceEntry& B)
			{
				auto GroupRank = [](int32 Tier) -> int32 { return (Tier >= 3) ? Tier : 0; };
				return GroupRank(A.Tier) < GroupRank(B.Tier);
			});
		}
		else
		{
			Entries.StableSort([](const FCWOrderedChoiceEntry& A, const FCWOrderedChoiceEntry& B)
			{
				return A.Tier < B.Tier;
			});
		}

		for (const FCWOrderedChoiceEntry& E : Entries)
		{
			OutChoices.Add(E.Choice);
			OutSessionIndices.Add(E.SessionIndex);
			OutTiers.Add(E.Tier);
			OutVisitedTopics.Add(E.bVisitedTopic);
		}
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
		HUD->SceneDialogueActionLabels.Add(Target->InvestigationPromptText.IsEmpty()
			? TEXT("仔细勘验周边与细节痕迹")
			: Target->InvestigationPromptText.ToString());
		HUD->SceneDialogueActionTags.Add(TEXT("现场调查"));
	}

	if (Target->IsContainerLikeType())
	{
		const int32 RemCount = Target->GetRemainingContainerItemCount(WS);
		if (RemCount > 0)
		{
			HUD->SceneDialogueActionIDs.Add(FName(TEXT("OpenContainer")));
			if (Target->InteractableType == ECWInteractableType::Corpse)
			{
				HUD->SceneDialogueActionLabels.Add(FString::Printf(TEXT("翻检随身遗物与行囊 (剩余 %d 件)"), RemCount));
			}
			else
			{
				HUD->SceneDialogueActionLabels.Add(FString::Printf(TEXT("打开箱子查看内部物品 (剩余 %d 件)"), RemCount));
			}
			HUD->SceneDialogueActionTags.Add(TEXT("打开容器"));
		}
	}
	else if (Target->InteractableType == ECWInteractableType::Fireplace && WS)
	{
		const FName PlayerInv(TEXT("Player_Inventory"));
		if (WS->HasItem(PlayerInv, FName(TEXT("Item_CipherBox")), 1))
		{
			HUD->SceneDialogueActionIDs.Add(FName(TEXT("Burn_CipherBox")));
			HUD->SceneDialogueActionLabels.Add(TEXT("将【王室加密铁匣】投入烈火彻底焚毁"));
			HUD->SceneDialogueActionTags.Add(TEXT("销毁物证"));
		}
		if (WS->HasItem(PlayerInv, FName(TEXT("Item_CellarLedger")), 1))
		{
			HUD->SceneDialogueActionIDs.Add(FName(TEXT("Burn_CellarLedger")));
			HUD->SceneDialogueActionLabels.Add(TEXT("将【地窖私酒账本】投入烈火焚毁"));
			HUD->SceneDialogueActionTags.Add(TEXT("销毁物证"));
		}
	}

	HUD->SceneDialogueActionIDs.Add(FName(TEXT("Leave")));
	HUD->SceneDialogueActionLabels.Add(TEXT("起身离开"));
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

	if (ActionID == FName(TEXT("Burn_CipherBox")) || ActionID == FName(TEXT("Burn_CellarLedger")))
	{
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			const FName PlayerInv(TEXT("Player_Inventory"));
			const bool bCipher = (ActionID == FName(TEXT("Burn_CipherBox")));
			const FName ItemID = bCipher ? FName(TEXT("Item_CipherBox")) : FName(TEXT("Item_CellarLedger"));
			const FName TruthKey = bCipher ? FName(TEXT("Truth.CipherBox.Destroyed")) : FName(TEXT("Truth.Ledger.Destroyed"));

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
					TEXT("【%s】已在修道院壁炉中化为灰烬，再无复原可能。院内众人围绕这件证物的盘算恐怕要彻底改写了。"),
					*ItemName);
				HUD->ShowNotification(
					FString::Printf(TEXT("【物理销毁】已将【%s】投入壁炉焚毁，世界真相已永久变更！"), *ItemName),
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
	HUD->bHasNegotiationResult = false;
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	// Plan A 单一对话流：默认优先进入传统 RPG 问询对白（0 AI 延迟），再由选项或顶部标签切入出示证物/指证盘
	HUD->OfferTrayIntent = ECWSocialIntent::PersuadeOrNegotiate;
	HUD->OfferTraySelectedChips.Empty();
	HUD->OfferTrayOptionalTarget = FName(TEXT("None"));
	HUD->bOfferTrayAwaitingResponse = false;
	HUD->LatestOfferTrayDialogue.Empty();
	HUD->bOfferTrayTabActive = false;
	HUD->OfferTrayChipCategory = 0;
	HUD->OfferTrayChipPage = 0;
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
		if (!HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueScriptRelativePath.IsEmpty())
		{
			HUD->CurrentDialogueNPC->InitializeDialogue();
		}

		if (HUD->CurrentDialogueNPC->DialogueSession && HUD->CurrentDialogueNPC->DialogueScript)
		{
			const FString NPCIDStr = HUD->CurrentDialogueNPC->NPCID.ToString();
			const bool bIsMirehavenNPC = NPCIDStr == TEXT("NPC_InquisitorVael") ||
				NPCIDStr == TEXT("NPC_AbbotCorvus") ||
				NPCIDStr == TEXT("NPC_ApothecaryNera") ||
				NPCIDStr == TEXT("NPC_CaravanMasterDorn");
			HUD->CurrentDialogueNPC->DialogueSession->SetDynamicContextMode(bIsMirehavenNPC);
			HUD->CurrentDialogueNPC->DialogueSession->StartSession(
				HUD->CurrentDialogueNPC->DialogueScript,
				HUD->CurrentDialogueNPC->CurrentDialogueNode,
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
	HUD->bOfferTrayTabActive = false;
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

	if (HUD->bIsDialogueActive && HUD->CurrentDialogueNPC)
	{
		if (UWorld* World = HUD->GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->InteractionDispatcher)
				{
					GM->InteractionDispatcher->CancelPendingOfferTray(HUD->CurrentDialogueNPC);
				}
			}
		}
	}

	HUD->bIsDialogueActive = false;
	HUD->bOfferTrayAwaitingResponse = false;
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
	HUD->bHasNegotiationResult = false;
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	HUD->OfferTraySelectedChips.Empty();
	HUD->OfferTrayOptionalTarget = FName(TEXT("None"));
	HUD->bOfferTrayAwaitingResponse = false;
	HUD->LatestOfferTrayDialogue.Empty();
	HUD->bOfferTrayTabActive = false;
	HUD->OfferTrayChipCategory = 0;
	HUD->OfferTrayChipPage = 0;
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
		const FName RedirectTarget = ChosenCopy.TargetNodeID;
		const FString RedirectStr = RedirectTarget.ToString();
		if (RedirectStr.StartsWith(TEXT("Open")) && RedirectStr.EndsWith(TEXT("Tray")))
		{
			if (RedirectTarget == FName(TEXT("OpenAccuseTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::ExposeOrAccuse;
			}
			else if (RedirectTarget == FName(TEXT("OpenTradeTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::TradeOrOffer;
			}
			else if (RedirectTarget == FName(TEXT("OpenServiceTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::RequestService;
			}
			else if (RedirectTarget == FName(TEXT("OpenExtortTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::IntimidateOrExtort;
			}
			else if (RedirectTarget == FName(TEXT("OpenAccessTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::RequestAccess;
			}
			else
			{
				HUD->OfferTrayIntent = ECWSocialIntent::PersuadeOrNegotiate;
			}
			HUD->LatestOfferTrayDialogue.Empty();
			HUD->bOfferTrayTabActive = true;
			HUD->HoveredOptionIndex = -1;
			return;
		}
		bool bOk = HUD->CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
			// 若玩家选择未配置显式 EventOnSelect 的 Channel 3 传统对白选项，同步评估旧版 AgentMind 路由
			if (ChosenCopy.Channel == ECWInteractionChannel::Channel3_EvidenceLeverage &&
				ChosenCopy.EventOnSelect.IsNone())
			{
				FString SemanticFeedback;
				HUD->LatestNegotiationResult.Channel = ECWInteractionChannel::Channel3_EvidenceLeverage;
				HUD->LatestNegotiationResult.RouterOutput = UCWInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
					HUD->GetWorld(),
					HUD->CurrentDialogueNPC,
					FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
					NAME_None,
					SemanticFeedback);
				if (!SemanticFeedback.IsEmpty())
				{
					HUD->LatestNegotiationResult.ControlledDialogue = SemanticFeedback;
					HUD->bHasNegotiationResult = true;
				}
			}

			HUD->DialogueScrollOffset = 0;
			const FCWDialogueNode* CurrentNode = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentNode();
			if (CurrentNode)
			{
				const FString NodeIDStr = CurrentNode->NodeID.ToString().ToLower();
				if (NodeIDStr.Contains(TEXT("panic")) || NodeIDStr.Contains(TEXT("candlestick")) || NodeIDStr.Contains(TEXT("threaten")))
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pain_Gesture")), 1.2f);
				}
				else if (NodeIDStr.Contains(TEXT("gate")) || NodeIDStr.Contains(TEXT("pass")) || NodeIDStr.Contains(TEXT("open")))
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pointing_Gesture")), 1.1f);
				}
				else if (CurrentNode->Emotion == ECWEmotion::Rage || CurrentNode->Emotion == ECWEmotion::Suspicious)
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Dismissing_Gesture")), 1.0f);
				}
				else
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Head_Nod_Yes")), 1.1f);
				}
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

	// 2. Legacy fallback if session is not active
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* PlayerStats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;

	ECWInteractionChannel TargetChannel = ECWInteractionChannel::Channel1_NativeDirect;
	FName OfferedPayload = NAME_None;

	if (OptionIndex == 1)
	{
		TargetChannel = ECWInteractionChannel::Channel1_NativeDirect;
	}
	else if (OptionIndex == 2)
	{
		TargetChannel = ECWInteractionChannel::Channel2_AttributeCheck;
	}
	else if (OptionIndex == 3)
	{
		TargetChannel = ECWInteractionChannel::Channel3_EvidenceLeverage;

		UWorld* World = HUD->GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				const FName PlayerInvID(TEXT("Player_Inventory"));
				if (const FCWItemStackContainer* Inv = GM->WorldState->FindContainer(PlayerInvID))
				{
					for (const FCWItemStack& Stack : Inv->Stacks)
					{
						if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick")))
						{
							OfferedPayload = Stack.ItemID;
							break;
						}
					}
					if (OfferedPayload.IsNone())
					{
						for (const FCWItemStack& Stack : Inv->Stacks)
						{
							if (Stack.ItemID == FName(TEXT("Item_Bronze_Dagger")) || Stack.ItemID == FName(TEXT("Item_Woodcutter_Axe")))
							{
								OfferedPayload = Stack.ItemID;
								break;
							}
						}
					}
				}
			}
		}
	}

	int64 Seed = 12345678LL;
	if (UWorld* World = HUD->GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldState)
			{
				Seed = GM->WorldState->GetSaveGameSeed();
			}
		}
	}

	HUD->LatestNegotiationResult = UCWInteractionFlowDispatcher::DispatchInteraction(
		TargetChannel,
		PlayerStats,
		HUD->CurrentDialogueNPC->SpecialStats,
		HUD->CurrentDialogueNPC->SmartObject,
		OfferedPayload,
		FName(TEXT("Node_NorthGate_Check")),
		static_cast<uint64>(Seed),
		HUD->CurrentDialogueNPC->BaseNegotiationDifficulty
	);

	if (TargetChannel == ECWInteractionChannel::Channel3_EvidenceLeverage)
	{
		FString LiveFeedback;
		const FCWRouterOutput LiveRouter = UCWInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
			HUD->GetWorld(),
			HUD->CurrentDialogueNPC,
			FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
			OfferedPayload,
			LiveFeedback);
		HUD->LatestNegotiationResult.RouterOutput = LiveRouter;
		if (!LiveFeedback.IsEmpty())
		{
			HUD->LatestNegotiationResult.ControlledDialogue = LiveFeedback;
		}
	}

	HUD->bHasNegotiationResult = true;
}


void UCWHUDDialogueOverlay::DrawDialogueNegotiationModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const bool bIsSceneInteractableMode = (HUD->CurrentDialogueInteractable != nullptr);
	if (!bIsSceneInteractableMode && !HUD->CurrentDialogueNPC)
	{
		return;
	}

	const FCWDialogueNode* ActiveNode = (!bIsSceneInteractableMode && HUD->CurrentDialogueNPC->DialogueSession)
		? HUD->CurrentDialogueNPC->DialogueSession->GetCurrentNode()
		: nullptr;

	// Bottom-anchored unified cinematic console: generous speech area for deep RPG dialogue
	const float ModalW = FMath::Min(980.0f, ScreenWidth - 72.0f);
	const float ModalH = (!bIsSceneInteractableMode && HUD->bOfferTrayTabActive) ? 470.0f : 428.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 16.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// 1. Layered Obsidian Backdrop & Warm Gold Border
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.95f), ModalX, ModalY, ModalW, ModalH);

	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// 2. Clean Header Banner (Height: 42px)
	const float HeaderH = 42.0f;
	HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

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
		if (Target->InteractableType == ECWInteractableType::Corpse)
		{
			BadgeChar = TEXT("尸");
			SubtitleStr = RemItems > 0
				? FString::Printf(TEXT("现场勘验  ·  可翻检 %d 件物品"), RemItems)
				: TEXT("现场勘验  ·  随身已空");
		}
		else if (Target->InteractableType == ECWInteractableType::Fireplace)
		{
			BadgeChar = TEXT("炉");
			SubtitleStr = TEXT("修道院设施  ·  烈火可销毁物证");
		}
		else
		{
			BadgeChar = TEXT("箱");
			SubtitleStr = RemItems > 0
				? FString::Printf(TEXT("容器查探  ·  内含 %d 件物品"), RemItems)
				: TEXT("容器查探  ·  箱内已空");
		}
	}
	else
	{
		// Avatar Badge & Dynamic Identity Parsing
		FString FactionName = TEXT("城镇平民");
		const FString CharacterName = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->DisplayName.ToString() : TEXT("未知角色");
		const FString CharacterIDStr = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->NPCID.ToString() : TEXT("");

		if (CharacterName.Contains(TEXT("木工")) || CharacterName.Contains(TEXT("库尼什")) || CharacterIDStr.Contains(TEXT("Kunesh")))
		{
			BadgeChar = TEXT("工");
			FactionName = TEXT("工坊木匠");
		}
		else if (CharacterName.Contains(TEXT("守卫")) || CharacterName.Contains(TEXT("格雷格")) || CharacterName.Contains(TEXT("汉斯")) || CharacterIDStr.Contains(TEXT("Guard")))
		{
			BadgeChar = TEXT("卫");
			FactionName = TEXT("北门守军");
		}
		else if (CharacterName.Contains(TEXT("治安官")) || CharacterName.Contains(TEXT("拉迪姆")) || CharacterIDStr.Contains(TEXT("Radim")))
		{
			BadgeChar = TEXT("官");
			FactionName = TEXT("城镇执政司");
		}
		else if (CharacterName.Contains(TEXT("杂货")) || CharacterName.Contains(TEXT("阿廖娜")) || CharacterIDStr.Contains(TEXT("Alena")))
		{
			BadgeChar = TEXT("商");
			FactionName = TEXT("集市商铺");
		}
		else if (CharacterName.Contains(TEXT("黑市")) || CharacterName.Contains(TEXT("弗里茨")) || CharacterIDStr.Contains(TEXT("Fritz")))
		{
			BadgeChar = TEXT("市");
			FactionName = TEXT("暗巷黑市");
		}
		else if (CharacterIDStr.Contains(TEXT("Vael")))
		{
			BadgeChar = TEXT("审");
			FactionName = TEXT("圣座宗教裁判所");
		}
		else if (CharacterIDStr.Contains(TEXT("Corvus")))
		{
			BadgeChar = TEXT("院");
			FactionName = TEXT("黑盐修道院");
		}
		else if (CharacterIDStr.Contains(TEXT("Nera")))
		{
			BadgeChar = TEXT("药");
			FactionName = TEXT("修道院草药房");
		}
		else if (CharacterIDStr.Contains(TEXT("Dorn")))
		{
			BadgeChar = TEXT("商");
			FactionName = TEXT("过境商队");
		}

		DisplayTitle = (!HUD->bOfferTrayTabActive && ActiveNode && !ActiveNode->SpeakerName.IsEmpty())
			? ActiveNode->SpeakerName.ToString()
			: HUD->CurrentDialogueNPC->DisplayName.ToString();

		FString EmotionStr = TEXT("神色平静");
		if (ActiveNode)
		{
			switch (ActiveNode->Emotion)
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

	HUD->DrawRect(FLinearColor(0.65f, 0.48f, 0.16f, 0.95f), ModalX + 16.0f, ModalY + 8.0f, 26.0f, 26.0f);
	HUD->DrawText(BadgeChar, FLinearColor::White, ModalX + 22.0f, ModalY + 11.0f, nullptr, 1.00f);
	HUD->DrawText(DisplayTitle, GoldTitle, ModalX + 52.0f, ModalY + 9.0f, nullptr, 1.22f);
	if (!bIsSceneInteractableMode && !HUD->bOfferTrayTabActive && HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicBranchID.IsNone())
	{
		SubtitleStr += TEXT("  ·  ↳ 深入追问中");
	}
	HUD->DrawText(SubtitleStr, FLinearColor(0.72f, 0.78f, 0.86f, 0.95f), ModalX + 290.0f, ModalY + 12.0f, nullptr, 0.92f);

	const TArray<FCWDialogueHistoryEntry>& ActiveHistory = (!bIsSceneInteractableMode && HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession)
		? HUD->CurrentDialogueNPC->DialogueSession->ConversationHistory
		: HUD->FallbackDialogueHistory;

	// History Transcript Toggle Button [📜 记录 (N)]
	const float HistW = 118.0f;
	const float HistH = 26.0f;
	const float CloseW = 104.0f;
	const float HistX = ModalX + ModalW - CloseW - 14.0f - HistW - 10.0f;
	const float HistY = ModalY + 8.0f;
	HUD->DialogueHistoryToggleRect = FBox2D(FVector2D(HistX, HistY), FVector2D(HistX + HistW, HistY + HistH));
	HUD->DrawRect(HUD->bShowDialogueHistory ? FLinearColor(0.24f, 0.40f, 0.56f, 0.95f) : FLinearColor(0.08f, 0.11f, 0.17f, 0.92f), HistX, HistY, HistW, HistH);
	HUD->DrawLine(HistX, HistY, HistX + HistW, HistY, GoldBorder, 1.0f);
	HUD->DrawLine(HistX, HistY + HistH, HistX + HistW, HistY + HistH, GoldBorder, 1.0f);
	HUD->DrawText(FString::Printf(TEXT("记录 (%d)"), ActiveHistory.Num()), HUD->bShowDialogueHistory ? GoldTitle : FLinearColor(0.86f, 0.90f, 0.96f), HistX + 18.0f, HistY + 4.0f, nullptr, 0.86f);

	// Interactive Tab Toggle Button: 仅保留给非动态语境模式（修道院主链路已废除筹码组合盘）
	const bool bShowOfferTrayButton = !bIsSceneInteractableMode &&
		!(HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession && HUD->CurrentDialogueNPC->DialogueSession->IsUsingDynamicContextDialogue());
	if (bShowOfferTrayButton)
	{
		const float TabW = 158.0f;
		const float TabH = 26.0f;
		const float TabX = HistX - TabW - 10.0f;
		const float TabY = ModalY + 8.0f;
		HUD->OfferTrayTabToggleRect = FBox2D(FVector2D(TabX, TabY), FVector2D(TabX + TabW, TabY + TabH));
		HUD->DrawRect(HUD->bOfferTrayTabActive ? FLinearColor(0.55f, 0.42f, 0.14f, 0.95f) : FLinearColor(0.10f, 0.15f, 0.24f, 0.92f), TabX, TabY, TabW, TabH);
		HUD->DrawLine(TabX, TabY, TabX + TabW, TabY, GoldBorder, 1.0f);
		HUD->DrawLine(TabX, TabY + TabH, TabX + TabW, TabY + TabH, GoldBorder, 1.0f);
		HUD->DrawText(HUD->bOfferTrayTabActive ? TEXT("← 返回常规对话") : TEXT("当面呈递 · 议事"), FLinearColor::White, TabX + 14.0f, TabY + 4.0f, nullptr, 0.86f);
	}
	else
	{
		HUD->OfferTrayTabToggleRect = FBox2D();
	}

	// Interactive Close Button [✕ 离开 (Esc)]
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 7.0f;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	const FLinearColor CloseBorderCol = HUD->bCloseButtonHovered ? FLinearColor(1.0f, 0.45f, 0.45f, 1.0f) : GoldBorder;

	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawText(TEXT("✕ 离开 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// ==============================================================
	// 3. Full-Width Speech Bubble (Expanded Height + Optional Narrative Cue)
	// ==============================================================
	const float ContentX = ModalX + 20.0f;
	const float ContentW = ModalW - 40.0f;

	const float SpeechBoxY = ModalY + 50.0f;
	const float SpeechBoxH = 152.0f;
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

	HUD->DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.92f), ContentX, SpeechBoxY, ContentW, SpeechBoxH);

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
	else if (HUD->bOfferTrayTabActive)
	{
		if (HUD->bOfferTrayAwaitingResponse || (HUD->CurrentDialogueNPC->GetCWAIController() && HUD->CurrentDialogueNPC->GetCWAIController()->bIsContemplating))
		{
			BodyText = TEXT("对方皱眉沉吟片刻，正在权衡你的交涉条件…… 按 [Esc] 可随时中止交谈");
			AccentBarCol = FLinearColor(0.95f, 0.78f, 0.28f);
			TextCol = FLinearColor(1.0f, 0.92f, 0.65f);
		}
		else if (!HUD->LatestOfferTrayDialogue.IsEmpty())
		{
			BodyText = HUD->LatestOfferTrayDialogue;
		}
		else
		{
			const FName TargetID = HUD->CurrentDialogueNPC->NPCID;
			if (TargetID == FName(TEXT("NPC_InquisitorVael")))
			{
				BodyText = TEXT("「圣座密令之下，此间一草一木皆受查问。你要为谁作保、检举何人，或是呈上哪件物证？直说吧，本官听着。」");
			}
			else if (TargetID == FName(TEXT("NPC_AbbotCorvus")))
			{
				BodyText = TEXT("「主啊……老朽只想保住修道院最后一点体面。阁下若拿到了那只铁匣，或者手上有话要与我私下分说，不妨此刻摊开谈谈。」");
			}
			else if (TargetID == FName(TEXT("NPC_ApothecaryNera")))
			{
				BodyText = TEXT("「有话快说，莫要当着大堂那位裁判官的面乱攀扯。要配药辨毒、置办器具，还是别有筹谋——先亮出你的价码与凭证来。」");
			}
			else if (TargetID == FName(TEXT("NPC_CaravanMasterDorn")))
			{
				BodyText = TEXT("「我的人马全困在院子里，没空听废话。要么把那只值钱铁匣交出来换条出路，要么告诉我那位黑衣裁判官到底盯上了什么。」");
			}
			else
			{
				BodyText = TEXT("「你想怎么谈这笔交涉？先定好来意，再把凭据与牵涉之人说清楚。」");
			}
		}
	}
	else if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		NarrativeCue = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentDialogueNarrativeCue();
		BodyText = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		if (ActiveNode)
		{
			const ECWEmotion CurEmo = HUD->CurrentDialogueNPC->DialogueSession->bHasActiveTopicResponse
				? HUD->CurrentDialogueNPC->DialogueSession->ActiveTopicEmotion
				: ActiveNode->Emotion;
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
			else if (CurEmo == ECWEmotion::Cooperative || ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")) || ActiveNode->NodeID == FName(TEXT("PresentPermit")))
			{
				AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
				TextCol = FLinearColor(0.82f, 1.0f, 0.86f);
			}
		}
	}
	else if (HUD->bHasNegotiationResult)
	{
		BodyText = HUD->LatestNegotiationResult.ControlledDialogue;
		if (HUD->LatestNegotiationResult.bPassed)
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
	// 4. Step 2 Universal Offer Tray OR Legacy Choice Cards
	// ==============================================================
	HUD->DynamicOptionRects.Empty();
	HUD->DynamicOptionEnabled.Empty();
	HUD->DynamicOptionDisabledReasons.Empty();
	HUD->DialogueScrollUpRect = FBox2D();
	HUD->DialogueScrollDownRect = FBox2D();
	HUD->OfferTrayIntentRects.Empty();
	HUD->OfferTrayCatItemsRect = FBox2D();
	HUD->OfferTrayCatCluesRect = FBox2D();
	HUD->OfferTrayChipRects.Empty();
	HUD->OfferTrayChipIDs.Empty();
	HUD->OfferTrayChipPrevRect = FBox2D();
	HUD->OfferTrayChipNextRect = FBox2D();
	HUD->OfferTrayTargetRects.Empty();
	HUD->OfferTrayTargetIDs.Empty();
	HUD->OfferTrayProposalRects.Empty();
	HUD->OfferTrayProposals.Empty();
	HUD->OfferTraySubmitRect = FBox2D();

	if (HUD->bOfferTrayTabActive)
	{
		float RowY = SpeechBoxY + SpeechBoxH + 10.0f;

		// Row 1: 6 档交涉立场 [Intent]
		HUD->DrawText(TEXT("1. 当面来意:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		static const TCHAR* IntentLabels[6] = {
			TEXT("请求通行"), TEXT("交易妥协"), TEXT("劝说周旋"), TEXT("施压要挟"), TEXT("揭发指证"), TEXT("委托事务")
		};
		float PillX = ContentX + 96.0f;
		const float PillW = 128.0f;
		const float PillH = 26.0f;
		for (int32 i = 0; i < 6; ++i)
		{
			const FBox2D Box(FVector2D(PillX, RowY), FVector2D(PillX + PillW, RowY + PillH));
			HUD->OfferTrayIntentRects.Add(Box);
			const bool bSelected = (static_cast<int32>(HUD->OfferTrayIntent) == i);
			HUD->DrawRect(bSelected ? FLinearColor(0.68f, 0.50f, 0.14f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.13f, 0.92f), PillX, RowY, PillW, PillH);
			HUD->DrawLine(PillX, RowY, PillX + PillW, RowY, bSelected ? GoldTitle : FLinearColor(0.28f, 0.34f, 0.44f), 1.0f);
			HUD->DrawText(IntentLabels[i], bSelected ? GoldTitle : FLinearColor::White, PillX + 12.0f, RowY + 4.0f, nullptr, 0.88f);
			PillX += PillW + 6.0f;
		}

		// Row 2 Header: 分类标签（随身物证 / 掌握情报）+ 已选凭据摘要 + 独立右侧翻页器
		RowY += 34.0f;
		HUD->DrawText(FString::Printf(TEXT("2. 出示凭据(%d/2):"), HUD->OfferTraySelectedChips.Num()), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 3.0f, nullptr, 0.90f);

		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		APlayerController* PC = HUD->GetOwningPlayerController();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

		TArray<FName> ItemChips, ClueChips;
		const FName CurNPCID = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->NPCID : NAME_None;
		UCWOfferTrayWidget::CollectCategorizedChips(GM ? GM->WorldState : nullptr, CurNPCID, ItemChips, ClueChips);

		const float CatTabX1 = ContentX + 128.0f;
		const float CatTabW = 126.0f;
		const float CatTabH = 22.0f;
		const float CatTabX2 = CatTabX1 + CatTabW + 8.0f;
		HUD->OfferTrayCatItemsRect = FBox2D(FVector2D(CatTabX1, RowY), FVector2D(CatTabX1 + CatTabW, RowY + CatTabH));
		HUD->OfferTrayCatCluesRect = FBox2D(FVector2D(CatTabX2, RowY), FVector2D(CatTabX2 + CatTabW, RowY + CatTabH));

		const bool bItemsTab = (HUD->OfferTrayChipCategory == 0);
		HUD->DrawRect(bItemsTab ? FLinearColor(0.22f, 0.36f, 0.56f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.13f, 0.90f), CatTabX1, RowY, CatTabW, CatTabH);
		HUD->DrawLine(CatTabX1, RowY, CatTabX1 + CatTabW, RowY, bItemsTab ? GoldTitle : FLinearColor(0.28f, 0.34f, 0.44f), 1.0f);
		HUD->DrawText(FString::Printf(TEXT("随身物证 (%d)"), ItemChips.Num()), bItemsTab ? GoldTitle : FLinearColor(0.75f, 0.80f, 0.88f), CatTabX1 + 10.0f, RowY + 2.0f, nullptr, 0.80f);

		HUD->DrawRect(!bItemsTab ? FLinearColor(0.22f, 0.36f, 0.56f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.13f, 0.90f), CatTabX2, RowY, CatTabW, CatTabH);
		HUD->DrawLine(CatTabX2, RowY, CatTabX2 + CatTabW, RowY, !bItemsTab ? GoldTitle : FLinearColor(0.28f, 0.34f, 0.44f), 1.0f);
		HUD->DrawText(FString::Printf(TEXT("掌握情报 (%d)"), ClueChips.Num()), !bItemsTab ? GoldTitle : FLinearColor(0.75f, 0.80f, 0.88f), CatTabX2 + 10.0f, RowY + 2.0f, nullptr, 0.80f);

		// 显示当前已选凭据摘要（跨越分类页也不忘选了什么）
		if (HUD->OfferTraySelectedChips.Num() > 0)
		{
			FString SelSummary = TEXT("已选: ");
			for (int32 i = 0; i < HUD->OfferTraySelectedChips.Num(); ++i)
			{
				if (i > 0) SelSummary += TEXT(" + ");
				SelSummary += FCWItemUtils::GetItemDisplayName(HUD->OfferTraySelectedChips[i]).ToString();
			}
			HUD->DrawText(SelSummary, FLinearColor(0.55f, 0.95f, 0.72f), CatTabX2 + CatTabW + 14.0f, RowY + 3.0f, nullptr, 0.80f);
		}

		const TArray<FName>& AvailChips = bItemsTab ? ItemChips : ClueChips;
		const int32 ChipsPerPage = 8;
		const int32 TotalChipPages = FMath::Max(1, FMath::DivideAndRoundUp(AvailChips.Num(), ChipsPerPage));
		HUD->OfferTrayChipPage = FMath::Clamp(HUD->OfferTrayChipPage, 0, TotalChipPages - 1);
		const int32 PageStartIdx = HUD->OfferTrayChipPage * ChipsPerPage;
		const int32 PageEndIdx = FMath::Min(AvailChips.Num(), PageStartIdx + ChipsPerPage);

		HUD->OfferTrayChipPrevRect = FBox2D();
		HUD->OfferTrayChipNextRect = FBox2D();
		if (TotalChipPages > 1)
		{
			const float BtnW = 26.0f;
			const float BtnH = 22.0f;
			const float NextX = ContentX + ContentW - BtnW;
			const float PrevX = NextX - 72.0f;
			HUD->OfferTrayChipPrevRect = FBox2D(FVector2D(PrevX, RowY), FVector2D(PrevX + BtnW, RowY + BtnH));
			HUD->DrawRect(HUD->OfferTrayChipPage > 0 ? FLinearColor(0.14f, 0.18f, 0.28f, 0.95f) : FLinearColor(0.05f, 0.06f, 0.09f, 0.7f),
				PrevX, RowY, BtnW, BtnH);
			HUD->DrawText(TEXT("◀"), HUD->OfferTrayChipPage > 0 ? GoldTitle : FLinearColor(0.4f, 0.4f, 0.45f), PrevX + 6.0f, RowY + 2.0f, nullptr, 0.80f);

			HUD->DrawText(FString::Printf(TEXT("%d/%d"), HUD->OfferTrayChipPage + 1, TotalChipPages),
				FLinearColor(0.75f, 0.80f, 0.88f), PrevX + BtnW + 8.0f, RowY + 3.0f, nullptr, 0.80f);

			HUD->OfferTrayChipNextRect = FBox2D(FVector2D(NextX, RowY), FVector2D(NextX + BtnW, RowY + BtnH));
			const bool bCanNext = (HUD->OfferTrayChipPage + 1 < TotalChipPages);
			HUD->DrawRect(bCanNext ? FLinearColor(0.14f, 0.18f, 0.28f, 0.95f) : FLinearColor(0.05f, 0.06f, 0.09f, 0.7f),
				NextX, RowY, BtnW, BtnH);
			HUD->DrawText(TEXT("▶"), bCanNext ? GoldTitle : FLinearColor(0.4f, 0.4f, 0.45f), NextX + 7.0f, RowY + 2.0f, nullptr, 0.80f);
		}

		// Row 2 Grid: 固定高度双排四列宽卡槽，绝不挤压 Row 3
		const float GridStartY = RowY + 28.0f;
		const float ChipW = 228.0f;
		const float ChipH = 25.0f;
		float ChipX = ContentX;
		float ChipY = GridStartY;
		if (AvailChips.Num() == 0)
		{
			HUD->DrawText(bItemsTab ? TEXT("随身暂无可呈递的物证或财物") : TEXT("暂未掌握与本案相关的公开情报"),
				FLinearColor(0.55f, 0.60f, 0.68f), ContentX + 8.0f, GridStartY + 14.0f, nullptr, 0.84f);
		}
		else
		{
			for (int32 Slot = 0; Slot < ChipsPerPage; ++Slot)
			{
				const int32 Idx = PageStartIdx + Slot;
				if (Idx >= PageEndIdx)
				{
					break;
				}
				if (Slot == 4)
				{
					ChipX = ContentX;
					ChipY = GridStartY + 29.0f;
				}
				const FName ChipID = AvailChips[Idx];
				HUD->OfferTrayChipIDs.Add(ChipID);
				HUD->OfferTrayChipRects.Add(FBox2D(FVector2D(ChipX, ChipY), FVector2D(ChipX + ChipW, ChipY + ChipH)));
				const bool bSel = HUD->OfferTraySelectedChips.Contains(ChipID);
				const bool bRelevant = UCWOfferTrayWidget::GetChipRelevanceScore(CurNPCID, ChipID) >= 2;
				HUD->DrawRect(bSel ? FLinearColor(0.18f, 0.42f, 0.28f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), ChipX, ChipY, ChipW, ChipH);
				HUD->DrawLine(ChipX, ChipY, ChipX + ChipW, ChipY, bSel ? FLinearColor(0.4f, 0.95f, 0.6f) : (bRelevant ? GoldBorder : FLinearColor(0.25f, 0.32f, 0.42f)), 1.0f);
				if (bRelevant && !bSel)
				{
					HUD->DrawRect(GoldTitle, ChipX, ChipY + 3.0f, 3.0f, ChipH - 6.0f);
				}
				FString ChipTitle = FCWItemUtils::GetItemDisplayName(ChipID).ToString();
				if (ChipTitle.Len() > 16)
				{
					ChipTitle = ChipTitle.Left(15) + TEXT("…");
				}
				HUD->DrawText(ChipTitle, bSel ? FLinearColor(0.75f, 1.0f, 0.8f) : (bRelevant ? FLinearColor(0.98f, 0.94f, 0.80f) : FLinearColor(0.85f, 0.88f, 0.94f)), ChipX + 9.0f, ChipY + 4.0f, nullptr, 0.82f);
				ChipX += ChipW + 9.0f;
			}
		}

		// Row 3: 固定安全 Y 坐标，确保绝不会与 Row 2 重叠
		RowY = GridStartY + 64.0f;
		HUD->DrawText(TEXT("3. 牵涉对象:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);

		TArray<TPair<FName, FString>> DynamicTargets;
		DynamicTargets.Emplace(FName(TEXT("None")), TEXT("无指定"));

		auto ResolveTargetDisplay = [GM](FName EntityID, const FString& FallbackName) -> FString
		{
			if (GM && GM->TextAssembler)
			{
				const FString Resolved = GM->TextAssembler->ResolveEntityDisplayName(EntityID);
				if (!Resolved.IsEmpty() && Resolved != EntityID.ToString())
				{
					return Resolved;
				}
			}
			if (!FallbackName.IsEmpty())
			{
				return FallbackName;
			}
			return FCWItemUtils::GetItemDisplayName(EntityID).ToString();
		};

		TArray<FName> DiscoveredCandidateTargets;
		if (UWorld* HUDWorld = HUD->GetWorld())
		{
			for (TActorIterator<ACWNPCCharacter> It(HUDWorld); It; ++It)
			{
				if (ACWNPCCharacter* OtherNPC = *It)
				{
					if (!OtherNPC->bIsDead && !OtherNPC->NPCID.IsNone() && OtherNPC->NPCID != CurNPCID)
					{
						DiscoveredCandidateTargets.AddUnique(OtherNPC->NPCID);
						DynamicTargets.Emplace(OtherNPC->NPCID, ResolveTargetDisplay(OtherNPC->NPCID, OtherNPC->DisplayName.ToString()));
					}
				}
			}
		}

		const UCWWorldState* WS = (GM && GM->WorldState) ? GM->WorldState : nullptr;
		const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
		const bool bCellarKnown = (CurNPCID == FName(TEXT("NPC_ApothecaryNera"))) ||
			(PlayerLoc.X > 680.0f && PlayerLoc.Y < -140.0f) ||
			(WS && (WS->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_CellarLedger")), 1) ||
				WS->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_OldVintageWine")), 1) ||
				WS->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_LockpickSet")), 1) ||
				WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CellarExamined"))) ||
				WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))) ||
				WS->IsWorldTruthTrue(FName(TEXT("Truth.Vael.InCellar")))));
		const bool bVentKnown = (CurNPCID == FName(TEXT("NPC_ApothecaryNera"))) ||
			(FVector::Dist(PlayerLoc, FVector(1357.0f, -506.0f, 0.0f)) < 500.0f) ||
			(WS && (WS->IsWorldTruthTrue(FName(TEXT("Truth.Vent.Unlocked"))) ||
				WS->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_LockpickSet")), 1)));

		const UCWActionRuleSetDataAsset* CurrentRuleSet = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->ActionRuleSet.Get() : nullptr;
		if (CurrentRuleSet)
		{
			for (const FName& ValidT : CurrentRuleSet->ValidTargets)
			{
				if (ValidT.IsNone() || ValidT == CurNPCID)
				{
					continue;
				}
				const FString TStr = ValidT.ToString();
				if (TStr.StartsWith(TEXT("NPC_")) || TStr.StartsWith(TEXT("Guard_")))
				{
					DiscoveredCandidateTargets.AddUnique(ValidT);
					const bool bAlreadyListed = DynamicTargets.ContainsByPredicate([ValidT](const TPair<FName, FString>& P) { return P.Key == ValidT; });
					if (!bAlreadyListed)
					{
						DynamicTargets.Emplace(ValidT, ResolveTargetDisplay(ValidT, FString()));
					}
					continue;
				}
				if (TStr.StartsWith(TEXT("Zone_")) || TStr.StartsWith(TEXT("Gate_")))
				{
					if (ValidT == FName(TEXT("Zone_ApothecaryCellar")) && !bCellarKnown)
					{
						continue;
					}
					if (ValidT == FName(TEXT("Gate_CellarVent")) && !bVentKnown)
					{
						continue;
					}
					DiscoveredCandidateTargets.AddUnique(ValidT);
					DynamicTargets.Emplace(ValidT, ResolveTargetDisplay(ValidT, FString()));
				}
			}
		}

		float TgtX = ContentX + 96.0f;
		const float TgtW = 122.0f;
		const float TgtH = 25.0f;
		for (int32 i = 0; i < DynamicTargets.Num() && i < 6; ++i)
		{
			HUD->OfferTrayTargetIDs.Add(DynamicTargets[i].Key);
			HUD->OfferTrayTargetRects.Add(FBox2D(FVector2D(TgtX, RowY), FVector2D(TgtX + TgtW, RowY + TgtH)));
			const bool bSel = (HUD->OfferTrayOptionalTarget == DynamicTargets[i].Key);
			HUD->DrawRect(bSel ? FLinearColor(0.22f, 0.36f, 0.56f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), TgtX, RowY, TgtW, TgtH);
			HUD->DrawText(DynamicTargets[i].Value, bSel ? GoldTitle : FLinearColor(0.82f, 0.86f, 0.92f), TgtX + 8.0f, RowY + 4.0f, nullptr, 0.82f);
			TgtX += TgtW + 8.0f;
		}

		// Row 4: 动态因果快捷主张 (AI Affordance Proposals，一键自动装配 Intent + Chips + Target)
		UCWCausalOntologyLibrary::BuildDynamicOfferProposals(
			WS,
			CurNPCID,
			HUD->OfferTrayProposals,
			CurrentRuleSet,
			DiscoveredCandidateTargets,
			GM ? GM->TextAssembler : nullptr);
		if (HUD->OfferTrayProposals.Num() > 0)
		{
			const float PropY = RowY + 34.0f;
			HUD->DrawText(TEXT("4. 快捷主张:"), FLinearColor(0.55f, 0.90f, 0.85f), ContentX, PropY + 4.0f, nullptr, 0.86f);
			float PropX = ContentX + 96.0f;
			const float PropW = 274.0f;
			const float PropH = 24.0f;
			for (int32 i = 0; i < HUD->OfferTrayProposals.Num() && i < 3; ++i)
			{
				const FCWCausalOfferProposal& Prop = HUD->OfferTrayProposals[i];
				HUD->OfferTrayProposalRects.Add(FBox2D(FVector2D(PropX, PropY), FVector2D(PropX + PropW, PropY + PropH)));
				const bool bMatchesProp = (HUD->OfferTrayIntent == Prop.Intent &&
					HUD->OfferTrayOptionalTarget == Prop.OptionalTargetID &&
					HUD->OfferTraySelectedChips == Prop.ChipIDs);
				HUD->DrawRect(bMatchesProp ? FLinearColor(0.14f, 0.34f, 0.32f, 0.95f) : FLinearColor(0.04f, 0.07f, 0.10f, 0.92f),
					PropX, PropY, PropW, PropH);
				HUD->DrawLine(PropX, PropY, PropX + PropW, PropY,
					bMatchesProp ? FLinearColor(0.42f, 0.95f, 0.85f) : FLinearColor(0.24f, 0.42f, 0.44f), 1.0f);
				FString PropLabel = Prop.Label;
				if (PropLabel.Len() > 19)
				{
					PropLabel = PropLabel.Left(18) + TEXT("…");
				}
				HUD->DrawText(PropLabel, bMatchesProp ? FLinearColor(0.75f, 1.0f, 0.94f) : FLinearColor(0.78f, 0.90f, 0.92f),
					PropX + 8.0f, PropY + 3.0f, nullptr, 0.78f);
				PropX += PropW + 8.0f;
			}
		}

		// Submit / Cancel Bar
		const float SubW = 200.0f;
		const float SubH = 34.0f;
		const float SubX = ModalX + ModalW - SubW - 22.0f;
		const float SubY = ModalY + ModalH - SubH - 12.0f;
		HUD->OfferTraySubmitRect = FBox2D(FVector2D(SubX, SubY), FVector2D(SubX + SubW, SubY + SubH));
		HUD->DrawRect(HUD->bOfferTrayAwaitingResponse ? FLinearColor(0.55f, 0.20f, 0.20f, 0.95f) : FLinearColor(0.16f, 0.45f, 0.26f, 0.95f), SubX, SubY, SubW, SubH);
		HUD->DrawLine(SubX, SubY, SubX + SubW, SubY, GoldTitle, 1.4f);
		HUD->DrawText(HUD->bOfferTrayAwaitingResponse ? TEXT("暂缓回应 [取消]") : TEXT("呈递提议 [发送]"), FLinearColor::White, SubX + 34.0f, SubY + 7.0f, nullptr, 0.98f);

		HUD->DrawText(TEXT("选定立场，最多出示 2 项凭据或线索，并指明牵涉对象  ·  [Esc] 离开"),
			FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ContentX, ModalY + ModalH - 24.0f, nullptr, 0.88f);
		return;
	}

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

		HUD->DrawRect(CardBg, CardX, CardY, CardW, CardH);
		HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);

		if (bHovered)
		{
			HUD->DrawRect(GoldTitle, CardX, CardY, 5.0f, CardH);
		}

		// Hotkey badge [1/2/3/4]
		const float BadgeW = 32.0f;
		const float BadgeH = 26.0f;
		const float BadgeX = CardX + 10.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		HUD->DrawRect(bHovered ? FLinearColor(0.75f, 0.58f, 0.20f) : FLinearColor(0.10f, 0.13f, 0.19f), BadgeX, BadgeY, BadgeW, BadgeH);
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
			if (TagStr == TEXT("打开容器"))
			{
				TagCol = FLinearColor(1.0f, 0.85f, 0.28f);
			}
			else if (TagStr == TEXT("销毁物证"))
			{
				TagCol = FLinearColor(1.0f, 0.45f, 0.22f);
			}
			else
			{
				TagCol = FLinearColor(0.35f, 0.92f, 1.0f);
			}
		}
		else if (!Choice.EventOnSelect.IsNone())
		{
			TagStr = TEXT("当场敲定");
			TagCol = FLinearColor(0.38f, 0.92f, 0.82f);
		}
		else if (Choice.Channel == ECWInteractionChannel::Channel2_AttributeCheck)
		{
			TagStr = TEXT("交涉检定");
			TagCol = FLinearColor(0.95f, 0.72f, 0.28f);
		}
		else if (Choice.Channel == ECWInteractionChannel::Channel3_EvidenceLeverage)
		{
			const FString NextStr = Choice.TargetNodeID.ToString();
			if (Choice.TargetNodeID == FName(TEXT("OpenAccuseTray")) || Choice.TargetNodeID == FName(TEXT("OpenExtortTray")))
			{
				TagStr = TEXT("指证/施压");
				TagCol = FLinearColor(0.95f, 0.56f, 0.34f);
			}
			else if (NextStr.StartsWith(TEXT("Open")) && NextStr.EndsWith(TEXT("Tray")))
			{
				TagStr = TEXT("出示/交涉");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
			else
			{
				TagStr = TEXT("出示信物");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
		}
		else if (bVisitedTopic)
		{
			TagStr = TEXT("曾经谈过");
			TagCol = FLinearColor(0.56f, 0.64f, 0.76f);
		}

		if (!TagStr.IsEmpty())
		{
			const float PillW = 86.0f;
			const float PillH = 24.0f;
			const float PillX = CardX + CardW - PillW - 12.0f;
			const float PillY = CardY + (CardH - PillH) * 0.5f;
			HUD->DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.85f), PillX, PillY, PillW, PillH);
			HUD->DrawLine(PillX, PillY, PillX + PillW, PillY, TagCol, 1.0f);
			HUD->DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, TagCol, 1.0f);
			HUD->DrawText(TagStr, TagCol, PillX + 10.0f, PillY + 4.0f, nullptr, 0.88f);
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

