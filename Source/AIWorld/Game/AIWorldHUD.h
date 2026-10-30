// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AIWorldTypes.h"
#include "AIWorldHUD.generated.h"

class AAIWorldNPCCharacter;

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
 * and three-channel negotiation & dialogue modal.
 * Pure Chinese user interface without bilingual text.
 */
UCLASS()
class AIWORLD_API AAIWorldHUD : public AHUD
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

	/** Open dialogue with the given NPC */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void OpenDialogue(AAIWorldNPCCharacter* InNPC);

	/** Close dialogue modal */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void CloseDialogue();

	/** Execute option [1], [2], or [3] */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void ExecuteChannelOption(int32 OptionIndex);

	UFUNCTION(BlueprintPure, Category = "AIWorld|Dialogue")
	bool IsDialogueOpen() const { return bIsDialogueActive; }

private:
	void DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc);
	void DrawCrosshair(float CenterX, float CenterY);
	void DrawInteractionPrompt(float CenterX, float CenterY);
	void DrawControlsHelp();
	void DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight);
};
