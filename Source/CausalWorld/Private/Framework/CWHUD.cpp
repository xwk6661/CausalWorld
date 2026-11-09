// Copyright CausalWorld Project. All Rights Reserved.

#include "Framework/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Framework/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Components/CWInteractionComponent.h"
#include "Framework/CWGameModeBase.h"
#include "SpecialStatsComponent.h"
#include "InteractionFlowDispatcher.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

ACWHUD::ACWHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	// 顶部 8 方位罗盘几何尺寸设定
	CompassWidth = 420.0f;
	CompassHeight = 32.0f;
	CompassTopOffset = 22.0f;
	CompassHalfFOV = 45.0f;
	bIsDialogueActive = false;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	CurrentDialogueNPC = nullptr;
	bHasNegotiationResult = false;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
}

void ACWHUD::RegisterPOI(FName Name, const FVector& Location, FLinearColor Color)
{
	// 若已存在同名地标，更新其坐标与着色
	for (FCompassPOI& POI : TrackedPOIs)
	{
		if (POI.Name == Name)
		{
			POI.WorldLocation = Location;
			POI.MarkerColor = Color;
			return;
		}
	}

	// 否则注册新地标
	FCompassPOI NewPOI;
	NewPOI.Name = Name;
	NewPOI.WorldLocation = Location;
	NewPOI.MarkerColor = Color;
	TrackedPOIs.Add(NewPOI);
}

bool ACWHUD::CalculateCompassPosition(
	float CenterX,
	float BarWidth,
	float HalfFOV,
	float CameraYaw,
	float TargetYaw,
	float& OutScreenX)
{
	// 计算摄像机朝向角与地标偏航角之间的标准化差值 [-180, 180]
	float DeltaYaw = FRotator::NormalizeAxis(TargetYaw - CameraYaw);
	if (FMath::Abs(DeltaYaw) > HalfFOV)
	{
		return false; // 超出罗盘半视场角，不渲染
	}

	// 映射到 [-1.0, 1.0] 空间并转换为屏幕像素坐标
	const float NormalizedOffset = DeltaYaw / HalfFOV;
	OutScreenX = CenterX + (NormalizedOffset * (BarWidth * 0.5f));
	return true;
}

int32 ACWHUD::DrawWrappedText(
	const FString& InText,
	const FLinearColor& Color,
	float StartX,
	float StartY,
	float MaxWidth,
	float LineSpacing,
	float Scale,
	UFont* InFont)
{
	if (InText.IsEmpty() || MaxWidth <= 0.0f)
	{
		return 0;
	}

	TArray<FString> SourceParagraphs;
	InText.ParseIntoArrayLines(SourceParagraphs, false);

	float CurrentY = StartY;
	int32 LineCount = 0;

	// 逐段逐字贪心断行算法，完美兼容 CJK 宽字符与标点
	for (const FString& Paragraph : SourceParagraphs)
	{
		if (Paragraph.IsEmpty())
		{
			CurrentY += LineSpacing;
			LineCount++;
			continue;
		}

		FString CurrentLine = TEXT("");
		for (int32 CharIdx = 0; CharIdx < Paragraph.Len(); ++CharIdx)
		{
			FString TestLine = CurrentLine + Paragraph.Mid(CharIdx, 1);
			float TestW = 0.f, TestH = 0.f;
			GetTextSize(TestLine, TestW, TestH, InFont, Scale);

			if (TestW > MaxWidth && !CurrentLine.IsEmpty())
			{
				DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
				CurrentY += LineSpacing;
				LineCount++;
				CurrentLine = Paragraph.Mid(CharIdx, 1);
			}
			else
			{
				CurrentLine = TestLine;
			}
		}

		if (!CurrentLine.IsEmpty())
		{
			DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
			CurrentY += LineSpacing;
			LineCount++;
		}
	}

	return LineCount;
}

void ACWHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const float ScreenWidth = Canvas->ClipX;
	const float ScreenHeight = Canvas->ClipY;
	const float CenterX = ScreenWidth * 0.5f;
	const float CenterY = ScreenHeight * 0.5f;

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const float CameraYaw = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	const FVector PawnLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	if (bIsPauseMenuActive)
	{
		float MouseX = 0.f, MouseY = 0.f;
		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);

			if (PauseSubMenuMode == EPauseSubMenuMode::Main)
			{
				HoveredPauseMenuItem = -1;
				for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
				{
					if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
					{
						HoveredPauseMenuItem = i;
						break;
					}
				}
			}
			else if (PauseSubMenuMode == EPauseSubMenuMode::SaveGameBrowser)
			{
				bSaveCreateNewHovered = SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos);
				bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
				HoveredSaveSlotIndex = -1;
				for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
				{
					if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						break;
					}
				}
			}
			else if (PauseSubMenuMode == EPauseSubMenuMode::LoadGameBrowser)
			{
				bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
				HoveredSaveSlotIndex = -1;
				HoveredSaveAction = -1;
				for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
				{
					if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 0; // Load
						break;
					}
					if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 1; // Delete
						break;
					}
					if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 0; // Default click row = Load
						break;
					}
				}
			}
		}

		if (PauseSubMenuMode == EPauseSubMenuMode::Main)
		{
			DrawPauseMenuModal(ScreenWidth, ScreenHeight);
		}
		else if (PauseSubMenuMode == EPauseSubMenuMode::SaveGameBrowser)
		{
			DrawSaveGameBrowserModal(ScreenWidth, ScreenHeight);
		}
		else if (PauseSubMenuMode == EPauseSubMenuMode::LoadGameBrowser)
		{
			DrawLoadGameBrowserModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsLootingActive)
	{
		// Update Looting Hover State
		float MouseX = 0.f, MouseY = 0.f;
		HoveredLootItemIndex = -1;
		bLootTakeAllHovered = false;
		bLootCloseHovered = false;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bLootTakeAllHovered = LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos);
			bLootCloseHovered = LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
			{
				if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
				{
					HoveredLootItemIndex = i;
					break;
				}
			}
		}

		DrawLootingModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsPickpocketActive)
	{
		// Update Pickpocketing Hover State
		float MouseX = 0.f, MouseY = 0.f;
		HoveredStealItemIndex = -1;
		bPickpocketCloseHovered = false;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bPickpocketCloseHovered = PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
			{
				if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
				{
					HoveredStealItemIndex = i;
					break;
				}
			}
		}

		DrawPickpocketingModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsDialogueActive)
	{
		// Update mouse hover states
		float MouseX = 0.f, MouseY = 0.f;
		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			HoveredOptionIndex = -1;
			for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
			{
				if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
				{
					HoveredOptionIndex = i + 1;
					break;
				}
			}
			if (HoveredOptionIndex == -1)
			{
				for (int32 i = 0; i < 3; ++i)
				{
					if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
					{
						HoveredOptionIndex = i + 1;
						break;
					}
				}
			}
			bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);
		}

		// Draw Dialogue Modal ONLY
		DrawDialogueNegotiationModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsInventoryActive)
	{
		// Update close button hover and item drop/use buttons hover
		float MouseX = 0.f, MouseY = 0.f;
		bCloseButtonHovered = false;
		HoveredDropItemIndex = -1;
		HoveredUseItemIndex = -1;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < InventoryDropButtonRects.Num(); ++i)
			{
				if (InventoryDropButtonRects[i].bIsValid && InventoryDropButtonRects[i].IsInside(MousePos))
				{
					HoveredDropItemIndex = i;
					break;
				}
			}

			for (int32 i = 0; i < InventoryUseButtonRects.Num(); ++i)
			{
				if (InventoryUseButtonRects[i].bIsValid && InventoryUseButtonRects[i].IsInside(MousePos))
				{
					HoveredUseItemIndex = i;
					break;
				}
			}
		}

		// Draw Character & Inventory Sheet
		DrawCharacterInventoryModal(ScreenWidth, ScreenHeight);
	}
	else
	{
		// 1. Compass Bar
		DrawCompassBar(CenterX, CompassTopOffset, CameraYaw, PawnLoc);

		// Draw Crosshair
		DrawCrosshair(CenterX, CenterY);

		// Draw Stealth Reticle (if in stealth)
		DrawStealthReticle(CenterX, CenterY);

		// Draw Interaction Prompts
		DrawInteractionPrompt(CenterX, CenterY);

		// Draw Controls Guide (Bottom-Left)
		DrawControlsHelp(ScreenWidth, ScreenHeight);

		// Draw Top-Right Situation Briefing Widget
		DrawSituationWidget(ScreenWidth, ScreenHeight);

		// Draw Combat HUD (HP, AP, Hit Feedback & Floating Numbers)
		DrawCombatHUD(ScreenWidth, ScreenHeight);
	}

	// Always overlay notifications at top center
	DrawNotifications(CenterX, CompassTopOffset + CompassHeight + 16.0f);
}

void ACWHUD::DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	const float BarLeft = CenterX - (CompassWidth * 0.5f);
	const float BarRight = CenterX + (CompassWidth * 0.5f);

	// 1. Semi-transparent backdrop with soft glow
	DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.88f), BarLeft, TopY, CompassWidth, CompassHeight);

	// 2. Compass frames
	DrawLine(BarLeft, TopY, BarRight, TopY, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);
	DrawLine(BarLeft, TopY + CompassHeight, BarRight, TopY + CompassHeight, FLinearColor(0.2f, 0.65f, 0.95f, 0.85f), 1.5f);

	// 3. Central indicator pip
	DrawLine(CenterX, TopY + CompassHeight, CenterX, TopY + CompassHeight + 7.0f, FLinearColor(1.0f, 0.85f, 0.25f, 1.0f), 2.0f);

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
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, H.Angle, ScreenX))
		{
			const float TickHeight = H.bMajor ? 8.0f : 4.0f;
			const bool bIsNorth = (FCString::Strcmp(H.Label, TEXT("北")) == 0);
			const FLinearColor TickCol = bIsNorth ? FLinearColor(1.0f, 0.3f, 0.3f, 1.0f) : FLinearColor(0.7f, 0.8f, 0.9f, 0.8f);

			DrawLine(ScreenX, TopY, ScreenX, TopY + TickHeight, TickCol, 1.0f);
			DrawText(H.Label, TickCol, ScreenX - 6.0f, TopY + TickHeight + 2.0f, nullptr, 0.75f);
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
	for (const FCompassPOI& POI : TrackedPOIs)
	{
		const FVector ToPOI = POI.WorldLocation - PawnLoc;
		const float POIYaw = FRotationMatrix::MakeFromX(ToPOI).Rotator().Yaw;
		const float DistMeters = ToPOI.Size() * 0.01f;

		float ScreenX = 0.0f;
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, POIYaw, ScreenX))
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
		DrawText(TEXT("◆"), Item.Color, Item.ScreenX - 4.0f, TopY + (CompassHeight * 0.5f) - 6.0f, nullptr, 0.9f);

		// Measure text width
		float TextW = 0.f, TextH = 0.f;
		GetTextSize(Item.Label, TextW, TextH, nullptr, 0.7f);
		float LabelLeft = Item.ScreenX - (TextW * 0.5f);

		// Anti-overlap two-row tiering: if overlapping with Row 0, move to Row 1
		int32 TargetRow = 0;
		if (LabelLeft < LastRow0Right + 8.0f)
		{
			TargetRow = 1;
		}

		const float LabelY = (TargetRow == 0) ? (TopY + CompassHeight + 5.0f) : (TopY + CompassHeight + 20.0f);

		// Subdued dark pill backdrop behind POI label for high contrast & zero overlap visual clutter
		DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.85f), LabelLeft - 3.0f, LabelY - 1.0f, TextW + 6.0f, TextH + 2.0f);
		DrawText(Item.Label, Item.Color, LabelLeft, LabelY, nullptr, 0.7f);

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

void ACWHUD::DrawCrosshair(float CenterX, float CenterY)
{
	const float Size = 6.0f;
	const float Gap = 4.0f;
	const FLinearColor ReticleCol(0.9f, 0.95f, 1.0f, 0.85f);

	DrawLine(CenterX - Gap - Size, CenterY, CenterX - Gap, CenterY, ReticleCol, 1.5f);
	DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Size, CenterY, ReticleCol, 1.5f);
	DrawLine(CenterX, CenterY - Gap - Size, CenterX, CenterY - Gap, ReticleCol, 1.5f);
	DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Size, ReticleCol, 1.5f);
}

void ACWHUD::DrawInteractionPrompt(float CenterX, float CenterY)
{
	APlayerController* PC = GetOwningPlayerController();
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
			if (UWorld* World = GetWorld())
			{
				if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
				{
					if (GM->WorldState)
					{
						FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *NPC->NPCID.ToString()));
						if (const FItemStackContainer* Cont = GM->WorldState->Containers.Find(CorpseID))
						{
							for (const FItemStack& Stk : Cont->Stacks)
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

			DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, DiamondCol, 2.0f);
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
		DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.88f), CenterX - (BadgeW * 0.5f), CenterY + 24.0f, BadgeW, 26.0f);
		DrawLine(CenterX - (BadgeW * 0.5f), CenterY + 50.0f, CenterX + (BadgeW * 0.5f), CenterY + 50.0f, BorderCol, 1.2f);
		DrawText(Prompt, TextCol, CenterX - (BadgeW * 0.5f) + 16.0f, CenterY + 28.0f, nullptr, 1.0f);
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
			DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, DiamondCol, 1.5f);
			DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, DiamondCol, 1.5f);
			DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, DiamondCol, 1.5f);
			DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, DiamondCol, 1.5f);
		}

		FString NameStr = Item->DisplayName.IsEmpty() ? Item->ItemUniqueId.ToString() : Item->DisplayName.ToString();
		FString Prompt = FString::Printf(TEXT("[E] 拾取 %s"), *NameStr);
		FLinearColor TextCol(0.3f, 1.0f, 0.4f, 1.0f);

		if (Item->bIsStolen)
		{
			Prompt += TEXT("  [!] 盗窃 (私有财产)");
			TextCol = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
		}

		DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.85f), CenterX - 120.0f, CenterY + 24.0f, 240.0f, 26.0f);
		DrawLine(CenterX - 120.0f, CenterY + 50.0f, CenterX + 120.0f, CenterY + 50.0f, TextCol, 1.0f);
		DrawText(Prompt, TextCol, CenterX - 100.0f, CenterY + 28.0f, nullptr, 1.0f);
	}
}

