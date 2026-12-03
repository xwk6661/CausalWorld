// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

#include "Core/HUD/CWHUDCompassRenderer.h"

void UCWHUDCompassRenderer::DrawCompassBar(ACWHUD* HUD, float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	if (!HUD) { return; }

	const float BarLeft = CenterX - (HUD->CompassWidth * 0.5f);
	const float BarRight = CenterX + (HUD->CompassWidth * 0.5f);

	// 1. Semi-transparent backdrop with soft glow
	HUD->DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.88f), BarLeft, TopY, HUD->CompassWidth, HUD->CompassHeight);

	// 2. Compass frames
	HUD->DrawLine(BarLeft, TopY, BarRight, TopY, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);
	HUD->DrawLine(BarLeft, TopY + HUD->CompassHeight, BarRight, TopY + HUD->CompassHeight, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);

	// 3. Central indicator pip
	HUD->DrawLine(CenterX, TopY + HUD->CompassHeight, CenterX, TopY + HUD->CompassHeight + 7.0f, FLinearColor(1.0f, 0.85f, 0.25f, 1.0f), 2.0f);

	// 4. Eight cardinal & intercardinal ticks
	struct FHeadingDef
	{
		const TCHAR* Label;
		float Angle;
		bool bMajor;
	};

	static const FHeadingDef Headings[] = {
		{ TEXT("北"),   0.0f,   true },
		{ TEXT("东北"),  45.0f,  false },
		{ TEXT("东"),   90.0f,  true },
		{ TEXT("东南"),  135.0f, false },
		{ TEXT("南"),   180.0f, true },
		{ TEXT("西南"),  -135.0f,false },
		{ TEXT("西"),   -90.0f, true },
		{ TEXT("西北"),  -45.0f, false },
	};

	for (const FHeadingDef& H : Headings)
	{
		float ScreenX = 0.0f;
		if (HUD->CalculateCompassPosition(CenterX, HUD->CompassWidth, HUD->CompassHalfFOV, CameraYaw, H.Angle, ScreenX))
		{
			const float TickHeight = H.bMajor ? 8.0f : 4.0f;
			const bool bIsNorth = (FCString::Strcmp(H.Label, TEXT("北")) == 0);
			const FLinearColor TickCol = bIsNorth ? FLinearColor(1.0f, 0.3f, 0.3f, 1.0f) : FLinearColor(0.7f, 0.8f, 0.9f, 0.8f);

			HUD->DrawLine(ScreenX, TopY, ScreenX, TopY + TickHeight, TickCol, 1.0f);
			HUD->DrawText(H.Label, TickCol, ScreenX - 6.0f, TopY + TickHeight + 2.0f, nullptr, 0.75f);
		}
	}

	// 5. POI Markers on Compass Tape (with intelligent collision avoidance & tiering)
	struct FPOIProjection
	{
		FName Name;
		FString Label;
		FLinearColor Color;
		float ScreenX;
	};

	UWorld* CompassWorld = HUD->GetWorld();
	ACWGameModeBase* CompassGM = CompassWorld ? CompassWorld->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const bool bIsMirehavenCompass = CompassWorld && CompassWorld->GetMapName().Contains(TEXT("Mirehaven"));

	auto IsMirehavenPOIDiscovered = [&](FName POIName) -> bool
	{
		if (!bIsMirehavenCompass)
		{
			return true;
		}
		if (POIName == FName(TEXT("修道院大堂")) || POIName == FName(TEXT("大堂壁炉")))
		{
			return true;
		}
		const UCWWorldState* WS = CompassGM ? CompassGM->WorldState : nullptr;
		const FName PInv(TEXT("Player_Inventory"));
		const bool bReadDecree = WS && WS->HasGlobalFact(FName(TEXT("Fact_Board_QuarantineDecree_Read")));
		if (POIName == FName(TEXT("草药地窖")))
		{
			return bReadDecree || (PawnLoc.X > 650.0f && PawnLoc.Y < -100.0f) ||
				(WS && (WS->HasItem(PInv, FName(TEXT("Item_CellarLedger")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_OldVintageWine")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_LockpickSet")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_ApothecaryNote")), 1) ||
					WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CellarExamined"))) ||
					WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))) ||
					WS->IsWorldTruthTrue(FName(TEXT("Truth.Vael.InCellar")))));
		}
		if (POIName == FName(TEXT("马厩偏院")))
		{
			return bReadDecree || (PawnLoc.X > 650.0f && PawnLoc.Y > 80.0f) ||
				(WS && (WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_DornCrateExamined"))) ||
					WS->HasItem(PInv, FName(TEXT("Item_AconiteResidue")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_CaravanManifest")), 1)));
		}
		if (POIName == FName(TEXT("院长书房")))
		{
			return bReadDecree || (PawnLoc.X > 1050.0f && PawnLoc.Y > 300.0f) ||
				(WS && (WS->HasGlobalFact(FName(TEXT("Fact.Abbot.Arrested"))) ||
					WS->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_StudyDoor"))) ||
					WS->HasItem(PInv, FName(TEXT("Item_StudyKey")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_CipherBox")), 1) ||
					WS->HasItem(PInv, FName(TEXT("Item_AbbotDiaryPage")), 1)));
		}
		return true;
	};

	TArray<FPOIProjection> VisiblePOIs;
	for (const FCWCompassPOI& POI : HUD->TrackedPOIs)
	{
		if (!IsMirehavenPOIDiscovered(POI.Name))
		{
			continue;
		}
		const FVector ToPOI = POI.WorldLocation - PawnLoc;
		const float POIYaw = FRotationMatrix::MakeFromX(ToPOI).Rotator().Yaw;
		const float DistMeters = ToPOI.Size() * 0.01f;

		float ScreenX = 0.0f;
		if (HUD->CalculateCompassPosition(CenterX, HUD->CompassWidth, HUD->CompassHalfFOV, CameraYaw, POIYaw, ScreenX))
		{
			FPOIProjection Proj;
			Proj.Name = POI.Name;
			Proj.Label = FString::Printf(TEXT("▼ %s (%.0fm)"), *POI.Name.ToString(), DistMeters);
			Proj.Color = POI.MarkerColor;
			Proj.ScreenX = ScreenX;
			VisiblePOIs.Add(Proj);
		}
	}

	// Sort visible POIs from left to right on screen
	VisiblePOIs.Sort([](const FPOIProjection& A, const FPOIProjection& B) {
		return A.ScreenX < B.ScreenX;
	});

	float LastRow0Right = -9999.0f;
	float LastRow1Right = -9999.0f;

	for (const FPOIProjection& Item : VisiblePOIs)
	{
		// Draw indicator diamond on compass track
		HUD->DrawText(TEXT("◆"), Item.Color, Item.ScreenX - 4.0f, TopY + (HUD->CompassHeight * 0.5f) - 6.0f, nullptr, 0.9f);

		// Measure text width
		float TextW = 0.f, TextH = 0.f;
		HUD->GetTextSize(Item.Label, TextW, TextH, nullptr, 0.7f);
		float LabelLeft = Item.ScreenX - (TextW * 0.5f);

		// Anti-overlap two-row tiering: if overlapping with Row 0, move to Row 1
		int32 TargetRow = 0;
		if (LabelLeft < LastRow0Right + 8.0f)
		{
			TargetRow = 1;
		}

		const float LabelY = (TargetRow == 0) ? (TopY + HUD->CompassHeight + 5.0f) : (TopY + HUD->CompassHeight + 20.0f);

		// Subdued dark pill backdrop behind POI label for high contrast & zero overlap visual clutter
		HUD->DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.85f), LabelLeft - 3.0f, LabelY - 1.0f, TextW + 6.0f, TextH + 2.0f);
		HUD->DrawText(Item.Label, Item.Color, LabelLeft, LabelY, nullptr, 0.7f);

		if (TargetRow == 0)
		{
			LastRow0Right = LabelLeft + TextW;
		}
		else
		{
			LastRow1Right = LabelLeft + TextW;
		}
	}
}


void UCWHUDCompassRenderer::DrawCrosshair(ACWHUD* HUD, float CenterX, float CenterY)
{
	if (!HUD) { return; }

	const float Size = 6.0f;
	const float Gap = 4.0f;
	const FLinearColor ReticleCol(0.9f, 0.95f, 1.0f, 0.85f);

	HUD->DrawLine(CenterX - Gap - Size, CenterY, CenterX - Gap, CenterY, ReticleCol, 1.5f);
	HUD->DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Size, CenterY, ReticleCol, 1.5f);
	HUD->DrawLine(CenterX, CenterY - Gap - Size, CenterX, CenterY - Gap, ReticleCol, 1.5f);
	HUD->DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Size, ReticleCol, 1.5f);
}


