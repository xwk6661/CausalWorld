// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AIWorldTypes.h"
#include "Dialogue/AIWorldDialogueTypes.h"
#include "Framework/AIWorldSaveManager.h"

UENUM(BlueprintType)
enum class EPauseSubMenuMode : uint8
{
	Main            UMETA(DisplayName = "主菜单 (Main)"),
	SaveGameBrowser UMETA(DisplayName = "储存游戏 (Save Game)"),
	LoadGameBrowser UMETA(DisplayName = "读取进度 (Load Game)")
};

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
USTRUCT(BlueprintType)
struct FHUDNotification
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Notification")
	FString Message;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Notification")
	FLinearColor Color = FLinearColor(0.2f, 1.0f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Notification")
	float RemainingTime = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Notification")
	float TotalDuration = 3.5f;
};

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
	double LastUIClosedTime = 0.0;

	UFUNCTION(BlueprintPure, Category = "AIWorld|HUD")
	double GetLastUIClosedTime() const { return LastUIClosedTime; }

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

	// Corpse Looting State (Skyrim-style)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Looting")
	bool bIsLootingActive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Looting")
	TObjectPtr<AAIWorldNPCCharacter> CurrentLootingNPC = nullptr;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Looting")
	void OpenLooting(AAIWorldNPCCharacter* InNPC);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Looting")
	void CloseLooting();

	UFUNCTION(BlueprintPure, Category = "AIWorld|Looting")
	bool IsLootingOpen() const { return bIsLootingActive; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Looting")
	void LootItem(int32 ItemIndex);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Looting")
	void LootAllItems();

	// Pause Menu State
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|PauseMenu")
	bool bIsPauseMenuActive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|PauseMenu")
	EPauseSubMenuMode PauseSubMenuMode = EPauseSubMenuMode::Main;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void OpenPauseMenu();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void ClosePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void TogglePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void OpenSaveGameBrowser();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void OpenLoadGameBrowser();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void BackToPauseMainMenu();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|PauseMenu")
	void RefreshSaveSlotList();

	UFUNCTION(BlueprintPure, Category = "AIWorld|PauseMenu")
	bool IsPauseMenuOpen() const { return bIsPauseMenuActive; }

	UFUNCTION(BlueprintPure, Category = "AIWorld|HUD")
	bool IsAnyModalOpen() const { return bIsDialogueActive || bIsInventoryActive || bIsLootingActive || bIsPauseMenuActive; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void ShowHitMarker() { HitMarkerTimer = 0.25f; }

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void AddFloatingDamage(float InDamage, bool bInCrit, const FVector& InWorldLoc);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|HUD")
	void ShowNotification(const FString& Message, FLinearColor Color = FLinearColor(0.2f, 1.0f, 0.4f), float Duration = 3.5f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|HUD")
	TArray<FHUDNotification> ActiveNotifications;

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
	void DrawLootingModal(float ScreenWidth, float ScreenHeight);
	void DrawPauseMenuModal(float ScreenWidth, float ScreenHeight);
	void DrawSaveGameBrowserModal(float ScreenWidth, float ScreenHeight);
	void DrawLoadGameBrowserModal(float ScreenWidth, float ScreenHeight);
	void DrawCombatHUD(float ScreenWidth, float ScreenHeight);
	void DrawNotifications(float CenterX, float TopY);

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

	// Looting interactive hit boxes
	TArray<FBox2D> LootItemButtonRects;
	int32 HoveredLootItemIndex = -1;
	FBox2D LootTakeAllButtonRect;
	bool bLootTakeAllHovered = false;
	FBox2D LootCloseButtonRect;
	bool bLootCloseHovered = false;

	// Pause menu interactive hit boxes
	TArray<FBox2D> PauseMenuButtonRects;
	int32 HoveredPauseMenuItem = -1;

	// Save & Load browser hit boxes
	TArray<FAISaveSlotMetadata> CachedSaveSlots;
	TArray<FBox2D> SaveSlotRowRects;
	TArray<FBox2D> SaveSlotActionLoadRects;
	TArray<FBox2D> SaveSlotActionDeleteRects;
	FBox2D SaveCreateNewButtonRect;
	bool bSaveCreateNewHovered = false;
	FBox2D SaveBackToMenuButtonRect;
	bool bSaveBackToMenuHovered = false;
	int32 HoveredSaveSlotIndex = -1;
	int32 HoveredSaveAction = -1; // 0 = Load, 1 = Delete
};
