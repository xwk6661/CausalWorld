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
#include "UI/CWUITheme.h"

void UCWHUDCompassRenderer::DrawCompassBar(ACWHUD* HUD, float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	if (!HUD) { return; }

	const float S = HUD->Canvas ? CWUITheme::ComputeUIScale(HUD->Canvas->ClipX, HUD->Canvas->ClipY) : 1.0f;
	const float BarWidth = HUD->CompassWidth * S;
	const float BarHeight = HUD->CompassHeight * S;
	const float BarLeft = CenterX - (BarWidth * 0.5f);
	const float BarRight = CenterX + (BarWidth * 0.5f);

	// 半透明细罗盘带；缺图时保持相同布局与暗色高对比回退。
	const bool bTrackTex = HUD->DrawUIKitBrush(TEXT("UI_Compass_Track"), BarLeft, TopY, BarWidth, BarHeight, CWUITheme::SpriteNormal, 14.0f * S);
	if (!bTrackTex)
	{
		HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), BarLeft, TopY, BarWidth, BarHeight);
		HUD->DrawLine(BarLeft, TopY, BarRight, TopY, CWUITheme::AntiqueBrass, 1.0f * S);
		HUD->DrawLine(BarLeft, TopY + BarHeight, BarRight, TopY + BarHeight, CWUITheme::AntiqueBrass, 1.0f * S);
	}

	const float PointerW = 22.0f * S;
	const float PointerH = 14.0f * S;
	if (!HUD->DrawUIKitIcon(TEXT("UI_Compass_Pointer"), CenterX - PointerW * 0.5f,
			TopY + BarHeight - 4.0f * S, PointerW, PointerH))
	{
		HUD->DrawLine(CenterX, TopY + BarHeight, CenterX, TopY + BarHeight + 7.0f * S, CWUITheme::GoldTitle, 1.5f * S);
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
		if (HUD->CalculateCompassPosition(CenterX, BarWidth, HUD->CompassHalfFOV, CameraYaw, H.Angle, ScreenX))
		{
			const float TickHeight = (H.bMajor ? 8.0f : 4.0f) * S;
			const bool bIsNorth = H.bIsNorth;
			const FLinearColor TickCol = bIsNorth ? CWUITheme::VitalDanger : CWUITheme::TextPrimary;

			HUD->DrawLine(ScreenX, TopY, ScreenX, TopY + TickHeight, TickCol, 1.0f * S);
			HUD->DrawTextCentered(H.Label, TickCol, ScreenX - 12.0f * S, TopY + TickHeight,
				24.0f * S, BarHeight - TickHeight, 0.75f * S, true);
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
		if (HUD->CalculateCompassPosition(CenterX, BarWidth, HUD->CompassHalfFOV, CameraYaw, POIYaw, ScreenX))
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
		const float POIMarkSize = 17.0f * S;
		if (!HUD->DrawUIKitIcon(CWUIKitMap::POIIcon(Item.Name), Item.ScreenX - POIMarkSize * 0.5f,
				TopY + (BarHeight - POIMarkSize) * 0.5f, POIMarkSize, POIMarkSize, Item.Color))
		{
			HUD->DrawShadowedText(TEXT("◆"), Item.Color, Item.ScreenX - 4.0f * S,
				TopY + (BarHeight * 0.5f) - 6.0f * S, 0.9f * S, 1.0f * S);
		}

		const float FontScale = 0.70f * S;
		float TextW = 0.0f;
		float TextH = 0.0f;
		HUD->GetTextSize(Item.Label, TextW, TextH, nullptr, FontScale);
		const float LabelLeft = Item.ScreenX - (TextW * 0.5f);

		int32 TargetRow = 0;
		if (LabelLeft < LastRow0Right + 10.0f * S)
		{
			if (LabelLeft < LastRow1Right + 10.0f * S)
			{
				continue;
			}
			TargetRow = 1;
		}

		const float LabelY = TopY + BarHeight + (TargetRow == 0 ? 13.0f : 31.0f) * S;
		const float PillX = LabelLeft - 8.0f * S;
		const float PillY = LabelY - 3.0f * S;
		const float PillW = TextW + 16.0f * S;
		const float PillH = TextH + 6.0f * S;
		HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.72f), PillX, PillY, PillW, PillH);
		HUD->DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, CWUITheme::AntiqueBrass, 1.0f * S);
		HUD->DrawShadowedText(Item.Label, Item.Color, LabelLeft, LabelY, FontScale, 1.0f * S);

		if (TargetRow == 0)
		{
			LastRow0Right = PillX + PillW;
		}
		else
		{
			LastRow1Right = PillX + PillW;
		}
	}
}