void UCWHUDCompassRenderer::DrawInteractionPrompt(ACWHUD* HUD, float CenterX, float CenterY)
{
	if (!HUD) { return; }

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) { return; }

	UCWInteractionComponent* InteractComp = Pawn->FindComponentByClass<UCWInteractionComponent>();
	if (!InteractComp) { return; }

	const float ViewW = FMath::Max(CenterX * 2.0f, 640.0f);
	const float ViewH = FMath::Max(CenterY * 2.0f, 360.0f);

	auto DrawFloatingPromptAbove = [&](const FVector& WorldAnchor, const FString& Prompt, const FLinearColor& TextCol, const FLinearColor& BorderCol, float DiaSize)
	{
		FVector2D ScreenPos(CenterX, CenterY - 60.0f);
		const bool bProjected = PC->ProjectWorldLocationToScreen(WorldAnchor, ScreenPos, true);

		const float BadgeW = FMath::Clamp(static_cast<float>(Prompt.Len()) * 14.5f + 44.0f, 190.0f, 400.0f);
		const float BadgeH = 28.0f;

		float AnchorX = bProjected ? ScreenPos.X : CenterX;
		float AnchorY = bProjected ? ScreenPos.Y : (CenterY - 40.0f);

		AnchorX = FMath::Clamp(AnchorX, 28.0f + BadgeW * 0.5f, ViewW - 28.0f - BadgeW * 0.5f);
		AnchorY = FMath::Clamp(AnchorY, 58.0f + BadgeH + 14.0f, ViewH - 28.0f);

		if (bProjected)
		{
			HUD->DrawLine(AnchorX, AnchorY - DiaSize, AnchorX + DiaSize, AnchorY, BorderCol, 1.8f);
			HUD->DrawLine(AnchorX + DiaSize, AnchorY, AnchorX, AnchorY + DiaSize, BorderCol, 1.8f);
			HUD->DrawLine(AnchorX, AnchorY + DiaSize, AnchorX - DiaSize, AnchorY, BorderCol, 1.8f);
			HUD->DrawLine(AnchorX - DiaSize, AnchorY, AnchorX, AnchorY - DiaSize, BorderCol, 1.8f);
		}

		const float BoxX = AnchorX - (BadgeW * 0.5f);
		const float BoxY = AnchorY - BadgeH - DiaSize - 8.0f;
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BoxX, BoxY, BadgeW, BadgeH);
		HUD->DrawLine(BoxX, BoxY + BadgeH, BoxX + BadgeW, BoxY + BadgeH, BorderCol, 1.4f);
		HUD->DrawText(Prompt, TextCol, BoxX + 14.0f, BoxY + 5.0f, nullptr, 0.98f);
	};

	// 1. Focus on NPC
	if (InteractComp->FocusedNPC)
	{
		ACWNPCCharacter* NPC = InteractComp->FocusedNPC;
		const bool bDead = NPC->IsDead();

		int32 CorpseItemCount = 0;
		if (bDead)
		{
			if (UWorld* World = HUD->GetWorld())
			{
				if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
				{
					if (GM->WorldState)
					{
						FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *NPC->NPCID.ToString()));
						if (const FCWItemStackContainer* Cont = GM->WorldState->FindContainer(CorpseID))
						{
							for (const FCWItemStack& Stk : Cont->Stacks)
							{
								if (Stk.Count > 0)
								{
									CorpseItemCount++;
								}
							}
						}
					}
				}
			}
		}

		FString Prompt;
		FLinearColor TextCol;
		FLinearColor BorderCol;

		if (bDead)
		{
			if (CorpseItemCount > 0)
			{
				Prompt = FString::Printf(TEXT("[E] 搜刮 【%s】 (%d件)"), *NPC->DisplayName.ToString(), CorpseItemCount);
				TextCol = FLinearColor(1.0f, 0.88f, 0.35f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.82f, 0.2f, 0.88f);
			}
			else
			{
				Prompt = FString::Printf(TEXT("【%s】 [已搜刮一空]"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(0.65f, 0.65f, 0.65f, 0.9f);
				BorderCol = FLinearColor(0.4f, 0.4f, 0.4f, 0.6f);
			}
		}
		else
		{
			ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
			const bool bStealthBehind = (PlayerChar && PlayerChar->IsInStealthMode() && InteractComp->IsBehindActor(NPC));
			if (bStealthBehind)
			{
				Prompt = FString::Printf(TEXT("[E] 潜行搜扒 / 栽赃 【%s】"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(1.0f, 0.75f, 0.2f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.65f, 0.1f, 0.92f);

				bool bWitnessedByOther = false;
				if (UWorld* W = HUD->GetWorld())
				{
					for (TActorIterator<ACWNPCCharacter> It(W); It; ++It)
					{
						ACWNPCCharacter* Other = *It;
						if (Other && Other != NPC && !Other->IsDead() && Other->CanSeeActor(Pawn))
						{
							bWitnessedByOther = true;
							break;
						}
					}
				}
				const FVector Anchor = NPC->GetOverheadPromptLocation();
				DrawFloatingPromptAbove(Anchor, Prompt, TextCol, BorderCol, 7.0f);
				const FString SightBadge = bWitnessedByOther ? TEXT("⚠ 旁人视线范围内 · 动手将被目击") : TEXT("✓ 视线盲区 · 可悄然窃取或塞物");
				const FLinearColor SightCol = bWitnessedByOther ? FLinearColor(1.0f, 0.38f, 0.28f, 1.0f) : FLinearColor(0.38f, 0.95f, 0.56f, 1.0f);
				FVector2D ScreenPos(CenterX, CenterY - 60.0f);
				if (PC->ProjectWorldLocationToScreen(Anchor, ScreenPos, true))
				{
					const float SubW = 246.0f;
					const float SubX = FMath::Clamp(ScreenPos.X - SubW * 0.5f, 20.0f, ViewW - SubW - 20.0f);
					const float SubY = FMath::Clamp(ScreenPos.Y + 12.0f, 70.0f, ViewH - 36.0f);
					HUD->DrawRect(FLinearColor(0.02f, 0.028f, 0.042f, 0.88f), SubX, SubY, SubW, 20.0f);
					HUD->DrawText(SightBadge, SightCol, SubX + 10.0f, SubY + 3.0f, nullptr, 0.76f);
				}
				return;
			}
			else
			{
				Prompt = FString::Printf(TEXT("[E] 对话 【%s】"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(0.35f, 0.95f, 1.0f, 1.0f);
				BorderCol = FLinearColor(0.2f, 0.8f, 1.0f, 0.85f);
			}
		}

		DrawFloatingPromptAbove(NPC->GetOverheadPromptLocation(), Prompt, TextCol, BorderCol, 7.0f);
		return;
	}

	// 2. Focus on Item
	if (InteractComp->FocusedItem)
	{
		ACWItemActor* Item = InteractComp->FocusedItem;
		FString NameStr = Item->DisplayName.IsEmpty() ? Item->ItemUniqueId.ToString() : Item->DisplayName.ToString();
		FString Prompt = FString::Printf(TEXT("[E] 拾取 %s"), *NameStr);
		FLinearColor TextCol(0.3f, 1.0f, 0.4f, 1.0f);

		if (Item->bIsStolen)
		{
			Prompt += TEXT(" [盗窃]");
			TextCol = FLinearColor(1.0f, 0.30f, 0.30f, 1.0f);
		}

		DrawFloatingPromptAbove(Item->GetOverheadPromptLocation(), Prompt, TextCol, TextCol, 6.0f);
		return;
	}

	// 3. Focus on Scene Interactable (Chest, NoticeBoard, Gate)
	if (InteractComp->FocusedInteractable)
	{
		ACWInteractableActor* Interactable = InteractComp->FocusedInteractable;
		FLinearColor MainCol(0.35f, 0.95f, 1.0f, 1.0f);
		if (Interactable->InteractableType == ECWInteractableType::Chest || Interactable->InteractableType == ECWInteractableType::Corpse)
		{
			MainCol = FLinearColor(1.0f, 0.85f, 0.25f, 1.0f);
		}
		else if (Interactable->IsGateLikeType())
		{
			MainCol = FLinearColor(0.35f, 1.0f, 0.55f, 1.0f);
		}

		const FVector Anchor = Interactable->GetOverheadPromptLocation();
		DrawFloatingPromptAbove(Anchor, Interactable->GetFormattedPromptText(), MainCol, MainCol, 7.0f);

		auto DrawSightBadgeForAnchor = [&](const FVector& TargetAnchor, bool bExposed, const TCHAR* ExposedMsg, const TCHAR* SafeMsg)
		{
			FVector2D ScreenPos(CenterX, CenterY - 60.0f);
			if (PC->ProjectWorldLocationToScreen(TargetAnchor, ScreenPos, true))
			{
				const float SubW = 246.0f;
				const float SubX = FMath::Clamp(ScreenPos.X - SubW * 0.5f, 20.0f, ViewW - SubW - 20.0f);
				const float SubY = FMath::Clamp(ScreenPos.Y + 12.0f, 70.0f, ViewH - 36.0f);
				const FLinearColor SightCol = bExposed ? FLinearColor(1.0f, 0.38f, 0.28f, 1.0f) : FLinearColor(0.38f, 0.95f, 0.56f, 1.0f);
				HUD->DrawRect(FLinearColor(0.02f, 0.028f, 0.042f, 0.88f), SubX, SubY, SubW, 20.0f);
				HUD->DrawText(bExposed ? ExposedMsg : SafeMsg, SightCol, SubX + 10.0f, SubY + 3.0f, nullptr, 0.76f);
			}
		};

		// 对有主宝箱/敏感容器实时给出“是否在他人视线中”的可读提示（无需按调试键 N）
		if (Interactable->bContainedItemStolen && Interactable->IsContainerLikeType() && !Interactable->bIsOpened)
		{
			bool bWitnessed = false;
			if (UWorld* W = HUD->GetWorld())
			{
				for (TActorIterator<ACWNPCCharacter> It(W); It; ++It)
				{
					ACWNPCCharacter* Watcher = *It;
					if (Watcher && !Watcher->IsDead() && Watcher->CanSeeActor(Pawn))
					{
						bWitnessed = true;
						break;
					}
				}
			}
			DrawSightBadgeForAnchor(Anchor, bWitnessed, TEXT("⚠ 处于他人视线中 · 取物将触发窃案"), TEXT("✓ 视线盲区 · 可悄然查探取物"));
		}
	}
}


void UCWHUDCompassRenderer::DrawControlsHelp(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const float LeftX = 24.0f;
	const float CardW = 435.0f;
	const float CardH = 228.0f;
	const float BottomY = ScreenHeight - CardH - 24.0f;

	// Dark semi-transparent card with subtle border
	HUD->DrawRect(FLinearColor(0.02f, 0.035f, 0.06f, 0.88f), LeftX, BottomY, CardW, CardH);
	HUD->DrawLine(LeftX, BottomY, LeftX + CardW, BottomY, FLinearColor(0.9f, 0.7f, 0.25f, 0.85f), 1.5f);

	float CurrentY = BottomY + 8.0f;
	HUD->DrawText(TEXT("◆ 类魂战斗操作指南 (Souls-Like Combat)"), FLinearColor(1.0f, 0.85f, 0.35f, 1.0f), LeftX + 12.0f, CurrentY, nullptr, 0.90f);
	CurrentY += 20.0f;
	HUD->DrawText(TEXT("• [Q / 鼠标中键] 类魂锁定敌对目标 | 鼠标左右微滑切锁"), FLinearColor(1.0f, 0.75f, 0.25f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [鼠标左键] 轻攻击连招 (三段) | [X] 重攻击蓄力劈砍"), FLinearColor(0.35f, 1.0f, 0.6f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [鼠标右键 按住] 举盾防御 (免伤85%) | [F] 完美招架弹反"), FLinearColor(0.3f, 0.85f, 1.0f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [V] 武器专属战技 (Weapon Art) | [Z] 切换武器库"), FLinearColor(1.0f, 0.65f, 0.2f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [空格 Space / Alt] 战术翻滚闪避 (0.35s 无敌帧)"), FLinearColor(0.3f, 1.0f, 0.9f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [W/A/S/D] 角色移动 | [CapsLock] 步行/慢跑 | [ [ / ] ] 微调移速"), FLinearColor(0.85f, 0.88f, 0.92f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [C] 潜行下蹲绕背扒窃 | [E] 拾取/交涉 | [K] 角色属性 | [I/Tab] 行囊"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [G] 慢放模式 (0.2x/0.05x) | [B] 碰撞箱可视化 | [N] 感知图例"), FLinearColor(0.2f, 0.95f, 0.85f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
}


void UCWHUDCompassRenderer::DrawSituationWidget(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FString MapName = World ? World->GetMapName() : TEXT("");
	if (World)
	{
		MapName.RemoveFromStart(World->StreamingLevelsPrefix);
	}
	const bool bIsMirehaven = MapName.Contains(TEXT("Mirehaven")) ||
		(GM && GM->QuestSubsystem && GM->QuestSubsystem->RegisteredNodes.Contains(FName(TEXT("Q3_EscapeAbbey"))));
	const bool bIsArena = MapName.Contains(TEXT("CombatArena"));
	const bool bIsMinimal = MapName.Contains(TEXT("MinimalSandbox"));

	const float CardW = bIsMirehaven ? 364.0f : 356.0f;
	const float CardH = bIsMirehaven ? 168.0f : 148.0f;
	const float CardX = ScreenWidth - CardW - 24.0f;
	const float CardY = 64.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.90f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// Unified Obsidian Backdrop & Gold Accent
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), CardX, CardY, CardW, CardH);
	HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, GoldBorder, 1.5f);
	HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, GoldBorder, 1.5f);

	float CurrentY = CardY + 12.0f;

	if (bIsMirehaven)
	{
		FString HeaderTitle = TEXT("黑盐修道院 · 雾锁驿站");
		if (const UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr)
		{
			if (Clock->IsCrisisActive() || Clock->IsCrisisExpired())
			{
				const int32 RemSec = FMath::CeilToInt(Clock->GetCrisisRemainingSeconds());
				const int32 Mins = RemSec / 60;
				const int32 Secs = RemSec % 60;
				HeaderTitle = Clock->IsCrisisExpired()
					? TEXT("黑盐修道院 · 封锁期限已至 (00:00)")
					: FString::Printf(TEXT("黑盐修道院 · 天亮封锁倒计时 %02d:%02d"), Mins, Secs);
			}
		}
		HUD->DrawText(HeaderTitle, GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.02f);
		CurrentY += 24.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 8.0f;

		FString GoalLine = TEXT("处境：驿站已封锁，探明死因或设法脱身");
		FString StepLine = TEXT("记事：堂前横卧一具信使遗体，局势不明");
		FString ClueLine = TEXT("行囊：60 枚银币 · 尚无可靠线索");
		FLinearColor StepColor(0.95f, 0.96f, 0.98f, 1.0f);
		FLinearColor ClueColor(0.68f, 0.74f, 0.82f);

		if (GM && GM->WorldState)
		{
			const FName PlayerInv(TEXT("Player_Inventory"));
			const int32 PlayerCoins = GM->WorldState->GetItemCount(PlayerInv, FName(TEXT("Item_PlayerCoins")));
			const bool bEscaped = GM->WorldState->HasGlobalFact(FName(TEXT("Fact.Milestone.MirehavenEscaped")));
			const bool bReadBoard = GM->WorldState->HasGlobalFact(FName(TEXT("Fact_Board_QuarantineDecree_Read")));
			const bool bCorpseExamined = GM->WorldState->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CorpseExamined")));
			const bool bHasVial = GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_SedativeVial")), 1);
			const bool bHasPass = GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_RoyalPass")), 1);
			const bool bHasStableKey = GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_StableKey")), 1);
			const bool bHasBellKey = GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_BellTowerKey")), 1);
			const bool bHasLockpick = GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_LockpickSet")), 1);
			const bool bAnyDoorUnlocked =
				GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_StableExit"))) ||
				GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_BellTowerSecret"))) ||
				GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.Vent.Unlocked")));
			const bool bKnowsPoison = GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite")));

			if (bEscaped)
			{
				GoalLine = TEXT("★ 已破雾脱身！成功逃离黑盐修道院");
				StepLine = TEXT("可继续自由探索，或按 [Esc] 重新开始");
				StepColor = FLinearColor(0.42f, 0.96f, 0.58f, 1.0f);
			}
			else if (bHasPass || bHasStableKey || bHasBellKey || bAnyDoorUnlocked)
			{
				StepLine = TEXT("记事：已掌握脱身通路，可前往相应出口撤离");
				StepColor = FLinearColor(0.42f, 0.96f, 0.58f, 1.0f);
			}
			else if (!bReadBoard && !bCorpseExamined && !bHasVial && !bKnowsPoison)
			{
				StepLine = TEXT("记事：山门紧锁，不妨先查探堂前告示与遗体");
			}
			else if (bHasVial && !bKnowsPoison)
			{
				StepLine = TEXT("记事：拾得可疑残药，或许懂草药之人能辨明成分");
				StepColor = FLinearColor(0.45f, 0.88f, 1.0f, 1.0f);
			}
			else if (bCorpseExamined && !bKnowsPoison)
			{
				StepLine = TEXT("记事：死者呈中毒症状，需进一步搜寻物证");
				StepColor = FLinearColor(0.45f, 0.88f, 1.0f, 1.0f);
			}
			else if (bHasLockpick && !bAnyDoorUnlocked)
			{
				StepLine = TEXT("记事：持有开锁器具，可寻机撬探偏僻锁具");
				StepColor = GoldTitle;
			}
			else
			{
				StepLine = TEXT("记事：四处盘桓探问，试着找出破局的关键");
				StepColor = GoldTitle;
			}

			if (bHasPass)
			{
				ClueLine = TEXT("凭据：圣座通行手谕");
				ClueColor = FLinearColor(0.42f, 0.92f, 0.58f);
			}
			else if (bHasStableKey || bHasBellKey)
			{
				ClueLine = TEXT("钥匙：已寻得修道院锁门钥匙");
				ClueColor = FLinearColor(0.42f, 0.92f, 0.58f);
			}
			else if (GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_CipherBox")), 1))
			{
				ClueLine = TEXT("重物：王室加密铁匣 (各方都在找它)");
				ClueColor = GoldTitle;
			}
			else if (bKnowsPoison)
			{
				ClueLine = TEXT("进展：信使实为致命乌头碱毒杀");
				ClueColor = FLinearColor(0.45f, 0.85f, 1.0f);
			}
			else if (bHasVial)
			{
				ClueLine = TEXT("证物：来历不明的残余药瓶");
				ClueColor = FLinearColor(0.45f, 0.85f, 1.0f);
			}
			else if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
			{
				ClueLine = TEXT("进展：那只铁匣已焚毁于壁炉之中");
				ClueColor = FLinearColor(1.0f, 0.65f, 0.35f);
			}
			else
			{
				ClueLine = FString::Printf(TEXT("行囊：%d 枚银币 · 尚待搜集更多线索"), PlayerCoins);
			}
		}

		HUD->DrawText(GoalLine, GoldTitle, CardX + 14.0f, CurrentY, nullptr, 0.85f);
		CurrentY += 22.0f;
		HUD->DrawText(StepLine, StepColor, CardX + 14.0f, CurrentY, nullptr, 0.85f);
		CurrentY += 22.0f;
		HUD->DrawText(ClueLine, ClueColor, CardX + 14.0f, CurrentY, nullptr, 0.83f);
		CurrentY += 22.0f;
		HUD->DrawText(TEXT("[E] 交互 / 交谈  ·  [C] 潜行蹲伏  ·  [K] 属性  ·  [I] 行囊"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.76f);
	}
	else if (bIsArena)
	{
		HUD->DrawText(TEXT("训练竞技场 · 类魂实战"), GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.08f);
		CurrentY += 26.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 10.0f;
		HUD->DrawText(TEXT("纯净战斗测试场景：格挡 / 弹反 / 闪避 / 三段连招"), FLinearColor(0.92f, 0.94f, 0.97f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;
		HUD->DrawText(TEXT("对手状态：敏捷环绕待战"), FLinearColor(0.45f, 0.85f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;
		HUD->DrawText(TEXT("[Q] 锁定对手  ·  [左键] 连击  ·  [F] 弹反"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
	}
	else if (bIsMinimal)
	{
		HUD->DrawText(TEXT("最小接入示例 · 数据驱动沙盒"), GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.08f);
		CurrentY += 26.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 10.0f;
		HUD->DrawText(TEXT("装配来源：SceneDefs/MinimalSandbox.json"), FLinearColor(0.92f, 0.94f, 0.97f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;

		FString GateStr = TEXT("库房门：需火漆印交涉，或取得库房钥匙");
		FLinearColor GateColor(0.68f, 0.74f, 0.82f);
		if (GM && GM->WorldState)
		{
			const bool bGateOpened = GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_Min_Storehouse")));
			const bool bHasKey = GM->WorldState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_Min_StoreKey")), 1);
			if (bGateOpened)
			{
				GateStr = TEXT("库房门：已放行");
				GateColor = FLinearColor(0.42f, 0.96f, 0.58f, 1.0f);
			}
			else if (bHasKey)
			{
				GateStr = TEXT("库房门：已取得钥匙，可直接开启");
				GateColor = FLinearColor(0.45f, 0.88f, 1.0f, 1.0f);
			}
		}
		HUD->DrawText(GateStr, GateColor, CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;
		HUD->DrawText(TEXT("[E] 交互 / 交涉  ·  [C] 潜行  ·  [F8] 因果遥测"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
	}
	else
	{
		HUD->DrawText(TEXT("北门哨卡 · 城镇动向"), GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.08f);
		CurrentY += 26.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 10.0f;

		HUD->DrawText(TEXT("全城戒严：北门暂无手谕不得通行"), FLinearColor(0.92f, 0.94f, 0.97f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.92f);
		CurrentY += 22.0f;

		FString HeldStr = TEXT("行囊凭据：暂未持有通关凭证");
		FLinearColor HeldColor(0.68f, 0.74f, 0.82f);

		if (GM && GM->WorldState)
		{
			if (const FCWItemStackContainer* Inv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
			{
				bool bHasPermit = false;
				bool bHasCandle = false;
				bool bHasDagger = false;
				for (const FCWItemStack& S : Inv->Stacks)
				{
					if (S.ItemID == FName(TEXT("Item_PassagePermit"))) { bHasPermit = true; }
					if (S.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
					if (S.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
				}

				if (bHasPermit)
				{
					HeldStr = TEXT("行囊凭据：治安官通行手谕");
					HeldColor = FLinearColor(0.42f, 0.92f, 0.58f);
				}
				else if (bHasCandle)
				{
					HeldStr = TEXT("行囊凭据：领主银质烛台");
					HeldColor = GoldTitle;
				}
				else if (bHasDagger)
				{
					HeldStr = TEXT("随身装备：古铜短剑");
					HeldColor = FLinearColor(0.45f, 0.85f, 1.0f);
				}
			}
		}

		HUD->DrawText(HeldStr, HeldColor, CardX + 14.0f, CurrentY, nullptr, 0.92f);
		CurrentY += 22.0f;

		HUD->DrawText(TEXT("对准人物或物件按 [E] 交互  ·  [K] 属性  ·  [I] 行囊"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.86f);
	}

	// Perception Debug Legend Card (when N/F3 visualizer is active)
	if (ACWNPCCharacter::IsGlobalPerceptionVisualizerEnabled())
	{
		const float LegW = 356.0f;
		const float LegH = 128.0f;
		const float LegX = ScreenWidth - LegW - 24.0f;
		const float LegY = CardY + CardH + 10.0f;

		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.92f), LegX, LegY, LegW, LegH);
		HUD->DrawLine(LegX, LegY, LegX + LegW, LegY, GoldBorder, 1.2f);
		HUD->DrawLine(LegX, LegY, LegX, LegY + LegH, GoldBorder, 1.2f);

		float LegTextY = LegY + 10.0f;
		HUD->DrawText(TEXT("NPC 感知视野图例 [N 开关]"), GoldTitle, LegX + 12.0f, LegTextY, nullptr, 0.95f);
		LegTextY += 22.0f;
		HUD->DrawText(TEXT("青色扇区：135° 视野 (8.5m)"), FLinearColor(0.35f, 0.88f, 0.95f, 0.95f), LegX + 12.0f, LegTextY, nullptr, 0.88f);
		LegTextY += 20.0f;
		HUD->DrawText(TEXT("黄色圆圈：听觉警戒圈 (3.5m)"), FLinearColor(1.0f, 0.85f, 0.30f, 0.95f), LegX + 12.0f, LegTextY, nullptr, 0.88f);
		LegTextY += 20.0f;
		HUD->DrawText(TEXT("绿线可见 / 红线遮挡 / 蓝线守卫联防"), FLinearColor(0.75f, 0.92f, 0.82f, 0.95f), LegX + 12.0f, LegTextY, nullptr, 0.88f);
		LegTextY += 20.0f;
		HUD->DrawText(TEXT("金色警觉 / 红色拔剑迎战"), FLinearColor(1.0f, 0.55f, 0.40f, 0.95f), LegX + 12.0f, LegTextY, nullptr, 0.88f);
	}
}


void UCWHUDCompassRenderer::AddFloatingDamage(ACWHUD* HUD, float InDamage, bool bInCrit, const FVector& InWorldLoc)
{
	if (!HUD) { return; }

	FCWFloatingDamage NewDmg;
	NewDmg.Damage = InDamage;
	NewDmg.bCritical = bInCrit;
	NewDmg.WorldLocation = InWorldLoc;
	NewDmg.RemainingLife = 0.9f;
	HUD->ActiveFloatingDamages.Add(NewDmg);
}


void UCWHUDCompassRenderer::DrawCombatHUD(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const float DeltaTime = (HUD->GetWorld() && HUD->GetWorld()->GetDeltaSeconds() > 0.0f) ? HUD->GetWorld()->GetDeltaSeconds() : 0.016f;
	if (HUD->HitMarkerTimer > 0.0f)
	{
		HUD->HitMarkerTimer -= DeltaTime;
	}

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
	if (!PlayerChar || !PlayerChar->SpecialStats)
	{
		return;
	}

	UCWSpecialStatsComponent* Stats = PlayerChar->SpecialStats;
	const float HP = Stats->CurrentHealth;
	const float MaxHP = Stats->GetMaxHealth();
	const float AP = Stats->CurrentActionPoints;
	const float MaxAP = Stats->GetMaxActionPoints();

	// 1. Player Status Bars (Bottom-Left, unified obsidian + gold accent, larger readable text)
	const float BarLeft = 24.0f;
	const float BarTop = ScreenHeight - 318.0f;
	const float BarWidth = 300.0f;
	const float HPBarHeight = 18.0f;
	const float StatBarHeight = 15.0f;

	// HP Bar Frame & Fill
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, BarTop, BarWidth, HPBarHeight);
	float HPPercent = FMath::Clamp(HP / FMath::Max(1.0f, MaxHP), 0.0f, 1.0f);
	HUD->DrawRect(FLinearColor(0.82f, 0.16f, 0.16f, 0.92f), BarLeft, BarTop, BarWidth * HPPercent, HPBarHeight);
	HUD->DrawLine(BarLeft, BarTop, BarLeft + BarWidth, BarTop, FLinearColor(0.85f, 0.68f, 0.28f, 0.65f), 1.0f);
	HUD->DrawLine(BarLeft, BarTop + HPBarHeight, BarLeft + BarWidth, BarTop + HPBarHeight, FLinearColor(0.85f, 0.68f, 0.28f, 0.65f), 1.0f);
	HUD->DrawText(FString::Printf(TEXT("生命值: %d / %d"), FMath::RoundToInt(HP), FMath::RoundToInt(MaxHP)), FLinearColor::White, BarLeft + 8.0f, BarTop + 1.0f, nullptr, 0.88f);

	// AP Bar Frame & Fill
	const float APTop = BarTop + HPBarHeight + 4.0f;
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, APTop, BarWidth, StatBarHeight);
	float APPercent = FMath::Clamp(AP / FMath::Max(1.0f, MaxAP), 0.0f, 1.0f);
	HUD->DrawRect(FLinearColor(0.18f, 0.72f, 0.36f, 0.92f), BarLeft, APTop, BarWidth * APPercent, StatBarHeight);
	HUD->DrawText(FString::Printf(TEXT("行动点: %d / %d"), FMath::RoundToInt(AP), FMath::RoundToInt(MaxAP)), FLinearColor::White, BarLeft + 8.0f, APTop + 0.0f, nullptr, 0.84f);

	// Souls Stamina Bar (精力槽)
	float CurrentStamina = 100.0f, MaxStam = 100.0f;
	float CurrentPoise = 100.0f, MaxPoiseVal = 100.0f;
	ECWCombatActionState CombatState = ECWCombatActionState::Idle;
	if (PlayerChar->CombatComponent)
	{
		CurrentStamina = PlayerChar->CombatComponent->CurrentStamina;
		MaxStam = PlayerChar->CombatComponent->MaxStamina;
		CurrentPoise = PlayerChar->CombatComponent->CurrentPoise;
		MaxPoiseVal = PlayerChar->CombatComponent->MaxPoise;
		CombatState = PlayerChar->CombatComponent->CurrentCombatState;
	}

	const float StamTop = APTop + StatBarHeight + 4.0f;
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, StamTop, BarWidth, StatBarHeight);
	float StamPct = FMath::Clamp(CurrentStamina / FMath::Max(1.0f, MaxStam), 0.0f, 1.0f);
	HUD->DrawRect(FLinearColor(0.16f, 0.68f, 0.28f, 0.94f), BarLeft, StamTop, BarWidth * StamPct, StatBarHeight);
	HUD->DrawText(FString::Printf(TEXT("精力值: %d / %d"), FMath::RoundToInt(CurrentStamina), FMath::RoundToInt(MaxStam)), FLinearColor::White, BarLeft + 8.0f, StamTop + 0.0f, nullptr, 0.84f);

	// Souls Poise Bar (架势条/韧性)
	const float PoiseTop = StamTop + StatBarHeight + 4.0f;
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, PoiseTop, BarWidth, StatBarHeight);
	float PoisePct = FMath::Clamp(CurrentPoise / FMath::Max(1.0f, MaxPoiseVal), 0.0f, 1.0f);
	FLinearColor PoiseFill = (CurrentPoise <= 25.0f) ? FLinearColor(0.95f, 0.25f, 0.2f, 0.95f) : FLinearColor(0.88f, 0.68f, 0.22f, 0.92f);
	HUD->DrawRect(PoiseFill, BarLeft, PoiseTop, BarWidth * PoisePct, StatBarHeight);
	HUD->DrawText(FString::Printf(TEXT("架势韧性: %d / %d"), FMath::RoundToInt(CurrentPoise), FMath::RoundToInt(MaxPoiseVal)), FLinearColor::White, BarLeft + 8.0f, PoiseTop + 0.0f, nullptr, 0.84f);

	// Combat State Badge
	FString StateBadge = TEXT("【常态 空闲】");
	FLinearColor StateCol(0.5f, 0.85f, 0.5f);
	switch (CombatState)
	{
	case ECWCombatActionState::Windup:
		StateBadge = TEXT("【攻击 抬手蓄力】");
		StateCol = FLinearColor(1.0f, 0.75f, 0.2f);
		break;
	case ECWCombatActionState::ActiveDamage:
		StateBadge = TEXT("【劈砍 判定激活中】");
		StateCol = FLinearColor(1.0f, 0.25f, 0.25f);
		break;
	case ECWCombatActionState::Recovery:
		StateBadge = TEXT("【后摇 恢复中】");
		StateCol = FLinearColor(0.7f, 0.7f, 0.4f);
		break;
	case ECWCombatActionState::Blocking:
		StateBadge = TEXT("【举盾 防御姿态 (免伤85%)】");
		StateCol = FLinearColor(0.2f, 0.65f, 1.0f);
		break;
	case ECWCombatActionState::Parrying:
		StateBadge = TEXT("【完美弹反 招架帧生效中！】");
		StateCol = FLinearColor(1.0f, 0.85f, 0.1f);
		break;
	case ECWCombatActionState::Dodge:
		StateBadge = TEXT("【翻滚闪避 无敌帧生效中！】");
		StateCol = FLinearColor(0.3f, 1.0f, 0.9f);
		break;
	case ECWCombatActionState::Staggered:
		StateBadge = TEXT("【受创 轻度硬直】");
		StateCol = FLinearColor(0.95f, 0.45f, 0.45f);
		break;
	case ECWCombatActionState::PoiseBroken:
		StateBadge = TEXT("【架势崩溃 破防虚弱大硬直！】");
		StateCol = FLinearColor(1.0f, 0.15f, 0.15f);
		break;
	case ECWCombatActionState::Deflected:
		StateBadge = TEXT("【弹刀 被弹反反冲僵直！】");
		StateCol = FLinearColor(1.0f, 0.5f, 0.15f);
		break;
	default:
		break;
	}
	HUD->DrawText(StateBadge, StateCol, BarLeft + BarWidth + 12.0f, StamTop - 4.0f, nullptr, 0.80f);

	// 2. Focused or Combat NPC Health Bar (Top Center, below Compass)
	ACWNPCCharacter* TargetNPC = HUD->CurrentDialogueNPC;
	if (!TargetNPC && PlayerChar->InteractionComponent)
	{
		TargetNPC = PlayerChar->InteractionComponent->FocusedNPC;
	}
	if (TargetNPC && TargetNPC->SpecialStats)
	{
		const float NPCHP = TargetNPC->SpecialStats->CurrentHealth;
		const float NPCMaxHP = TargetNPC->SpecialStats->GetMaxHealth();
		const float CenterX = ScreenWidth * 0.5f;
		const float EnemyBarWidth = 280.0f;
		const float EnemyBarHeight = 14.0f;
		const float EnemyBarLeft = CenterX - (EnemyBarWidth * 0.5f);
		const float EnemyBarTop = HUD->CompassTopOffset + HUD->CompassHeight + 14.0f;

		HUD->DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyBarTop, EnemyBarWidth, EnemyBarHeight);
		float NPCPct = FMath::Clamp(NPCHP / FMath::Max(1.0f, NPCMaxHP), 0.0f, 1.0f);
		FLinearColor NPCHitCol = TargetNPC->IsDead() ? FLinearColor(0.35f, 0.35f, 0.35f, 0.9f) : FLinearColor(0.9f, 0.25f, 0.2f, 0.9f);
		HUD->DrawRect(NPCHitCol, EnemyBarLeft, EnemyBarTop, EnemyBarWidth * NPCPct, EnemyBarHeight);
		HUD->DrawLine(EnemyBarLeft, EnemyBarTop, EnemyBarLeft + EnemyBarWidth, EnemyBarTop, FLinearColor(0.8f, 0.4f, 0.4f, 0.6f), 1.0f);

		FString NameStr = TargetNPC->DisplayName.IsEmpty() ? TargetNPC->NPCID.ToString() : TargetNPC->DisplayName.ToString();
		FString NPCText = FString::Printf(TEXT("%s [%d/%d]"), *NameStr, FMath::RoundToInt(NPCHP), FMath::RoundToInt(NPCMaxHP));
		HUD->DrawText(NPCText, FLinearColor(1.0f, 0.95f, 0.85f, 1.0f), EnemyBarLeft + 10.0f, EnemyBarTop + 1.0f, nullptr, 0.75f);

		// Enemy Poise Bar (架势韧性条)
		if (TargetNPC->CombatComponent)
		{
			const float EnemyPoiseTop = EnemyBarTop + EnemyBarHeight + 2.0f;
			const float EnemyPoiseH = 5.0f;
			HUD->DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth, EnemyPoiseH);
			float NPCEnPoise = TargetNPC->CombatComponent->CurrentPoise;
			float NPCMaxPoise = TargetNPC->CombatComponent->MaxPoise;
			float EnPoisePct = FMath::Clamp(NPCEnPoise / FMath::Max(1.0f, NPCMaxPoise), 0.0f, 1.0f);
			HUD->DrawRect(FLinearColor(1.0f, 0.75f, 0.2f, 0.9f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth * EnPoisePct, EnemyPoiseH);
		}
	}

	// 2.5 Souls Lock-On Diamond Reticle in World Space
	if (PlayerChar->TargetingComponent && PlayerChar->TargetingComponent->IsLockedOn())
	{
		if (AActor* LockedActor = PlayerChar->TargetingComponent->GetLockedTarget())
		{
			FVector TargetAimLoc = LockedActor->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			FVector2D ScreenPos;
			if (PC && PC->ProjectWorldLocationToScreen(TargetAimLoc, ScreenPos))
			{
				const float LockSize = 12.0f;
				const FLinearColor LockGold(1.0f, 0.85f, 0.2f, 0.95f);
				HUD->DrawLine(ScreenPos.X - LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - LockSize, LockGold, 2.0f);
				HUD->DrawLine(ScreenPos.X, ScreenPos.Y - LockSize, ScreenPos.X + LockSize, ScreenPos.Y, LockGold, 2.0f);
				HUD->DrawLine(ScreenPos.X + LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + LockSize, LockGold, 2.0f);
				HUD->DrawLine(ScreenPos.X, ScreenPos.Y + LockSize, ScreenPos.X - LockSize, ScreenPos.Y, LockGold, 2.0f);
				HUD->DrawText(TEXT("◆ 锁定"), LockGold, ScreenPos.X - 18.0f, ScreenPos.Y - LockSize - 15.0f, nullptr, 0.72f);
			}
		}
	}

	// 3. Floating Damage Numbers
	for (int32 i = HUD->ActiveFloatingDamages.Num() - 1; i >= 0; --i)
	{
		FCWFloatingDamage& Dmg = HUD->ActiveFloatingDamages[i];
		Dmg.RemainingLife -= DeltaTime;
		if (Dmg.RemainingLife <= 0.0f)
		{
			HUD->ActiveFloatingDamages.RemoveAt(i);
			continue;
		}

		FVector2D ScreenLoc;
		float Elapsed = 0.9f - Dmg.RemainingLife;
		FVector WorldLoc = Dmg.WorldLocation + FVector(0.f, 0.f, Elapsed * 45.0f);
		if (PC->ProjectWorldLocationToScreen(WorldLoc, ScreenLoc))
		{
			float FadeAlpha = FMath::Clamp(Dmg.RemainingLife / 0.4f, 0.0f, 1.0f);
			FLinearColor DmgColor = Dmg.bCritical ? FLinearColor(1.0f, 0.85f, 0.1f, FadeAlpha) : FLinearColor(1.0f, 0.25f, 0.25f, FadeAlpha);
			FString DmgStr = Dmg.bCritical ? FString::Printf(TEXT("-%d 暴击!"), FMath::RoundToInt(Dmg.Damage)) : FString::Printf(TEXT("-%d"), FMath::RoundToInt(Dmg.Damage));
			HUD->DrawText(DmgStr, DmgColor, ScreenLoc.X - 20.0f, ScreenLoc.Y, nullptr, Dmg.bCritical ? 1.15f : 1.0f);
		}
	}
}


void UCWHUDCompassRenderer::ShowNotification(ACWHUD* HUD, const FString& Message, FLinearColor Color, float Duration)
{
	if (!HUD) { return; }

	FCWHUDNotification Notif;
	Notif.Message = Message;
	Notif.Color = Color;
	Notif.RemainingTime = Duration;
	Notif.TotalDuration = Duration;

	if (HUD->ActiveNotifications.Num() >= 4)
	{
		HUD->ActiveNotifications.RemoveAt(0);
	}
	HUD->ActiveNotifications.Add(Notif);
}


void UCWHUDCompassRenderer::DrawNotifications(ACWHUD* HUD, float CenterX, float TopY)
{
	if (!HUD) { return; }

	if (HUD->ActiveNotifications.Num() == 0 || !HUD->Canvas)
	{
		return;
	}

	const float DeltaSeconds = HUD->GetWorld() ? HUD->GetWorld()->GetDeltaSeconds() : 0.016f;
	float CurrentY = TopY;

	for (int32 i = HUD->ActiveNotifications.Num() - 1; i >= 0; --i)
	{
		FCWHUDNotification& Notif = HUD->ActiveNotifications[i];
		Notif.RemainingTime -= DeltaSeconds;

		if (Notif.RemainingTime <= 0.0f)
		{
			HUD->ActiveNotifications.RemoveAt(i);
			continue;
		}

		float Alpha = FMath::Clamp(Notif.RemainingTime / 0.4f, 0.0f, 1.0f);
		float Width = 460.0f;
		float Height = 32.0f;
		float BoxX = CenterX - (Width * 0.5f);

		// Background box (Unified Obsidian)
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f * Alpha), BoxX, CurrentY, Width, Height);

		// Accent left bar
		FLinearColor BarColor = Notif.Color;
		BarColor.A = Alpha;
		HUD->DrawRect(BarColor, BoxX, CurrentY, 5.0f, Height);

		// Notification Text
		FLinearColor TextColor = FLinearColor(0.95f, 0.96f, 0.98f, Alpha);
		HUD->DrawText(Notif.Message, TextColor, BoxX + 14.0f, CurrentY + 6.0f, nullptr, 0.94f);

		CurrentY += Height + 6.0f;
	}
}


void UCWHUDCompassRenderer::DrawStealthReticle(ACWHUD* HUD, float CenterX, float CenterY)
{
	if (!HUD) { return; }

	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->IsInStealthMode()) return;

	const ECWStealthState StealthState = PlayerChar->GetStealthState();

	FString ReticleLabel = TEXT("[ · ] 完全隐蔽 (HIDDEN)");
	FLinearColor ReticleCol = FLinearColor(0.25f, 1.0f, 0.55f, 0.95f);

	switch (StealthState)
	{
	case ECWStealthState::Hidden:
		ReticleLabel = TEXT("[ · ] 完全隐蔽 (HIDDEN)");
		ReticleCol = FLinearColor(0.25f, 1.0f, 0.55f, 0.95f);
		break;
	case ECWStealthState::Caution:
		ReticleLabel = TEXT("[ (·) ] 警觉察知 (CAUTION)");
		ReticleCol = FLinearColor(1.0f, 0.85f, 0.25f, 0.95f);
		break;
	case ECWStealthState::Detected:
		ReticleLabel = TEXT("[ <·> ] 暴露曝光 (DETECTED)");
		ReticleCol = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
		break;
	}

	const float BadgeW = 180.0f;
	const float BadgeH = 22.0f;
	const float BadgeX = CenterX - (BadgeW * 0.5f);
	const float BadgeY = CenterY - 48.0f;

	// Dark semi-transparent pill badge
	HUD->DrawRect(FLinearColor(0.02f, 0.035f, 0.06f, 0.82f), BadgeX, BadgeY, BadgeW, BadgeH);
	HUD->DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, ReticleCol, 1.2f);

	HUD->DrawText(ReticleLabel, ReticleCol, BadgeX + 16.0f, BadgeY + 4.0f, nullptr, 0.78f);
}
