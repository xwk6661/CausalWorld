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
#include "Core/HUD/CWHUDQuestLogOverlay.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWSpatialRegistrySubsystem.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

#include "Core/HUD/CWHUDCompassRenderer.h"

#include "UI/CWUIKitMap.h"

void UCWHUDCompassRenderer::DrawCompassBar(ACWHUD* HUD, float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	if (!HUD) { return; }

	const float BarLeft = CenterX - (HUD->CompassWidth * 0.5f);
	const float BarRight = CenterX + (HUD->CompassWidth * 0.5f);

	// 1-3. 罗盘底槽与中心指针：2D-14 接入，缺图时回退纯程序绘制
	const bool bTrackTex = HUD->DrawUIKitBrush(TEXT("UI_Compass_Track"), BarLeft, TopY, HUD->CompassWidth, HUD->CompassHeight);
	if (!bTrackTex)
	{
		HUD->DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.88f), BarLeft, TopY, HUD->CompassWidth, HUD->CompassHeight);
		HUD->DrawLine(BarLeft, TopY, BarRight, TopY, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);
		HUD->DrawLine(BarLeft, TopY + HUD->CompassHeight, BarRight, TopY + HUD->CompassHeight, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);
	}

	const float PointerW = 22.0f;
	const float PointerH = 14.0f;
	if (!HUD->DrawUIKitIcon(TEXT("UI_Compass_Pointer"), CenterX - PointerW * 0.5f,
			TopY + HUD->CompassHeight - 4.0f, PointerW, PointerH))
	{
		HUD->DrawLine(CenterX, TopY + HUD->CompassHeight, CenterX, TopY + HUD->CompassHeight + 7.0f, FLinearColor(1.0f, 0.85f, 0.25f, 1.0f), 2.0f);
	}

	// 4. Eight cardinal & intercardinal ticks
	// [R4] 方位词改为内容包 MetadataStrings 驱动（HUD.Compass.Dir.*），
	//      渲染器按「注册表 + 包 ID」缓存一次，避免每帧查表；北向高亮改由索引判定而非文案比较。
	struct FHeadingDef
	{
		FString Label;
		float Angle = 0.0f;
		bool bMajor = false;
		bool bIsNorth = false;
	};

	static const TCHAR* HeadingKeys[] = {
		TEXT("HUD.Compass.Dir.N"),  TEXT("HUD.Compass.Dir.NE"), TEXT("HUD.Compass.Dir.E"),  TEXT("HUD.Compass.Dir.SE"),
		TEXT("HUD.Compass.Dir.S"),  TEXT("HUD.Compass.Dir.SW"), TEXT("HUD.Compass.Dir.W"),  TEXT("HUD.Compass.Dir.NW")
	};
	static const TCHAR* HeadingFallbacks[] = {
		TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW")
	};
	static const float HeadingAngles[] = { 0.0f, 45.0f, 90.0f, 135.0f, 180.0f, -135.0f, -90.0f, -45.0f };
	static const bool HeadingMajor[] = { true, false, true, false, true, false, true, false };

	const UCWContentRegistrySubsystem* HeadingRegistry = UCWContentRegistrySubsystem::Get(HUD);
	static TWeakObjectPtr<const UCWContentRegistrySubsystem> CachedHeadingRegistry;
	static FName CachedHeadingPackID = NAME_None;
	static TArray<FHeadingDef> CachedHeadings;

	const FName CurrentPackID = HeadingRegistry ? HeadingRegistry->GetActivePackID() : NAME_None;
	if (CachedHeadings.Num() != 8 ||
		CachedHeadingRegistry.Get() != HeadingRegistry ||
		CachedHeadingPackID != CurrentPackID)
	{
		CachedHeadings.Reset(8);
		for (int32 Idx = 0; Idx < 8; ++Idx)
		{
			FHeadingDef Def;
			Def.Label = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(HeadingKeys[Idx]), HeadingFallbacks[Idx]);
			Def.Angle = HeadingAngles[Idx];
			Def.bMajor = HeadingMajor[Idx];
			Def.bIsNorth = (Idx == 0);
			CachedHeadings.Add(MoveTemp(Def));
		}
		CachedHeadingRegistry = HeadingRegistry;
		CachedHeadingPackID = CurrentPackID;
	}

	for (const FHeadingDef& H : CachedHeadings)
	{
		float ScreenX = 0.0f;
		if (HUD->CalculateCompassPosition(CenterX, HUD->CompassWidth, HUD->CompassHalfFOV, CameraYaw, H.Angle, ScreenX))
		{
			const float TickHeight = H.bMajor ? 8.0f : 4.0f;
			const bool bIsNorth = H.bIsNorth;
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
		// POI 标记：优先绘制 2D-01 地标图标（按 POIID 1:1 映射），缺图回退 ◆ 字符
		const float POIMarkSize = 17.0f;
		if (!HUD->DrawUIKitIcon(CWUIKitMap::POIIcon(Item.Name), Item.ScreenX - POIMarkSize * 0.5f,
				TopY + (HUD->CompassHeight - POIMarkSize) * 0.5f, POIMarkSize, POIMarkSize, Item.Color))
		{
			HUD->DrawText(TEXT("◆"), Item.Color, Item.ScreenX - 4.0f, TopY + (HUD->CompassHeight * 0.5f) - 6.0f, nullptr, 0.9f);
		}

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

	// 2D-14 极简准星贴图（24×24）；缺图回退四短棒线绘
	if (HUD->DrawUIKitIconSize(TEXT("UI_Crosshair_Reticle"), CenterX - 12.0f, CenterY - 12.0f, 24.0f, ReticleCol))
	{
		return;
	}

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
			// 2D-14 菱形锚点：整体按 DiaSize 缩放；缺图回退四段线绘
			if (!HUD->DrawUIKitIcon(TEXT("UI_Prompt_DiamondAnchor"), AnchorX - DiaSize * 1.5f,
					AnchorY - DiaSize * 1.5f, DiaSize * 3.0f, DiaSize * 3.0f, BorderCol))
			{
				HUD->DrawLine(AnchorX, AnchorY - DiaSize, AnchorX + DiaSize, AnchorY, BorderCol, 1.8f);
				HUD->DrawLine(AnchorX + DiaSize, AnchorY, AnchorX, AnchorY + DiaSize, BorderCol, 1.8f);
				HUD->DrawLine(AnchorX, AnchorY + DiaSize, AnchorX - DiaSize, AnchorY, BorderCol, 1.8f);
				HUD->DrawLine(AnchorX - DiaSize, AnchorY, AnchorX, AnchorY - DiaSize, BorderCol, 1.8f);
			}
		}

		const float BoxX = AnchorX - (BadgeW * 0.5f);
		const float BoxY = AnchorY - BadgeH - DiaSize - 8.0f;
		// 2D-14 交互浮窗底板（9-slice）；缺图回退纯色矩形 + 底线
		if (!HUD->DrawUIKitBrush(TEXT("UI_Prompt_FloatingBar"), BoxX, BoxY, BadgeW, BadgeH))
		{
			HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BoxX, BoxY, BadgeW, BadgeH);
			HUD->DrawLine(BoxX, BoxY + BadgeH, BoxX + BadgeW, BoxY + BadgeH, BorderCol, 1.4f);
		}
		// 交互键帽：把提示里的 "[E]" 前缀换成键帽贴图（保留文本，避免语义丢失）
		float PromptTextX = BoxX + 14.0f;
		const float KeycapSize = BadgeH - 8.0f;
		if (HUD->DrawUIKitIconSize(TEXT("UI_Key_E"), BoxX + 8.0f, BoxY + 4.0f, KeycapSize))
		{
			PromptTextX = BoxX + 12.0f + KeycapSize;
		}
		HUD->DrawText(Prompt, TextCol, PromptTextX, BoxY + 5.0f, nullptr, 0.98f);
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
				// [P1-4] 每帧热路径：改走空间网格邻域查询（视野上限 850cm，取 1200cm 保守包围盒）
				if (UWorld* W = HUD->GetWorld())
				{
					if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(W))
					{
						TArray<ACWNPCCharacter*> Watchers;
						Spatial->QueryNPCsInRadius(Pawn ? Pawn->GetActorLocation() : NPC->GetActorLocation(),
							1200.0f, Watchers, /*bAliveOnly*/ true);
						for (ACWNPCCharacter* Other : Watchers)
						{
							if (Other && Other != NPC && Other->CanSeeActor(Pawn))
							{
								bWitnessedByOther = true;
								break;
							}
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
			// [P1-4] 每帧热路径：改走空间网格邻域查询
			if (UWorld* W = HUD->GetWorld())
			{
				if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(W))
				{
					TArray<ACWNPCCharacter*> Watchers;
					Spatial->QueryNPCsInRadius(Pawn ? Pawn->GetActorLocation() : Interactable->GetActorLocation(),
						1200.0f, Watchers, /*bAliveOnly*/ true);
					for (ACWNPCCharacter* Watcher : Watchers)
					{
						if (Watcher && Watcher->CanSeeActor(Pawn))
						{
							bWitnessed = true;
							break;
						}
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
	const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(World);
	const bool bHasContentPack = Registry && Registry->HasLoadedContentPack();
	const bool bIsArena = MapName.Contains(TEXT("CombatArena"));
	const bool bIsMinimal = MapName.Contains(TEXT("MinimalSandbox"));

	const float CardW = bHasContentPack ? 364.0f : 356.0f;
	const float CardH = bHasContentPack ? 168.0f : 148.0f;
	const float CardX = ScreenWidth - CardW - 24.0f;
	const float CardY = 64.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.90f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), CardX, CardY, CardW, CardH);
	HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, GoldBorder, 1.5f);
	HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, GoldBorder, 1.5f);

	float CurrentY = CardY + 12.0f;

	if (bHasContentPack && !bIsMinimal)
	{
		FString HeaderTitle = Registry->GetActiveSceneName();
		if (const UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr)
		{
			if (Clock->IsCrisisActive() || Clock->IsCrisisExpired())
			{
				const int32 RemSec = FMath::CeilToInt(Clock->GetCrisisRemainingSeconds());
				const int32 Mins = RemSec / 60;
				const int32 Secs = RemSec % 60;
				HeaderTitle = Clock->IsCrisisExpired()
					? FString::Printf(TEXT("%s · 倒计时截止 (00:00)"), *Registry->GetActiveSceneName())
					: FString::Printf(TEXT("%s · 危机倒计时 %02d:%02d"), *Registry->GetActiveSceneName(), Mins, Secs);
			}
		}
		HUD->DrawText(HeaderTitle, GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.02f);
		CurrentY += 24.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 8.0f;

		FString GoalLine = TEXT("当前局势：摸清各方线索并寻找突破手段");
		FString StepLine = TEXT("记事：与在场人物交涉或勘验现场遗物");
		FString ClueLine = TEXT("行囊：整理关键物证与凭据");
		FLinearColor StepColor(0.95f, 0.96f, 0.98f, 1.0f);
		FLinearColor ClueColor(0.68f, 0.74f, 0.82f);

		if (GM && GM->WorldState)
		{
			const FName PlayerInv(TEXT("Player_Inventory"));
			const int32 PlayerCoins = GM->WorldState->GetItemCount(PlayerInv, FName(TEXT("Item_PlayerCoins")));
			const FString ExitFactStr = Registry->GetMetadataString(FName(TEXT("ExitMilestoneFactID")));
			const bool bEscaped = !ExitFactStr.IsEmpty() && GM->WorldState->HasGlobalFact(FName(*ExitFactStr));
			if (bEscaped)
			{
				GoalLine = TEXT("★ 已突破封锁！达成核心撤离里程碑");
				StepLine = TEXT("可继续自由探索，或按 [Esc] 重新开始");
				StepColor = FLinearColor(0.42f, 0.96f, 0.58f, 1.0f);
			}
			else if (UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(HUD->GetWorld()))
			{
				UCWHUDQuestLogOverlay::DrawQuestSummaryStrip(HUD, CardX, CurrentY, CardW, QuestWeb, GM->WorldState);
				GoalLine.Empty();
				StepLine.Empty();
			}
			ClueLine = FString::Printf(TEXT("行囊：持有 %d 枚银币 · 已记全局事实 %d 条"), PlayerCoins, GM->WorldState->GetGlobalFacts().Num());
		}

		if (!GoalLine.IsEmpty())
		{
			HUD->DrawText(GoalLine, GoldTitle, CardX + 14.0f, CurrentY, nullptr, 0.85f);
			CurrentY += 22.0f;
		}
		if (!StepLine.IsEmpty())
		{
			HUD->DrawText(StepLine, StepColor, CardX + 14.0f, CurrentY, nullptr, 0.85f);
			CurrentY += 22.0f;
		}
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
		// [P0-2] 城镇卡文案来自内容包（TownSandbox.json / 对应场景包），不再硬编码
		static const FName KeyTownTitle(TEXT("HUD.Compass.TownTitle"));
		static const FName KeyCurfew(TEXT("HUD.Compass.Curfew"));
		const FString TownTitleStr = UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, KeyTownTitle, TEXT("Town Watch"));
		const FString CurfewStr = UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, KeyCurfew, TEXT("Movement restricted."));

		HUD->DrawText(TownTitleStr, GoldTitle, CardX + 14.0f, CurrentY, nullptr, 1.08f);
		CurrentY += 26.0f;
		HUD->DrawLine(CardX + 14.0f, CurrentY, CardX + CardW - 14.0f, CurrentY, FLinearColor(0.85f, 0.68f, 0.28f, 0.35f), 1.0f);
		CurrentY += 10.0f;

		HUD->DrawText(CurfewStr, FLinearColor(0.92f, 0.94f, 0.97f, 1.0f), CardX + 14.0f, CurrentY, nullptr, 0.92f);
		CurrentY += 22.0f;

		FString HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, FName(TEXT("HUD.Compass.NoPermit")), TEXT("Papers: no passage writ held"));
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
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldPermit")), TEXT("Papers: magistrate writ"));
					HeldColor = FLinearColor(0.42f, 0.92f, 0.58f);
				}
				else if (bHasCandle)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldCandle")), TEXT("Papers: lordship candlestick"));
					HeldColor = GoldTitle;
				}
				else if (bHasDagger)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldDagger")), TEXT("Kit: bronze dagger"));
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

	// HP / AP 条：2D-14 底槽 + 填充条 + 2D-06 生存图标；任一缺图回退纯色矩形
	float HPPercent = FMath::Clamp(HP / FMath::Max(1.0f, MaxHP), 0.0f, 1.0f);
	if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), BarLeft, BarTop, BarWidth, HPBarHeight,
			HPPercent, FLinearColor(0.82f, 0.16f, 0.16f, 0.92f)))
	{
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, BarTop, BarWidth, HPBarHeight);
		HUD->DrawRect(FLinearColor(0.82f, 0.16f, 0.16f, 0.92f), BarLeft, BarTop, BarWidth * HPPercent, HPBarHeight);
		HUD->DrawLine(BarLeft, BarTop, BarLeft + BarWidth, BarTop, FLinearColor(0.85f, 0.68f, 0.28f, 0.65f), 1.0f);
		HUD->DrawLine(BarLeft, BarTop + HPBarHeight, BarLeft + BarWidth, BarTop + HPBarHeight, FLinearColor(0.85f, 0.68f, 0.28f, 0.65f), 1.0f);
	}
	HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(TEXT("HP")), BarLeft - 24.0f, BarTop + 1.0f, HPBarHeight);
	HUD->DrawText(FString::Printf(TEXT("生命值: %d / %d"), FMath::RoundToInt(HP), FMath::RoundToInt(MaxHP)), FLinearColor::White, BarLeft + 8.0f, BarTop + 1.0f, nullptr, 0.88f);

	// AP Bar Frame & Fill
	const float APTop = BarTop + HPBarHeight + 4.0f;
	float APPercent = FMath::Clamp(AP / FMath::Max(1.0f, MaxAP), 0.0f, 1.0f);
	if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), BarLeft, APTop, BarWidth, StatBarHeight,
			APPercent, FLinearColor(0.18f, 0.72f, 0.36f, 0.92f)))
	{
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, APTop, BarWidth, StatBarHeight);
		HUD->DrawRect(FLinearColor(0.18f, 0.72f, 0.36f, 0.92f), BarLeft, APTop, BarWidth * APPercent, StatBarHeight);
	}
	HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(TEXT("AP")), BarLeft - 24.0f, APTop, StatBarHeight);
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
	float StamPct = FMath::Clamp(CurrentStamina / FMath::Max(1.0f, MaxStam), 0.0f, 1.0f);
	if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), BarLeft, StamTop, BarWidth, StatBarHeight,
			StamPct, FLinearColor(0.16f, 0.68f, 0.28f, 0.94f)))
	{
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, StamTop, BarWidth, StatBarHeight);
		HUD->DrawRect(FLinearColor(0.16f, 0.68f, 0.28f, 0.94f), BarLeft, StamTop, BarWidth * StamPct, StatBarHeight);
	}
	HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(TEXT("Stamina")), BarLeft - 24.0f, StamTop, StatBarHeight);
	HUD->DrawText(FString::Printf(TEXT("精力值: %d / %d"), FMath::RoundToInt(CurrentStamina), FMath::RoundToInt(MaxStam)), FLinearColor::White, BarLeft + 8.0f, StamTop + 0.0f, nullptr, 0.84f);

	// Souls Poise Bar (架势条/韧性)
	const float PoiseTop = StamTop + StatBarHeight + 4.0f;
	float PoisePct = FMath::Clamp(CurrentPoise / FMath::Max(1.0f, MaxPoiseVal), 0.0f, 1.0f);
	FLinearColor PoiseFill = (CurrentPoise <= 25.0f) ? FLinearColor(0.95f, 0.25f, 0.2f, 0.95f) : FLinearColor(0.88f, 0.68f, 0.22f, 0.92f);
	if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), BarLeft, PoiseTop, BarWidth, StatBarHeight,
			PoisePct, PoiseFill))
	{
		HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f), BarLeft, PoiseTop, BarWidth, StatBarHeight);
		HUD->DrawRect(PoiseFill, BarLeft, PoiseTop, BarWidth * PoisePct, StatBarHeight);
	}
	HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(TEXT("Poise")), BarLeft - 24.0f, PoiseTop, StatBarHeight);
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

		float NPCPct = FMath::Clamp(NPCHP / FMath::Max(1.0f, NPCMaxHP), 0.0f, 1.0f);
		FLinearColor NPCHitCol = TargetNPC->IsDead() ? FLinearColor(0.35f, 0.35f, 0.35f, 0.9f) : FLinearColor(0.9f, 0.25f, 0.2f, 0.9f);
		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), EnemyBarLeft, EnemyBarTop,
				EnemyBarWidth, EnemyBarHeight, NPCPct, NPCHitCol))
		{
			HUD->DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyBarTop, EnemyBarWidth, EnemyBarHeight);
			HUD->DrawRect(NPCHitCol, EnemyBarLeft, EnemyBarTop, EnemyBarWidth * NPCPct, EnemyBarHeight);
			HUD->DrawLine(EnemyBarLeft, EnemyBarTop, EnemyBarLeft + EnemyBarWidth, EnemyBarTop, FLinearColor(0.8f, 0.4f, 0.4f, 0.6f), 1.0f);
		}

		FString NameStr = TargetNPC->DisplayName.IsEmpty() ? TargetNPC->NPCID.ToString() : TargetNPC->DisplayName.ToString();
		FString NPCText = FString::Printf(TEXT("%s [%d/%d]"), *NameStr, FMath::RoundToInt(NPCHP), FMath::RoundToInt(NPCMaxHP));
		HUD->DrawText(NPCText, FLinearColor(1.0f, 0.95f, 0.85f, 1.0f), EnemyBarLeft + 10.0f, EnemyBarTop + 1.0f, nullptr, 0.75f);

		// Enemy Poise Bar (架势韧性条)
		if (TargetNPC->CombatComponent)
		{
			const float EnemyPoiseTop = EnemyBarTop + EnemyBarHeight + 2.0f;
			const float EnemyPoiseH = 7.0f;
			float NPCEnPoise = TargetNPC->CombatComponent->CurrentPoise;
			float NPCMaxPoise = TargetNPC->CombatComponent->MaxPoise;
			float EnPoisePct = FMath::Clamp(NPCEnPoise / FMath::Max(1.0f, NPCMaxPoise), 0.0f, 1.0f);
			if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), EnemyBarLeft, EnemyPoiseTop,
					EnemyBarWidth, EnemyPoiseH, EnPoisePct, FLinearColor(1.0f, 0.75f, 0.2f, 0.9f)))
			{
				HUD->DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth, EnemyPoiseH);
				HUD->DrawRect(FLinearColor(1.0f, 0.75f, 0.2f, 0.9f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth * EnPoisePct, EnemyPoiseH);
			}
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
				// 2D-06 锁定件；缺图回退四段线绘菱形
				if (!HUD->DrawUIKitIcon(TEXT("UI_LockOn"), ScreenPos.X - LockSize * 1.5f, ScreenPos.Y - LockSize * 1.5f,
						LockSize * 3.0f, LockSize * 3.0f, LockGold))
				{
					HUD->DrawLine(ScreenPos.X - LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - LockSize, LockGold, 2.0f);
					HUD->DrawLine(ScreenPos.X, ScreenPos.Y - LockSize, ScreenPos.X + LockSize, ScreenPos.Y, LockGold, 2.0f);
					HUD->DrawLine(ScreenPos.X + LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + LockSize, LockGold, 2.0f);
					HUD->DrawLine(ScreenPos.X, ScreenPos.Y + LockSize, ScreenPos.X - LockSize, ScreenPos.Y, LockGold, 2.0f);
				}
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

		// 2D-14 通知条底板（9-slice，按 Color 着色）；缺图回退纯色矩形 + 左竖条
		FLinearColor BarColor = Notif.Color;
		BarColor.A = Alpha;
		FLinearColor ToastTint = FLinearColor(1.0f, 1.0f, 1.0f, Alpha);
		const bool bToastTex = HUD->DrawUIKitBrush(TEXT("UI_Toast_Notification"), BoxX, CurrentY, Width, Height, ToastTint);
		float ToastIconX = BoxX + 8.0f;
		float TextOffsetX = 14.0f;
		if (bToastTex)
		{
			if (HUD->DrawUIKitIconSize(TEXT("UI_Notify"), BoxX + 8.0f, CurrentY + 6.0f, Height - 12.0f, BarColor))
			{
				TextOffsetX = 34.0f;
				ToastIconX = BoxX + 8.0f;
			}
		}
		else
		{
			HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f * Alpha), BoxX, CurrentY, Width, Height);
			HUD->DrawRect(BarColor, BoxX, CurrentY, 5.0f, Height);
		}
		(void)ToastIconX;

		// Notification Text
		FLinearColor TextColor = FLinearColor(0.95f, 0.96f, 0.98f, Alpha);
		HUD->DrawText(Notif.Message, TextColor, BoxX + TextOffsetX, CurrentY + 6.0f, nullptr, 0.94f);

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

	const float BadgeW = 200.0f;
	const float BadgeH = 24.0f;
	const float BadgeX = CenterX - (BadgeW * 0.5f);
	const float BadgeY = CenterY - 48.0f;

	// 2D-06 潜行三态徽章（绿/琥珀/红）+ 2D-14 浮窗底板；缺图回退纯色胶囊
	FName StealthIcon = FName(TEXT("UI_Stealth_Hidden"));
	if (StealthState == ECWStealthState::Caution) { StealthIcon = FName(TEXT("UI_Stealth_Caution")); }
	else if (StealthState == ECWStealthState::Detected) { StealthIcon = FName(TEXT("UI_Stealth_Detected")); }

	float TextX = BadgeX + 16.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Prompt_FloatingBar"), BadgeX, BadgeY, BadgeW, BadgeH))
	{
		HUD->DrawRect(FLinearColor(0.02f, 0.035f, 0.06f, 0.82f), BadgeX, BadgeY, BadgeW, BadgeH);
		HUD->DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, ReticleCol, 1.2f);
	}
	if (HUD->DrawUIKitIconSize(StealthIcon, BadgeX + 7.0f, BadgeY + 3.0f, BadgeH - 6.0f, ReticleCol))
	{
		TextX = BadgeX + 12.0f + (BadgeH - 6.0f);
	}

	HUD->DrawText(ReticleLabel, ReticleCol, TextX, BadgeY + 4.0f, nullptr, 0.78f);
}