void ACWHUD::DrawControlsHelp(float ScreenWidth, float ScreenHeight)
{
	const float LeftX = 24.0f;
	const float CardW = 425.0f;
	const float CardH = 194.0f;
	const float BottomY = ScreenHeight - CardH - 24.0f;

	// Dark semi-transparent card with subtle border
	DrawRect(FLinearColor(0.02f, 0.035f, 0.06f, 0.88f), LeftX, BottomY, CardW, CardH);
	DrawLine(LeftX, BottomY, LeftX + CardW, BottomY, FLinearColor(0.9f, 0.7f, 0.25f, 0.85f), 1.5f);

	float CurrentY = BottomY + 8.0f;
	DrawText(TEXT("◆ 类魂战斗操作指南 (Souls-Like Combat)"), FLinearColor(1.0f, 0.85f, 0.35f, 1.0f), LeftX + 12.0f, CurrentY, nullptr, 0.90f);
	CurrentY += 20.0f;
	DrawText(TEXT("• [Q / 鼠标中键] 类魂锁定敌对目标 | 鼠标左右微滑切锁"), FLinearColor(1.0f, 0.75f, 0.25f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [鼠标左键] 轻攻击连招 (三段) | [X] 重攻击蓄力劈砍"), FLinearColor(0.35f, 1.0f, 0.6f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [鼠标右键 按住] 举盾防御 (免伤85%) | [F] 完美招架弹反"), FLinearColor(0.3f, 0.85f, 1.0f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [V] 武器专属战技 (Weapon Art) | [Z] 切换武器库"), FLinearColor(1.0f, 0.65f, 0.2f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [空格 Space / Alt] 战术翻滚闪避 (0.35s 无敌帧)"), FLinearColor(0.3f, 1.0f, 0.9f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [W/A/S/D] 角色移动 (锁定下八向平移) | [C] 潜行绕背扒窃"), FLinearColor(0.85f, 0.88f, 0.92f, 0.95f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
	CurrentY += 17.0f;
	DrawText(TEXT("• [E] 拾取/对白交涉 | [Tab] SPECIAL行囊 | [Esc] 暂停菜单"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), LeftX + 12.0f, CurrentY, nullptr, 0.76f);
}

void ACWHUD::DrawSituationWidget(float ScreenWidth, float ScreenHeight)
{
	const float CardW = 330.0f;
	const float CardH = 135.0f;
	const float CardX = ScreenWidth - CardW - 24.0f;
	const float CardY = 65.0f;

	// Backdrop
	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.85f), CardX, CardY, CardW, CardH);
	DrawLine(CardX, CardY, CardX + CardW, CardY, FLinearColor(0.25f, 0.7f, 1.0f, 0.85f), 1.5f);
	DrawLine(CardX, CardY, CardX, CardY + CardH, FLinearColor(0.25f, 0.7f, 1.0f, 0.85f), 1.5f);

	float CurrentY = CardY + 10.0f;
	DrawText(TEXT("◆ 局势简报 · 北门哨卡"), FLinearColor(1.0f, 0.85f, 0.3f, 1.0f), CardX + 12.0f, CurrentY, nullptr, 0.95f);
	CurrentY += 24.0f;
	DrawLine(CardX + 12.0f, CurrentY, CardX + CardW - 12.0f, CurrentY, FLinearColor(0.3f, 0.5f, 0.7f, 0.4f), 1.0f);
	CurrentY += 8.0f;

	DrawText(TEXT("• 哨卡状态: 全城戒严中 (严禁无手谕出关)"), FLinearColor(0.85f, 0.88f, 0.92f, 1.0f), CardX + 12.0f, CurrentY, nullptr, 0.8f);
	CurrentY += 18.0f;

	DrawText(TEXT("• 当前目标: 与守卫交涉，出示通关凭据"), FLinearColor(0.85f, 0.88f, 0.92f, 1.0f), CardX + 12.0f, CurrentY, nullptr, 0.8f);
	CurrentY += 18.0f;

	// Check player inventory for key item
	FString HeldStr = TEXT("• 关键行囊: 空 (可拾取地面短剑或烛台)");
	FLinearColor HeldColor(0.7f, 0.75f, 0.8f);

	UWorld* World = GetWorld();
	if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
	{
		if (GM->WorldState)
		{
			if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
			{
				bool bHasCandle = false;
				bool bHasDagger = false;
				for (const FItemStack& S : Inv->Stacks)
				{
					if (S.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
					if (S.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
				}

				if (bHasCandle)
				{
					HeldStr = TEXT("• 关键行囊: 【领主银质烛台】 (绝密把柄)");
					HeldColor = FLinearColor(1.0f, 0.85f, 0.25f);
				}
				else if (bHasDagger)
				{
					HeldStr = TEXT("• 关键行囊: 【古铜短剑】 (自卫武器)");
					HeldColor = FLinearColor(0.35f, 0.9f, 1.0f);
				}
			}
		}
	}

	DrawText(HeldStr, HeldColor, CardX + 12.0f, CurrentY, nullptr, 0.8f);
	CurrentY += 18.0f;

	DrawText(TEXT("• 操作提示: 准星对准守卫按 [E] 开启交涉"), FLinearColor(0.35f, 0.95f, 0.5f, 0.95f), CardX + 12.0f, CurrentY, nullptr, 0.8f);

	// Perception Debug Legend Card (when F3 visualizer is active)
	if (ACWNPCCharacter::IsGlobalPerceptionVisualizerEnabled())
	{
		const float LegW = 330.0f;
		const float LegH = 114.0f;
		const float LegX = ScreenWidth - LegW - 24.0f;
		const float LegY = CardY + CardH + 10.0f;

		DrawRect(FLinearColor(0.015f, 0.03f, 0.055f, 0.88f), LegX, LegY, LegW, LegH);
		DrawLine(LegX, LegY, LegX + LegW, LegY, FLinearColor(0.2f, 0.75f, 0.95f, 0.85f), 1.2f);
		DrawLine(LegX, LegY, LegX, LegY + LegH, FLinearColor(0.2f, 0.75f, 0.95f, 0.85f), 1.2f);

		float LegTextY = LegY + 8.0f;
		DrawText(TEXT("◆ NPC感知可视化图例 [F3 开关]"), FLinearColor(0.25f, 0.88f, 1.0f, 1.0f), LegX + 10.0f, LegTextY, nullptr, 0.82f);
		LegTextY += 18.0f;
		DrawText(TEXT("• 青色扇区: 135° 视野视锥 (2500cm / 25米)"), FLinearColor(0.2f, 0.85f, 0.9f, 0.95f), LegX + 10.0f, LegTextY, nullptr, 0.72f);
		LegTextY += 16.0f;
		DrawText(TEXT("• 黄色圆圈: 360° 近距听觉范围 (350cm / 3.5米)"), FLinearColor(1.0f, 0.85f, 0.2f, 0.95f), LegX + 10.0f, LegTextY, nullptr, 0.72f);
		LegTextY += 16.0f;
		DrawText(TEXT("• 绿线: 目标在视野内 | 红线: 视线被掩体阻挡"), FLinearColor(0.4f, 1.0f, 0.5f, 0.95f), LegX + 10.0f, LegTextY, nullptr, 0.72f);
		LegTextY += 16.0f;
		DrawText(TEXT("• 蓝线: 守卫同盟协同互保视线 (联防合围)"), FLinearColor(0.45f, 0.75f, 1.0f, 0.95f), LegX + 10.0f, LegTextY, nullptr, 0.72f);
		LegTextY += 16.0f;
		DrawText(TEXT("• 金色/红色: 守卫受刺激警觉 / 拔剑迎战姿态"), FLinearColor(1.0f, 0.5f, 0.35f, 0.95f), LegX + 10.0f, LegTextY, nullptr, 0.72f);
	}
}

void ACWHUD::OpenDialogue(ACWNPCCharacter* InNPC)
{
	bIsDialogueActive = true;
	CurrentDialogueNPC = InNPC;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueStarted(GetOwningPlayerController() ? GetOwningPlayerController()->GetPawn() : nullptr);
		}
	}
	bHasNegotiationResult = false;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
	DialogueScrollOffset = 0;

	APlayerController* PC = GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

	if (CurrentDialogueNPC)
	{
		if (!CurrentDialogueNPC->DialogueSession)
		{
			CurrentDialogueNPC->InitializeDialogue();
		}

		if (CurrentDialogueNPC->DialogueSession && CurrentDialogueNPC->DialogueScript)
		{
			CurrentDialogueNPC->DialogueSession->StartSession(
				CurrentDialogueNPC->DialogueScript,
				CurrentDialogueNPC->CurrentDialogueNode,
				CurrentDialogueNPC,
				PlayerPawn
			);
		}
	}

	// Seamless UI modal - world ticks smoothly without hard pause stutter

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

void ACWHUD::CloseDialogue()
{
	bIsDialogueActive = false;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	CurrentDialogueNPC = nullptr;
	bHasNegotiationResult = false;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
	DialogueScrollOffset = 0;
	DynamicOptionRects.Empty();
	DynamicOptionEnabled.Empty();
	DynamicOptionDisabledReasons.Empty();
	DialogueScrollUpRect = FBox2D();
	DialogueScrollDownRect = FBox2D();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
	}

	// Restore mouse lock for over-the-shoulder gameplay
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::ScrollDialogueOptions(int32 Delta)
{
	if (!bIsDialogueActive || !CurrentDialogueNPC)
	{
		return;
	}

	TArray<FDialogueChoice> Choices;
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		Choices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(MaxVisibleDialogueChoices, 1, 4);
	if (TotalChoices <= MaxVisible)
	{
		DialogueScrollOffset = 0;
		return;
	}

	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	DialogueScrollOffset = FMath::Clamp(DialogueScrollOffset + Delta, 0, MaxScrollOffset);
}

void ACWHUD::HandleMouseClick()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	float MouseX = 0.f, MouseY = 0.f;
	if (!PC->GetMousePosition(MouseX, MouseY))
	{
		return;
	}
	const FVector2D MousePos(MouseX, MouseY);

	// Case 1: Pause Menu is active
	if (bIsPauseMenuActive)
	{
		UCWSaveManager* SaveMgr = UCWSaveManager::Get(this);
		ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

		if (PauseSubMenuMode == EPauseSubMenuMode::Main)
		{
			int32 ClickedItem = HoveredPauseMenuItem;
			if (ClickedItem < 0)
			{
				for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
				{
					if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
					{
						ClickedItem = i;
						break;
					}
				}
			}

			if (ClickedItem >= 0)
			{
				switch (ClickedItem)
				{
				case 0: // 继续游戏 (Resume)
					ClosePauseMenu();
					break;
				case 1: // 储存游戏 (Save Game Browser)
					OpenSaveGameBrowser();
					break;
				case 2: // 读取进度 (Load Game Browser)
					OpenLoadGameBrowser();
					break;
				case 3: // 快速保存 (Quick Save)
					if (SaveMgr)
					{
						SaveMgr->QuickSave();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickSaveGame();
					}
					break;
				case 4: // 快速读取 (Quick Load)
					ClosePauseMenu();
					if (SaveMgr)
					{
						SaveMgr->QuickLoad();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickLoadGame();
					}
					break;
				case 5: // 角色与行囊 (Inventory)
					ClosePauseMenu();
					OpenInventory();
					break;
				case 6: // 退出游戏 (Quit Game)
					UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
					break;
				default:
					break;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == EPauseSubMenuMode::SaveGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			if (bSaveCreateNewHovered || (SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos)))
			{
				if (SaveMgr)
				{
					FString NewSlot = SaveMgr->GenerateNewManualSlotName();
					SaveMgr->SaveGame(NewSlot, ESaveSlotType::Manual);
					RefreshSaveSlotList();
				}
				return;
			}
			for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
			{
				if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (CachedSaveSlots.IsValidIndex(i) && SaveMgr)
					{
						SaveMgr->SaveGame(CachedSaveSlots[i].SlotName, CachedSaveSlots[i].SaveType, CachedSaveSlots[i].DisplayName);
						RefreshSaveSlotList();
					}
					return;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == EPauseSubMenuMode::LoadGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
			{
				// Load button check
				if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
				// Delete button check
				if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						SaveMgr->DeleteSaveSlot(CachedSaveSlots[i].SlotName);
						RefreshSaveSlotList();
					}
					return;
				}
				// Direct row click -> Load
				if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
			}
			return;
		}
	}

	// Case 2: Corpse Looting is active (Skyrim-style)
	if (bIsLootingActive)
	{
		// 1. Close button check
		if (bLootCloseHovered || (LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos)))
		{
			CloseLooting();
			return;
		}

		// 2. Take All button check
		if (bLootTakeAllHovered || (LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos)))
		{
			LootAllItems();
			return;
		}

		// 3. Single Item pickup check
		if (HoveredLootItemIndex >= 0)
		{
			LootItem(HoveredLootItemIndex);
			return;
		}

		for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
		{
			if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
			{
				LootItem(i);
				return;
			}
		}
		return;
	}

	// Case 3: Pickpocketing is active
	if (bIsPickpocketActive)
	{
		// 1. Close button check
		if (bPickpocketCloseHovered || (PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos)))
		{
			ClosePickpocketing();
			return;
		}

		// 2. Single Item steal check
		if (HoveredStealItemIndex >= 0)
		{
			StealItem(HoveredStealItemIndex);
			return;
		}

		for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
		{
			if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
			{
				StealItem(i);
				return;
			}
		}
		return;
	}

	// Case 3: Inventory is open
	if (bIsInventoryActive)
	{
		// 1. Check Close button
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseInventory();
			return;
		}

		// 2. Check Item Use & Drop buttons
		if (HoveredUseItemIndex >= 0)
		{
			UseInventoryItem(HoveredUseItemIndex);
			return;
		}

		for (int32 i = 0; i < InventoryUseButtonRects.Num(); ++i)
		{
			if (InventoryUseButtonRects[i].bIsValid && InventoryUseButtonRects[i].IsInside(MousePos))
			{
				UseInventoryItem(i);
				return;
			}
		}

		if (HoveredDropItemIndex >= 0)
		{
			DropInventoryItem(HoveredDropItemIndex);
			return;
		}

		for (int32 i = 0; i < InventoryDropButtonRects.Num(); ++i)
		{
			if (InventoryDropButtonRects[i].bIsValid && InventoryDropButtonRects[i].IsInside(MousePos))
			{
				DropInventoryItem(i);
				return;
			}
		}
		return;
	}

	// Case 4: Dialogue is open
	if (bIsDialogueActive)
	{
		// 1. Close button check
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseDialogue();
			return;
		}

		// 2. Scroll Up/Down arrow button check
		if (DialogueScrollUpRect.bIsValid && DialogueScrollUpRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(-1);
			return;
		}
		if (DialogueScrollDownRect.bIsValid && DialogueScrollDownRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(1);
			return;
		}

		// 3. Dynamic options check (1-based index)
		for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
		{
			if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}

		// 3. Fallback fixed 3 options
		for (int32 i = 0; i < 3; ++i)
		{
			if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}
		return;
	}
}

