// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldHUD.h"
#include "AIWorldItemActor.h"
#include "AIWorldNPCCharacter.h"
#include "AIWorldInteractionComponent.h"
#include "AIWorldGameModeBase.h"
#include "SpecialStatsComponent.h"
#include "InteractionFlowDispatcher.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

AAIWorldHUD::AAIWorldHUD()
{
	CompassWidth = 420.0f;
	CompassHeight = 32.0f;
	CompassTopOffset = 22.0f;
	CompassHalfFOV = 45.0f;
	bIsDialogueActive = false;
	CurrentDialogueNPC = nullptr;
	bHasNegotiationResult = false;
}

void AAIWorldHUD::RegisterPOI(FName Name, const FVector& Location, FLinearColor Color)
{
	for (FCompassPOI& POI : TrackedPOIs)
	{
		if (POI.Name == Name)
		{
			POI.WorldLocation = Location;
			POI.MarkerColor = Color;
			return;
		}
	}

	FCompassPOI NewPOI;
	NewPOI.Name = Name;
	NewPOI.WorldLocation = Location;
	NewPOI.MarkerColor = Color;
	TrackedPOIs.Add(NewPOI);
}

bool AAIWorldHUD::CalculateCompassPosition(
	float CenterX,
	float BarWidth,
	float HalfFOV,
	float CameraYaw,
	float TargetYaw,
	float& OutScreenX)
{
	float DeltaYaw = FRotator::NormalizeAxis(TargetYaw - CameraYaw);
	if (FMath::Abs(DeltaYaw) > HalfFOV)
	{
		return false;
	}

	const float NormalizedOffset = DeltaYaw / HalfFOV; // -1.0 ~ 1.0
	OutScreenX = CenterX + (NormalizedOffset * (BarWidth * 0.5f));
	return true;
}

void AAIWorldHUD::DrawHUD()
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
	const float CameraYaw = PC ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	const FVector PawnLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	// Draw Compass Bar
	DrawCompassBar(CenterX, CompassTopOffset, CameraYaw, PawnLoc);

	if (bIsDialogueActive)
	{
		DrawDialogueNegotiationModal(ScreenWidth, ScreenHeight);
	}
	else
	{
		// Draw Reticle
		DrawCrosshair(CenterX, CenterY);

		// Draw Interaction Prompts
		DrawInteractionPrompt(CenterX, CenterY);

		// Draw Controls Guide
		DrawControlsHelp();
	}
}

void AAIWorldHUD::DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	const float BarLeft = CenterX - (CompassWidth * 0.5f);
	const float BarRight = CenterX + (CompassWidth * 0.5f);

	// 1. Semi-transparent backdrop
	DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.75f), BarLeft, TopY, CompassWidth, CompassHeight);

	// 2. Compass frame
	DrawLine(BarLeft, TopY, BarRight, TopY, FLinearColor(0.2f, 0.7f, 1.0f, 0.8f), 1.5f);
	DrawLine(BarLeft, TopY + CompassHeight, BarRight, TopY + CompassHeight, FLinearColor(0.2f, 0.7f, 1.0f, 0.8f), 1.5f);

	// 3. Central indicator pip
	DrawLine(CenterX, TopY + CompassHeight, CenterX, TopY + CompassHeight + 6.0f, FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), 2.0f);

	// 4. Eight cardinal & intercardinal ticks
	struct FHeadingDef
	{
		const TCHAR* Label;
		float Angle;
		bool bMajor;
	};

	static const FHeadingDef Headings[] = {
		{ TEXT("N"),   0.0f,   true },
		{ TEXT("NE"),  45.0f,  false },
		{ TEXT("E"),   90.0f,  true },
		{ TEXT("SE"),  135.0f, false },
		{ TEXT("S"),   180.0f, true },
		{ TEXT("SW"),  -135.0f,false },
		{ TEXT("W"),   -90.0f, true },
		{ TEXT("NW"),  -45.0f, false },
	};

	for (const FHeadingDef& H : Headings)
	{
		float ScreenX = 0.0f;
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, H.Angle, ScreenX))
		{
			const float TickHeight = H.bMajor ? 8.0f : 4.0f;
			const bool bIsNorth = (FCString::Strcmp(H.Label, TEXT("N")) == 0);
			const FLinearColor TickCol = bIsNorth ? FLinearColor(1.0f, 0.25f, 0.25f, 1.0f) : FLinearColor(0.7f, 0.7f, 0.7f, 0.8f);

			DrawLine(ScreenX, TopY, ScreenX, TopY + TickHeight, TickCol, 1.0f);
			DrawText(H.Label, TickCol, ScreenX - 4.0f, TopY + TickHeight + 2.0f, nullptr, 0.8f);
		}
	}

	// 5. POI Markers on Compass Tape
	for (const FCompassPOI& POI : TrackedPOIs)
	{
		const FVector ToPOI = POI.WorldLocation - PawnLoc;
		const float POIYaw = FRotationMatrix::MakeFromX(ToPOI).Rotator().Yaw;
		const float DistMeters = ToPOI.Size() * 0.01f;

		float ScreenX = 0.0f;
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, POIYaw, ScreenX))
		{
			DrawText(TEXT("◆"), POI.MarkerColor, ScreenX - 4.0f, TopY + (CompassHeight * 0.5f) - 6.0f, nullptr, 0.9f);
			const FString Label = FString::Printf(TEXT("▼ %s (%.0fm)"), *POI.Name.ToString(), DistMeters);
			DrawText(Label, POI.MarkerColor, ScreenX - 20.0f, TopY + CompassHeight + 8.0f, nullptr, 0.7f);
		}
	}
}