void UCWHUDCompassRenderer::DrawCrosshair(ACWHUD* HUD, float CenterX, float CenterY)
{
	if (!HUD) { return; }

	const float S = HUD->Canvas ? CWUITheme::ComputeUIScale(HUD->Canvas->ClipX, HUD->Canvas->ClipY) : 1.0f;
	const float Size = 6.0f * S;
	const float Gap = 4.0f * S;
	const float Shadow = 1.0f * S;
	const FLinearColor ReticleCol = CWUITheme::TextPrimary;
	const FLinearColor OutlineCol(0.0f, 0.0f, 0.0f, 0.65f);
	const float IconSize = 24.0f * S;

	// 先画暗轮廓再画象牙白主体，保证亮沙地与深阴影中都可辨。
	if (HUD->DrawUIKitIconSize(TEXT("UI_Crosshair_Reticle"), CenterX - IconSize * 0.5f + Shadow,
			CenterY - IconSize * 0.5f + Shadow, IconSize, OutlineCol))
	{
		HUD->DrawUIKitIconSize(TEXT("UI_Crosshair_Reticle"), CenterX - IconSize * 0.5f,
			CenterY - IconSize * 0.5f, IconSize, ReticleCol);
		return;
	}

	const float LineW = 1.5f * S;
	HUD->DrawLine(CenterX - Gap - Size, CenterY + Shadow, CenterX - Gap, CenterY + Shadow, OutlineCol, LineW + 1.0f * S);
	HUD->DrawLine(CenterX + Gap, CenterY + Shadow, CenterX + Gap + Size, CenterY + Shadow, OutlineCol, LineW + 1.0f * S);
	HUD->DrawLine(CenterX, CenterY - Gap - Size + Shadow, CenterX, CenterY - Gap + Shadow, OutlineCol, LineW + 1.0f * S);
	HUD->DrawLine(CenterX, CenterY + Gap + Shadow, CenterX, CenterY + Gap + Size + Shadow, OutlineCol, LineW + 1.0f * S);
	HUD->DrawLine(CenterX - Gap - Size, CenterY, CenterX - Gap, CenterY, ReticleCol, LineW);
	HUD->DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Size, CenterY, ReticleCol, LineW);
	HUD->DrawLine(CenterX, CenterY - Gap - Size, CenterX, CenterY - Gap, ReticleCol, LineW);
	HUD->DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Size, ReticleCol, LineW);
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
	const float S = CWUITheme::ComputeUIScale(ViewW, ViewH);

	auto DrawFloatingPromptAbove = [&](const FVector& WorldAnchor, const FString& Prompt, const FLinearColor& TextCol, const FLinearColor& BorderCol, float DiaSize)
	{
		DiaSize *= S;
		FVector2D ScreenPos(CenterX, CenterY - 60.0f * S);
		const bool bProjected = PC->ProjectWorldLocationToScreen(WorldAnchor, ScreenPos, true);

		const bool bHasKeyPrefix = Prompt.StartsWith(TEXT("[E] "));
		const bool bUseKeycap = bHasKeyPrefix && HUD->HasUIKitTexture(TEXT("UI_Key_E"));
		const FString DisplayPrompt = bUseKeycap ? Prompt.Mid(4) : Prompt;

		const float BadgeH = 28.0f * S;
		const float KeycapSize = BadgeH - 8.0f * S;
		const float FontScale = 0.96f * S;
		float PromptW = 0.0f, PromptH = 0.0f;
		HUD->GetTextSize(DisplayPrompt, PromptW, PromptH, nullptr, FontScale);
		const float PadLeft = (bUseKeycap ? (16.0f * S + KeycapSize + 6.0f * S) : 18.0f * S);
		const float BadgeW = FMath::Clamp(PromptW + PadLeft + 18.0f * S, 160.0f * S, 440.0f * S);

		float AnchorX = bProjected ? ScreenPos.X : CenterX;
		float AnchorY = bProjected ? ScreenPos.Y : (CenterY - 40.0f * S);

		AnchorX = FMath::Clamp(AnchorX, 28.0f * S + BadgeW * 0.5f, ViewW - 28.0f * S - BadgeW * 0.5f);
		AnchorY = FMath::Clamp(AnchorY, 58.0f * S + BadgeH + 14.0f * S, ViewH - 28.0f * S);

		if (bProjected)
		{
			if (!HUD->DrawUIKitIcon(TEXT("UI_Prompt_DiamondAnchor"), AnchorX - DiaSize * 1.5f,
					AnchorY - DiaSize * 1.5f, DiaSize * 3.0f, DiaSize * 3.0f, BorderCol))
			{
				HUD->DrawLine(AnchorX, AnchorY - DiaSize, AnchorX + DiaSize, AnchorY, BorderCol, 1.8f * S);
				HUD->DrawLine(AnchorX + DiaSize, AnchorY, AnchorX, AnchorY + DiaSize, BorderCol, 1.8f * S);
				HUD->DrawLine(AnchorX, AnchorY + DiaSize, AnchorX - DiaSize, AnchorY, BorderCol, 1.8f * S);
				HUD->DrawLine(AnchorX - DiaSize, AnchorY, AnchorX, AnchorY - DiaSize, BorderCol, 1.8f * S);
			}
		}

		const float BoxX = AnchorX - (BadgeW * 0.5f);
		const float BoxY = AnchorY - BadgeH - DiaSize - 8.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Prompt_FloatingBar"), BoxX, BoxY, BadgeW, BadgeH,
				CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackPanelBg, BoxX, BoxY, BadgeW, BadgeH);
			HUD->DrawLine(BoxX, BoxY + BadgeH, BoxX + BadgeW, BoxY + BadgeH, BorderCol, 1.4f * S);
		}
		if (bUseKeycap)
		{
			HUD->DrawUIKitIconSize(TEXT("UI_Key_E"), BoxX + 14.0f * S, BoxY + 4.0f * S, KeycapSize);
		}
		HUD->DrawShadowedText(DisplayPrompt, TextCol, BoxX + PadLeft,
			BoxY + (BadgeH - PromptH) * 0.5f, FontScale, 1.2f * S);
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
					const float SubW = 246.0f * S;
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
				const float SubW = 246.0f * S;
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

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);
	const float LeftX = 24.0f * S;
	const float CardW = 435.0f * S;
	const float CardH = 228.0f * S;
	const float BottomY = ScreenHeight - CardH - 24.0f * S;

	// 2D-11 侧边卡皮肤；缺图回退暗底 + 金顶线
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SideCard"), LeftX, BottomY, CardW, CardH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, LeftX, BottomY, CardW, CardH);
		HUD->DrawLine(LeftX, BottomY, LeftX + CardW, BottomY, CWUITheme::GoldBorder, 1.5f);
	}

	struct FHelpLine
	{
		const TCHAR* Text;
		FLinearColor Color;
	};

	static const FHelpLine HelpLines[] = {
		{ TEXT("◆ 类魂战斗操作指南 (Souls-Like Combat)"), CWUITheme::GoldTitle },
		{ TEXT("• [Q / 鼠标中键] 类魂锁定敌对目标 | 鼠标左右微滑切锁"), CWUITheme::VitalAmber },
		{ TEXT("• [鼠标左键] 轻攻击连招 (三段) | [X] 重攻击蓄力劈砍"), CWUITheme::VitalAP },
		{ TEXT("• [鼠标右键 按住] 举盾防御 (免伤85%) | [F] 完美招架弹反"), CWUITheme::CyanAccent },
		{ TEXT("• [V] 武器专属战技 (Weapon Art) | [Z] 切换武器库"), CWUITheme::VitalAmber },
		{ TEXT("• [空格 Space / Alt] 战术翻滚闪避 (0.35s 无敌帧)"), CWUITheme::CyanAccent },
		{ TEXT("• [W/A/S/D] 角色移动 | [CapsLock] 步行/慢跑 | [ [ / ] ] 微调移速"), CWUITheme::TextPrimary },
		{ TEXT("• [C] 潜行下蹲绕背扒窃 | [E] 拾取/交涉 | [K] 角色属性 | [I/Tab] 行囊"), CWUITheme::TextSecondary },
		{ TEXT("• [G] 慢放模式 (0.2x/0.05x) | [B] 碰撞箱可视化 | [N] 感知图例"), CWUITheme::TextSecondary }
	};

	float CurrentY = BottomY + 8.0f * S;
	for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(HelpLines); ++Idx)
	{
		const bool bHeader = (Idx == 0);
		const float LineScale = (bHeader ? 0.90f : 0.76f) * S;
		HUD->DrawShadowedText(HelpLines[Idx].Text, HelpLines[Idx].Color,
			LeftX + 12.0f * S, CurrentY, LineScale, 1.0f * S);
		CurrentY += (bHeader ? 20.0f : 17.0f) * S;
	}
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

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	struct FSituationLine
	{
		FString Text;
		FLinearColor Color = CWUITheme::TextPrimary;
		float Scale = 0.86f;
		float Advance = 20.0f;
	};

	TArray<FSituationLine> Lines;
	auto AddLine = [&Lines](const FString& Text, const FLinearColor& Color, float Scale, float Advance)
	{
		FSituationLine NewLine;
		NewLine.Text = Text;
		NewLine.Color = Color;
		NewLine.Scale = Scale;
		NewLine.Advance = Advance;
		Lines.Add(NewLine);
	};

	FString HeaderTitle;
	FString FooterHint = TEXT("[E] 交互 · [C] 潜行 · [K] 档案 · [I] 行囊");
	bool bUseQuestStrip = false;
	int32 QuestBlocks = 0;

	UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);

	if (bHasContentPack && !bIsMinimal)
	{
		HeaderTitle = Registry->GetActiveSceneName();
		if (const UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr)
		{
			if (Clock->IsCrisisActive() || Clock->IsCrisisExpired())
			{
				const int32 RemSec = FMath::CeilToInt(Clock->GetCrisisRemainingSeconds());
				HeaderTitle = Clock->IsCrisisExpired()
					? FString::Printf(TEXT("%s · 倒计时截止 (00:00)"), *Registry->GetActiveSceneName())
					: FString::Printf(TEXT("%s · 危机倒计时 %02d:%02d"), *Registry->GetActiveSceneName(), RemSec / 60, RemSec % 60);
			}
		}

		bool bEscaped = false;
		if (GM && GM->WorldState)
		{
			const FString ExitFactStr = Registry->GetMetadataString(FName(TEXT("ExitMilestoneFactID")));
			bEscaped = !ExitFactStr.IsEmpty() && GM->WorldState->HasGlobalFact(FName(*ExitFactStr));
		}

		if (bEscaped)
		{
			AddLine(TEXT("★ 已突破封锁！达成核心撤离里程碑"), CWUITheme::VitalAP, 0.88f, 21.0f);
			AddLine(TEXT("可继续自由探索，或按 [Esc] 重新开始"), CWUITheme::TextSecondary, 0.82f, 20.0f);
			FooterHint = TEXT("[Esc] 重新开始 · [K] 档案 · [I] 行囊");
		}
		else if (QuestWeb && GM && GM->WorldState)
		{
			// 任务条由 QuestLog Overlay 绘制；此处只按相同规则预估块数用于动态卡高。
			bUseQuestStrip = true;
			for (const FCWQuestRuntimeState& Q : QuestWeb->GetAllQuestsSnapshot(GM->WorldState))
			{
				if (Q.Lifecycle != ECWQuestLifecycle::Active && QuestBlocks > 0)
				{
					continue;
				}
				++QuestBlocks;
				if (QuestBlocks >= 2)
				{
					break;
				}
			}
		}
		else
		{
			AddLine(TEXT("当前局势：摸清各方线索并寻找突破手段"), CWUITheme::GoldTitle, 0.84f, 21.0f);
			AddLine(TEXT("记事：与在场人物交涉或勘验现场遗物"), CWUITheme::TextPrimary, 0.84f, 20.0f);
		}
	}
	else if (bIsArena)
	{
		HeaderTitle = TEXT("训练竞技场 · 类魂实战");
		AddLine(TEXT("纯净战斗测试场景：格挡 / 弹反 / 闪避 / 三段连招"), CWUITheme::TextPrimary, 0.84f, 21.0f);
		AddLine(TEXT("对手状态：敏捷环绕待战"), CWUITheme::CyanAccent, 0.84f, 20.0f);
		FooterHint = TEXT("[Q] 锁定对手 · [左键] 连击 · [F] 弹反");
	}
	else if (bIsMinimal)
	{
		HeaderTitle = TEXT("最小接入示例 · 数据驱动沙盒");
		AddLine(TEXT("装配来源：SceneDefs/MinimalSandbox.json"), CWUITheme::TextPrimary, 0.84f, 21.0f);

		FString GateStr = TEXT("库房门：需火漆印交涉，或取得库房钥匙");
		FLinearColor GateColor = CWUITheme::TextSecondary;
		if (GM && GM->WorldState)
		{
			const bool bGateOpened = GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_Min_Storehouse")));
			const bool bHasKey = GM->WorldState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_Min_StoreKey")), 1);
			if (bGateOpened)
			{
				GateStr = TEXT("库房门：已放行");
				GateColor = CWUITheme::VitalAP;
			}
			else if (bHasKey)
			{
				GateStr = TEXT("库房门：已取得钥匙，可直接开启");
				GateColor = CWUITheme::CyanAccent;
			}
		}
		AddLine(GateStr, GateColor, 0.84f, 20.0f);
		FooterHint = TEXT("[E] 交互 / 交涉 · [C] 潜行 · [F8] 因果遥测");
	}
	else
	{
		// [P0-2] 城镇卡文案来自内容包（TownSandbox.json / 对应场景包），不再硬编码
		static const FName KeyTownTitle(TEXT("HUD.Compass.TownTitle"));
		static const FName KeyCurfew(TEXT("HUD.Compass.Curfew"));
		HeaderTitle = UCWContentRegistrySubsystem::ResolveMetadataString(HUD, KeyTownTitle, TEXT("Town Watch"));
		AddLine(UCWContentRegistrySubsystem::ResolveMetadataString(HUD, KeyCurfew, TEXT("Movement restricted.")),
			CWUITheme::TextPrimary, 0.86f, 21.0f);

		FString HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, FName(TEXT("HUD.Compass.NoPermit")), TEXT("Papers: no passage writ held"));
		FLinearColor HeldColor = CWUITheme::TextSecondary;

		if (GM && GM->WorldState)
		{
			if (const FCWItemStackContainer* Inv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
			{
				bool bHasPermit = false;
				bool bHasCandle = false;
				bool bHasDagger = false;
				for (const FCWItemStack& St : Inv->Stacks)
				{
					if (St.ItemID == FName(TEXT("Item_PassagePermit"))) { bHasPermit = true; }
					if (St.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
					if (St.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
				}

				if (bHasPermit)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldPermit")), TEXT("Papers: magistrate writ"));
					HeldColor = CWUITheme::VitalAP;
				}
				else if (bHasCandle)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldCandle")), TEXT("Papers: lordship candlestick"));
					HeldColor = CWUITheme::GoldTitle;
				}
				else if (bHasDagger)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldDagger")), TEXT("Kit: bronze dagger"));
					HeldColor = CWUITheme::CyanAccent;
				}
			}
		}
		AddLine(HeldStr, HeldColor, 0.86f, 20.0f);
		FooterHint = TEXT("对准人物或物件按 [E] 交互 · [K] 档案 · [I] 行囊");
	}

	// ---- 轻量侧栏卡片：半透明黑曜石底 + 左侧 2.5px 哑金竖条 + 1px 暗描边 ----
	const float PadL = 16.0f * S;
	const float PadR = 14.0f * S;
	const float PadT = 12.0f * S;
	const float PadB = 12.0f * S;
	const float CardW = (bHasContentPack ? 368.0f : 344.0f) * S;
	const float CardX = ScreenWidth - CardW - 24.0f * S;
	const float CardY = 24.0f * S;
	const float TextX = CardX + PadL;
	const float TextW = CardW - PadL - PadR;

	const float HeaderH = 24.0f * S;
	const float GapH = 8.0f * S;
	const float FooterH = 18.0f * S;

	float BodyH = 0.0f;
	if (bUseQuestStrip)
	{
		BodyH = QuestBlocks * 46.0f * S + FMath::Max(0, QuestBlocks - 1) * 6.0f * S;
	}
	else
	{
		for (const FSituationLine& Line : Lines)
		{
			BodyH += Line.Advance * S;
		}
	}

	const float CardH = PadT + HeaderH + GapH + BodyH + GapH + FooterH + PadB;

	HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), CardX, CardY, CardW, CardH);
	HUD->DrawRect(CWUITheme::AntiqueBrass, CardX, CardY, FMath::Max(2.0f, 2.5f * S), CardH);
	HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, CWUITheme::HairlineDivider, 1.0f);
	HUD->DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CWUITheme::HairlineDivider, 1.0f);
	HUD->DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CWUITheme::HairlineDivider, 1.0f);

	float Y = CardY + PadT;
	HUD->DrawShadowedText(HUD->FitTextToWidth(HeaderTitle, TextW, 1.08f * S),
		CWUITheme::GoldTitle, TextX, Y, 1.08f * S, 1.2f * S);
	Y += HeaderH;

	HUD->DrawLine(TextX, Y, CardX + CardW - PadR, Y, CWUITheme::HairlineDivider, 1.0f);
	Y += GapH;

	if (bUseQuestStrip && QuestWeb && GM && GM->WorldState)
	{
		UCWHUDQuestLogOverlay::DrawQuestSummaryStrip(HUD, CardX, Y, CardW, QuestWeb, GM->WorldState);
		Y = CardY + PadT + HeaderH + GapH + BodyH;
	}
	else
	{
		for (const FSituationLine& Line : Lines)
		{
			HUD->DrawShadowedText(HUD->FitTextToWidth(Line.Text, TextW, Line.Scale * S),
				Line.Color, TextX, Y, Line.Scale * S, 1.0f * S);
			Y += Line.Advance * S;
		}
	}

	Y += GapH * 0.5f;
	HUD->DrawLine(TextX, Y, CardX + CardW - PadR, Y, CWUITheme::HairlineDivider, 1.0f);
	Y += GapH * 0.5f;
	HUD->DrawShadowedText(HUD->FitTextToWidth(FooterHint, TextW, 0.76f * S),
		CWUITheme::TextSecondary, TextX, Y, 0.76f * S, 1.0f * S);

	// Perception Debug Legend Card (when N/F3 visualizer is active)
	if (ACWNPCCharacter::IsGlobalPerceptionVisualizerEnabled())
	{
		const float LegW = 344.0f * S;
		const float LegH = 124.0f * S;
		const float LegX = ScreenWidth - LegW - 24.0f * S;
		const float LegY = CardY + CardH + 10.0f * S;

		HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), LegX, LegY, LegW, LegH);
		HUD->DrawRect(CWUITheme::AntiqueBrass, LegX, LegY, FMath::Max(2.0f, 2.5f * S), LegH);
		HUD->DrawLine(LegX, LegY, LegX + LegW, LegY, CWUITheme::HairlineDivider, 1.0f);
		HUD->DrawLine(LegX, LegY + LegH, LegX + LegW, LegY + LegH, CWUITheme::HairlineDivider, 1.0f);
		HUD->DrawLine(LegX + LegW, LegY, LegX + LegW, LegY + LegH, CWUITheme::HairlineDivider, 1.0f);

		float LegTextY = LegY + 12.0f * S;
		HUD->DrawShadowedText(TEXT("NPC 感知视野图例 [N 开关]"), CWUITheme::GoldTitle, LegX + 16.0f * S, LegTextY, 0.92f * S, 1.0f * S);
		LegTextY += 22.0f * S;
		HUD->DrawShadowedText(TEXT("青色扇区：135° 视野 (8.5m)"), CWUITheme::CyanAccent, LegX + 16.0f * S, LegTextY, 0.84f * S, 1.0f * S);
		LegTextY += 20.0f * S;
		HUD->DrawShadowedText(TEXT("黄色圆圈：听觉警戒圈 (3.5m)"), CWUITheme::VitalAmber, LegX + 16.0f * S, LegTextY, 0.84f * S, 1.0f * S);
		LegTextY += 20.0f * S;
		HUD->DrawShadowedText(TEXT("绿线可见 / 红线遮挡 / 蓝线守卫联防"), CWUITheme::TextSecondary, LegX + 16.0f * S, LegTextY, 0.84f * S, 1.0f * S);
		LegTextY += 20.0f * S;
		HUD->DrawShadowedText(TEXT("金色警觉 / 红色拔剑迎战"), CWUITheme::VitalDanger, LegX + 16.0f * S, LegTextY, 0.84f * S, 1.0f * S);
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

	// 1. Player Status Rows (bottom-left)：暗色底托 + 左侧哑金细线 + 主次分级的 4 条状态槽。
	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);
	const float Pad = 12.0f * S;
	const float RowStride = 23.0f * S;
	const float PanelX = 16.0f * S;
	const float PanelW = 406.0f * S;
	const float PanelH = Pad * 2.0f + RowStride * 4.0f;
	const float PanelY = ScreenHeight - PanelH - 16.0f * S;

	const float RowX = PanelX + Pad;
	const float RowTop = PanelY + Pad;
	const float BarLeft = RowX + 100.0f * S;
	const float BarWidth = 190.0f * S;
	const float ValueRight = BarLeft + BarWidth + 92.0f * S;

	// 半透明烟熏黑曜石底托：亮沙地上保证文字与进度条 ≥7:1 对比度。
	HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.62f), PanelX, PanelY, PanelW, PanelH);
	HUD->DrawRect(CWUITheme::AntiqueBrass, PanelX, PanelY, FMath::Max(2.0f, 2.0f * S), PanelH);

	// Souls Stamina / Poise state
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

	FLinearColor PoiseFill = (CurrentPoise <= 25.0f) ? CWUITheme::VitalDanger : CWUITheme::VitalCarry;

	auto DrawStatRow = [&](int32 Row, const TCHAR* Label, const TCHAR* VitalKey,
		float CurVal, float MaxVal, const FLinearColor& Fill, float BarH)
	{
		const float Y = RowTop + Row * RowStride;
		const float Pct = FMath::Clamp(CurVal / FMath::Max(1.0f, MaxVal), 0.0f, 1.0f);
		const bool bLow = Pct <= 0.25f;
		const FLinearColor LabelCol = bLow ? CWUITheme::VitalDanger : CWUITheme::TextPrimary;
		const float BarTop = Y + (RowStride - BarH) * 0.5f;

		HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(VitalKey), RowX, Y + (RowStride - 16.0f * S) * 0.5f, 16.0f * S);
		HUD->DrawShadowedText(Label, LabelCol, RowX + 24.0f * S, Y + 3.0f * S, 0.88f * S, 1.0f * S);

		const FString ValTxt = FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(CurVal), FMath::RoundToInt(MaxVal));
		HUD->DrawTextRightAligned(ValTxt, bLow ? CWUITheme::VitalDanger : CWUITheme::TextSecondary,
			ValueRight, Y + 3.0f * S, 0.84f * S, true);

		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"),
				BarLeft, BarTop, BarWidth, BarH, Pct, Fill))
		{
			HUD->DrawRect(CWUITheme::FallbackPanelBg, BarLeft, BarTop, BarWidth, BarH);
			HUD->DrawRect(Fill, BarLeft, BarTop, BarWidth * Pct, BarH);
			HUD->DrawLine(BarLeft, BarTop, BarLeft + BarWidth, BarTop, CWUITheme::GoldBorder, 1.0f);
			HUD->DrawLine(BarLeft, BarTop + BarH, BarLeft + BarWidth, BarTop + BarH, CWUITheme::GoldBorder, 1.0f);
		}
	};

	// 主次分级：HP 主条 14 / AP 与精力次条 10 / 架势韧性细条 7（均随 UIScale 缩放）
	DrawStatRow(0, TEXT("生命值"), TEXT("HP"), HP, MaxHP, CWUITheme::VitalHP, 14.0f * S);
	DrawStatRow(1, TEXT("行动点"), TEXT("AP"), AP, MaxAP, CWUITheme::VitalAP, 10.0f * S);
	DrawStatRow(2, TEXT("精力值"), TEXT("Stamina"), CurrentStamina, MaxStam, CWUITheme::SkillFill, 10.0f * S);
	DrawStatRow(3, TEXT("架势韧性"), TEXT("Poise"), CurrentPoise, MaxPoiseVal, PoiseFill, 7.0f * S);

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
	// 常态空闲时不再漂浮状态标签（消除亮沙地上几乎隐形的噪音文案）；
	// 仅在非空闲战斗态以暗底胶囊形式弹出在状态槽上方。
	if (CombatState != ECWCombatActionState::Idle)
	{
		HUD->DrawUIKitTagPill(StateBadge, StateCol, PanelX + PanelW, PanelY - 14.0f * S, 22.0f * S, 0.80f * S, 120.0f * S);
	}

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
		const float EnemyBarWidth = 280.0f * S;
		const float EnemyBarHeight = 14.0f * S;
		const float EnemyBarLeft = CenterX - (EnemyBarWidth * 0.5f);
		const float EnemyBarTop = (HUD->CompassTopOffset + HUD->CompassHeight) * S + 48.0f * S;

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
		HUD->DrawShadowedText(NPCText, CWUITheme::TextPrimary, EnemyBarLeft + 10.0f * S, EnemyBarTop + 1.0f * S, 0.75f * S, 1.0f * S);

		// Enemy Poise Bar (架势韧性条)
		if (TargetNPC->CombatComponent)
		{
			const float EnemyPoiseTop = EnemyBarTop + EnemyBarHeight + 2.0f * S;
			const float EnemyPoiseH = 7.0f * S;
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
				const float LockSize = 12.0f * S;
				const FLinearColor LockGold = CWUITheme::GoldTitle;
				// 2D-06 锁定件；缺图回退四段线绘菱形
				if (!HUD->DrawUIKitIcon(TEXT("UI_LockOn"), ScreenPos.X - LockSize * 1.5f, ScreenPos.Y - LockSize * 1.5f,
						LockSize * 3.0f, LockSize * 3.0f, LockGold))
				{
					HUD->DrawLine(ScreenPos.X - LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - LockSize, LockGold, 2.0f * S);
					HUD->DrawLine(ScreenPos.X, ScreenPos.Y - LockSize, ScreenPos.X + LockSize, ScreenPos.Y, LockGold, 2.0f * S);
					HUD->DrawLine(ScreenPos.X + LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + LockSize, LockGold, 2.0f * S);
					HUD->DrawLine(ScreenPos.X, ScreenPos.Y + LockSize, ScreenPos.X - LockSize, ScreenPos.Y, LockGold, 2.0f * S);
				}
				HUD->DrawShadowedText(TEXT("◆ 锁定"), LockGold, ScreenPos.X - 18.0f * S,
					ScreenPos.Y - LockSize - 15.0f * S, 0.72f * S, 1.0f * S);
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
			HUD->DrawShadowedText(DmgStr, DmgColor, ScreenLoc.X - 20.0f * S, ScreenLoc.Y,
				(Dmg.bCritical ? 1.15f : 1.0f) * S, 1.2f * S);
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
	const float S = CWUITheme::ComputeUIScale(HUD->Canvas->ClipX, HUD->Canvas->ClipY);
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
		float MsgW = 0.0f, MsgH = 0.0f;
		HUD->GetTextSize(Notif.Message, MsgW, MsgH, nullptr, 0.92f * S);
		float Width = FMath::Clamp(MsgW + 76.0f * S, 360.0f * S, 640.0f * S);
		float Height = 34.0f * S;
		float BoxX = CenterX - (Width * 0.5f);

		// 2D-14 通知条底板（9-slice，限制端帽像素，图标/文字内缩避让端饰）
		FLinearColor BarColor = Notif.Color;
		BarColor.A = Alpha;
		FLinearColor ToastTint = FLinearColor(1.0f, 1.0f, 1.0f, Alpha);
		const bool bToastTex = HUD->DrawUIKitBrush(TEXT("UI_Toast_Notification"), BoxX, CurrentY, Width, Height, ToastTint, 16.0f * S);
		float TextOffsetX = 22.0f * S;
		if (bToastTex)
		{
			if (HUD->DrawUIKitIconSize(TEXT("UI_Notify"), BoxX + 20.0f * S, CurrentY + 7.0f * S, Height - 14.0f * S, BarColor))
			{
				TextOffsetX = 46.0f * S;
			}
		}
		else
		{
			HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.90f * Alpha), BoxX, CurrentY, Width, Height);
			HUD->DrawRect(BarColor, BoxX, CurrentY, 5.0f * S, Height);
		}

		// Notification Text
		FLinearColor TextColor = CWUITheme::TextPrimary;
		TextColor.A = Alpha;
		HUD->DrawShadowedText(Notif.Message, TextColor, BoxX + TextOffsetX, CurrentY + 7.0f * S, 0.92f * S, 1.2f * S);

		CurrentY += Height + 6.0f * S;
	}
}