void ACWHUD::ExecuteChannelOption(int32 OptionIndex)
{
	if (!bIsDialogueActive || !CurrentDialogueNPC)
	{
		return;
	}

	// 1. Check if NPC has an active DialogueSession
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		const int32 ChoiceIdx = DialogueScrollOffset + (OptionIndex - 1);
		bool bOk = CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
			DialogueScrollOffset = 0;
			if (CurrentDialogueNPC->DialogueSession->bIsEnded)
			{
				CloseDialogue();
				return;
			}
			// Automatically refreshed in next DrawHUD!
			HoveredOptionIndex = -1;
			return;
		}
	}

	// 2. Legacy fallback if session is not active
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	USpecialStatsComponent* PlayerStats = Pawn ? Pawn->FindComponentByClass<USpecialStatsComponent>() : nullptr;

	EInteractionChannel TargetChannel = EInteractionChannel::Channel1_NativeDirect;
	FName OfferedPayload = NAME_None;

	if (OptionIndex == 1)
	{
		TargetChannel = EInteractionChannel::Channel1_NativeDirect;
	}
	else if (OptionIndex == 2)
	{
		TargetChannel = EInteractionChannel::Channel2_AttributeCheck;
	}
	else if (OptionIndex == 3)
	{
		TargetChannel = EInteractionChannel::Channel3_EvidenceLeverage;

		UWorld* World = GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				const FName PlayerInvID(TEXT("Player_Inventory"));
				if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID))
				{
					for (const FItemStack& Stack : Inv->Stacks)
					{
						if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick")))
						{
							OfferedPayload = Stack.ItemID;
							break;
						}
					}
					if (OfferedPayload.IsNone())
					{
						for (const FItemStack& Stack : Inv->Stacks)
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

	LatestNegotiationResult = UInteractionFlowDispatcher::DispatchInteraction(
		TargetChannel,
		PlayerStats,
		CurrentDialogueNPC->SpecialStats,
		CurrentDialogueNPC->SmartObject,
		OfferedPayload,
		FName(TEXT("Node_NorthGate_Check")),
		12345678ULL,
		CurrentDialogueNPC->BaseNegotiationDifficulty
	);

	bHasNegotiationResult = true;
}

void ACWHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentDialogueNPC)
	{
		return;
	}

	const FDialogueNode* ActiveNode = CurrentDialogueNPC->DialogueSession ? CurrentDialogueNPC->DialogueSession->GetCurrentNode() : nullptr;

	// Bottom-anchored dual-column console layout: leaves top 400px completely open for 3D characters & scene!
	const float ModalW = FMath::Min(1120.0f, ScreenWidth - 60.0f);
	const float ModalH = 340.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 16.0f;

	// 1. Layered Frosted Glass / Shadow
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.035f, 0.055f, 0.095f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	// Outer Glowing Border
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);

	// 2. Compact Header Banner (Height: 34px)
	const float HeaderH = 34.0f;
	DrawRect(FLinearColor(0.06f, 0.10f, 0.18f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, FLinearColor(0.25f, 0.6f, 0.9f, 0.8f), 1.5f);

	// Avatar Badge & Dynamic Identity Parsing
	FString BadgeChar = TEXT("民");
	FString FactionName = TEXT("自由平民");
	FString SpeakerJob = TEXT("平民");

	const FString CharacterName = CurrentDialogueNPC ? CurrentDialogueNPC->DisplayName.ToString() : TEXT("未知角色");
	const FString CharacterIDStr = CurrentDialogueNPC ? CurrentDialogueNPC->NPCID.ToString() : TEXT("");

	if (CharacterName.Contains(TEXT("木工")) || CharacterName.Contains(TEXT("库尼什")) || CharacterIDStr.Contains(TEXT("Kunesh")))
	{
		BadgeChar = TEXT("工");
		FactionName = TEXT("工坊平民");
		SpeakerJob = TEXT("工坊木工");
	}
	else if (CharacterName.Contains(TEXT("守卫")) || CharacterName.Contains(TEXT("格雷格")) || CharacterName.Contains(TEXT("汉斯")) || CharacterIDStr.Contains(TEXT("Guard")))
	{
		BadgeChar = TEXT("卫");
		FactionName = TEXT("守卫军团");
		SpeakerJob = TEXT("当值哨卫");
	}
	else if (CharacterName.Contains(TEXT("治安官")) || CharacterName.Contains(TEXT("拉迪姆")) || CharacterIDStr.Contains(TEXT("Radim")))
	{
		BadgeChar = TEXT("官");
		FactionName = TEXT("城镇执政司");
		SpeakerJob = TEXT("当值治安官");
	}
	else if (CharacterName.Contains(TEXT("杂货")) || CharacterName.Contains(TEXT("阿廖娜")) || CharacterIDStr.Contains(TEXT("Alena")))
	{
		BadgeChar = TEXT("商");
		FactionName = TEXT("集市商会");
		SpeakerJob = TEXT("杂货掌柜");
	}
	else if (CharacterName.Contains(TEXT("黑市")) || CharacterName.Contains(TEXT("弗里茨")) || CharacterIDStr.Contains(TEXT("Fritz")))
	{
		BadgeChar = TEXT("市");
		FactionName = TEXT("暗巷黑市");
		SpeakerJob = TEXT("黑市掮客");
	}

	DrawRect(FLinearColor(0.12f, 0.35f, 0.75f, 0.9f), ModalX + 14.0f, ModalY + 6.0f, 22.0f, 22.0f);
	DrawText(BadgeChar, FLinearColor::White, ModalX + 19.0f, ModalY + 9.0f, nullptr, 0.85f);

	FString DisplayTitle = ActiveNode && !ActiveNode->SpeakerName.IsEmpty() ? ActiveNode->SpeakerName.ToString() : CurrentDialogueNPC->DisplayName.ToString();
	const FString TitleStr = FString::Printf(TEXT("【%s】"), *DisplayTitle);
	DrawText(TitleStr, FLinearColor(1.0f, 0.88f, 0.35f, 1.0f), ModalX + 44.0f, ModalY + 8.0f, nullptr, 1.05f);

	// Dynamic Posture & Attitude Subtitle
	FString EmotionStr = TEXT("从容平静");
	if (ActiveNode)
	{
		switch (ActiveNode->Emotion)
		{
		case EEmotion::Rage: EmotionStr = TEXT("暴怒戒备 (RAGE)"); break;
		case EEmotion::Alert: EmotionStr = TEXT("严加防卫 (ALERT)"); break;
		case EEmotion::Suspicious: EmotionStr = TEXT("起疑审视 (SUSPICIOUS)"); break;
		case EEmotion::Panic: EmotionStr = TEXT("惊恐动摇 (PANIC)"); break;
		case EEmotion::Greed: EmotionStr = TEXT("贪婪试探 (GREED)"); break;
		default: EmotionStr = TEXT("从容从理 (CALM)"); break;
		}
	}
	const FString SubtitleStr = FString::Printf(TEXT("阵营: %s  |  当值姿态: %s"), *FactionName, *EmotionStr);
	DrawText(SubtitleStr, FLinearColor(0.6f, 0.85f, 1.0f, 0.9f), ModalX + 260.0f, ModalY + 11.0f, nullptr, 0.75f);

	// Interactive Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 24.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 5.0f;
	CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bCloseButtonHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.9f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.8f);
	const FLinearColor CloseBorderCol = bCloseButtonHovered ? FLinearColor(1.0f, 0.4f, 0.4f, 1.0f) : FLinearColor(0.35f, 0.5f, 0.7f, 0.8f);

	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 10.0f, CloseY + 5.0f, nullptr, 0.75f);

	// ==============================================================
	// 3. Left Column: Speech Bubble & Dynamic Strategy Cards (Width: 640px)
	// ==============================================================
	const float LeftColX = ModalX + 14.0f;
	const float LeftColW = 640.0f;

	// 3.1 Speech Bubble (Integrated A+B+C)
	const float SpeechBoxY = ModalY + 40.0f;
	const float SpeechBoxH = 62.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.95f), LeftColX, SpeechBoxY, LeftColW, SpeechBoxH);
	DrawLine(LeftColX, SpeechBoxY, LeftColX + LeftColW, SpeechBoxY, FLinearColor(0.2f, 0.4f, 0.65f, 0.6f), 1.0f);

	FLinearColor AccentBarCol = FLinearColor(0.25f, 0.7f, 1.0f);
	FLinearColor TextCol = FLinearColor(0.9f, 0.95f, 1.0f);
	FString BodyText;

	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		BodyText = CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		if (ActiveNode)
		{
			if (ActiveNode->Emotion == EEmotion::Panic)
			{
				AccentBarCol = FLinearColor(1.0f, 0.85f, 0.25f);
				TextCol = FLinearColor(1.0f, 0.92f, 0.6f);
			}
			else if (ActiveNode->Emotion == EEmotion::Rage)
			{
				AccentBarCol = FLinearColor(1.0f, 0.35f, 0.35f);
				TextCol = FLinearColor(1.0f, 0.6f, 0.6f);
			}
			else if (ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")))
			{
				AccentBarCol = FLinearColor(0.3f, 1.0f, 0.45f);
				TextCol = FLinearColor(0.6f, 1.0f, 0.7f);
			}
		}
	}
	else if (bHasNegotiationResult)
	{
		BodyText = LatestNegotiationResult.ControlledDialogue;
		if (LatestNegotiationResult.bPassed)
		{
			AccentBarCol = FLinearColor(0.3f, 1.0f, 0.45f);
			TextCol = FLinearColor(0.45f, 1.0f, 0.55f);
		}
	}
	else
	{
		BodyText = TEXT("此地通往北境荒原，目前全城戒严。请出示合规通行凭据或特别手谕，否则禁止擅自放行。");
	}

	const FString SpeakerHeader = FString::Printf(TEXT("%s (%s):"), *DisplayTitle, *SpeakerJob);
	DrawRect(AccentBarCol, LeftColX, SpeechBoxY, 4.0f, SpeechBoxH);
	DrawText(SpeakerHeader, FLinearColor(0.4f, 0.8f, 1.0f, 0.9f), LeftColX + 12.0f, SpeechBoxY + 6.0f, nullptr, 0.75f);
	DrawWrappedText(BodyText, TextCol, LeftColX + 12.0f, SpeechBoxY + 24.0f, LeftColW - 24.0f, 18.0f, 0.85f);

	// 3.2 Dynamic Strategy Option Cards (with Scroll Box)
	DynamicOptionRects.Empty();
	DynamicOptionEnabled.Empty();
	DynamicOptionDisabledReasons.Empty();
	DialogueScrollUpRect = FBox2D();
	DialogueScrollDownRect = FBox2D();

	TArray<FDialogueChoice> Choices;
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		Choices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
	}

	// Exit node fallback choice if no options are specified
	if (Choices.Num() == 0)
	{
		FDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("【告辞离开】结束交涉并收起兵刃"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	DialogueScrollOffset = FMath::Clamp(DialogueScrollOffset, 0, MaxScrollOffset);

	const bool bNeedScrollBar = (TotalChoices > MaxVisible);
	const float ScrollBarW = 20.0f;
	const float CardW = bNeedScrollBar ? (LeftColW - ScrollBarW - 8.0f) : LeftColW;
	const float CardH = 38.0f;
	const float CardGap = 5.0f;
	const float CardsStartY = SpeechBoxY + SpeechBoxH + 8.0f;

	const int32 VisibleCount = FMath::Min(TotalChoices - DialogueScrollOffset, MaxVisible);

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->GetMousePosition(MouseX, MouseY);
	}

	for (int32 SlotIdx = 0; SlotIdx < VisibleCount; ++SlotIdx)
	{
		const int32 ChoiceIdx = DialogueScrollOffset + SlotIdx;
		if (!Choices.IsValidIndex(ChoiceIdx))
		{
			break;
		}

		const FDialogueChoice& Choice = Choices[ChoiceIdx];
		const float CardX = LeftColX;
		const float CardY = CardsStartY + (SlotIdx * (CardH + CardGap));

		FBox2D CardBox(FVector2D(CardX, CardY), FVector2D(CardX + CardW, CardY + CardH));
		DynamicOptionRects.Add(CardBox);
		if (SlotIdx < 3)
		{
			OptionRects[SlotIdx] = CardBox;
		}

		FString DisabledReason;
		bool bCanChoose = true;
		if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
		{
			bCanChoose = CurrentDialogueNPC->DialogueSession->CanChooseOption(Choice, DisabledReason);
		}
		DynamicOptionEnabled.Add(bCanChoose);
		DynamicOptionDisabledReasons.Add(DisabledReason);

		const bool bHovered = (HoveredOptionIndex == (SlotIdx + 1)) && bCanChoose;
		FLinearColor CardBg = bHovered ? FLinearColor(0.09f, 0.22f, 0.38f, 0.95f) : FLinearColor(0.045f, 0.075f, 0.125f, 0.85f);
		FLinearColor CardBorder = bHovered ? FLinearColor(0.35f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.2f, 0.35f, 0.55f, 0.6f);

		if (!bCanChoose)
		{
			CardBg = FLinearColor(0.03f, 0.04f, 0.06f, 0.65f);
			CardBorder = FLinearColor(0.2f, 0.22f, 0.28f, 0.5f);
		}

		DrawRect(CardBg, CardX, CardY, CardW, CardH);
		DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);

		if (bHovered)
		{
			DrawRect(FLinearColor(0.3f, 0.85f, 1.0f), CardX, CardY, 5.0f, CardH);
		}

		// Hotkey badge [ 1 / 2 / 3 / 4 ] (基于当前可见槽位，方便直接按数字键触发)
		const float BadgeW = 28.0f;
		const float BadgeH = 22.0f;
		const float BadgeX = CardX + 8.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		DrawRect(bCanChoose ? (bHovered ? FLinearColor(0.2f, 0.6f, 0.95f) : FLinearColor(0.12f, 0.18f, 0.28f)) : FLinearColor(0.08f, 0.09f, 0.12f), BadgeX, BadgeY, BadgeW, BadgeH);
		DrawText(FString::Printf(TEXT("[%d]"), SlotIdx + 1), bCanChoose ? (bHovered ? FLinearColor::White : FLinearColor(0.85f, 0.9f, 1.0f)) : FLinearColor(0.4f, 0.45f, 0.5f), BadgeX + 6.0f, BadgeY + 3.0f, nullptr, 0.8f);

		// Title Text
		FLinearColor TitleCol = bCanChoose ? (bHovered ? FLinearColor(1.0f, 0.9f, 0.4f) : FLinearColor::White) : FLinearColor(0.5f, 0.55f, 0.6f);
		DrawText(Choice.ChoiceText.ToString(), TitleCol, CardX + 44.0f, CardY + (CardH - 18.0f) * 0.5f, nullptr, 0.82f);

		// Category Pill / Status Badge on Right
		const float PillW = bCanChoose ? 92.0f : 175.0f;
		const float PillH = 20.0f;
		const float PillX = CardX + CardW - PillW - 8.0f;
		const float PillY = CardY + (CardH - PillH) * 0.5f;

		if (!bCanChoose)
		{
			DrawRect(FLinearColor(0.25f, 0.08f, 0.08f, 0.9f), PillX, PillY, PillW, PillH);
			DrawLine(PillX, PillY, PillX + PillW, PillY, FLinearColor(0.85f, 0.25f, 0.25f), 1.0f);
			DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, FLinearColor(0.85f, 0.25f, 0.25f), 1.0f);
			DrawText(DisabledReason, FLinearColor(1.0f, 0.45f, 0.45f), PillX + 6.0f, PillY + 3.0f, nullptr, 0.70f);
		}
		else
		{
			FString TagStr = TEXT("常规交涉");
			FLinearColor TagCol = FLinearColor(0.2f, 0.8f, 1.0f);
			if (Choice.bIsExit)
			{
				TagStr = TEXT("离开");
				TagCol = FLinearColor(0.6f, 0.7f, 0.8f);
			}
			else if (Choice.Channel == EInteractionChannel::Channel2_AttributeCheck)
			{
				TagStr = TEXT("属性数值检定");
				TagCol = FLinearColor(1.0f, 0.7f, 0.25f);
			}
			else if (Choice.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
			{
				TagStr = TEXT("三区段临界博弈");
				TagCol = FLinearColor(1.0f, 0.85f, 0.25f);
			}

			DrawRect(FLinearColor(0.08f, 0.12f, 0.2f, 0.9f), PillX, PillY, PillW, PillH);
			DrawLine(PillX, PillY, PillX + PillW, PillY, TagCol, 1.0f);
			DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, TagCol, 1.0f);
			DrawText(TagStr, TagCol, PillX + 6.0f, PillY + 3.0f, nullptr, 0.70f);
		}
	}

	// 3.3 Scrollbar & Navigation Arrows
	if (bNeedScrollBar)
	{
		const float TrackX = LeftColX + CardW + 6.0f;
		const float TrackY = CardsStartY;
		const float TrackW = ScrollBarW;
		const float TrackTotalH = MaxVisible * CardH + (MaxVisible - 1) * CardGap;

		// Up Arrow Button (▲)
		const float ArrowH = 18.0f;
		const float UpY = TrackY;
		DialogueScrollUpRect = FBox2D(FVector2D(TrackX, UpY), FVector2D(TrackX + TrackW, UpY + ArrowH));
		const bool bUpHovered = DialogueScrollUpRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollUp = (DialogueScrollOffset > 0);
		DrawRect(bUpHovered ? FLinearColor(0.18f, 0.35f, 0.6f, 0.95f) : FLinearColor(0.06f, 0.10f, 0.18f, 0.85f), TrackX, UpY, TrackW, ArrowH);
		DrawLine(TrackX, UpY, TrackX + TrackW, UpY, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawLine(TrackX, UpY + ArrowH, TrackX + TrackW, UpY + ArrowH, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawText(TEXT("▲"), bCanScrollUp ? FLinearColor(0.6f, 0.9f, 1.0f) : FLinearColor(0.3f, 0.35f, 0.4f), TrackX + 4.0f, UpY + 2.0f, nullptr, 0.72f);

		// Down Arrow Button (▼)
		const float DownY = TrackY + TrackTotalH - ArrowH;
		DialogueScrollDownRect = FBox2D(FVector2D(TrackX, DownY), FVector2D(TrackX + TrackW, DownY + ArrowH));
		const bool bDownHovered = DialogueScrollDownRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollDown = (DialogueScrollOffset < MaxScrollOffset);
		DrawRect(bDownHovered ? FLinearColor(0.18f, 0.35f, 0.6f, 0.95f) : FLinearColor(0.06f, 0.10f, 0.18f, 0.85f), TrackX, DownY, TrackW, ArrowH);
		DrawLine(TrackX, DownY, TrackX + TrackW, DownY, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawLine(TrackX, DownY + ArrowH, TrackX + TrackW, DownY + ArrowH, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawText(TEXT("▼"), bCanScrollDown ? FLinearColor(0.6f, 0.9f, 1.0f) : FLinearColor(0.3f, 0.35f, 0.4f), TrackX + 4.0f, DownY + 2.0f, nullptr, 0.72f);

		// Middle Track & Draggable Thumb Indicator
		const float MidTrackY = UpY + ArrowH + 2.0f;
		const float MidTrackH = DownY - MidTrackY - 2.0f;
		if (MidTrackH > 10.0f)
		{
			DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.7f), TrackX, MidTrackY, TrackW, MidTrackH);

			const float ThumbH = FMath::Max(18.0f, (float)MaxVisible / (float)TotalChoices * MidTrackH);
			const float ThumbTravel = MidTrackH - ThumbH;
			const float ThumbOffsetRatio = MaxScrollOffset > 0 ? ((float)DialogueScrollOffset / (float)MaxScrollOffset) : 0.0f;
			const float ThumbY = MidTrackY + (ThumbOffsetRatio * ThumbTravel);

			DrawRect(FLinearColor(0.25f, 0.65f, 0.95f, 0.85f), TrackX + 2.0f, ThumbY, TrackW - 4.0f, ThumbH);
			DrawLine(TrackX + 2.0f, ThumbY, TrackX + TrackW - 2.0f, ThumbY, FLinearColor(0.6f, 0.9f, 1.0f), 1.0f);
		}
	}

	// ==============================================================
	// 4. Right Column: Transparent Negotiation Dashboard & Inventory (Width: 436px)
	// ==============================================================
	const float RightColX = LeftColX + LeftColW + 16.0f;
	const float RightColW = ModalW - LeftColW - 44.0f;
	const float DashY = ModalY + 40.0f;
	const float DashH = 264.0f;

	DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.95f), RightColX, DashY, RightColW, DashH);
	DrawLine(RightColX, DashY, RightColX + RightColW, DashY, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX, DashY + DashH, RightColX + RightColW, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX, DashY, RightColX, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX + RightColW, DashY, RightColX + RightColW, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);

	bool bGateCleared = (ActiveNode && (ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")) || ActiveNode->NodeID == FName(TEXT("ThreatenSuccess"))));

	if (bGateCleared)
	{
		DrawText(TEXT("【哨卡通行许可生效中】"), FLinearColor(0.35f, 1.0f, 0.5f, 0.95f), RightColX + 12.0f, DashY + 12.0f, nullptr, 0.92f);
		DrawText(TEXT("✔ 守卫已核准通行信物或被施压屈服。"), FLinearColor(0.85f, 0.95f, 1.0f), RightColX + 12.0f, DashY + 38.0f, nullptr, 0.8f);
		DrawText(TEXT("✔ 北门大门已降下防线，北境荒原无阻碍通行。"), FLinearColor(0.85f, 0.95f, 1.0f), RightColX + 12.0f, DashY + 58.0f, nullptr, 0.8f);
		DrawText(TEXT("• 提示：您可以随时按 [Esc] 或点击 [✕ 关闭] 继续冒险。"), FLinearColor(0.55f, 0.85f, 1.0f), RightColX + 12.0f, DashY + 84.0f, nullptr, 0.78f);
	}
	else
	{
		DrawText(TEXT("【三区段透明博弈看板】 (防S/L确定性掷骰)"), FLinearColor(0.4f, 0.8f, 1.0f, 0.95f), RightColX + 12.0f, DashY + 8.0f, nullptr, 0.85f);

		// Key Inventory Item Snapshot
		FString HeldStr = TEXT("• 关键信物: 空 (可拾取地面短剑或烛台)");
		FLinearColor HeldColor(0.65f, 0.7f, 0.75f);
		UWorld* World = GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
				{
					bool bHasCandle = false;
					bool bHasDagger = false;
					for (const FItemStack& S : Inv->Stacks)
					{
						if (S.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
						if (S.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
					}

					if (bHasCandle)
					{
						HeldStr = TEXT("• 关键信物: 【领主银质烛台】(致命把柄 -30 门槛)");
						HeldColor = FLinearColor(1.0f, 0.85f, 0.25f);
					}
					else if (bHasDagger)
					{
						HeldStr = TEXT("• 关键信物: 【古铜短剑】(自卫兵刃 +10 威慑)");
						HeldColor = FLinearColor(0.35f, 0.9f, 1.0f);
					}
				}
			}
		}
		DrawText(HeldStr, HeldColor, RightColX + 12.0f, DashY + 28.0f, nullptr, 0.78f);

		if (bHasNegotiationResult && LatestNegotiationResult.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
		{
			// Visual Probability Progress Bar
			const float BarX = RightColX + 12.0f;
			const float BarY = DashY + 52.0f;
			const float BarW = 280.0f;
			const float BarH = 14.0f;
			const float FilledW = BarW * FMath::Clamp(LatestNegotiationResult.SuccessProbability, 0.0f, 1.0f);

			DrawRect(FLinearColor(0.08f, 0.10f, 0.15f), BarX, BarY, BarW, BarH);

			FLinearColor FillCol = FLinearColor(0.3f, 1.0f, 0.45f);
			if (LatestNegotiationResult.SuccessProbability < 0.4f)
			{
				FillCol = FLinearColor(1.0f, 0.3f, 0.3f);
			}
			else if (LatestNegotiationResult.SuccessProbability < 0.75f)
			{
				FillCol = FLinearColor(1.0f, 0.8f, 0.25f);
			}

			if (FilledW > 0.f)
			{
				DrawRect(FillCol, BarX, BarY, FilledW, BarH);
			}
			DrawLine(BarX, BarY, BarX + BarW, BarY, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);
			DrawLine(BarX, BarY + BarH, BarX + BarW, BarY + BarH, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);

			const FString ProbStr = FString::Printf(TEXT("胜率: %.0f%%"), LatestNegotiationResult.SuccessProbability * 100.0f);
			DrawText(ProbStr, FillCol, BarX + BarW + 10.0f, BarY + 1.0f, nullptr, 0.88f);

			const FString MathStr1 = FString::Printf(TEXT("门槛公式: T = 基础(60) + 特质(-10) - 把柄 = %d"), LatestNegotiationResult.FinalThreshold);
			const FString MathStr2 = FString::Printf(TEXT("差值判定: Δ = 玩家技能 - 门槛 = %+d"), LatestNegotiationResult.DeltaNorm);
			DrawText(MathStr1, FLinearColor(0.82f, 0.88f, 0.96f), RightColX + 12.0f, DashY + 74.0f, nullptr, 0.78f);
			DrawText(MathStr2, FLinearColor(0.82f, 0.88f, 0.96f), RightColX + 12.0f, DashY + 92.0f, nullptr, 0.78f);
		}
		else
		{
			DrawText(TEXT("• 动态博弈机制：综合基础门槛、NPC特质修正与递交信物加权。"),
				FLinearColor(0.7f, 0.8f, 0.9f), RightColX + 12.0f, DashY + 54.0f, nullptr, 0.75f);
			DrawText(TEXT("• 探索提示：拾取地面【领主银质烛台】递交，可直接触发绝对稳过区！"),
				FLinearColor(1.0f, 0.85f, 0.35f), RightColX + 12.0f, DashY + 74.0f, nullptr, 0.78f);
			DrawText(TEXT("• 增量原则：常规询问秒级放行；凭证出示直接触发节点跃迁并刷新对白。"),
				FLinearColor(0.6f, 0.72f, 0.85f), RightColX + 12.0f, DashY + 94.0f, nullptr, 0.75f);
		}
	}

	// 5. Footer Navigation Hint (With Scroll Tip, safely below option cards)
	DrawText(TEXT("• 点击卡片或按键 [1/2/3/4] 执行 | 滚轮翻页 [滚轮/▲▼] | 选择离开或点击右上角 [✕ 关闭] 恢复自由移动"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + 20.0f, ModalY + ModalH - 20.0f, nullptr, 0.75f);
}

void ACWHUD::ToggleInventory()
{
	if (bIsInventoryActive)
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void ACWHUD::OpenInventory()
{
	if (bIsDialogueActive)
	{
		return;
	}

	bIsInventoryActive = true;
	bCloseButtonHovered = false;

	// Seamless inventory modal - world ticks smoothly without pause stutter

	if (APlayerController* PC = GetOwningPlayerController())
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

void ACWHUD::DropInventoryItem(int32 ItemIndex)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FItemStack DroppedStack = Inv->Stacks[ItemIndex];
	const FName ItemID = DroppedStack.ItemID;
	const bool bStolen = DroppedStack.bIsStolen;
	const FName OriginalOwner = DroppedStack.OriginalOwnerID;

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// 1. Perform transaction via single-writer WorldSimulation
	const FName GroundContainerID(TEXT("Ground"));
	const bool bTransferred = GM->WorldSimulation->MoveItem(PlayerInvID, GroundContainerID, ItemID, 1, false, FName(TEXT("Player")));
	if (!bTransferred)
	{
		UE_LOG(LogCW, Warning, TEXT("[Inventory] MoveItem rejected dropping %s"), *ItemID.ToString());
		return;
	}

	// 2. Spawn physical item actor into world with physics launch
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector SpawnLoc = Pawn->GetActorLocation() + (Forward * 85.0f) + FVector(0.f, 0.f, 25.0f);
	const FVector LaunchVel = (Forward * 260.0f) + FVector(0.f, 0.f, 160.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACWItemActor* DroppedActor = World->SpawnActor<ACWItemActor>(ACWItemActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (DroppedActor)
	{
		DroppedActor->ItemUniqueId = ItemID;
		DroppedActor->Count = 1;
		DroppedActor->bIsStolen = bStolen;
		DroppedActor->OriginalOwnerID = OriginalOwner;

		if (ItemID == FName(TEXT("Item_Bronze_Dagger")))
		{
			DroppedActor->DisplayName = FText::FromString(TEXT("古铜短剑"));
		}
		else if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
		{
			DroppedActor->DisplayName = FText::FromString(TEXT("领主银质烛台"));
		}
		else if (ItemID == FName(TEXT("Item_Woodcutter_Axe")))
		{
			DroppedActor->DisplayName = FText::FromString(TEXT("木工伐木斧"));
		}
		else
		{
			DroppedActor->DisplayName = FText::FromName(ItemID);
		}

		DroppedActor->DropFrom(SpawnLoc, LaunchVel);
	}

	// 3. Recalculate carry weight & update movement constraints
	USpecialStatsComponent* Stats = Pawn->FindComponentByClass<USpecialStatsComponent>();
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	ACWCharacter* AIChar = Cast<ACWCharacter>(Pawn);
	if (AIChar)
	{
		AIChar->UpdateMovementConstraints();
	}

	UE_LOG(LogCW, Log, TEXT("[Inventory] Player dropped 1x %s into world at %s. New carry weight: %.1f kg"),
		*ItemID.ToString(), *SpawnLoc.ToString(), Stats ? Stats->CurrentCarryWeight : 0.f);
}

void ACWHUD::UseInventoryItem(int32 ItemIndex)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FItemStack StackToUse = Inv->Stacks[ItemIndex];
	const FName ItemID = StackToUse.ItemID;

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	USpecialStatsComponent* Stats = Pawn->FindComponentByClass<USpecialStatsComponent>();
	if (!Stats)
	{
		return;
	}

	// 1. Check consumable type and apply status effect
	bool bConsumed = false;
	FString ConsumedMsg;

	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")))
	{
		const float MaxHP = Stats->GetMaxHealth();
		if (Stats->CurrentHealth >= MaxHP)
		{
			ShowNotification(TEXT("【使用提示】生命值已处于满值状态，无需饮用药水。"), FLinearColor(1.0f, 0.85f, 0.3f), 3.0f);
			return;
		}

		const float HealAmount = 50.0f;
		Stats->CurrentHealth = FMath::Clamp(Stats->CurrentHealth + HealAmount, 0.0f, MaxHP);
		bConsumed = true;
		ConsumedMsg = FString::Printf(TEXT("【药剂使用】饮用了金创药水，恢复了 %.0f 点生命值！(当前 HP: %.0f/%.0f)"), HealAmount, Stats->CurrentHealth, MaxHP);

		AddFloatingDamage(HealAmount, true, Pawn->GetActorLocation() + FVector(0.f, 0.f, 40.0f));
	}
	else if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		const float MaxAP = Stats->GetMaxActionPoints();
		if (Stats->CurrentActionPoints >= MaxAP)
		{
			ShowNotification(TEXT("【使用提示】行动力处于充沛状态，无需进食。"), FLinearColor(1.0f, 0.85f, 0.3f), 3.0f);
			return;
		}

		const float RestoreAmount = 40.0f;
		Stats->CurrentActionPoints = FMath::Clamp(Stats->CurrentActionPoints + RestoreAmount, 0.0f, MaxAP);
		bConsumed = true;
		ConsumedMsg = FString::Printf(TEXT("【补给食用】食用了干粮便当，补充了 %.0f 点行动力！(当前 AP: %.0f/%.0f)"), RestoreAmount, Stats->CurrentActionPoints, MaxAP);
	}
	else
	{
		ShowNotification(FString::Printf(TEXT("【使用提示】%s 不是可直接消耗的物品。"), *ItemID.ToString()), FLinearColor(0.8f, 0.8f, 0.8f), 3.0f);
		return;
	}

	if (bConsumed)
	{
		// Deduct 1 item stack from single-writer simulation
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, ItemID, 1);

		// Recalculate carry weight
		if (FItemStackContainer* UpdatedInv = GM->WorldState->Containers.Find(PlayerInvID))
		{
			Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
		}

		if (ACWCharacter* AIChar = Cast<ACWCharacter>(Pawn))
		{
			AIChar->UpdateMovementConstraints();
		}

		ShowNotification(ConsumedMsg, FLinearColor(0.25f, 1.0f, 0.45f), 4.5f);
		UE_LOG(LogCW, Log, TEXT("[Inventory] Player consumed 1x %s. %s"), *ItemID.ToString(), *ConsumedMsg);
	}
}

void ACWHUD::CloseInventory()
{
	bIsInventoryActive = false;
	bCloseButtonHovered = false;

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
	}

	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::DrawCharacterInventoryModal(float ScreenWidth, float ScreenHeight)
{
	const float ModalW = 940.0f;
	const float ModalH = 520.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.70f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.05f, 0.085f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Outer borders
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);

	// 1. Header Banner
	const float HeaderH = 40.0f;
	DrawRect(FLinearColor(0.06f, 0.10f, 0.18f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, FLinearColor(0.25f, 0.6f, 0.9f, 0.8f), 1.5f);

	DrawText(TEXT("【角色属性档案与行囊清单】 (SPECIAL System & Carry Weight)"),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 10.0f, nullptr, 1.05f);

	// Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 7.0f;
	CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bCloseButtonHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.9f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.8f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 关闭 [I/Esc]"), FLinearColor::White, CloseX + 8.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Fetch Player Stats & Inventory
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	USpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<USpecialStatsComponent>() : nullptr;

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FItemStackContainer* Inv = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))) : nullptr;

	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	// 2. Left Column: SPECIAL Attributes & Survival Derived Stats (Width: 420px)
	const float LeftX = ModalX + 18.0f;
	const float LeftW = 420.0f;
	const float BodyY = ModalY + 52.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.92f), LeftX, BodyY, LeftW, 420.0f);
	DrawLine(LeftX, BodyY, LeftX + LeftW, BodyY, FLinearColor(0.2f, 0.45f, 0.7f, 0.5f), 1.0f);

	float CurY = BodyY + 10.0f;
	DrawText(TEXT("◆ SPECIAL 核心属性与生存衍生"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.95f);
	CurY += 24.0f;

	if (Stats)
	{
		DrawText(FString::Printf(TEXT("• 角色等级: Lv.%d   |   经验值: %d / %d   |   未分配点数: %d"),
			Stats->CharacterLevel, Stats->CurrentXP, Stats->CharacterLevel * 100, Stats->UnassignedSkillPoints),
			FLinearColor(1.0f, 0.9f, 0.45f), LeftX + 12.0f, CurY, nullptr, 0.82f);
		CurY += 22.0f;

		// Attribute rows
		const FString AttrStr1 = FString::Printf(TEXT("[S] 力量: %2d  ->  近战伤害 +%.0f  |  负重上限 +%.0f kg"), Stats->Strength, Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight());
		const FString AttrStr2 = FString::Printf(TEXT("[P] 感知: %2d  ->  高敏侦测精度 & 察觉力"), Stats->Perception);
		const FString AttrStr3 = FString::Printf(TEXT("[E] 耐力: %2d  ->  生命上限: %.0f HP"), Stats->Endurance, Stats->GetMaxHealth());
		const FString AttrStr4 = FString::Printf(TEXT("[C] 魅力: %2d  ->  基础口才: %d  |  议价: %d"), Stats->Charisma, Stats->GetSpeech(), Stats->GetBarter());
		const FString AttrStr5 = FString::Printf(TEXT("[I] 智力: %2d  ->  升级技能点倍率 & 战术推演"), Stats->Intelligence);
		const FString AttrStr6 = FString::Printf(TEXT("[A] 敏捷: %2d  ->  行动力 AP: %.0f  |  潜行: %d"), Stats->Agility, Stats->GetMaxActionPoints(), Stats->GetSneak());
		const FString AttrStr7 = FString::Printf(TEXT("[L] 幸运: %2d  ->  暴击率: %.1f%%  |  防S/L投骰加成"), Stats->Luck, Stats->GetCriticalChance());

		const TCHAR* Attrs[] = { *AttrStr1, *AttrStr2, *AttrStr3, *AttrStr4, *AttrStr5, *AttrStr6, *AttrStr7 };
		for (int32 i = 0; i < 7; ++i)
		{
			DrawText(Attrs[i], FLinearColor(0.85f, 0.9f, 0.95f), LeftX + 12.0f, CurY, nullptr, 0.78f);
			CurY += 19.0f;
		}

		CurY += 8.0f;
		DrawLine(LeftX + 12.0f, CurY, LeftX + LeftW - 12.0f, CurY, FLinearColor(0.2f, 0.4f, 0.6f, 0.4f), 1.0f);
		CurY += 10.0f;

		// Carry Weight Meter
		const float MaxW = Stats->GetMaxCarryWeight();
		const float CurW = Stats->CurrentCarryWeight;
		const bool bOver = Stats->IsOverencumbered();

		DrawText(TEXT("◆ 角色负重状态 (Carry Weight)"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.88f);
		CurY += 20.0f;

		const float BarX = LeftX + 12.0f;
		const float BarW = 280.0f;
		const float BarH = 14.0f;
		const float Ratio = FMath::Clamp(CurW / FMath::Max(1.0f, MaxW), 0.0f, 1.0f);

		DrawRect(FLinearColor(0.08f, 0.1f, 0.15f), BarX, CurY, BarW, BarH);
		DrawRect(bOver ? FLinearColor(1.0f, 0.25f, 0.25f) : FLinearColor(0.3f, 0.85f, 0.45f), BarX, CurY, BarW * Ratio, BarH);
		DrawLine(BarX, CurY, BarX + BarW, CurY, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);
		DrawLine(BarX, CurY + BarH, BarX + BarW, CurY + BarH, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);

		const FString WeightStr = FString::Printf(TEXT("%.1f / %.1f kg"), CurW, MaxW);
		DrawText(WeightStr, FLinearColor::White, BarX + BarW + 10.0f, CurY - 1.0f, nullptr, 0.82f);
		CurY += 22.0f;

		if (bOver)
		{
			DrawText(TEXT("【已超重！移动降为步行 · 禁止起跳 (按[R]可丢弃)】"), FLinearColor(1.0f, 0.35f, 0.35f), LeftX + 12.0f, CurY, nullptr, 0.78f);
		}
		else
		{
			DrawText(TEXT("【负重健康 · 动作自如 · 全速奔跑】"), FLinearColor(0.4f, 1.0f, 0.55f), LeftX + 12.0f, CurY, nullptr, 0.78f);
		}
		CurY += 24.0f;

		// Bounty Status
		int32 GuardBounty = 0;
		if (GM && GM->WorldState)
		{
			if (int32* BVal = GM->WorldState->BountyLedger.Find(FName(TEXT("Player"))))
			{
				GuardBounty = *BVal;
			}
		}

		if (GuardBounty > 0)
		{
			DrawText(FString::Printf(TEXT("【通缉状态 · 守卫悬赏: %d 金币 (遇哨卫盘查)】"), GuardBounty),
				FLinearColor(1.0f, 0.3f, 0.3f), LeftX + 12.0f, CurY, nullptr, 0.85f);
		}
		else
		{
			DrawText(TEXT("【全城清白之身 · 无犯罪悬赏登记】"), FLinearColor(0.45f, 0.9f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.82f);
		}
	}

	// 3. Right Column: Inventory Items List (Width: 460px)
	const float RightX = LeftX + LeftW + 18.0f;
	const float RightW = ModalW - LeftW - 54.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.92f), RightX, BodyY, RightW, 420.0f);
	DrawLine(RightX, BodyY, RightX + RightW, BodyY, FLinearColor(0.2f, 0.45f, 0.7f, 0.5f), 1.0f);

	float ItemY = BodyY + 10.0f;
	DrawText(TEXT("◆ 随身物品清单 (Player_Inventory)"), FLinearColor(0.35f, 0.85f, 1.0f), RightX + 12.0f, ItemY, nullptr, 0.95f);
	ItemY += 24.0f;

	InventoryDropButtonRects.Empty();
	InventoryUseButtonRects.Empty();

	if (Inv && Inv->Stacks.Num() > 0)
	{
		InventoryUseButtonRects.Init(FBox2D(), Inv->Stacks.Num());

		for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = Inv->Stacks[i];
			const float RowH = 36.0f;
			const float RowX = RightX + 8.0f;
			const float RowW = RightW - 16.0f;

			const bool bItemHovered = (HoveredDropItemIndex == i || HoveredUseItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.06f, 0.11f, 0.18f, 0.95f) : FLinearColor(0.04f, 0.07f, 0.12f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
			}

			FString ItemNameStr = Stack.ItemID.ToString();
			if (Stack.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { ItemNameStr = TEXT("古铜短剑"); }
			else if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { ItemNameStr = TEXT("领主银质烛台"); }
			else if (Stack.ItemID == FName(TEXT("Item_Woodcutter_Axe"))) { ItemNameStr = TEXT("木工伐木斧"); }
			else if (Stack.ItemID == FName(TEXT("Item_GoldCoin")) || Stack.ItemID == FName(TEXT("item_gold_coin"))) { ItemNameStr = TEXT("流通金币"); }
			else if (Stack.ItemID == FName(TEXT("Item_Potion_Health")) || Stack.ItemID == FName(TEXT("item_potion_health"))) { ItemNameStr = TEXT("金创药水"); }
			else if (Stack.ItemID == FName(TEXT("Item_Ration")) || Stack.ItemID == FName(TEXT("item_ration"))) { ItemNameStr = TEXT("干粮便当"); }
			else if (Stack.ItemID == FName(TEXT("Item_PassagePermit"))) { ItemNameStr = TEXT("北门通行手谕"); }
			else if (Stack.ItemID == FName(TEXT("Item_GateKey")) || Stack.ItemID == FName(TEXT("item_chest_key"))) { ItemNameStr = TEXT("哨卡/木箱钥匙"); }

			const FString NameLabel = FString::Printf(TEXT("• %s  x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, FLinearColor::White, RowX + 8.0f, ItemY + 9.0f, nullptr, 0.85f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg | %d 金币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			DrawText(DetailLabel, FLinearColor(0.7f, 0.8f, 0.9f), RowX + 175.0f, ItemY + 10.0f, nullptr, 0.78f);

			// Interactive Drop Button [丢弃] on the far right
			const float DropBtnW = 56.0f;
			const float DropBtnH = 24.0f;
			const float DropBtnX = RowX + RowW - DropBtnW - 8.0f;
			const float DropBtnY = ItemY + 6.0f;

			InventoryDropButtonRects.Add(FBox2D(FVector2D(DropBtnX, DropBtnY), FVector2D(DropBtnX + DropBtnW, DropBtnY + DropBtnH)));

			const bool bDropHovered = (HoveredDropItemIndex == i);
			const FLinearColor DropBtnBgCol = bDropHovered ? FLinearColor(0.85f, 0.32f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			DrawRect(DropBtnBgCol, DropBtnX, DropBtnY, DropBtnW, DropBtnH);
			DrawLine(DropBtnX, DropBtnY, DropBtnX + DropBtnW, DropBtnY, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			DrawLine(DropBtnX, DropBtnY + DropBtnH, DropBtnX + DropBtnW, DropBtnY + DropBtnH, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			DrawText(TEXT("丢弃"), FLinearColor::White, DropBtnX + 14.0f, DropBtnY + 5.0f, nullptr, 0.78f);

			float LeftAnchorX = DropBtnX;

			// Interactive Use Button [使用] for consumables
			const bool bIsConsumable = (Stack.ItemID == FName(TEXT("Item_Potion_Health")) ||
				Stack.ItemID == FName(TEXT("item_potion_health")) ||
				Stack.ItemID == FName(TEXT("Item_Ration")) ||
				Stack.ItemID == FName(TEXT("item_ration")));

			if (bIsConsumable)
			{
				const float UseBtnW = 56.0f;
				const float UseBtnH = 24.0f;
				const float UseBtnX = DropBtnX - UseBtnW - 6.0f;
				const float UseBtnY = ItemY + 6.0f;

				InventoryUseButtonRects[i] = FBox2D(FVector2D(UseBtnX, UseBtnY), FVector2D(UseBtnX + UseBtnW, UseBtnY + UseBtnH));

				const bool bUseHovered = (HoveredUseItemIndex == i);
				const FLinearColor UseBtnBgCol = bUseHovered ? FLinearColor(0.2f, 0.75f, 0.35f, 0.95f) : FLinearColor(0.12f, 0.45f, 0.22f, 0.85f);
				DrawRect(UseBtnBgCol, UseBtnX, UseBtnY, UseBtnW, UseBtnH);
				DrawLine(UseBtnX, UseBtnY, UseBtnX + UseBtnW, UseBtnY, FLinearColor(0.35f, 0.9f, 0.45f, 0.5f), 1.0f);
				DrawLine(UseBtnX, UseBtnY + UseBtnH, UseBtnX + UseBtnW, UseBtnY + UseBtnH, FLinearColor(0.35f, 0.9f, 0.45f, 0.5f), 1.0f);
				DrawText(TEXT("使用"), FLinearColor::White, UseBtnX + 14.0f, UseBtnY + 5.0f, nullptr, 0.78f);

				LeftAnchorX = UseBtnX;
			}

			// Stolen Badge (to the left of the use/drop buttons)
			if (Stack.bIsStolen)
			{
				const float BadgeW = 76.0f;
				const float BadgeH = 22.0f;
				const float BadgeX = LeftAnchorX - BadgeW - 8.0f;
				const float BadgeY = ItemY + 7.0f;

				DrawRect(FLinearColor(0.7f, 0.15f, 0.15f, 0.9f), BadgeX, BadgeY, BadgeW, BadgeH);
				DrawText(TEXT("[红标赃物]"), FLinearColor::White, BadgeX + 6.0f, BadgeY + 4.0f, nullptr, 0.72f);
			}

			ItemY += RowH + 6.0f;
		}
	}
	else
	{
		DrawText(TEXT("(行囊中空空如也，可在场景中准心对准物品按 [E] 拾取)"),
			FLinearColor(0.6f, 0.65f, 0.7f), RightX + 16.0f, ItemY + 20.0f, nullptr, 0.8f);
	}

	// 4. Footer Hint
	DrawText(TEXT("• 提示: 点击物品右侧 [丢弃] 可将其掷回现实场景 | 移动时按 [R] 快捷抛掷 | 点击右上角 [✕ 关闭] 或按 [I/Esc] 恢复自由移动"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + 20.0f, ModalY + ModalH - 18.0f, nullptr, 0.75f);
}

void ACWHUD::AddFloatingDamage(float InDamage, bool bInCrit, const FVector& InWorldLoc)
{
	FFloatingDamage NewDmg;
	NewDmg.Damage = InDamage;
	NewDmg.bCritical = bInCrit;
	NewDmg.WorldLocation = InWorldLoc;
	NewDmg.RemainingLife = 0.9f;
	ActiveFloatingDamages.Add(NewDmg);
}

void ACWHUD::DrawCombatHUD(float ScreenWidth, float ScreenHeight)
{
	if (HitMarkerTimer > 0.0f)
	{
		HitMarkerTimer -= 0.016f;
	}

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
	if (!PlayerChar || !PlayerChar->SpecialStats)
	{
		return;
	}

	USpecialStatsComponent* Stats = PlayerChar->SpecialStats;
	const float HP = Stats->CurrentHealth;
	const float MaxHP = Stats->GetMaxHealth();
	const float AP = Stats->CurrentActionPoints;
	const float MaxAP = Stats->GetMaxActionPoints();

	// 1. Player Status Bars (Bottom-Left, positioned cleanly above controls card)
	const float BarLeft = 24.0f;
	const float BarTop = ScreenHeight - 292.0f;
	const float BarWidth = 280.0f;
	const float HPBarHeight = 13.0f;
	const float StatBarHeight = 10.0f;

	// HP Bar Frame & Fill
	DrawRect(FLinearColor(0.04f, 0.05f, 0.08f, 0.85f), BarLeft, BarTop, BarWidth, HPBarHeight);
	float HPPercent = FMath::Clamp(HP / FMath::Max(1.0f, MaxHP), 0.0f, 1.0f);
	DrawRect(FLinearColor(0.85f, 0.15f, 0.15f, 0.9f), BarLeft, BarTop, BarWidth * HPPercent, HPBarHeight);
	DrawLine(BarLeft, BarTop, BarLeft + BarWidth, BarTop, FLinearColor(1.0f, 0.3f, 0.3f, 0.6f), 1.0f);
	DrawLine(BarLeft, BarTop + HPBarHeight, BarLeft + BarWidth, BarTop + HPBarHeight, FLinearColor(1.0f, 0.3f, 0.3f, 0.6f), 1.0f);
	DrawText(FString::Printf(TEXT("生命值: %d / %d"), FMath::RoundToInt(HP), FMath::RoundToInt(MaxHP)), FLinearColor::White, BarLeft + 8.0f, BarTop + 0.0f, nullptr, 0.70f);

	// AP Bar Frame & Fill
	const float APTop = BarTop + HPBarHeight + 3.0f;
	DrawRect(FLinearColor(0.04f, 0.05f, 0.08f, 0.85f), BarLeft, APTop, BarWidth, StatBarHeight);
	float APPercent = FMath::Clamp(AP / FMath::Max(1.0f, MaxAP), 0.0f, 1.0f);
	DrawRect(FLinearColor(0.18f, 0.78f, 0.35f, 0.9f), BarLeft, APTop, BarWidth * APPercent, StatBarHeight);
	DrawText(FString::Printf(TEXT("行动点(AP): %d / %d"), FMath::RoundToInt(AP), FMath::RoundToInt(MaxAP)), FLinearColor::White, BarLeft + 8.0f, APTop - 1.0f, nullptr, 0.65f);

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

	const float StamTop = APTop + StatBarHeight + 3.0f;
	DrawRect(FLinearColor(0.04f, 0.05f, 0.08f, 0.85f), BarLeft, StamTop, BarWidth, StatBarHeight);
	float StamPct = FMath::Clamp(CurrentStamina / FMath::Max(1.0f, MaxStam), 0.0f, 1.0f);
	DrawRect(FLinearColor(0.15f, 0.75f, 0.25f, 0.95f), BarLeft, StamTop, BarWidth * StamPct, StatBarHeight);
	DrawText(FString::Printf(TEXT("精力值: %d / %d"), FMath::RoundToInt(CurrentStamina), FMath::RoundToInt(MaxStam)), FLinearColor::White, BarLeft + 8.0f, StamTop - 1.0f, nullptr, 0.65f);

	// Souls Poise Bar (架势条/韧性)
	const float PoiseTop = StamTop + StatBarHeight + 3.0f;
	DrawRect(FLinearColor(0.04f, 0.05f, 0.08f, 0.85f), BarLeft, PoiseTop, BarWidth, StatBarHeight);
	float PoisePct = FMath::Clamp(CurrentPoise / FMath::Max(1.0f, MaxPoiseVal), 0.0f, 1.0f);
	FLinearColor PoiseFill = (CurrentPoise <= 25.0f) ? FLinearColor(1.0f, 0.25f, 0.2f, 0.95f) : FLinearColor(0.95f, 0.75f, 0.2f, 0.9f);
	DrawRect(PoiseFill, BarLeft, PoiseTop, BarWidth * PoisePct, StatBarHeight);
	DrawText(FString::Printf(TEXT("架势韧性: %d / %d"), FMath::RoundToInt(CurrentPoise), FMath::RoundToInt(MaxPoiseVal)), FLinearColor::White, BarLeft + 8.0f, PoiseTop - 1.0f, nullptr, 0.65f);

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
	DrawText(StateBadge, StateCol, BarLeft + BarWidth + 12.0f, StamTop - 4.0f, nullptr, 0.80f);

	// 2. Focused or Combat NPC Health Bar (Top Center, below Compass)
	ACWNPCCharacter* TargetNPC = CurrentDialogueNPC;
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
		const float EnemyBarTop = CompassTopOffset + CompassHeight + 14.0f;

		DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyBarTop, EnemyBarWidth, EnemyBarHeight);
		float NPCPct = FMath::Clamp(NPCHP / FMath::Max(1.0f, NPCMaxHP), 0.0f, 1.0f);
		FLinearColor NPCHitCol = TargetNPC->IsDead() ? FLinearColor(0.35f, 0.35f, 0.35f, 0.9f) : FLinearColor(0.9f, 0.25f, 0.2f, 0.9f);
		DrawRect(NPCHitCol, EnemyBarLeft, EnemyBarTop, EnemyBarWidth * NPCPct, EnemyBarHeight);
		DrawLine(EnemyBarLeft, EnemyBarTop, EnemyBarLeft + EnemyBarWidth, EnemyBarTop, FLinearColor(0.8f, 0.4f, 0.4f, 0.6f), 1.0f);

		FString NameStr = TargetNPC->DisplayName.IsEmpty() ? TargetNPC->NPCID.ToString() : TargetNPC->DisplayName.ToString();
		FString NPCText = FString::Printf(TEXT("%s [%d/%d]"), *NameStr, FMath::RoundToInt(NPCHP), FMath::RoundToInt(NPCMaxHP));
		DrawText(NPCText, FLinearColor(1.0f, 0.95f, 0.85f, 1.0f), EnemyBarLeft + 10.0f, EnemyBarTop + 1.0f, nullptr, 0.75f);

		// Enemy Poise Bar (架势韧性条)
		if (TargetNPC->CombatComponent)
		{
			const float EnemyPoiseTop = EnemyBarTop + EnemyBarHeight + 2.0f;
			const float EnemyPoiseH = 5.0f;
			DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth, EnemyPoiseH);
			float NPCEnPoise = TargetNPC->CombatComponent->CurrentPoise;
			float NPCMaxPoise = TargetNPC->CombatComponent->MaxPoise;
			float EnPoisePct = FMath::Clamp(NPCEnPoise / FMath::Max(1.0f, NPCMaxPoise), 0.0f, 1.0f);
			DrawRect(FLinearColor(1.0f, 0.75f, 0.2f, 0.9f), EnemyBarLeft, EnemyPoiseTop, EnemyBarWidth * EnPoisePct, EnemyPoiseH);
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
				DrawLine(ScreenPos.X - LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - LockSize, LockGold, 2.0f);
				DrawLine(ScreenPos.X, ScreenPos.Y - LockSize, ScreenPos.X + LockSize, ScreenPos.Y, LockGold, 2.0f);
				DrawLine(ScreenPos.X + LockSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + LockSize, LockGold, 2.0f);
				DrawLine(ScreenPos.X, ScreenPos.Y + LockSize, ScreenPos.X - LockSize, ScreenPos.Y, LockGold, 2.0f);
				DrawText(TEXT("◆ 锁定"), LockGold, ScreenPos.X - 18.0f, ScreenPos.Y - LockSize - 15.0f, nullptr, 0.72f);
			}
		}
	}

	// 3. Floating Damage Numbers
	for (int32 i = ActiveFloatingDamages.Num() - 1; i >= 0; --i)
	{
		FFloatingDamage& Dmg = ActiveFloatingDamages[i];
		Dmg.RemainingLife -= 0.016f;
		if (Dmg.RemainingLife <= 0.0f)
		{
			ActiveFloatingDamages.RemoveAt(i);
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
			DrawText(DmgStr, DmgColor, ScreenLoc.X - 20.0f, ScreenLoc.Y, nullptr, Dmg.bCritical ? 1.15f : 1.0f);
		}
	}
}

void ACWHUD::ShowNotification(const FString& Message, FLinearColor Color, float Duration)
{
	FCWHUDNotification Notif;
	Notif.Message = Message;
	Notif.Color = Color;
	Notif.RemainingTime = Duration;
	Notif.TotalDuration = Duration;

	if (ActiveNotifications.Num() >= 4)
	{
		ActiveNotifications.RemoveAt(0);
	}
	ActiveNotifications.Add(Notif);
}

void ACWHUD::DrawNotifications(float CenterX, float TopY)
{
	if (ActiveNotifications.Num() == 0 || !Canvas)
	{
		return;
	}

	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	float CurrentY = TopY;

	for (int32 i = ActiveNotifications.Num() - 1; i >= 0; --i)
	{
		FCWHUDNotification& Notif = ActiveNotifications[i];
		Notif.RemainingTime -= DeltaSeconds;

		if (Notif.RemainingTime <= 0.0f)
		{
			ActiveNotifications.RemoveAt(i);
			continue;
		}

		float Alpha = FMath::Clamp(Notif.RemainingTime / 0.4f, 0.0f, 1.0f);
		float Width = 560.0f;
		float Height = 34.0f;
		float BoxX = CenterX - (Width * 0.5f);

		// Background box
		DrawRect(FLinearColor(0.04f, 0.06f, 0.1f, 0.85f * Alpha), BoxX, CurrentY, Width, Height);

		// Accent left bar
		FLinearColor BarColor = Notif.Color;
		BarColor.A = Alpha;
		DrawRect(BarColor, BoxX, CurrentY, 5.0f, Height);

		// Notification Text
		FLinearColor TextColor = FLinearColor(0.95f, 0.95f, 0.95f, Alpha);
		DrawText(Notif.Message, TextColor, BoxX + 16.0f, CurrentY + 7.0f, nullptr, 1.05f);

		CurrentY += Height + 6.0f;
	}
}

void ACWHUD::OpenLooting(ACWNPCCharacter* InNPC)
{
	if (!InNPC) return;
	bIsLootingActive = true;
	CurrentLootingNPC = InNPC;
	HoveredLootItemIndex = -1;
	bLootTakeAllHovered = false;
	bLootCloseHovered = false;

	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsPauseMenuActive = false;

	if (APlayerController* PC = GetOwningPlayerController())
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

void ACWHUD::CloseLooting()
{
	bIsLootingActive = false;
	CurrentLootingNPC = nullptr;
	HoveredLootItemIndex = -1;
	bLootTakeAllHovered = false;
	bLootCloseHovered = false;
	LootItemButtonRects.Empty();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		MyPC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		MyPC->SetInputMode(InputMode);
	}
}

void ACWHUD::LootItem(int32 ItemIndex)
{
	if (!CurrentLootingNPC) return;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = GM->WorldState->Containers.Find(CorpseID);
	if (!CorpseCont || !CorpseCont->Stacks.IsValidIndex(ItemIndex)) return;

	FItemStack TargetStack = CorpseCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0) return;

	bool bOk = GM->WorldSimulation->MoveItem(
		CorpseID,
		FName(TEXT("Player_Inventory")),
		TargetStack.ItemID,
		TargetStack.Count,
		false,
		FName(TEXT("Player"))
	);

	if (bOk)
	{
		FString ItemName = TargetStack.ItemID.ToString();
		if (TargetStack.ItemID == FName(TEXT("Item_IronSword"))) { ItemName = TEXT("精钢直剑"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_GateKey"))) { ItemName = TEXT("哨卡通行手谕钥匙"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemName = TEXT("领地金币"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_Ration"))) { ItemName = TEXT("士兵干粮配给"); }

		ShowNotification(FString::Printf(TEXT("【战利品拾取】获得 %s x%d"), *ItemName, TargetStack.Count), FLinearColor(1.0f, 0.88f, 0.35f));

		if (APlayerController* PC = GetOwningPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
					}
				}
				PlayerChar->UpdateMovementConstraints();
			}
		}

		int32 RemainingCount = 0;
		for (const FItemStack& Stk : CorpseCont->Stacks)
		{
			if (Stk.Count > 0) RemainingCount++;
		}
		if (RemainingCount == 0)
		{
			ShowNotification(TEXT("【搜刮完成】尸体战利品已全部拾取！"), FLinearColor(0.3f, 1.0f, 0.45f));
			CloseLooting();
		}
	}
}

