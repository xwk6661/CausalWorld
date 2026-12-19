// Copyright TheCovertWeb Project. All Rights Reserved.

/**
 * @file CWHUDRootWidgetInternal.h
 * @brief UCWHUDRootWidget 各界面域拆分实现共享的内部布局与样式内联辅助
 *
 * 架构说明：
 * - 本头文件仅限 Private/UI/ 下的 CWHUDRootWidget_*.cpp 内部包含，严禁暴露到 Public/；
 * - 所有辅助函数均内置空指针防卫，避免在控件尚未构建或销毁阶段触发空解引用。
 */

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "GameFramework/PlayerController.h"

namespace CWHUDRootWidgetInternal
{
	/** @brief 安全获取控件所在的 UCanvasPanelSlot（非 Canvas 子项或空指针返回 nullptr） */
	inline UCanvasPanelSlot* CanvasSlotOf(UWidget* Widget)
	{
		return Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
	}

	/** @brief 安全设置 Canvas 子控件的左上角像素坐标 */
	inline void SetSlotPos(UWidget* Widget, const FVector2D& Position)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
		}
	}

	/** @brief 安全同时设置 Canvas 子控件的坐标与宽高尺寸 */
	inline void SetSlotPosSize(UWidget* Widget, const FVector2D& Position, const FVector2D& Size)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
		}
	}

	/** @brief 安全更新文本字号（下限钳制为 6pt，避免缩放到极小分辨率时字体不可读或触发 Slate 警告） */
	inline void SetFontSize(UTextBlock* Text, float Size)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FMath::Max(6, FMath::RoundToInt(Size));
		Text->SetFont(Font);
	}

	/** @brief 安全更新文本前景色 */
	inline void SetTextColor(UTextBlock* Text, const FLinearColor& Color)
	{
		if (Text)
		{
			Text->SetColorAndOpacity(FSlateColor(Color));
		}
	}

	/** @brief 按给定缩放系数乘算颜色 Alpha 通道（系数钳制在 [0, 1] 区间） */
	inline FLinearColor WithAlpha(const FLinearColor& Color, float Alpha)
	{
		FLinearColor Result = Color;
		Result.A *= FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Result;
	}

	/** @brief 安全设置 UImage 的乘色 Tint（注意：带纹理素材应保持接近白色以免压黑） */
	inline void SetImageTint(UImage* Image, const FLinearColor& Color)
	{
		if (Image)
		{
			Image->SetColorAndOpacity(Color);
		}
	}

	/**
	 * @brief 将 3D 世界坐标投影到 UMG CanvasPanel 逻辑坐标系（已自动完成 DPI 缩放换算）
	 *
	 * 修复直接使用 APlayerController::ProjectWorldLocationToScreen 返回物理视口像素、
	 * 导致 720p/非 1.0 DPI 下头顶 Bark / 交互提示 / 锁定准星严重偏左上的坐标系错位问题。
	 */
	inline bool ProjectWorldToHUDCanvas(
		APlayerController* PC,
		const FVector& WorldLocation,
		FVector2D& OutCanvasPos)
	{
		if (!PC)
		{
			return false;
		}
		return UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
			PC, WorldLocation, OutCanvasPos, /*bPlayerViewportRelative=*/false);
	}
}
