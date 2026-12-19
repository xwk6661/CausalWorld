// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CWSemanticTypes.generated.h"

// ==============================================================================
// 通用五维事实载荷 (从 CWSemanticTypes 收口至此，随核心世界状态长期保留)
// ==============================================================================

/** 物证真实性标签 */
UENUM(BlueprintType)
enum class ECWAuthenticityTag : uint8
{
	Authentic    UMETA(DisplayName = "真凭实据"),
	Forged_Low   UMETA(DisplayName = "劣质伪证/空口无凭"),
	Forged_High  UMETA(DisplayName = "高仿伪证")
};

/** 语义载荷承载形式类别 */
UENUM(BlueprintType)
enum class ECWPayloadType : uint8
{
	Item         UMETA(DisplayName = "实物道具"),
	Clue         UMETA(DisplayName = "情报线索"),
	WorldFact    UMETA(DisplayName = "既定世界事实")
};

/** 双轨载荷语法形式 */
UENUM(BlueprintType)
enum class ECWPayloadForm : uint8
{
	EntityItem   UMETA(DisplayName = "实物道具轨"),
	EventFact    UMETA(DisplayName = "既定事实/情报轨")
};

/** 5 维原子元组结构 */
USTRUCT(BlueprintType)
struct FCWPayloadAtomicTuple
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag CategoryTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName SubjectEntityID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag ActionOrEffectTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName ObjectEntityID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag StateOrAuthTag;
};

/** 通用语义条目 */
USTRUCT(BlueprintType)
struct FCWSemanticEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FName EntryID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadType PayloadType = ECWPayloadType::Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTagContainer NativeFuncTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FCWPayloadAtomicTuple AtomicTuple;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag ForgeryFlawTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	bool bConcealed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWAuthenticityTag AuthenticityTag = ECWAuthenticityTag::Authentic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 StackCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag QuestTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadForm PayloadForm = ECWPayloadForm::EntityItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 LeveragePower = 15;

	static FCWSemanticEntry MakeItem(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 15)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::Item;
		E.PayloadForm = ECWPayloadForm::EntityItem;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	static FCWSemanticEntry MakeClue(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 20)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::Clue;
		E.PayloadForm = ECWPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	static FCWSemanticEntry MakeFact(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::WorldFact;
		E.PayloadForm = ECWPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		return E;
	}
};

