// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWCharacterProbeLibrary.generated.h"

/**
 * @class UCWCharacterProbeLibrary
 * @brief 角色数据化验收探针（编辑器专用）：手势库与 NPC 视觉档案的运行时解析结果。
 *
 * 供 `Scripts/verify_character_tables.py` 对照"改造前 C++ 逻辑"验证零语义回归。
 */
UCLASS()
class THECOVERTWEBEDITOR_API UCWCharacterProbeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 手势库是否就绪 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Character")
	static bool IsGestureLibraryReady();

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Character")
	static int32 GetGestureRowCount();

	/**
	 * @brief 按旧式手势名解析，返回 "AnimName|FullBody"（未命中返回空串）
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Character")
	static FString ResolveGesture(const FString& GestureName);

	/** @brief NPC 视觉档案是否就绪 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Character")
	static bool IsNPCVisualProfileReady();

	/** @brief 按原型返回骨骼网格资源名（未命中/未配置返回空串） */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Character")
	static FString ResolveNPCProfileMesh(const FString& Archetype);
};