void AAIWorldHUD::DrawCrosshair(float CenterX, float CenterY)
{
	const float Size = 6.0f;
	const float Gap = 4.0f;
	const FLinearColor ReticleCol(0.9f, 0.95f, 1.0f, 0.85f);

	DrawLine(CenterX - Gap - Size, CenterY, CenterX - Gap, CenterY, ReticleCol, 1.5f);
	DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Size, CenterY, ReticleCol, 1.5f);
	DrawLine(CenterX, CenterY - Gap - Size, CenterX, CenterY - Gap, ReticleCol, 1.5f);
	DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Size, ReticleCol, 1.5f);
}

void AAIWorldHUD::DrawInteractionPrompt(float CenterX, float CenterY)
{
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) { return; }

	UAIWorldInteractionComponent* InteractComp = Pawn->FindComponentByClass<UAIWorldInteractionComponent>();
	if (!InteractComp) { return; }

	// 1. Focus on NPC
	if (InteractComp->FocusedNPC)
	{
		AAIWorldNPCCharacter* NPC = InteractComp->FocusedNPC;
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (PC->ProjectWorldLocationToScreen(NPC->GetOverheadPromptLocation(), ScreenPos))
		{
			const float DiaSize = 8.0f;
			const FLinearColor DiamondCol(0.2f, 0.85f, 1.0f, 0.95f);
			DrawLine(ScreenPos.X, ScreenPos.Y - DiaSize, ScreenPos.X + DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X + DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + DiaSize, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X, ScreenPos.Y + DiaSize, ScreenPos.X - DiaSize, ScreenPos.Y, DiamondCol, 2.0f);
			DrawLine(ScreenPos.X - DiaSize, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - DiaSize, DiamondCol, 2.0f);
		}

		const FString Prompt = FString::Printf(TEXT("[E] 对话 【%s】"), *NPC->DisplayName.ToString());
		const FLinearColor TextCol(0.3f, 0.9f, 1.0f, 1.0f);
		DrawText(Prompt, TextCol, CenterX - 80.0f, CenterY + 28.0f, nullptr, 1.1f);
		return;
	}

	// 2. Focus on Item
	if (InteractComp->FocusedItem)
	{
		AAIWorldItemActor* Item = InteractComp->FocusedItem;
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

		DrawText(Prompt, TextCol, CenterX - 80.0f, CenterY + 28.0f, nullptr, 1.0f);
	}
}

