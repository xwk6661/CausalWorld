// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * @brief 《黑河商路》统一 UI 色板与模态窗安全区盒模型
 *
 * 目标：
 *   1. 收敛所有 Overlay 的配色口径（黑曜石 + 哑金 + 羊皮纸白 + 暗朱红/苔藓绿/松石青），
 *      消除旧式刺眼纯色（亮粉红/亮薄荷绿）与散落硬编码 RGB；
 *   2. 提供统一的模态窗安全区（Header / Content / Footer），杜绝文字压底金边、
 *      页签撞左上角饰、右上按钮压边框等重叠问题；
 *   3. 明确区分 DrawUIKitBrush 的乘色 Tint（应始终接近白色）与回退 DrawRect 的底色。
 */
namespace CWUITheme
{
	// ---- 贴图乘色（传给 DrawUIKitBrush，严禁传入深色背景 RGB 导致贴图压黑）----
	inline const FLinearColor SpriteNormal(1.0f, 1.0f, 1.0f, 1.0f);
	inline const FLinearColor SpriteHover(1.12f, 1.08f, 0.96f, 1.0f);
	inline const FLinearColor SpriteSubtle(0.92f, 0.94f, 0.98f, 0.98f);
	inline const FLinearColor SpriteDimmed(0.76f, 0.78f, 0.84f, 0.95f);

	// ---- 黑曜石与哑金核心色板 ----
	inline const FLinearColor ScreenScrim(0.006f, 0.009f, 0.016f, 0.74f);
	inline const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.95f);
	inline const FLinearColor GoldTitle(0.98f, 0.87f, 0.48f, 1.0f);
	inline const FLinearColor CyanAccent(0.42f, 0.84f, 0.92f, 1.0f);

	// ---- 文本层级 ----
	inline const FLinearColor TextPrimary(0.94f, 0.93f, 0.90f, 1.0f);
	inline const FLinearColor TextSecondary(0.76f, 0.80f, 0.86f, 1.0f);
	inline const FLinearColor TextMuted(0.58f, 0.63f, 0.72f, 0.95f);

	// ---- 语义状态色（与黑曜石哑金协调的低饱和质感色）----
	inline const FLinearColor VitalHP(0.76f, 0.20f, 0.22f, 1.0f);
	inline const FLinearColor VitalAP(0.24f, 0.66f, 0.44f, 1.0f);
	inline const FLinearColor VitalCarry(0.82f, 0.64f, 0.24f, 1.0f);
	inline const FLinearColor VitalDanger(0.88f, 0.24f, 0.22f, 1.0f);
	inline const FLinearColor SkillFill(0.30f, 0.70f, 0.82f, 1.0f);

	// ---- 回退白盒底色（仅在 DrawUIKitBrush 返回 false 时用于 DrawRect）----
	inline const FLinearColor FallbackPanelBg(0.024f, 0.031f, 0.048f, 0.97f);
	inline const FLinearColor FallbackSubBg(0.018f, 0.024f, 0.038f, 0.94f);
	inline const FLinearColor FallbackCardBg(0.035f, 0.046f, 0.068f, 0.92f);
	inline const FLinearColor FallbackCardHover(0.095f, 0.125f, 0.185f, 0.96f);

	// ---- 统一度量 ----
	constexpr float ModalMaxCornerPx = 28.0f;
	constexpr float CardMaxCornerPx  = 16.0f;
	constexpr float BtnMaxCornerPx   = 14.0f;
}

/**
 * @struct FCWModalChromeLayout
 * @brief 模态窗安全区切分结果（保证任何子控件/提示字不压外框金边与角饰）
 */
struct FCWModalChromeLayout
{
	float ModalX = 0.0f;
	float ModalY = 0.0f;
	float ModalW = 0.0f;
	float ModalH = 0.0f;

	// 顶栏横幅矩形（内缩避开外框顶/左右金边）
	float BannerX = 0.0f;
	float BannerY = 0.0f;
	float BannerW = 0.0f;
	float BannerH = 0.0f;

	// 顶栏内安全起止 X（避开左右角饰）
	float HeaderLeftX = 0.0f;
	float HeaderRightX = 0.0f;

	// 主体内容安全区
	float ContentX = 0.0f;
	float ContentY = 0.0f;
	float ContentW = 0.0f;
	float ContentH = 0.0f;

	// 底部提示栏安全 Y（位于底金边上方至少 16px 净空处）
	float FooterY = 0.0f;

	static FCWModalChromeLayout Build(
		float InModalX, float InModalY, float InModalW, float InModalH,
		float InHeaderH = 48.0f, float InFooterH = 26.0f,
		float InSidePad = 24.0f, float InCornerClearance = 38.0f)
	{
		FCWModalChromeLayout L;
		L.ModalX = InModalX;
		L.ModalY = InModalY;
		L.ModalW = InModalW;
		L.ModalH = InModalH;

		// 横幅紧贴外框内沿，不压左右外金边
		L.BannerX = InModalX + 14.0f;
		L.BannerY = InModalY + 8.0f;
		L.BannerW = InModalW - 28.0f;
		L.BannerH = InHeaderH;

		L.HeaderLeftX = InModalX + InCornerClearance;
		L.HeaderRightX = InModalX + InModalW - InCornerClearance;

		L.ContentX = InModalX + InSidePad;
		L.ContentY = L.BannerY + L.BannerH + 10.0f;
		L.ContentW = InModalW - InSidePad * 2.0f;

		const float BottomBorderSafe = 22.0f;
		L.FooterY = InModalY + InModalH - BottomBorderSafe - InFooterH + 4.0f;
		L.ContentH = FMath::Max(40.0f, (InModalY + InModalH - BottomBorderSafe - InFooterH - 6.0f) - L.ContentY);
		return L;
	}
};
