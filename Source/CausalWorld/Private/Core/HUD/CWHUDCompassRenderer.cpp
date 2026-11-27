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
#include "Engine/Canvas.h"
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

	TArray<FPOIProjection> VisiblePOIs;
	for (const FCWCompassPOI& POI : HUD->TrackedPOIs)
	{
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

	// 1. Focus on NPC
	if (InteractComp->FocusedNPC)
	{
		ACWNPCCharacter* NPC = InteractComp->FocusedNPC;
		FVector2D ScreenPos = FVector2D::ZeroVector;
		const bool bDead = NPC->IsDead();

		// Query remaining corpse loot items if dead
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
						if (const FCWItemStackContainer* Cont = GM->WorldState->Containers.Find(CorpseID))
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

		if (PC->ProjectWorldLocationToScreen(NPC->GetOverheadPromptLocation(), ScreenPos))
		{
			const float DiaSize = 8.0f;
			FLinearColor DiamondCol = FLinearColor(0.2f, 0.85f, 1.0f, 0.95f);
			if (bDead)
			{
				DiamondCol = (CorpseItemCount > 0) ? FLinearColor(1.0f, 0.82f, 0.2f, 0.95f) : FLinearColor(0.5f, 0.5f, 0.5f, 0.6f);
			}

			HUD->DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			HUD->DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, DiamondCol, 2.0f);
			HUD->DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			HUD->DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, DiamondCol, 2.0f);
		}

		FString Prompt;
		FLinearColor TextCol;
		FLinearColor BorderCol;

		if (bDead)
		{
			if (CorpseItemCount > 0)
			{
				Prompt = FString::Printf(TEXT("[E] 搜刮战利品 【%s】 (%d件物品)"), *NPC->DisplayName.ToString(), CorpseItemCount);
				TextCol = FLinearColor(1.0f, 0.88f, 0.35f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.82f, 0.2f, 0.85f);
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
				Prompt = FString::Printf(TEXT("[E] 顺手牵羊 · 窃取 【%s】 (潜行搜扒)"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(1.0f, 0.75f, 0.2f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.65f, 0.1f, 0.9f);
			}
			else
			{
				Prompt = FString::Printf(TEXT("[E] 对话 【%s】"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(0.35f, 0.95f, 1.0f, 1.0f);
				BorderCol = FLinearColor(0.2f, 0.8f, 1.0f, 0.8f);
			}
		}

		// Badge background for clean readability
		const float BadgeW = 350.0f;
		HUD->DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.88f), CenterX - (BadgeW * 0.5f), CenterY + 24.0f, BadgeW, 26.0f);
		HUD->DrawLine(CenterX - (BadgeW * 0.5f), CenterY + 50.0f, CenterX + (BadgeW * 0.5f), CenterY + 50.0f, BorderCol, 1.2f);
		HUD->DrawText(Prompt, TextCol, CenterX - (BadgeW * 0.5f) + 16.0f, CenterY + 28.0f, nullptr, 1.0f);
		return;
	}

	// 2. Focus on Item
	if (InteractComp->FocusedItem)
	{
		ACWItemActor* Item = InteractComp->FocusedItem;
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (PC->ProjectWorldLocationToScreen(Item->GetOverheadPromptLocation(), ScreenPos))
		{
			const float DiaSize = 6.0f;
			const FLinearColor DiamondCol(0.3f, 1.0f, 0.4f, 0.9f);
			HUD->DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, DiamondCol, 1.5f);
			HUD->DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, DiamondCol, 1.5f);
			HUD->DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, DiamondCol, 1.5f);
			HUD->DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, DiamondCol, 1.5f);
		}

		FString NameStr = Item->DisplayName.IsEmpty() ? Item->ItemUniqueId.ToString() : Item->DisplayName.ToString();
		FString Prompt = FString::Printf(TEXT("[E] 拾取 %s"), *NameStr);
		FLinearColor TextCol(0.3f, 1.0f, 0.4f, 1.0f);

		if (Item->bIsStolen)
		{
			Prompt += TEXT("  [!] 盗窃 (私有财产)");
			TextCol = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
		}

		HUD->DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.85f), CenterX - 120.0f, CenterY + 24.0f, 240.0f, 26.0f);
		HUD->DrawLine(CenterX - 120.0f, CenterY + 50.0f, CenterX + 120.0f, CenterY + 50.0f, TextCol, 1.0f);
		HUD->DrawText(Prompt, TextCol, CenterX - 100.0f, CenterY + 28.0f, nullptr, 1.0f);
		return;
	}

	// 3. Focus on Scene Interactable (Chest, NoticeBoard, Gate)
	if (InteractComp->FocusedInteractable)
	{
		ACWInteractableActor* Interactable = InteractComp->FocusedInteractable;
		FVector2D ScreenPos = FVector2D::ZeroVector;

		FLinearColor MainCol(0.35f, 0.95f, 1.0f, 1.0f); // Default Cyan for NoticeBoard
		if (Interactable->InteractableType == ECWInteractableType::Chest)
		{
			MainCol = FLinearColor(1.0f, 0.85f, 0.25f, 1.0f); // Amber gold for Chest
		}
		else if (Interactable->InteractableType == ECWInteractableType::Gate)
		{
			MainCol = FLinearColor(0.35f, 1.0f, 0.55f, 1.0f); // Emerald green for Gate
		}

		if (PC->ProjectWorldLocationToScreen(Interactable->GetOverheadPromptLocation(), ScreenPos))
		{
			const float DiaSize = 7.0f;
			HUD->DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, MainCol, 1.8f);
			HUD->DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, MainCol, 1.8f);
			HUD->DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, MainCol, 1.8f);
			HUD->DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, MainCol, 1.8f);
		}

		FString Prompt = Interactable->GetFormattedPromptText();
		const float BadgeW = 360.0f;
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.92f), CenterX - (BadgeW * 0.5f), CenterY + 24.0f, BadgeW, 30.0f);
		HUD->DrawLine(CenterX - (BadgeW * 0.5f), CenterY + 54.0f, CenterX + (BadgeW * 0.5f), CenterY + 54.0f, FLinearColor(0.85f, 0.68f, 0.28f, 0.9f), 1.4f);
		HUD->DrawText(Prompt, MainCol, CenterX - (BadgeW * 0.5f) + 18.0f, CenterY + 29.0f, nullptr, 1.06f);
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
	HUD->DrawText(TEXT("• [C] 潜行下蹲绕背扒窃 | [E] 拾取/交涉 | [Tab] SPECIAL行囊"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	HUD->DrawText(TEXT("• [G] 慢放模式 (0.2x/0.05x) | [B] 碰撞箱可视化 | [N] 感知图例"), FLinearColor(0.2f, 0.95f, 0.85f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
}


void UCWHUDCompassRenderer::DrawSituationWidget(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const float CardW = 356.0f;
	const float CardH = 148.0f;
	const float CardX = ScreenWidth - CardW - 24.0f;
	const float CardY = 64.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.90f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// Unified Obsidian Backdrop & Gold Accent
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), CardX, CardY, CardW, CardH);
	HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, GoldBorder, 1.5f);
	HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, GoldBorder, 1.5f);

	float CurrentY = CardY + 12.0f;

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

	if (bIsMirehaven)
	{
		HUD->DrawText(TEXT("黑盐修道院 · 雾锁驿站"), GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.08f);
		CurrentY += 26.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 10.0f;

		FString StatusLine = TEXT("修道院封锁：信使暴毙于堂前，密匣下落不明");
		FString ClueLine = TEXT("行囊筹码：暂未查明毒因与通行凭据");
		FLinearColor ClueColor(0.68f, 0.74f, 0.82f);

		if (GM && GM->WorldState)
		{
			if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated"))))
			{
				StatusLine = TEXT("沉冤洗清：已揭破内鬼，可凭证离开修道院");
			}
			else if (GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison"))))
			{
				StatusLine = TEXT("案情骤变：裁判官维尔已怀疑信使遭下毒谋害");
			}
			else if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
			{
				StatusLine = TEXT("密匣已焚：正途受阻，另寻地窖暗道或实告");
			}

			const FName PlayerInv(TEXT("Player_Inventory"));
			if (GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_RoyalPass")), 1))
			{
				ClueLine = TEXT("通关凭据：圣座裁判官通行手谕");
				ClueColor = FLinearColor(0.42f, 0.92f, 0.58f);
			}
			else if (GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_CipherBox")), 1))
			{
				ClueLine = TEXT("核心物证：王室加密铁匣 (可交易/栽赃/焚毁)");
				ClueColor = GoldTitle;
			}
			else if (GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
			{
				ClueLine = TEXT("已掌认知：信使死于致命乌头碱毒液");
				ClueColor = FLinearColor(0.45f, 0.85f, 1.0f);
			}
			else if (GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_SedativeVial")), 1))
			{
				ClueLine = TEXT("现场线索：半瓶可疑安神药水 (可找涅拉鉴毒)");
				ClueColor = FLinearColor(0.45f, 0.85f, 1.0f);
			}
		}

		HUD->DrawText(StatusLine, FLinearColor(0.92f, 0.94f, 0.97f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;
		HUD->DrawText(ClueLine, ClueColor, CardX + 14.0f, CurrentY, nullptr, 0.90f);
		CurrentY += 22.0f;
		HUD->DrawText(TEXT("[E] 筹码组合盘 / [Ctrl+E] 扒窃栽赃 / [Tab] 行囊"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.84f);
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
			if (FCWItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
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

		HUD->DrawText(TEXT("对准人物或物件按 [E] 交互  ·  [Tab] 行囊"), FLinearColor(0.75f, 0.82f, 0.90f, 0.95f), CardX + 14.0f, CurrentY, nullptr, 0.90f);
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
		float Width = 490.0f;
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