void ACWHUD::LootAllItems()
{
	if (!CurrentLootingNPC) return;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = GM->WorldState->Containers.Find(CorpseID);
	if (!CorpseCont) return;

	int32 TotalTaken = 0;
	TArray<FItemStack> StacksToMove = CorpseCont->Stacks;
	for (const FItemStack& Stk : StacksToMove)
	{
		if (Stk.Count > 0)
		{
			bool bOk = GM->WorldSimulation->MoveItem(
				CorpseID,
				FName(TEXT("Player_Inventory")),
				Stk.ItemID,
				Stk.Count,
				false,
				FName(TEXT("Player"))
			);
			if (bOk) TotalTaken++;
		}
	}

	if (TotalTaken > 0)
	{
		ShowNotification(TEXT("【全部搜刮】已将所有战利品转移至背包！"), FLinearColor(0.25f, 1.0f, 0.45f));

		if (APlayerController* PC = GetOwningPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
					}
				}
				PlayerChar->UpdateMovementConstraints();
			}
		}
	}

	CloseLooting();
}

void ACWHUD::DrawLootingModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentLootingNPC) return;

	const float ModalW = 560.0f;
	const float ModalH = 440.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.025f, 0.035f, 0.06f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Borders (Warm Gold Skyrim Theme)
	const FLinearColor GoldBorder(0.95f, 0.78f, 0.25f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header Banner
	const float HeaderH = 42.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.15f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	DrawText(FString::Printf(TEXT("【搜刮战利品 · %s】"), *CurrentLootingNPC->DisplayName.ToString()),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 11.0f, nullptr, 1.05f);

	// Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 8.0f;
	LootCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bLootCloseHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.95f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.85f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 关闭 [E/Esc]"), FLinearColor::White, CloseX + 6.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Fetch Corpse Items
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(CorpseID) : nullptr;

	LootItemButtonRects.Empty();
	float ItemY = ModalY + 54.0f;
	int32 ValidStackCount = 0;

	if (CorpseCont && CorpseCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < CorpseCont->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = CorpseCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 42.0f;
			const float RowX = ModalX + 16.0f;
			const float RowW = ModalW - 32.0f;

			const bool bItemHovered = (HoveredLootItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.18f, 0.15f, 0.06f, 0.95f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, GoldBorder, 1.2f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, GoldBorder, 1.2f);
			}

			FString ItemNameStr = Stack.ItemID.ToString();
			if (Stack.ItemID == FName(TEXT("Item_IronSword"))) { ItemNameStr = TEXT("精钢直剑 (近战长兵)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GateKey"))) { ItemNameStr = TEXT("关卡手谕钥匙 (关隘通行凭据)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemNameStr = TEXT("领地军饷金币 (通用货币)"); }
			else if (Stack.ItemID == FName(TEXT("Item_Ration"))) { ItemNameStr = TEXT("士兵野战干粮 (口粮补给)"); }

			const FString NameLabel = FString::Printf(TEXT("• %s   x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, bItemHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White, RowX + 12.0f, ItemY + 11.0f, nullptr, 0.90f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  |  %d 金币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			DrawText(DetailLabel, FLinearColor(0.8f, 0.85f, 0.95f), RowX + 270.0f, ItemY + 12.0f, nullptr, 0.80f);

			// Take Button [拾取]
			const float TakeBtnW = 64.0f;
			const float TakeBtnH = 26.0f;
			const float TakeBtnX = RowX + RowW - TakeBtnW - 8.0f;
			const float TakeBtnY = ItemY + 8.0f;

			LootItemButtonRects.Add(FBox2D(FVector2D(TakeBtnX, TakeBtnY), FVector2D(TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH)));

			const FLinearColor TakeBtnBgCol = bItemHovered ? FLinearColor(0.85f, 0.68f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			DrawRect(TakeBtnBgCol, TakeBtnX, TakeBtnY, TakeBtnW, TakeBtnH);
			DrawLine(TakeBtnX, TakeBtnY, TakeBtnX + TakeBtnW, TakeBtnY, GoldBorder, 1.0f);
			DrawLine(TakeBtnX, TakeBtnY + TakeBtnH, TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH, GoldBorder, 1.0f);
			DrawText(TEXT("拾取"), FLinearColor::White, TakeBtnX + 18.0f, TakeBtnY + 6.0f, nullptr, 0.80f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		DrawText(TEXT("(此尸体已被搜刮一空，未发现任何有价值的物品)"),
			FLinearColor(0.65f, 0.65f, 0.7f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 0.88f);
	}

	// Bottom Action Bar
	const float TakeAllW = 160.0f;
	const float TakeAllH = 34.0f;
	const float TakeAllX = ModalX + 16.0f;
	const float TakeAllY = ModalY + ModalH - TakeAllH - 12.0f;
	LootTakeAllButtonRect = FBox2D(FVector2D(TakeAllX, TakeAllY), FVector2D(TakeAllX + TakeAllW, TakeAllY + TakeAllH));

	const FLinearColor TakeAllBgCol = bLootTakeAllHovered ? FLinearColor(0.95f, 0.80f, 0.22f, 0.98f) : FLinearColor(0.12f, 0.24f, 0.38f, 0.90f);
	DrawRect(TakeAllBgCol, TakeAllX, TakeAllY, TakeAllW, TakeAllH);
	DrawLine(TakeAllX, TakeAllY, TakeAllX + TakeAllW, TakeAllY, GoldBorder, 1.5f);
	DrawLine(TakeAllX, TakeAllY + TakeAllH, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	DrawLine(TakeAllX, TakeAllY, TakeAllX, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	DrawLine(TakeAllX + TakeAllW, TakeAllY, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);

	DrawText(TEXT("[R] 全部拾取 (Take All)"), bLootTakeAllHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.9f, 0.45f),
		TakeAllX + 14.0f, TakeAllY + 9.0f, nullptr, 0.85f);

	// Footer Hint
	DrawText(TEXT("• 按 [R] 快捷全部拾取 · 点击单项右侧 [拾取] 装入行囊 · [E/Esc] 关闭搜刮窗口"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + TakeAllW + 28.0f, ModalY + ModalH - 22.0f, nullptr, 0.75f);
}

void ACWHUD::OpenPauseMenu()
{
	bIsPauseMenuActive = true;
	PauseSubMenuMode = EPauseSubMenuMode::Main;
	HoveredPauseMenuItem = -1;

	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsLootingActive = false;

	if (APlayerController* PC = GetOwningPlayerController())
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

void ACWHUD::ClosePauseMenu()
{
	bIsPauseMenuActive = false;
	PauseSubMenuMode = EPauseSubMenuMode::Main;
	HoveredPauseMenuItem = -1;
	PauseMenuButtonRects.Empty();
	SaveSlotRowRects.Empty();
	SaveSlotActionLoadRects.Empty();
	SaveSlotActionDeleteRects.Empty();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		MyPC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		MyPC->SetInputMode(InputMode);
	}
}

void ACWHUD::TogglePauseMenu()
{
	if (bIsPauseMenuActive)
	{
		if (PauseSubMenuMode != EPauseSubMenuMode::Main)
		{
			BackToPauseMainMenu();
		}
		else
		{
			ClosePauseMenu();
		}
	}
	else
	{
		OpenPauseMenu();
	}
}

void ACWHUD::OpenSaveGameBrowser()
{
	PauseSubMenuMode = EPauseSubMenuMode::SaveGameBrowser;
	RefreshSaveSlotList();
}

void ACWHUD::OpenLoadGameBrowser()
{
	PauseSubMenuMode = EPauseSubMenuMode::LoadGameBrowser;
	RefreshSaveSlotList();
}

void ACWHUD::BackToPauseMainMenu()
{
	PauseSubMenuMode = EPauseSubMenuMode::Main;
}

void ACWHUD::RefreshSaveSlotList()
{
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->EnumerateSaveSlots(CachedSaveSlots, true);
	}
}

void ACWHUD::DrawPauseMenuModal(float ScreenWidth, float ScreenHeight)
{
	// Fullscreen backdrop darkening mask
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.78f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float MenuW = 460.0f;
	const float MenuH = 550.0f;
	const float MenuX = (ScreenWidth - MenuW) * 0.5f;
	const float MenuY = (ScreenHeight - MenuH) * 0.5f;

	// Shadow & Body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), MenuX + 6.0f, MenuY + 6.0f, MenuW, MenuH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), MenuX, MenuY, MenuW, MenuH);

	// Borders
	const FLinearColor BlueBorder(0.2f, 0.65f, 0.95f, 0.92f);
	DrawLine(MenuX, MenuY, MenuX + MenuW, MenuY, BlueBorder, 2.0f);
	DrawLine(MenuX, MenuY + MenuH, MenuX + MenuW, MenuY + MenuH, BlueBorder, 2.0f);
	DrawLine(MenuX, MenuY, MenuX, MenuY + MenuH, BlueBorder, 2.0f);
	DrawLine(MenuX + MenuW, MenuY, MenuX + MenuW, MenuY + MenuH, BlueBorder, 2.0f);

	// Header Banner
	const float HeaderH = 50.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.16f, 0.98f), MenuX, MenuY, MenuW, HeaderH);
	DrawLine(MenuX, MenuY + HeaderH, MenuX + MenuW, MenuY + HeaderH, BlueBorder, 1.5f);

	DrawText(TEXT("系统暂停菜单 · SYSTEM PAUSE"), FLinearColor(1.0f, 0.88f, 0.35f), MenuX + 90.0f, MenuY + 14.0f, nullptr, 1.15f);

	// Player Status Briefing
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
	float HP = 100.f, MaxHP = 100.f, AP = 83.f, MaxAP = 83.f, CurW = 0.f, MaxW = 150.f;
	if (PlayerChar && PlayerChar->SpecialStats)
	{
		HP = PlayerChar->SpecialStats->CurrentHealth;
		MaxHP = PlayerChar->SpecialStats->GetMaxHealth();
		AP = PlayerChar->SpecialStats->CurrentActionPoints;
		MaxAP = PlayerChar->SpecialStats->GetMaxActionPoints();
		CurW = PlayerChar->SpecialStats->CurrentCarryWeight;
		MaxW = PlayerChar->SpecialStats->GetMaxCarryWeight();
	}

	const FString Summary = FString::Printf(TEXT("生命: %.0f/%.0f  |  耐力: %.0f/%.0f  |  负重: %.1f/%.1f kg"), HP, MaxHP, AP, MaxAP, CurW, MaxW);
	DrawText(Summary, FLinearColor(0.7f, 0.82f, 0.95f), MenuX + 28.0f, MenuY + 62.0f, nullptr, 0.80f);

	// Menu Buttons
	const TCHAR* BtnLabels[] = {
		TEXT("【 继 续 游 戏 】  (Resume)"),
		TEXT("【 储 存 进 度 】  (Save Game Browser)"),
		TEXT("【 读 取 进 度 】  (Load Game Browser)"),
		TEXT("【 快 速 保 存 】  (Quick Save)"),
		TEXT("【 快 速 读 取 】  (Quick Load · F9)"),
		TEXT("【 角色与行囊 】  (Inventory & SPECIAL)"),
		TEXT("【 退 出 游 戏 】  (Quit Game)")
	};

	PauseMenuButtonRects.Empty();
	const float BtnW = 380.0f;
	const float BtnH = 40.0f;
	const float BtnSpacing = 10.0f;
	float BtnY = MenuY + 90.0f;

	for (int32 i = 0; i < 7; ++i)
	{
		const float BtnX = MenuX + (MenuW - BtnW) * 0.5f;
		PauseMenuButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));

		const bool bHover = (HoveredPauseMenuItem == i);
		const FLinearColor BgCol = bHover ? FLinearColor(0.12f, 0.32f, 0.55f, 0.95f) : FLinearColor(0.05f, 0.08f, 0.14f, 0.88f);
		const FLinearColor BorderCol = bHover ? FLinearColor(0.4f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.2f, 0.45f, 0.7f, 0.65f);
		const FLinearColor TextCol = bHover ? FLinearColor(1.0f, 0.92f, 0.45f) : FLinearColor(0.9f, 0.95f, 1.0f);

		DrawRect(BgCol, BtnX, BtnY, BtnW, BtnH);
		DrawLine(BtnX, BtnY, BtnX + BtnW, BtnY, BorderCol, 1.2f);
		DrawLine(BtnX, BtnY + BtnH, BtnX + BtnW, BtnY + BtnH, BorderCol, 1.2f);
		DrawLine(BtnX, BtnY, BtnX, BtnY + BtnH, BorderCol, 1.2f);
		DrawLine(BtnX + BtnW, BtnY, BtnX + BtnW, BtnY + BtnH, BorderCol, 1.2f);

		DrawText(BtnLabels[i], TextCol, BtnX + 48.0f, BtnY + 10.0f, nullptr, 0.88f);
		BtnY += BtnH + BtnSpacing;
	}

	// Footer Hint
	DrawText(TEXT("• 按 [Esc] 继续游戏 · 支持多槽位存档、快速读写与自动备份"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.85f), MenuX + 24.0f, MenuY + MenuH - 22.0f, nullptr, 0.75f);
}

void ACWHUD::DrawSaveGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.22f, 0.95f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header
	const float HeaderH = 48.0f;
	DrawRect(FLinearColor(0.08f, 0.07f, 0.04f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);
	DrawText(TEXT("储存游戏 · SAVE GAME (上古卷轴式存档槽位)"), FLinearColor(1.0f, 0.90f, 0.40f), ModalX + 24.0f, ModalY + 13.0f, nullptr, 1.15f);

	// Create New Save Button
	const float NewBtnW = ModalW - 48.0f;
	const float NewBtnH = 36.0f;
	const float NewBtnX = ModalX + 24.0f;
	const float NewBtnY = ModalY + 58.0f;
	SaveCreateNewButtonRect = FBox2D(FVector2D(NewBtnX, NewBtnY), FVector2D(NewBtnX + NewBtnW, NewBtnY + NewBtnH));

	const FLinearColor NewBtnBgCol = bSaveCreateNewHovered ? FLinearColor(0.85f, 0.70f, 0.22f, 0.98f) : FLinearColor(0.10f, 0.25f, 0.45f, 0.90f);
	DrawRect(NewBtnBgCol, NewBtnX, NewBtnY, NewBtnW, NewBtnH);
	DrawLine(NewBtnX, NewBtnY, NewBtnX + NewBtnW, NewBtnY, GoldBorder, 1.2f);
	DrawLine(NewBtnX, NewBtnY + NewBtnH, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	DrawLine(NewBtnX, NewBtnY, NewBtnX, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	DrawLine(NewBtnX + NewBtnW, NewBtnY, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);

	DrawText(TEXT("+ 建立新存档槽位 (Create New Save)"),
		bSaveCreateNewHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.92f, 0.50f),
		NewBtnX + 200.0f, NewBtnY + 9.0f, nullptr, 0.95f);

	// Slot List
	SaveSlotRowRects.Empty();
	float SlotY = ModalY + 104.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(CachedSaveSlots.Num(), 5);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.12f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(1.0f, 0.85f, 0.35f, 1.0f) : FLinearColor(0.25f, 0.40f, 0.60f, 0.70f);

		DrawRect(CardBg, CardX, SlotY, CardW, CardH);
		DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
		DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ESaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ESaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Overwrite indicator
		DrawText(TEXT("[点击覆盖保存]"), bHover ? FLinearColor(1.0f, 0.85f, 0.35f) : FLinearColor(0.5f, 0.65f, 0.85f),
			CardX + CardW - 130.0f, SlotY + 24.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (CachedSaveSlots.Num() == 0)
	{
		DrawText(TEXT("暂无存档记录，点击上方【+ 建立新存档槽位】创建"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 160.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 12.0f;
	SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FLinearColor BackBtnBgCol = bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
	DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, GoldBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY, BackBtnX, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	DrawLine(BackBtnX + BackBtnW, BackBtnY, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);

	DrawText(TEXT("返 回 主 菜 单 (Back)"), bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}

void ACWHUD::DrawLoadGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor BlueBorder(0.2f, 0.65f, 0.95f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, BlueBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, BlueBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);

	// Header
	const float HeaderH = 48.0f;
	DrawRect(FLinearColor(0.05f, 0.09f, 0.16f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, BlueBorder, 1.5f);
	DrawText(TEXT("读取进度 · LOAD GAME (上古卷轴式多存档管理)"), FLinearColor(0.35f, 0.85f, 1.0f), ModalX + 24.0f, ModalY + 13.0f, nullptr, 1.15f);

	// Slot List
	SaveSlotRowRects.Empty();
	SaveSlotActionLoadRects.Empty();
	SaveSlotActionDeleteRects.Empty();

	float SlotY = ModalY + 58.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(CachedSaveSlots.Num(), 6);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.10f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(0.40f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.20f, 0.35f, 0.55f, 0.70f);

		DrawRect(CardBg, CardX, SlotY, CardW, CardH);
		DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
		DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ESaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ESaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Action Buttons: [读取] and [删除]
		const float ActionBtnH = 30.0f;
		const float LoadBtnW = 68.0f;
		const float DelBtnW = 54.0f;

		const float DelBtnX = CardX + CardW - DelBtnW - 12.0f;
		const float DelBtnY = SlotY + 18.0f;
		SaveSlotActionDeleteRects.Add(FBox2D(FVector2D(DelBtnX, DelBtnY), FVector2D(DelBtnX + DelBtnW, DelBtnY + ActionBtnH)));

		const float LoadBtnX = DelBtnX - LoadBtnW - 8.0f;
		const float LoadBtnY = SlotY + 18.0f;
		SaveSlotActionLoadRects.Add(FBox2D(FVector2D(LoadBtnX, LoadBtnY), FVector2D(LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH)));

		// Draw Load Button
		const bool bLoadHover = (HoveredSaveSlotIndex == i && HoveredSaveAction == 0);
		const FLinearColor LoadBgCol = bLoadHover ? FLinearColor(0.95f, 0.80f, 0.25f, 0.98f) : FLinearColor(0.18f, 0.38f, 0.65f, 0.90f);
		DrawRect(LoadBgCol, LoadBtnX, LoadBtnY, LoadBtnW, ActionBtnH);
		DrawLine(LoadBtnX, LoadBtnY, LoadBtnX + LoadBtnW, LoadBtnY, BlueBorder, 1.0f);
		DrawLine(LoadBtnX, LoadBtnY + ActionBtnH, LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawLine(LoadBtnX, LoadBtnY, LoadBtnX, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawLine(LoadBtnX + LoadBtnW, LoadBtnY, LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawText(TEXT("读取"), bLoadHover ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White, LoadBtnX + 18.0f, LoadBtnY + 7.0f, nullptr, 0.85f);

		// Draw Delete Button
		const bool bDelHover = (HoveredSaveSlotIndex == i && HoveredSaveAction == 1);
		const FLinearColor DelBgCol = bDelHover ? FLinearColor(0.90f, 0.20f, 0.20f, 0.98f) : FLinearColor(0.40f, 0.12f, 0.12f, 0.85f);
		DrawRect(DelBgCol, DelBtnX, DelBtnY, DelBtnW, ActionBtnH);
		DrawLine(DelBtnX, DelBtnY, DelBtnX + DelBtnW, DelBtnY, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX, DelBtnY + ActionBtnH, DelBtnX + DelBtnW, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX, DelBtnY, DelBtnX, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX + DelBtnW, DelBtnY, DelBtnX + DelBtnW, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawText(TEXT("删除"), FLinearColor::White, DelBtnX + 13.0f, DelBtnY + 7.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (CachedSaveSlots.Num() == 0)
	{
		DrawText(TEXT("未找到任何存档文件，请先在游戏中或暂停菜单中保存"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 170.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 12.0f;
	SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FLinearColor BackBtnBgCol = bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
	DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, BlueBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, BlueBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY, BackBtnX, BackBtnY + BackBtnH, BlueBorder, 1.2f);
	DrawLine(BackBtnX + BackBtnW, BackBtnY, BackBtnX + BackBtnW, BackBtnY + BackBtnH, BlueBorder, 1.2f);

	DrawText(TEXT("返 回 主 菜 单 (Back)"), bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}

// ==========================================
// 潜行与顺手牵羊系统实现 (Stealth & Pickpocketing)
// ==========================================

void ACWHUD::OpenPickpocketing(ACWNPCCharacter* InNPC)
{
	if (!InNPC || InNPC->IsDead()) return;
	bIsPickpocketActive = true;
	CurrentPickpocketNPC = InNPC;
	HoveredStealItemIndex = -1;
	bPickpocketCloseHovered = false;

	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsLootingActive = false;
	bIsPauseMenuActive = false;

	if (APlayerController* PC = GetOwningPlayerController())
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

void ACWHUD::ClosePickpocketing()
{
	bIsPickpocketActive = false;
	CurrentPickpocketNPC = nullptr;
	HoveredStealItemIndex = -1;
	bPickpocketCloseHovered = false;
	PickpocketStealButtonRects.Empty();
	PickpocketSuccessChances.Empty();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		MyPC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		MyPC->SetInputMode(InputMode);
	}
}

void ACWHUD::StealItem(int32 ItemIndex)
{
	if (!CurrentPickpocketNPC || CurrentPickpocketNPC->IsDead()) return;

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar) return;

	const FName PocketID = CurrentPickpocketNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = GM->WorldState->Containers.Find(PocketID);
	if (!PocketCont || !PocketCont->Stacks.IsValidIndex(ItemIndex)) return;

	const FItemStack TargetStack = PocketCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0) return;

	// SPECIAL stats evaluation
	const int32 PlayerAGI = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;
	const float ItemWeight = TargetStack.UnitWeight * TargetStack.Count;
	const int32 ItemValue = TargetStack.UnitValue * TargetStack.Count;

	const float SuccessChance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
		PlayerSleight, PlayerAGI, TargetPER, TargetOBS, ItemWeight, ItemValue
	);

	const float Roll = FMath::FRandRange(0.0f, 100.0f);
	const bool bSuccess = (Roll <= SuccessChance);

	FString ItemName = TargetStack.ItemID.ToString();
	if (TargetStack.ItemID == FName(TEXT("Item_IronSword"))) { ItemName = TEXT("精钢直剑"); }
	else if (TargetStack.ItemID == FName(TEXT("Item_GateKey"))) { ItemName = TEXT("关卡手谕钥匙"); }
	else if (TargetStack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemName = TEXT("领地金币"); }
	else if (TargetStack.ItemID == FName(TEXT("Item_Ration"))) { ItemName = TEXT("士兵干粮配给"); }
	else if (TargetStack.ItemID == FName(TEXT("Item_HealthPotion"))) { ItemName = TEXT("强效金创药水"); }

	if (bSuccess)
	{
		// 1. Move item from pocket to player inventory atomically
		bool bOk = GM->WorldSimulation->MoveItem(
			PocketID,
			FName(TEXT("Player_Inventory")),
			TargetStack.ItemID,
			TargetStack.Count,
			false,
			FName(TEXT("Player"))
		);

		if (bOk)
		{
			// 2. Award stealth experience
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->AddXP(25);
				if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
				{
					PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
				}
				PlayerChar->UpdateMovementConstraints();
			}

			ShowNotification(
				FString::Printf(TEXT("【顺手牵羊成功】神不知鬼不觉窃取 %s x%d！(成功率: %.0f%% | +25 潜行经验)"),
					*ItemName, TargetStack.Count, SuccessChance),
				FLinearColor(0.25f, 1.0f, 0.45f)
			);

			// Check if target pocket is emptied
			int32 RemainingCount = 0;
			for (const FItemStack& Stk : PocketCont->Stacks)
			{
				if (Stk.Count > 0) RemainingCount++;
			}
			if (RemainingCount == 0)
			{
				ShowNotification(TEXT("【搜扒一空】目标衣兜与随身口袋已空！"), FLinearColor(0.35f, 0.95f, 1.0f));
				ClosePickpocketing();
			}
		}
	}
	else
	{
		// FAILURE: Caught red-handed!
		ACWNPCCharacter* CaughtNPC = CurrentPickpocketNPC;
		ClosePickpocketing();

		// Force exit stealth
		PlayerChar->SetStealthMode(false);

		// Show notification
		ShowNotification(
			FString::Printf(TEXT("【扒窃失败 · 当场抓获】%s 察觉了你的偷窃企图！(悬赏 +100)"), *CaughtNPC->DisplayName.ToString()),
			FLinearColor(1.0f, 0.2f, 0.2f)
		);

		// Turn NPC towards player
		FVector Dir = PlayerChar->GetActorLocation() - CaughtNPC->GetActorLocation();
		Dir.Z = 0.0f;
		if (!Dir.IsNearlyZero())
		{
			CaughtNPC->SetActorRotation(Dir.Rotation());
		}

		// Accrue crime bounty in simulation
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 100);
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Pickpocket"), false),
			FName(TEXT("Player")),
			CaughtNPC->NPCID
		);

		// Transition NPC to melee combat & rage emotion
		CaughtNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
		CaughtNPC->CombatTarget = PlayerChar;
		if (CaughtNPC->SpecialStats)
		{
			CaughtNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
		}

		// Broadcast alert to nearby town guards
		CaughtNPC->NotifyNearbyAlliesOfAttack(PlayerChar);
	}
}

void ACWHUD::DrawPickpocketingModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentPickpocketNPC || CurrentPickpocketNPC->IsDead()) return;

	const float ModalW = 580.0f;
	const float ModalH = 460.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Borders (Stealth Slate-Indigo)
	const FLinearColor IndigoBorder(0.35f, 0.65f, 1.0f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, IndigoBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, IndigoBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, IndigoBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, IndigoBorder, 2.0f);

	// Header Banner
	const float HeaderH = 42.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.16f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, IndigoBorder, 1.5f);

	DrawText(FString::Printf(TEXT("【顺手牵羊 · 窃取目标: %s】"), *CurrentPickpocketNPC->DisplayName.ToString()),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 11.0f, nullptr, 1.05f);

	// Close Button [✕ 放弃 (Esc)]
	const float CloseW = 100.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 8.0f;
	PickpocketCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bPickpocketCloseHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.95f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.85f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 放弃 [E/Esc]"), FLinearColor::White, CloseX + 8.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Stats Comparison Subheader
	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;

	const float SubheaderY = ModalY + HeaderH + 4.0f;
	const float SubheaderH = 28.0f;
	DrawRect(FLinearColor(0.04f, 0.06f, 0.10f, 0.90f), ModalX + 16.0f, SubheaderY, ModalW - 32.0f, SubheaderH);

	const FString StatsSummary = FString::Printf(
		TEXT("◆ 盗者身手: 敏捷 %d / 巧手 %d   VS   目标警觉: 感知 %d / 观察 %d"),
		PlayerAGI, PlayerSleight, TargetPER, TargetOBS
	);
	DrawText(StatsSummary, FLinearColor(0.45f, 0.85f, 1.0f, 0.95f), ModalX + 26.0f, SubheaderY + 6.0f, nullptr, 0.80f);

	// Fetch Target Pocket Items
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = CurrentPickpocketNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(PocketID) : nullptr;

	PickpocketStealButtonRects.Empty();
	PickpocketSuccessChances.Empty();

	float ItemY = SubheaderY + SubheaderH + 8.0f;
	int32 ValidStackCount = 0;

	if (PocketCont && PocketCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < PocketCont->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = PocketCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 44.0f;
			const float RowX = ModalX + 16.0f;
			const float RowW = ModalW - 32.0f;

			const bool bItemHovered = (HoveredStealItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.12f, 0.16f, 0.25f, 0.95f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, IndigoBorder, 1.2f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, IndigoBorder, 1.2f);
			}

			FString ItemNameStr = Stack.ItemID.ToString();
			if (Stack.ItemID == FName(TEXT("Item_IronSword"))) { ItemNameStr = TEXT("精钢直剑 (近战长兵)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GateKey"))) { ItemNameStr = TEXT("关卡手谕钥匙 (通关凭据)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemNameStr = TEXT("领地军饷金币 (通用货币)"); }
			else if (Stack.ItemID == FName(TEXT("Item_Ration"))) { ItemNameStr = TEXT("士兵野战干粮 (口粮配给)"); }
			else if (Stack.ItemID == FName(TEXT("Item_HealthPotion"))) { ItemNameStr = TEXT("强效金创药水 (急救药品)"); }

			const FString NameLabel = FString::Printf(TEXT("• %s   x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, bItemHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White, RowX + 12.0f, ItemY + 12.0f, nullptr, 0.88f);

			const float StackWeight = Stack.UnitWeight * Stack.Count;
			const int32 StackValue = Stack.UnitValue * Stack.Count;
			const float Chance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
				PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue
			);
			PickpocketSuccessChances.Add(Chance);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  |  %d 金币"), StackWeight, static_cast<int32>(StackValue));
			DrawText(DetailLabel, FLinearColor(0.75f, 0.8f, 0.9f), RowX + 270.0f, ItemY + 13.0f, nullptr, 0.78f);

			// Chance Color
			FLinearColor ChanceCol = FLinearColor(0.3f, 0.95f, 0.4f);
			if (Chance < 50.0f) { ChanceCol = FLinearColor(1.0f, 0.35f, 0.35f); }
			else if (Chance < 75.0f) { ChanceCol = FLinearColor(1.0f, 0.85f, 0.25f); }

			// Steal Button [ 窃取 XX% ]
			const float StealBtnW = 100.0f;
			const float StealBtnH = 28.0f;
			const float StealBtnX = RowX + RowW - StealBtnW - 8.0f;
			const float StealBtnY = ItemY + 8.0f;

			PickpocketStealButtonRects.Add(FBox2D(FVector2D(StealBtnX, StealBtnY), FVector2D(StealBtnX + StealBtnW, StealBtnY + StealBtnH)));

			const FLinearColor StealBtnBg = bItemHovered ? FLinearColor(0.2f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.12f, 0.20f, 0.32f, 0.85f);
			DrawRect(StealBtnBg, StealBtnX, StealBtnY, StealBtnW, StealBtnH);
			DrawLine(StealBtnX, StealBtnY, StealBtnX + StealBtnW, StealBtnY, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY + StealBtnH, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY, StealBtnX, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX + StealBtnW, StealBtnY, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);

			DrawText(FString::Printf(TEXT("窃取 (%.0f%%)"), Chance), ChanceCol, StealBtnX + 12.0f, StealBtnY + 6.0f, nullptr, 0.80f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		DrawText(TEXT("(目标衣物口袋已空，未发现任何可扒窃财物)"),
			FLinearColor(0.65f, 0.65f, 0.7f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 0.88f);
	}

	// Bottom Risk Warning Banner
	const float WarningH = 46.0f;
	const float WarningY = ModalY + ModalH - WarningH - 10.0f;
	DrawRect(FLinearColor(0.08f, 0.03f, 0.03f, 0.92f), ModalX + 16.0f, WarningY, ModalW - 32.0f, WarningH);
	DrawLine(ModalX + 16.0f, WarningY, ModalX + ModalW - 16.0f, WarningY, FLinearColor(0.85f, 0.3f, 0.2f, 0.7f), 1.0f);

	DrawText(TEXT("! 风险警示: 若顺手牵羊失败被目标当场抓获，将立即追加 +100 悬赏金并引发现场近战追捕！"),
		FLinearColor(1.0f, 0.45f, 0.4f, 0.95f), ModalX + 24.0f, WarningY + 6.0f, nullptr, 0.75f);
	DrawText(TEXT("• 点击右侧 [窃取] 开始行窃 · 按 [Esc / E] 放弃退出"),
		FLinearColor(0.5f, 0.75f, 0.95f, 0.9f), ModalX + 24.0f, WarningY + 24.0f, nullptr, 0.75f);
}

void ACWHUD::DrawStealthReticle(float CenterX, float CenterY)
{
	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->IsInStealthMode()) return;

	const EStealthState StealthState = PlayerChar->GetStealthState();

	FString ReticleLabel = TEXT("[ · ] 完全隐蔽 (HIDDEN)");
	FLinearColor ReticleCol = FLinearColor(0.25f, 1.0f, 0.55f, 0.95f);

	switch (StealthState)
	{
	case EStealthState::Hidden:
		ReticleLabel = TEXT("[ · ] 完全隐蔽 (HIDDEN)");
		ReticleCol = FLinearColor(0.25f, 1.0f, 0.55f, 0.95f);
		break;
	case EStealthState::Caution:
		ReticleLabel = TEXT("[ (·) ] 警觉察知 (CAUTION)");
		ReticleCol = FLinearColor(1.0f, 0.85f, 0.25f, 0.95f);
		break;
	case EStealthState::Detected:
		ReticleLabel = TEXT("[ <·> ] 暴露曝光 (DETECTED)");
		ReticleCol = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
		break;
	}

	const float BadgeW = 180.0f;
	const float BadgeH = 22.0f;
	const float BadgeX = CenterX - (BadgeW * 0.5f);
	const float BadgeY = CenterY - 48.0f;

	// Dark semi-transparent pill badge
	DrawRect(FLinearColor(0.02f, 0.035f, 0.06f, 0.82f), BadgeX, BadgeY, BadgeW, BadgeH);
	DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, ReticleCol, 1.2f);

	DrawText(ReticleLabel, ReticleCol, BadgeX + 16.0f, BadgeY + 4.0f, nullptr, 0.78f);
}