void UCWHUDCompassRenderer::DrawStealthReticle(ACWHUD* HUD, float CenterX, float CenterY)
{
	if (!HUD) { return; }

	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->IsInStealthMode()) return;

	const ECWStealthState StealthState = PlayerChar->GetStealthState();

	FName StealthIcon = FName(TEXT("UI_Stealth_Hidden"));
	FString PlainLabel = TEXT("完全隐蔽 (HIDDEN)");
	FString AsciiPrefix = TEXT("[ · ] ");
	FLinearColor ReticleCol = CWUITheme::VitalAP;

	switch (StealthState)
	{
	case ECWStealthState::Hidden:
		StealthIcon = FName(TEXT("UI_Stealth_Hidden"));
		PlainLabel = TEXT("完全隐蔽 (HIDDEN)");
		AsciiPrefix = TEXT("[ · ] ");
		ReticleCol = CWUITheme::VitalAP;
		break;
	case ECWStealthState::Caution:
		StealthIcon = FName(TEXT("UI_Stealth_Caution"));
		PlainLabel = TEXT("警觉察知 (CAUTION)");
		AsciiPrefix = TEXT("[ (·) ] ");
		ReticleCol = CWUITheme::GoldTitle;
		break;
	case ECWStealthState::Detected:
		StealthIcon = FName(TEXT("UI_Stealth_Detected"));
		PlainLabel = TEXT("暴露曝光 (DETECTED)");
		AsciiPrefix = TEXT("[ <·> ] ");
		ReticleCol = CWUITheme::VitalDanger;
		break;
	}

	const bool bHasStealthIcon = HUD->HasUIKitTexture(StealthIcon);
	const FString ReticleLabel = bHasStealthIcon ? PlainLabel : (AsciiPrefix + PlainLabel);

	const float S = HUD->Canvas ? CWUITheme::ComputeUIScale(HUD->Canvas->ClipX, HUD->Canvas->ClipY) : 1.0f;
	const float BadgeH = 26.0f * S;
	float LabelW = 0.0f, LabelH = 0.0f;
	HUD->GetTextSize(ReticleLabel, LabelW, LabelH, nullptr, 0.80f * S);
	const float IconSize = BadgeH - 8.0f * S;
	const float PadLeft = bHasStealthIcon ? (14.0f * S + IconSize + 6.0f * S) : 16.0f * S;
	const float BadgeW = FMath::Max(196.0f * S, LabelW + PadLeft + 16.0f * S);
	const float BadgeX = CenterX - (BadgeW * 0.5f);
	const float BadgeY = CenterY - 50.0f * S;

	if (!HUD->DrawUIKitBrush(TEXT("UI_Prompt_FloatingBar"), BadgeX, BadgeY, BadgeW, BadgeH,
			CWUITheme::SpriteNormal, 12.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, BadgeX, BadgeY, BadgeW, BadgeH);
		HUD->DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, ReticleCol, 1.2f * S);
	}
	if (bHasStealthIcon)
	{
		HUD->DrawUIKitIconSize(StealthIcon, BadgeX + 12.0f * S, BadgeY + 4.0f * S, IconSize, ReticleCol);
	}

	HUD->DrawShadowedText(ReticleLabel, ReticleCol, BadgeX + PadLeft,
		BadgeY + (BadgeH - LabelH) * 0.5f, 0.80f * S, 1.0f * S);
}
