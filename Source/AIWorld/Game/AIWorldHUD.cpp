// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldHUD.h"
#include "AIWorldItemActor.h"
#include "AIWorldInteractionComponent.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

AAIWorldHUD::AAIWorldHUD()
{
	CompassWidth = 420.0f;
	CompassHeight = 30.0f;
	CompassTopOffset = 20.0f;
	CompassHalfFOV = 45.0f;
}

void AAIWorldHUD::RegisterPOI(FName Name, const FVector& Location, FLinearColor Color)
{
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
	if (HalfFOV <= KINDA_SMALL_NUMBER)
	{
		OutScreenX = CenterX;
		return false;
	}

	float DeltaAngle = FMath::FindDeltaAngleDegrees(CameraYaw, TargetYaw);
	if (FMath::Abs(DeltaAngle) <= HalfFOV)
	{
		float Normalized = DeltaAngle / HalfFOV; // [-1.0, 1.0]
		OutScreenX = CenterX + (Normalized * (BarWidth * 0.5f));
		return true;
	}

	OutScreenX = 0.0f;
	return false;
}

void AAIWorldHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const float ScreenW = Canvas->ClipX;
	const float ScreenH = Canvas->ClipY;
	const float CenterX = ScreenW * 0.5f;
	const float CenterY = ScreenH * 0.5f;

	APlayerController* PC = GetOwningPlayerController();
	const float CameraYaw = PC ? PC->GetControlRotation().Yaw : 0.0f;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector PawnLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	// 1. Top 8-Heading Compass
	DrawCompassBar(CenterX, CompassTopOffset, CameraYaw, PawnLoc);

	// 2. Crosshair reticle
	DrawCrosshair(CenterX, CenterY);

	// 3. Interaction prompt & World Indicator
	DrawInteractionPrompt(CenterX, CenterY);

	// 4. Instructions overlay
	DrawControlsHelp();
}

void AAIWorldHUD::DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	const float BarLeft = CenterX - (CompassWidth * 0.5f);

	// Translucent dark background
	DrawRect(FLinearColor(0.04f, 0.04f, 0.07f, 0.80f), BarLeft, TopY, CompassWidth, CompassHeight);

	// Borders
	DrawLine(BarLeft, TopY, BarLeft + CompassWidth, TopY, FLinearColor(0.6f, 0.65f, 0.75f, 0.7f), 1.0f);
	DrawLine(BarLeft, TopY + CompassHeight, BarLeft + CompassWidth, TopY + CompassHeight, FLinearColor(0.6f, 0.65f, 0.75f, 0.7f), 1.0f);

	// Center forward indicator
	DrawLine(CenterX, TopY, CenterX, TopY + 7.0f, FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), 2.0f);
	DrawLine(CenterX, TopY + CompassHeight - 7.0f, CenterX, TopY + CompassHeight, FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), 2.0f);

	// 8 Headings
	struct FHeadingDef
	{
		const TCHAR* Label;
		float Yaw;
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
		float MarkerX = 0.0f;
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, H.Yaw, MarkerX))
		{
			const float TickLen = H.bMajor ? 9.0f : 5.0f;
			const bool bIsNorth = (FCString::Strcmp(H.Label, TEXT("N")) == 0);
			const FLinearColor TickCol = bIsNorth ? FLinearColor(1.0f, 0.35f, 0.35f, 1.0f) : (H.bMajor ? FLinearColor::White : FLinearColor(0.65f, 0.65f, 0.7f, 0.8f));

			DrawLine(MarkerX, TopY, MarkerX, TopY + TickLen, TickCol, H.bMajor ? 1.5f : 1.0f);
			DrawText(H.Label, TickCol, MarkerX - 4.0f, TopY + 11.0f, nullptr, 0.85f);
		}
	}

	// Draw Tracked POIs
	for (const FCompassPOI& POI : TrackedPOIs)
	{
		if (PawnLoc.IsNearlyZero() && POI.WorldLocation.IsNearlyZero())
		{
			continue;
		}

		const FVector ToPOI = (POI.WorldLocation - PawnLoc).GetSafeNormal2D();
		const float POIYaw = ToPOI.Rotation().Yaw;
		float MarkerX = 0.0f;
		if (CalculateCompassPosition(CenterX, CompassWidth, CompassHalfFOV, CameraYaw, POIYaw, MarkerX))
		{
			const float DistMeters = FVector::Dist2D(PawnLoc, POI.WorldLocation) * 0.01f;
			const FString Label = FString::Printf(TEXT("▼ %s (%.0fm)"), *POI.Name.ToString(), DistMeters);
			DrawLine(MarkerX, TopY + CompassHeight - 6.0f, MarkerX, TopY + CompassHeight, POI.MarkerColor, 2.0f);
			DrawText(Label, POI.MarkerColor, MarkerX - 22.0f, TopY - 14.0f, nullptr, 0.8f);
		}
	}
}

