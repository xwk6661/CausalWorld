// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Dialogue/CWDialogueTypes.h"
#include "CWDialogueScriptAsset.generated.h"

/**
 * @class UCWDialogueScriptAsset
 * @brief 对白脚本资源容器
 *
 * 负责从 Content 目录下的 `.dialogue` 文本文件中解析类 SUDS DSL 语法树，
 * 构造内存节点哈希映射表 (Nodes Map)。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWDialogueScriptAsset : public UObject
{
	GENERATED_BODY()

public:
	/** @brief 脚本资源唯一标识 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName ScriptID;

	/** @brief 默认起始对话节点 ID（缺省为 Greeting） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName DefaultStartNodeID = FName(TEXT("Greeting"));

	/** @brief 解析完成的节点映射字典 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TMap<FName, FCWDialogueNode> Nodes;

	/**
	 * @brief 从项目磁盘相对路径加载并解析 DSL 文件
	 * @param FilePath 脚本相对路径（如 "Dialogue/NorthGateGuard.dialogue"）
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool LoadFromFile(const FString& FilePath);

	/**
	 * @brief 解析原始 DSL 字符串并构建对话语法树
	 * @param ScriptContent 类 SUDS 纯文本 DSL 内容
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool ParseScriptText(const FString& ScriptContent);

	/** @brief 根据节点 ID 查找对应节点结构体指针 */
	const FCWDialogueNode* FindNode(FName NodeID) const;
};
