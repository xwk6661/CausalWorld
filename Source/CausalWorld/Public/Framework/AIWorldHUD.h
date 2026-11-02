// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AIWorldTypes.h"
#include "Dialogue/AIWorldDialogueTypes.h"
#include "AIWorldHUD.generated.h"

class AAIWorldNPCCharacter;

USTRUCT(BlueprintType)
struct FFloatingDamage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float Damage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bCritical = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float RemainingLife = 0.9f;
};

USTRUCT(BlueprintType)
struct FCompassPOI
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass")
	FLinearColor MarkerColor = FLinearColor(1.0f, 0.8f, 0.2f);
};

/**
 * AAIWorldHUD
 * Canvas HUD implementing 420px top 8-heading compass, reticle, dynamic interaction prompts,
 * top-right situation briefings, and three-channel negotiation & dialogue modal with mouse & auto-wrap.
 * Pure Chinese user interface without bilingual text.
 */
UCLASS()
class CAUSALWORLD_API AAIWorldHUD : public AHUD
{
	GENERATED_BODY()

public:
	AAIWorldHUD();

	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Compass")
	float CompassWidth = 420.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Compass")
	float CompassHeight = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Compass")
	float CompassTopOffset = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Compass")
	float CompassHalfFOV = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Compass")
	TArray<FCompassPOI> TrackedPOIs;

	// Dialogue & Negotiation State
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	bool bIsDialogueActive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	TObjectPtr<AAIWorldNPCCharacter> CurrentDialogueNPC = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	FNegotiationTurnResult LatestNegotiationResult;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	bool bHasNegotiationResult = false;

	// Inventory & Character Sheet State
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Inventory")
	bool bIsInventoryActive = false;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Compass")
	void RegisterPOI(FName Name, const FVector& Location, FLinearColor Color = FLinearColor(1.f, 0.8f, 0.2f));

	UFUNCTION(BlueprintPure, Category = "AIWorld|Compass")
	static bool CalculateCompassPosition(
		float CenterX,
		float BarWidth,
		float HalfFOV,
		float CameraYaw,
		float TargetYaw,
		float& OutScreenX);

	/** Open dialogue with the given NPC (pauses game, shows mouse) */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void OpenDialogue(AAIWorldNPCCharacter* InNPC);

	/** Close dialogue modal (unpauses game, hides mouse) */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void CloseDialogue();

	/** Execute option [1], [2], or [3] */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void ExecuteChannelOption(int32 OptionIndex);

	/** Handle mouse click while in dialogue mode */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void HandleMouseClick();

	UFUNCTION(BlueprintPure, Category = "AIWorld|Dialogue")
	bool IsDialogueOpen() const { return bIsDialogueActive; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Inventory")
	void ToggleInventory();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Inventory")
	void OpenInventory();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Inventory")
	void CloseInventory();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Inventory")
	void DropInventoryItem(int32 ItemIndex);

	UFUNCTION(BlueprintPure, Category = "AIWorld|Inventory")
	bool IsInventoryOpen() const { return bIsInventoryActive; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void ShowHitMarker() { HitMarkerTimer = 0.25f; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void AddFloatingDamage(float InDamage, bool bInCrit, const FVector& InWorldLoc);

	/** Multi-line auto-wrapping text drawing helper */
	int32 DrawWrappedText(
		const FString& InText,
		const FLinearColor& Color,
		float StartX,
		float StartY,
		float MaxWidth,
		float LineSpacing = 22.0f,
		float Scale = 1.0f,
		UFont* InFont = nullptr);

private:
	void DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc);
	void DrawCrosshair(float CenterX, float CenterY);
	void DrawInteractionPrompt(float CenterX, float CenterY);
	void DrawControlsHelp(float ScreenWidth, float ScreenHeight);
	void DrawSituationWidget(float ScreenWidth, float ScreenHeight);
	void DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight);
	void DrawCharacterInventoryModal(float ScreenWidth, float ScreenHeight);
	void DrawCombatHUD(float ScreenWidth, float ScreenHeight);

	float HitMarkerTimer = 0.0f;
	TArray<FFloatingDamage> ActiveFloatingDamages;

	// Mouse hit test bounding boxes
	FBox2D OptionRects[3];
	TArray<FBox2D> DynamicOptionRects;
	TArray<bool> DynamicOptionEnabled;
	TArray<FString> DynamicOptionDisabledReasons;
	FBox2D CloseButtonRect;
	int32 HoveredOptionIndex = -1;
	bool bCloseButtonHovered = false;

	// Inventory interactive hit boxes
	TArray<FBox2D> InventoryDropButtonRects;
	int32 HoveredDropItemIndex = -1;
};