void AAIWorldHUD::DrawCrosshair(float CenterX, float CenterY)
{
	const float Gap = 5.0f;
	const float Len = 6.0f;
	const FLinearColor CrossCol(1.0f, 1.0f, 1.0f, 0.75f);

	DrawLine(CenterX - Gap - Len, CenterY, CenterX - Gap, CenterY, CrossCol, 1.5f);
	DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Len, CenterY, CrossCol, 1.5f);
	DrawLine(CenterX, CenterY - Gap - Len, CenterX, CenterY - Gap, CrossCol, 1.5f);
	DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Len, CrossCol, 1.5f);
}

void AAIWorldHUD::DrawInteractionPrompt(float CenterX, float CenterY)
{
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	UAIWorldInteractionComponent* InteractComp = Pawn->FindComponentByClass<UAIWorldInteractionComponent>();
	if (!InteractComp || !InteractComp->FocusedItem)
	{
		return;
	}

	AAIWorldItemActor* Item = InteractComp->FocusedItem;
	FString NameStr = Item->DisplayName.IsEmpty() ? Item->ItemUniqueId.ToString() : Item->DisplayName.ToString();
	FString Prompt = FString::Printf(TEXT("[E] 拾取 / Pick up: %s"), *NameStr);
	FLinearColor TextCol(0.3f, 1.0f, 0.4f, 1.0f);

	if (Item->bIsStolen)
	{
		Prompt += TEXT("  [!] 盗窃 / STOLEN");
		TextCol = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
	}

	// 1. Draw glowing 3D world bracket on the item itself
	FVector2D ItemScreenPos;
	if (PC->ProjectWorldLocationToScreen(Item->GetActorLocation() + FVector(0.f, 0.f, 20.f), ItemScreenPos))
	{
		const float D = 12.0f;
		DrawLine(ItemScreenPos.X - D, ItemScreenPos.Y, ItemScreenPos.X, ItemScreenPos.Y - D, TextCol, 2.0f);
		DrawLine(ItemScreenPos.X, ItemScreenPos.Y - D, ItemScreenPos.X + D, ItemScreenPos.Y, TextCol, 2.0f);
		DrawLine(ItemScreenPos.X + D, ItemScreenPos.Y, ItemScreenPos.X, ItemScreenPos.Y + D, TextCol, 2.0f);
		DrawLine(ItemScreenPos.X, ItemScreenPos.Y + D, ItemScreenPos.X - D, ItemScreenPos.Y, TextCol, 2.0f);
	}

	// 2. Draw prompt box below reticle
	const float PromptY = CenterY + 36.0f;
	const float BoxWidth = FMath::Max(260.0f, Prompt.Len() * 8.5f);
	const float BoxHeight = 28.0f;
	const float BoxLeft = CenterX - (BoxWidth * 0.5f);

	DrawRect(FLinearColor(0.04f, 0.04f, 0.07f, 0.88f), BoxLeft, PromptY, BoxWidth, BoxHeight);
	DrawLine(BoxLeft, PromptY, BoxLeft + BoxWidth, PromptY, TextCol, 1.5f);
	DrawLine(BoxLeft, PromptY + BoxHeight, BoxLeft + BoxWidth, PromptY + BoxHeight, TextCol, 1.5f);
	DrawLine(BoxLeft, PromptY, BoxLeft, PromptY + BoxHeight, TextCol, 1.5f);
	DrawLine(BoxLeft + BoxWidth, PromptY, BoxLeft + BoxWidth, PromptY + BoxHeight, TextCol, 1.5f);

	DrawText(Prompt, TextCol, BoxLeft + 10.0f, PromptY + 7.0f, nullptr, 0.95f);
}

void AAIWorldHUD::DrawControlsHelp()
{
	const float LeftX = 24.0f;
	float CurrentY = 24.0f;
	const float LineHeight = 18.0f;

	DrawRect(FLinearColor(0.04f, 0.04f, 0.07f, 0.70f), LeftX - 8.0f, CurrentY - 6.0f, 320.0f, 110.0f);

	DrawText(TEXT("AI-WORLD 沉浸探索切片 MVP 体验版"), FLinearColor(1.0f, 0.85f, 0.3f, 1.0f), LeftX, CurrentY, nullptr, 0.9f);
	CurrentY += LineHeight + 2.0f;

	DrawText(TEXT("• [W/A/S/D] 移动 | [鼠标] 环顾视口"), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineHeight;

	DrawText(TEXT("• [E] 准星拾取 (400cm 视线 / 50cm 磁性柔性吸附)"), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineHeight;

	DrawText(TEXT("• [R] 丢弃抛掷物品 (Chaos 0.6s 自适应休眠)"), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
	CurrentY += LineHeight;

	DrawText(TEXT("• 顶部 420px 8 航向罗盘实时导航"), FLinearColor(0.7f, 0.9f, 1.0f, 1.0f), LeftX, CurrentY, nullptr, 0.8f);
}
