// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AIWorldTypes.h"
#include "AIWorldNPCCharacter.generated.h"

class USpecialStatsComponent;
class USmartObjectComponent;
class UStaticMeshComponent;

/**
 * AAIWorldNPCCharacter
 * Interactive NPC actor for dialogue and three-channel negotiation slices.
 * Equipped with USpecialStatsComponent and USmartObjectComponent.
 */
UCLASS()
class AIWORLD_API AAIWorldNPCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAIWorldNPCCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> AvatarMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SPECIAL")
	TObjectPtr<USpecialStatsComponent> SpecialStats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SmartObject")
	TObjectPtr<USmartObjectComponent> SmartObject;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	FName NPCID = FName(TEXT("Guard_Greg"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	int32 BaseNegotiationDifficulty = 60;

	virtual void BeginPlay() override;

	/** Get 3D diamond box / nameplate overhead location */
	FVector GetOverheadPromptLocation() const;
};
