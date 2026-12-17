// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "CWOverheadBarkWidget.generated.h"

class UBorder;
class UImage;
class USizeBox;
class UTextBlock;

/**
 * @class UCWOverheadBarkWidget
 * @brief Stage 2 试点：NPC 头顶 Bark 气泡的 C++ 逻辑基类（配合轻量 WBP_CWOverheadBark 壳使用）
 *
 * 架构边界：
 * - C++ 负责数据填充、透明度/字号缩放、颜色同步与空指针安全防卫；
 * - 蓝图子类（WBP_CWOverheadBark）负责视觉布局、九宫格底框、字体描边与动效微调；
 * - 强制绑定控件（BindWidget）：SpeakerText、BodyText；
 * - 可选绑定控件（BindWidgetOptional）：RootBorder、AccentStrip、StripSizeBox、ContentSizeBox、TailGlyph。
 */
UCLASS(Abstract, Blueprintable, BlueprintType)
class CAUSALWORLD_API UCWOverheadBarkWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	/** @brief 将运行时 Bark 数据应用到绑定的 UMG 控件，并触发蓝图视觉钩子 */
	UFUNCTION(BlueprintCallable, Category = "CW|UI|Bark")
	void ApplyBarkData(
		const FString& SpeakerName,
		const FString& Message,
		const FLinearColor& AccentColor,
		float Alpha,
		float UIScale,
		float MaxWidth);

	/** @brief 蓝图扩展事件：Bark 内容或主色刷新后触发，可用于叠加淡入动效或装饰变色 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|UI|Bark", meta = (DisplayName = "On Bark Updated"))
	void BP_OnBarkUpdated(const FText& Speaker, const FText& Message, FLinearColor AccentColor);

protected:
	/** @brief 发言人名称文本（必填 BindWidget） */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidget))
	TObjectPtr<UTextBlock> SpeakerText = nullptr;

	/** @brief 气泡正文文本（必填 BindWidget，建议在 WBP 中开启 AutoWrapText） */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidget))
	TObjectPtr<UTextBlock> BodyText = nullptr;

	/** @brief 可选：外层底框 Border */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> RootBorder = nullptr;

	/** @brief 可选：左侧阵营/情绪色条 Image */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidgetOptional))
	TObjectPtr<UImage> AccentStrip = nullptr;

	/** @brief 可选：色条尺寸盒 */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> StripSizeBox = nullptr;

	/** @brief 可选：正文最大宽度约束盒 */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> ContentSizeBox = nullptr;

	/** @brief 可选：气泡底部指向箭头文本 */
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TailGlyph = nullptr;
};
