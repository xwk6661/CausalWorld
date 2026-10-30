// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AIWorldHUD.generated.h"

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
 * Canvas HUD implementing 420px top 8-heading compass, reticle, and dynamic interaction prompts.
 * Complies with UE5_客户端架构与自动化测试规约 §2.3.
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

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Compass")
	void RegisterPOI(FName Name, const FVector& Location, FLinearColor Color = FLinearColor(1.f, 0.8f, 0.2f));

	/** Computes horizontal screen X on compass bar for given relative delta angle. Returns false if outside FOV. */
	UFUNCTION(BlueprintPure, Category = "AIWorld|Compass")
	static bool CalculateCompassPosition(
		float CenterX,
		float BarWidth,
		float HalfFOV,
		float CameraYaw,
		float TargetYaw,
		float& OutScreenX);

private:
	void DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc);
	void DrawCrosshair(float CenterX, float CenterY);
	void DrawInteractionPrompt(float CenterX, float CenterY);
	void DrawControlsHelp();
};