void AAIWorldHUD::DrawControlsHelp()
{
	const float LeftX = 30.0f;
	float CurrentY = 70.0f;
	const float LineSpacing = 18.0f;

	DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.75f), LeftX - 10.0f, CurrentY - 6.0f, 400.0f, 135.0f);
	DrawLine(LeftX - 10.0f, CurrentY - 6.0f, LeftX + 390.0f, CurrentY - 6.0f, FLinearColor(0.3f, 0.6f, 1.0f, 0.8f), 1.0f);

	DrawText(TEXT("AI-WORLD 交互与博弈切片 MVP 体验版"), FLinearColor(1.0f, 0.85f, 0.3f, 1.0f), LeftX, CurrentY, nullptr, 0.9f);
	CurrentY += LineSpacing;
	DrawText(TEXT("• [W/A/S/D] 移动 | [鼠标] 环顾视口"), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineSpacing;
	DrawText(TEXT("• [E] 准星拾取道具 / 对准守卫开启对话博弈"), FLinearColor(0.3f, 1.0f, 0.4f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineSpacing;
	DrawText(TEXT("• [R] 丢弃抛掷物品 (Chaos 0.6s 自适应休眠)"), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineSpacing;
	DrawText(TEXT("• 顶部 420px 8 航向罗盘实时导航"), FLinearColor(0.7f, 0.9f, 1.0f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
}

void AAIWorldHUD::OpenDialogue(AAIWorldNPCCharacter* InNPC)
{
	bIsDialogueActive = true;
	CurrentDialogueNPC = InNPC;
	bHasNegotiationResult = false;
}

void AAIWorldHUD::CloseDialogue()
{
	bIsDialogueActive = false;
	CurrentDialogueNPC = nullptr;
	bHasNegotiationResult = false;
}

void AAIWorldHUD::ExecuteChannelOption(int32 OptionIndex)
{
	if (!bIsDialogueActive || !CurrentDialogueNPC)
	{
		return;
	}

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

		// Inspect player inventory for leverage items
		UWorld* World = GetWorld();
		if (AAIWorldGameModeBase* GM = World ? World->GetAuthGameMode<AAIWorldGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				const FName PlayerInvID(TEXT("Player_Inventory"));
				if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID))
				{
					// Prefer stolen lord candlestick if player picked it up!
					for (const FItemStack& Stack : Inv->Stacks)
					{
						if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick")))
						{
							OfferedPayload = Stack.ItemID;
							break;
						}
					}
					// Otherwise try dagger or axe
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

void AAIWorldHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentDialogueNPC) { return; }

	const float ModalW = 760.0f;
	const float ModalH = 380.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f + 40.0f;

	// 1. Dark semi-transparent background
	DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.94f), ModalX, ModalY, ModalW, ModalH);

	// 2. Gold/Cyan Border
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, FLinearColor(0.2f, 0.75f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.75f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, FLinearColor(0.2f, 0.75f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.75f, 1.0f, 0.9f), 2.0f);

	float CurrentY = ModalY + 16.0f;
	const float LeftPad = ModalX + 24.0f;

	// 3. Header
	const FString HeaderStr = FString::Printf(TEXT("【%s】 (阵营: 守卫军 / 特质: 胆小防卫)"), *CurrentDialogueNPC->DisplayName.ToString());
	DrawText(HeaderStr, FLinearColor(1.0f, 0.85f, 0.3f, 1.0f), LeftPad, CurrentY, nullptr, 1.15f);
	CurrentY += 28.0f;
	DrawLine(LeftPad, CurrentY, ModalX + ModalW - 24.0f, CurrentY, FLinearColor(0.3f, 0.5f, 0.7f, 0.6f), 1.0f);
	CurrentY += 12.0f;

	// 4. Dialogue Text
	FString BodyText;
	FLinearColor DialogueColor(0.9f, 0.95f, 1.0f, 1.0f);

	if (bHasNegotiationResult)
	{
		BodyText = LatestNegotiationResult.ControlledDialogue;
		if (LatestNegotiationResult.bPassed)
		{
			DialogueColor = FLinearColor(0.4f, 1.0f, 0.5f, 1.0f);
		}
		else if (LatestNegotiationResult.bTriggeredFloorProtection)
		{
			DialogueColor = FLinearColor(1.0f, 0.85f, 0.3f, 1.0f);
		}
		else
		{
			DialogueColor = FLinearColor(1.0f, 0.35f, 0.35f, 1.0f);
		}
	}
	else
	{
		BodyText = TEXT("北门哨卡守卫：“此地通往北境荒原，目前全城处于戒严状态。请出示合规通行凭证或领主特别手谕，否则一律禁止擅自放行。”");
	}

	DrawText(BodyText, DialogueColor, LeftPad, CurrentY, nullptr, 1.0f);
	CurrentY += 46.0f;

	// 5. Options
	DrawLine(LeftPad, CurrentY, ModalX + ModalW - 24.0f, CurrentY, FLinearColor(0.3f, 0.5f, 0.7f, 0.4f), 1.0f);
	CurrentY += 10.0f;

	DrawText(TEXT("请选择交涉方式 (按数字键 1 / 2 / 3 直接触发)："), FLinearColor(0.7f, 0.85f, 1.0f, 0.9f), LeftPad, CurrentY, nullptr, 0.85f);
	CurrentY += 22.0f;

	DrawText(TEXT("[1] 通道一 (日常交涉)：询问关卡戒严与通关规矩 (0 模型开销，即时放行常规信息)"),
		FLinearColor(0.85f, 0.9f, 0.95f, 1.0f), LeftPad + 10.0f, CurrentY, nullptr, 0.95f);
	CurrentY += 22.0f;

	DrawText(TEXT("[2] 通道二 (威慑施压)：[力量 / 魅力检定] 凭借气场与武器震慑强令放行"),
		FLinearColor(0.85f, 0.9f, 0.95f, 1.0f), LeftPad + 10.0f, CurrentY, nullptr, 0.95f);
	CurrentY += 22.0f;

	DrawText(TEXT("[3] 通道三 (凭证出示)：从行囊出示有效信物/把柄进行三区段临界博弈"),
		FLinearColor(1.0f, 0.85f, 0.35f, 1.0f), LeftPad + 10.0f, CurrentY, nullptr, 0.95f);
	CurrentY += 32.0f;

	// 6. Transparent Dashboard
	DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.9f), LeftPad, CurrentY, ModalW - 48.0f, 62.0f);
	DrawLine(LeftPad, CurrentY, LeftPad + ModalW - 48.0f, CurrentY, FLinearColor(0.3f, 0.6f, 0.9f, 0.5f), 1.0f);

	if (bHasNegotiationResult && LatestNegotiationResult.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
	{
		FString BandStr;
		FLinearColor BandCol;

		switch (LatestNegotiationResult.Band)
		{
		case ENegotiationBand::GreenSuccess:
			BandStr = TEXT("【绝对稳过区 (100% 成功)】");
			BandCol = FLinearColor(0.3f, 1.0f, 0.4f);
			break;
		case ENegotiationBand::StalemateBand:
			BandStr = TEXT("【临界博弈带 (防 S/L 确定性掷骰)】");
			BandCol = FLinearColor(1.0f, 0.85f, 0.2f);
			break;
		case ENegotiationBand::FloorProtectionFallback:
			BandStr = TEXT("【把柄保底保护激活 (软性引导降级)】");
			BandCol = FLinearColor(0.3f, 0.85f, 1.0f);
			break;
		default:
			BandStr = TEXT("【绝对稳败区】");
			BandCol = FLinearColor(1.0f, 0.3f, 0.3f);
			break;
		}

		const FString DashStr = FString::Printf(TEXT("门槛难度 T: %d | 归一化差值 Δ: %d | 成功概率: %.0f%% | 最终判定: %s"),
			LatestNegotiationResult.FinalThreshold,
			LatestNegotiationResult.DeltaNorm,
			LatestNegotiationResult.SuccessProbability * 100.0f,
			LatestNegotiationResult.bPassed ? TEXT("通过") : TEXT("未通过"));

		DrawText(DashStr, FLinearColor(0.85f, 0.9f, 1.0f), LeftPad + 12.0f, CurrentY + 8.0f, nullptr, 0.85f);
		DrawText(FString::Printf(TEXT("博弈区段: %s"), *BandStr), BandCol, LeftPad + 12.0f, CurrentY + 30.0f, nullptr, 0.95f);
	}
	else
	{
		DrawText(TEXT("博弈仪表盘：实时计算基础门槛 T、特质修正、把柄削减与防 S/L 确定性胜率"),
			FLinearColor(0.6f, 0.7f, 0.8f), LeftPad + 12.0f, CurrentY + 10.0f, nullptr, 0.85f);
		DrawText(TEXT("提示：拾取地上的【领主银质烛台】作为致命把柄递交，可直接触发绝对稳过区！"),
			FLinearColor(1.0f, 0.85f, 0.3f), LeftPad + 12.0f, CurrentY + 32.0f, nullptr, 0.85f);
	}

	CurrentY += 72.0f;

	// 7. Footer
	DrawText(TEXT("[1 / 2 / 3] 选择方案 | [E / Esc] 离开对话"), FLinearColor(0.5f, 0.8f, 1.0f, 0.85f), LeftPad, CurrentY, nullptr, 0.85f);
}
