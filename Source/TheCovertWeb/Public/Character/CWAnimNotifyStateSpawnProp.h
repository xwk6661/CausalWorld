// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Engine/StaticMesh.h"
#include "CWAnimNotifyStateSpawnProp.generated.h"

class UStaticMeshComponent;

/**
 * @class UCWAnimNotifyStateSpawnProp
 * @brief 通用动画演出临时道具挂件 NotifyState
 *
 * 用于在 UAnimMontage 时间轴中挂接临时演出物件（如羊皮纸、印章、账本、火把）：
 * NotifyBegin 自动附着到骨骼 Socket，NotifyEnd（含动画被战斗/移动打断）自动销毁，
 * 彻底将复杂动作的道具演出与 C++ 业务逻辑隔离。
 */
UCLASS(meta = (DisplayName = "CW Spawn Presentation Prop"))
class THECOVERTWEB_API UCWAnimNotifyStateSpawnProp : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** 要挂载的临时静态网格体（软引用，零硬编码路径） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PresentationProp")
	TSoftObjectPtr<UStaticMesh> PropMesh;

	/** 目标骨骼插槽名（如 hand_r / hand_l） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PresentationProp")
	FName AttachSocketName = FName(TEXT("hand_r"));

	/** 相对插槽的局部变换 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PresentationProp")
	FTransform RelativeTransform = FTransform::Identity;

	virtual void NotifyBegin(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyEnd(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

private:
	/** 按目标 SkeletalMeshComponent 跟踪当前临时挂件，防止多 NPC 共用同一 Montage 资产串台 */
	UPROPERTY(Transient)
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, TWeakObjectPtr<UStaticMeshComponent>> SpawnedProps;
};
