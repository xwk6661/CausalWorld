// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDCharacterSheetOverlay.h"

#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"
#include "Core/CWHUD.h"
#include "UI/CWCharacterSheetWidget.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

void UCWHUDCharacterSheetOverlay::ToggleCharacterSheet(ACWHUD* HUD)
{
	if (!HUD)
	{
		return;
	}

	if (HUD->bIsCharacterSheetActive)
	{
		CloseCharacterSheet(HUD);
	}
	else
	{
		OpenCharacterSheet(HUD);
	}
}

void UCWHUDCharacterSheetOverlay::OpenCharacterSheet(ACWHUD* HUD)
{
	if (!HUD || HUD->bIsDialogueActive)
	{
		return;
	}

	HUD->CloseAllModalStates();
	HUD->bIsCharacterSheetActive = true;
	HUD->bCloseButtonHovered = false;

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);

		if (HUD->CharacterSheetWidgetClass)
		{
			if (!HUD->ActiveCharacterSheetWidget)
			{
				HUD->ActiveCharacterSheetWidget = CreateWidget<UCWCharacterSheetWidget>(PC, HUD->CharacterSheetWidgetClass);
			}
			if (HUD->ActiveCharacterSheetWidget)
			{
				if (!HUD->ActiveCharacterSheetWidget->IsInViewport())
				{
					HUD->ActiveCharacterSheetWidget->AddToViewport(10);
				}
				HUD->ActiveCharacterSheetWidget->OnModalOpened();
			}
		}
	}
}

void UCWHUDCharacterSheetOverlay::CloseCharacterSheet(ACWHUD* HUD)
{
	if (!HUD)
	{
		return;
	}

	HUD->bIsCharacterSheetActive = false;
	HUD->bCloseButtonHovered = false;

	if (HUD->ActiveCharacterSheetWidget && HUD->ActiveCharacterSheetWidget->IsInViewport())
	{
		HUD->ActiveCharacterSheetWidget->OnModalClosed();
		HUD->ActiveCharacterSheetWidget->RemoveFromParent();
	}

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}

void UCWHUDCharacterSheetOverlay::DrawCharacterSheetModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD)
	{
		return;
	}

	if (HUD->ActiveCharacterSheetWidget && HUD->ActiveCharacterSheetWidget->IsInViewport())
	{
		return;
	}

	const float ModalW = 1060.0f;
	const float ModalH = 620.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const FLinearColor SubPanelBg = CWUITheme::FallbackSubBg;
	const FLinearColor CyanAccent = CWUITheme::CyanAccent;

	const float HeaderH = 46.0f;
	const FCWModalChromeLayout Layout = FCWModalChromeLayout::Build(ModalX, ModalY, ModalW, ModalH, HeaderH, 24.0f, 24.0f, 44.0f);

	// 1. 全屏暗角与主体框体
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), ModalX + 7.0f, ModalY + 7.0f, ModalW, ModalH);
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// 2. 顶部导航栏（内嵌于安全区，不压左右角饰）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH, CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(FLinearColor(0.042f, 0.058f, 0.092f, 0.98f), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH);
		HUD->DrawLine(Layout.BannerX, Layout.BannerY + Layout.BannerH, Layout.BannerX + Layout.BannerW, Layout.BannerY + Layout.BannerH, GoldBorder, 1.5f);
	}

	// 角色档案 Active Tab Pill（从 HeaderLeftX 起排，彻底避开左上金角）
	const float CharTabX = Layout.HeaderLeftX;
	const float TabH = 28.0f;
	const float TabY = Layout.BannerY + (Layout.BannerH - TabH) * 0.5f;
	const float TabW = 166.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavActive"), CharTabX, TabY, TabW, TabH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), CharTabX, TabY, TabW, TabH);
		HUD->DrawLine(CharTabX, TabY, CharTabX + TabW, TabY, GoldTitle, 1.6f);
	}
	HUD->DrawText(TEXT("角色档案与属性 [K]"), FLinearColor::White, CharTabX + 14.0f, TabY + 7.0f, nullptr, 0.96f);

	// 快速切入行囊按钮
	const float InvTabX = CharTabX + TabW + 10.0f;
	HUD->CharSheetSwitchToInventoryRect = FBox2D(FVector2D(InvTabX, TabY), FVector2D(InvTabX + TabW, TabY + TabH));
	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavInactive"), InvTabX, TabY, TabW, TabH))
	{
		HUD->DrawRect(FLinearColor(0.08f, 0.11f, 0.17f, 0.94f), InvTabX, TabY, TabW, TabH);
		HUD->DrawLine(InvTabX, TabY, InvTabX + TabW, TabY, FLinearColor(0.35f, 0.42f, 0.55f), 1.0f);
	}
	HUD->DrawText(TEXT("切换：随身行囊 [I]"), FLinearColor(0.80f, 0.86f, 0.94f), InvTabX + 16.0f, TabY + 7.0f, nullptr, 0.94f);

	// 关闭按钮（右对齐于 HeaderRightX）
	const float CloseW = 108.0f;
	const float CloseH = TabH;
	const float CloseX = Layout.HeaderRightX - CloseW;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, TabY), FVector2D(CloseX + CloseW, TabY + CloseH));
	const FName CloseSkin = HUD->bCloseButtonHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseSkin, CloseX, TabY, CloseW, CloseH, HUD->bCloseButtonHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.92f), CloseX, TabY, CloseW, CloseH);
	}
	HUD->DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 12.0f, TabY + 7.0f, nullptr, 0.92f);

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const FCWItemStackContainer* Inv = WS ? WS->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	HUD->StatPlusButtonRects.Empty();
	HUD->SkillPlusButtonRects.Empty();

	if (!Stats)
	{
		HUD->DrawText(TEXT("未检测到角色属性组件"), FLinearColor::Red, ModalX + 40.0f, ModalY + 90.0f, nullptr, 1.1f);
		return;
	}

	// 顶部等级与经验胶囊
	const int32 MaxXP = FMath::Max(100, Stats->CharacterLevel * 100);
	HUD->DrawText(FString::Printf(TEXT("LV.%d  流浪调查者   ·   经验 %d / %d"), Stats->CharacterLevel, Stats->CurrentXP, MaxXP),
		GoldTitle, InvTabX + TabW + 32.0f, TabY + 6.0f, nullptr, 0.95f);

	const float BodyY = Layout.ContentY;
	const float ColH = Layout.ContentH;

	// ==============================================================
	// 左栏 (Width: 274px): 角色立绘徽记 + 生存资源槽 + 战斗衍生概览
	// ==============================================================
	const float LeftX = Layout.ContentX;
	const float LeftW = 272.0f;
	// 重要：DrawUIKitBrush 必须传 SpriteNormal（不可传深色 SubPanelBg 压黑纹理）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), LeftX, BodyY, LeftW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, LeftX, BodyY, LeftW, ColH);
		HUD->DrawLine(LeftX, BodyY, LeftX + LeftW, BodyY, GoldBorder, 1.2f);
	}

	// 角色徽章与肖像卡片（统一走 UI_Row_ListCard）
	const float CrestX = LeftX + 14.0f;
	const float CrestY = BodyY + 12.0f;
	const float CrestW = LeftW - 28.0f;
	const float CrestH = 114.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CrestX, CrestY, CrestW, CrestH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.04f, 0.055f, 0.088f, 0.95f), CrestX, CrestY, CrestW, CrestH);
		HUD->DrawLine(CrestX, CrestY, CrestX + CrestW, CrestY, GoldBorder, 1.0f);
		HUD->DrawLine(CrestX, CrestY + CrestH, CrestX + CrestW, CrestY + CrestH, GoldBorder, 1.0f);
	}

	// 纹章圆盾框占位符
	const float AvatarSize = 68.0f;
	const float AvatarX = CrestX + 14.0f;
	const float AvatarY = CrestY + 26.0f;
	// 肖像托框（2D-11）+ 主角头像（2D-04 Player 格）；缺图回退 "侠" 字方框
	const bool bPortraitFrame = HUD->DrawUIKitIcon(TEXT("CMP_PortraitFrame_256"), AvatarX - 4.0f, AvatarY - 4.0f,
		AvatarSize + 8.0f, AvatarSize + 8.0f);
	const bool bPortrait = HUD->DrawUIKitIcon(CWUIKitMap::PortraitForPlayer(), AvatarX + 3.0f, AvatarY + 3.0f,
		AvatarSize - 6.0f, AvatarSize - 6.0f);
	if (!bPortrait)
	{
		HUD->DrawRect(FLinearColor(0.18f, 0.24f, 0.34f, 0.95f), AvatarX, AvatarY, AvatarSize, AvatarSize);
		HUD->DrawLine(AvatarX, AvatarY, AvatarX + AvatarSize, AvatarY, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY + AvatarSize, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY, AvatarX, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX + AvatarSize, AvatarY, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawText(TEXT("侠"), GoldTitle, AvatarX + 20.0f, AvatarY + 16.0f, nullptr, 1.85f);
	}
	else if (!bPortraitFrame)
	{
		HUD->DrawLine(AvatarX, AvatarY, AvatarX + AvatarSize, AvatarY, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY + AvatarSize, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY, AvatarX, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX + AvatarSize, AvatarY, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
	}
	// 中立徽章放在角色名称右侧，不遮挡人物立绘肩部
	HUD->DrawText(TEXT("无名旅人"), GoldTitle, AvatarX + AvatarSize + 14.0f, AvatarY + 4.0f, nullptr, 1.12f);
	HUD->DrawUIKitIconSize(TEXT("UI_Fac_Neutral"), CrestX + CrestW - 26.0f, AvatarY + 2.0f, 18.0f);
	HUD->DrawText(FString::Printf(TEXT("等阶: Lv.%d 调查者"), Stats->CharacterLevel), FLinearColor(0.82f, 0.88f, 0.96f), AvatarX + AvatarSize + 14.0f, AvatarY + 30.0f, nullptr, 0.84f);
	const int32 CoinsCount = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
	HUD->DrawText(FString::Printf(TEXT("随身银币: %d 枚"), CoinsCount), FLinearColor(0.95f, 0.82f, 0.35f), AvatarX + AvatarSize + 14.0f, AvatarY + 50.0f, nullptr, 0.82f);

	// 生存计量条：生命 / 体力 / 负重
	float LeftY = CrestY + CrestH + 16.0f;
	auto DrawVitalBar = [&](const FString& Label, const TCHAR* VitalKey, float CurVal, float MaxVal,
		const TCHAR* Unit, const FLinearColor& FillCol)
	{
		// 2D-06 生存图标（生命/行动力/负重）；缺图则纯文字，布局不变
		const float IconSize = 15.0f;
		const bool bIcon = HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(VitalKey), CrestX, LeftY - 2.0f, IconSize);
		const float LabelX = CrestX + (bIcon ? IconSize + 5.0f : 0.0f);
		HUD->DrawText(Label, FLinearColor(0.86f, 0.90f, 0.96f), LabelX, LeftY, nullptr, 0.86f);
		const FString ValTxt = FString::Printf(TEXT("%.0f / %.0f %s"), CurVal, MaxVal, Unit);
		HUD->DrawText(ValTxt, FLinearColor::White, CrestX + CrestW - 108.0f, LeftY, nullptr, 0.82f);
		LeftY += 18.0f;
		const float Ratio = FMath::Clamp(CurVal / FMath::Max(1.0f, MaxVal), 0.0f, 1.0f);
		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), CrestX, LeftY, CrestW, 12.0f, Ratio, FillCol))
		{
			HUD->DrawRect(FLinearColor(0.06f, 0.08f, 0.12f), CrestX, LeftY, CrestW, 12.0f);
			HUD->DrawRect(FillCol, CrestX, LeftY, CrestW * Ratio, 12.0f);
			HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, FLinearColor(0.35f, 0.40f, 0.50f), 1.0f);
		}
		LeftY += 20.0f;
	};

	DrawVitalBar(TEXT("生命值 (HP)"), TEXT("HP"), Stats->CurrentHealth, Stats->GetMaxHealth(), TEXT(""), CWUITheme::VitalHP);
	DrawVitalBar(TEXT("行动力 / 耐力 (AP)"), TEXT("AP"), Stats->CurrentActionPoints, Stats->GetMaxActionPoints(), TEXT(""), CWUITheme::VitalAP);
	DrawVitalBar(TEXT("行囊负重"), TEXT("Carry"), Stats->CurrentCarryWeight, Stats->GetMaxCarryWeight(), TEXT("kg"),
		Stats->IsOverencumbered() ? CWUITheme::VitalDanger : CWUITheme::VitalCarry);

	LeftY += 6.0f;
	HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, FLinearColor(0.25f, 0.35f, 0.48f, 0.6f), 1.0f);
	LeftY += 10.0f;
	HUD->DrawText(TEXT("◆ 战斗与防御衍生评估"), CyanAccent, CrestX, LeftY, nullptr, 0.90f);
	LeftY += 22.0f;
	HUD->DrawText(FString::Printf(TEXT("• 徒手/近战基础伤害:  %.0f"), Stats->GetMeleeDamage()), FLinearColor(0.88f, 0.92f, 0.96f), CrestX + 4.0f, LeftY, nullptr, 0.82f);
	LeftY += 19.0f;
	HUD->DrawText(FString::Printf(TEXT("• 会心暴击几率 (Luck): %.1f%%"), Stats->GetCriticalChance()), FLinearColor(0.88f, 0.92f, 0.96f), CrestX + 4.0f, LeftY, nullptr, 0.82f);
	LeftY += 19.0f;
	HUD->DrawText(Stats->IsOverencumbered() ? TEXT("• 机动状态: 超重迟缓 (禁止冲刺跳跃)") : TEXT("• 机动状态: 身轻如燕 (可翻滚疾奔)"),
		Stats->IsOverencumbered() ? FLinearColor(1.0f, 0.38f, 0.38f) : FLinearColor(0.45f, 0.95f, 0.58f), CrestX + 4.0f, LeftY, nullptr, 0.80f);
	LeftY += 26.0f;

	// 通缉悬赏与社会声誉框
	int32 GuardBounty = 0;
	if (WS)
	{
		GuardBounty = WS->GetBounty(FName(TEXT("Player")));
	}
	const FName RepBoxAsset = GuardBounty > 0 ? FName(TEXT("UI_Box_AlertRed")) : FName(TEXT("UI_Box_InfoCyan"));
	if (!HUD->DrawUIKitBrush(RepBoxAsset, CrestX, LeftY, CrestW, 56.0f, CWUITheme::SpriteNormal, 12.0f))
	{
		HUD->DrawRect(GuardBounty > 0 ? FLinearColor(0.22f, 0.05f, 0.06f, 0.90f) : FLinearColor(0.05f, 0.11f, 0.14f, 0.90f), CrestX, LeftY, CrestW, 56.0f);
		HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, GuardBounty > 0 ? FLinearColor(0.95f, 0.30f, 0.30f) : FLinearColor(0.30f, 0.72f, 0.85f), 1.0f);
	}
	HUD->DrawText(GuardBounty > 0 ? TEXT("通缉警示 · 法网追查") : TEXT("地区声誉 · 清白良民"),
		GuardBounty > 0 ? FLinearColor(1.0f, 0.42f, 0.42f) : CyanAccent, CrestX + 10.0f, LeftY + 8.0f, nullptr, 0.88f);
	HUD->DrawText(GuardBounty > 0 ? FString::Printf(TEXT("当前悬赏金：%d 枚银币（遇卫兵易被盘查）"), GuardBounty) : TEXT("未有公开通缉悬赏，可自由出入公共区域。"),
		FLinearColor(0.84f, 0.88f, 0.94f), CrestX + 10.0f, LeftY + 30.0f, nullptr, 0.78f);

	// ==============================================================
	// 中栏 (Width: 378px): 7 维 S.P.E.C.I.A.L. 核心属性卡片
	// ==============================================================
	const float MidX = LeftX + LeftW + 12.0f;
	const float MidW = 378.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), MidX, BodyY, MidW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, MidX, BodyY, MidW, ColH);
		HUD->DrawLine(MidX, BodyY, MidX + MidW, BodyY, GoldBorder, 1.2f);
	}

	HUD->DrawText(TEXT("S.P.E.C.I.A.L. 天赋属性"), GoldTitle, MidX + 16.0f, BodyY + 12.0f, nullptr, 1.02f);
	if (Stats->UnassignedStatPoints > 0)
	{
		HUD->DrawUIKitTagPill(FString::Printf(TEXT("待分配属性点: %d"), Stats->UnassignedStatPoints),
			GoldTitle, MidX + MidW - 14.0f, BodyY + 21.0f, 22.0f, 0.80f, 118.0f);
	}
	else
	{
		HUD->DrawText(TEXT("待分配: 0 点"), FLinearColor(0.55f, 0.62f, 0.72f), MidX + MidW - 94.0f, BodyY + 13.0f, nullptr, 0.82f);
	}

	const FName AttrKeys[] = {
		FName(TEXT("Strength")), FName(TEXT("Perception")), FName(TEXT("Endurance")),
		FName(TEXT("Charisma")), FName(TEXT("Intelligence")), FName(TEXT("Agility")), FName(TEXT("Luck"))
	};
	const TCHAR* AttrCodes[] = { TEXT("S"), TEXT("P"), TEXT("E"), TEXT("C"), TEXT("I"), TEXT("A"), TEXT("L") };
	const TCHAR* AttrNames[] = {
		TEXT("力量 Strength"), TEXT("感知 Perception"), TEXT("耐力 Endurance"),
		TEXT("魅力 Charisma"), TEXT("智力 Intelligence"), TEXT("敏捷 Agility"), TEXT("幸运 Luck")
	};
	const int32 AttrVals[] = {
		Stats->Strength, Stats->Perception, Stats->Endurance,
		Stats->Charisma, Stats->Intelligence, Stats->Agility, Stats->Luck
	};
	const FString AttrEffects[] = {
		FString::Printf(TEXT("近战伤害+%.0f · 负重上限%.0fkg"), Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight()),
		TEXT("侦测敏锐度 · 识破伪证与暗门细节"),
		FString::Printf(TEXT("生命上限 %.0f · 抗击打韧性"), Stats->GetMaxHealth()),
		FString::Printf(TEXT("口才加成 · 议价 %d · 对话威望"), Stats->GetBarter()),
		TEXT("因果推演 · 自主化验剧毒与破译密文"),
		FString::Printf(TEXT("行动力 %.0f AP · 潜行 %d"), Stats->GetMaxActionPoints(), Stats->GetSneak()),
		FString::Printf(TEXT("暴击几率 %.1f%% · 偷窃/投骰运气"), Stats->GetCriticalChance())
	};

	float SpecY = BodyY + 42.0f;
	const float CardH = 60.0f;
	for (int32 i = 0; i < 7; ++i)
	{
		const float CX = MidX + 14.0f;
		const float CW = MidW - 28.0f;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CX, SpecY, CW, CardH, CWUITheme::SpriteNormal, 12.0f))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, CX, SpecY, CW, CardH);
			HUD->DrawLine(CX, SpecY, CX + CW, SpecY, FLinearColor(0.24f, 0.30f, 0.42f, 0.8f), 1.0f);
		}

		// 左侧 SPECIAL 属性图标（2D-07）；缺图回退字母方章
		if (!HUD->DrawUIKitIconSize(CWUIKitMap::AttributeIcon(AttrCodes[i][0]), CX + 8.0f, SpecY + 10.0f, 34.0f))
		{
			HUD->DrawRect(FLinearColor(0.14f, 0.22f, 0.34f, 0.95f), CX + 8.0f, SpecY + 10.0f, 34.0f, 34.0f);
			HUD->DrawText(AttrCodes[i], GoldTitle, CX + 19.0f, SpecY + 15.0f, nullptr, 1.15f);
		}

		// 名称与 1~10 分值
		HUD->DrawText(AttrNames[i], FLinearColor(0.95f, 0.96f, 0.98f), CX + 52.0f, SpecY + 8.0f, nullptr, 0.92f);
		HUD->DrawText(FString::Printf(TEXT("%d / 10"), AttrVals[i]), GoldTitle, CX + CW - 92.0f, SpecY + 8.0f, nullptr, 0.92f);

		// 10 格分段计量条
		const float PipXStart = CX + 52.0f;
		const float PipY = SpecY + 30.0f;
		const float PipW = 19.0f;
		const float PipH = 8.0f;
		for (int32 Pip = 0; Pip < 10; ++Pip)
		{
			const float PX = PipXStart + Pip * (PipW + 3.0f);
			const bool bFilled = (Pip < AttrVals[i]);
			// 2D-14 分段格满/空两件；缺图回退纯色
			const FName PipSkin = bFilled ? FName(TEXT("UI_Pip_SpecialFull")) : FName(TEXT("UI_Pip_SpecialEmpty"));
			if (!HUD->DrawUIKitBrush(PipSkin, PX, PipY, PipW, PipH))
			{
				HUD->DrawRect(bFilled ? FLinearColor(0.86f, 0.68f, 0.24f, 0.96f) : FLinearColor(0.08f, 0.10f, 0.15f, 0.95f), PX, PipY, PipW, PipH);
			}
		}

		// 效果说明
		HUD->DrawText(AttrEffects[i], CWUITheme::TextSecondary, CX + 52.0f, SpecY + 41.0f, nullptr, 0.74f);

		// [+] 加点按钮（统一走 UI_Btn_ActionPositive）
		if (Stats->UnassignedStatPoints > 0 && AttrVals[i] < 10)
		{
			const float BtnW = 52.0f;
			const float BtnH = 22.0f;
			const float BtnX = CX + CW - BtnW - 8.0f;
			const float BtnY = SpecY + 20.0f;
			HUD->StatPlusButtonRects.Add(AttrKeys[i], FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
			const bool bHov = (HUD->HoveredStatPlusName == AttrKeys[i]);
			const FName PlusSkin = bHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive"));
			if (!HUD->DrawUIKitBrush(PlusSkin, BtnX, BtnY, BtnW, BtnH, bHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f))
			{
				HUD->DrawRect(bHov ? FLinearColor(0.95f, 0.75f, 0.15f, 0.98f) : FLinearColor(0.26f, 0.38f, 0.14f, 0.92f), BtnX, BtnY, BtnW, BtnH);
			}
			HUD->DrawText(TEXT("+提升"), bHov ? GoldTitle : CWUITheme::TextPrimary, BtnX + 8.0f, BtnY + 3.0f, nullptr, 0.76f);
		}

		SpecY += CardH + 5.0f;
	}

	// ==============================================================
	// 右栏: 7 大派生技能与经验特质记录
	// ==============================================================
	const float RightX = MidX + MidW + 12.0f;
	const float RightW = (Layout.ContentX + Layout.ContentW) - RightX;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), RightX, BodyY, RightW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, RightX, BodyY, RightW, ColH);
		HUD->DrawLine(RightX, BodyY, RightX + RightW, BodyY, GoldBorder, 1.2f);
	}

	HUD->DrawText(TEXT("核心博弈与探索技能"), CyanAccent, RightX + 16.0f, BodyY + 12.0f, nullptr, 1.02f);
	if (Stats->UnassignedSkillPoints > 0)
	{
		HUD->DrawUIKitTagPill(FString::Printf(TEXT("技能点: %d"), Stats->UnassignedSkillPoints),
			FLinearColor(0.55f, 0.95f, 0.72f), RightX + RightW - 14.0f, BodyY + 21.0f, 22.0f, 0.80f, 88.0f);
	}

	const FName SkillKeys[] = {
		FName(TEXT("Speech")), FName(TEXT("Barter")), FName(TEXT("Sneak")),
		FName(TEXT("Lockpick")), FName(TEXT("Sleight")), FName(TEXT("Melee")), FName(TEXT("Observation"))
	};
	const TCHAR* SkillTitles[] = {
		TEXT("口才 · Speech"), TEXT("议价 · Barter"), TEXT("潜行 · Sneak"),
		TEXT("开锁 · Lockpick"), TEXT("妙手 · Sleight"), TEXT("近战 · Melee"), TEXT("侦测 · Observation")
	};
	const TCHAR* SkillFormulas[] = {
		TEXT("主导属性：魅力 [C]"), TEXT("主导属性：魅力 [C] + 智力 [I]"), TEXT("主导属性：敏捷 [A]"),
		TEXT("主导属性：感知 [P] + 敏捷 [A]"), TEXT("主导属性：敏捷 [A] + 幸运 [L]"), TEXT("主导属性：力量 [S] + 敏捷 [A]"), TEXT("主导属性：感知 [P] + 智力 [I]")
	};

	float SkY = BodyY + 42.0f;
	const float SkH = 51.0f;
	for (int32 s = 0; s < 7; ++s)
	{
		const int32 SkVal = Stats->GetDerivedSkill(SkillKeys[s]);
		const float SX = RightX + 14.0f;
		const float SW = RightW - 28.0f;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), SX, SkY, SW, SkH, CWUITheme::SpriteNormal, 12.0f))
		{
			HUD->DrawRect(FLinearColor(0.028f, 0.038f, 0.058f, 0.90f), SX, SkY, SW, SkH);
		}

		// 技能图标（2D-07 冷色家族）+ 名称右移
		const float SkillIconSize = 26.0f;
		const bool bSkillIcon = HUD->DrawUIKitIconSize(CWUIKitMap::SkillIcon(SkillKeys[s].ToString()),
			SX + 8.0f, SkY + 6.0f, SkillIconSize);
		const float SkTextX = SX + (bSkillIcon ? SkillIconSize + 14.0f : 10.0f);

		HUD->DrawText(SkillTitles[s], FLinearColor(0.92f, 0.95f, 0.98f), SkTextX, SkY + 6.0f, nullptr, 0.88f);
		HUD->DrawText(FString::Printf(TEXT("%d / 100"), SkVal), CyanAccent, SX + SW - 108.0f, SkY + 6.0f, nullptr, 0.86f);
		HUD->DrawText(SkillFormulas[s], FLinearColor(0.56f, 0.64f, 0.74f), SkTextX, SkY + 25.0f, nullptr, 0.74f);

		const float BarW = SW - 76.0f;
		const float Ratio = FMath::Clamp(static_cast<float>(SkVal) / 100.0f, 0.0f, 1.0f);
		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), SX + 10.0f, SkY + 38.0f, BarW, 8.0f, Ratio, CWUITheme::SkillFill))
		{
			HUD->DrawRect(FLinearColor(0.06f, 0.08f, 0.12f), SX + 10.0f, SkY + 38.0f, BarW, 8.0f);
			HUD->DrawRect(CWUITheme::SkillFill, SX + 10.0f, SkY + 38.0f, BarW * Ratio, 8.0f);
		}

		if (Stats->UnassignedSkillPoints > 0 && SkVal < 100)
		{
			const float BtnW = 52.0f;
			const float BtnH = 22.0f;
			const float BtnX = SX + SW - BtnW - 8.0f;
			const float BtnY = SkY + 15.0f;
			HUD->SkillPlusButtonRects.Add(SkillKeys[s], FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
			const bool bHov = (HUD->HoveredSkillPlusName == SkillKeys[s]);
			const FName PlusSkin = bHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive"));
			if (!HUD->DrawUIKitBrush(PlusSkin, BtnX, BtnY, BtnW, BtnH, bHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f))
			{
				HUD->DrawRect(bHov ? FLinearColor(0.20f, 0.85f, 0.45f, 0.98f) : FLinearColor(0.12f, 0.36f, 0.25f, 0.92f), BtnX, BtnY, BtnW, BtnH);
			}
			HUD->DrawText(TEXT("+提升"), bHov ? GoldTitle : CWUITheme::TextPrimary, BtnX + 8.0f, BtnY + 3.0f, nullptr, 0.76f);
		}

		SkY += SkH + 4.0f;
	}

	// 因果特质与已知专长摘要（统一走 UI_Row_ListCard）
	const float TraitY = SkY + 4.0f;
	const float TraitH = (BodyY + ColH) - TraitY - 10.0f;
	if (TraitH >= 44.0f)
	{
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), RightX + 14.0f, TraitY, RightW - 28.0f, TraitH, CWUITheme::SpriteNormal, 12.0f))
		{
			HUD->DrawRect(FLinearColor(0.04f, 0.05f, 0.08f, 0.92f), RightX + 14.0f, TraitY, RightW - 28.0f, TraitH);
		}
		HUD->DrawText(TEXT("◆ 已觉醒因果认知特质"), GoldTitle, RightX + 24.0f, TraitY + 8.0f, nullptr, 0.84f);
		const bool bKnowsPoison = WS && WS->IsNPCBeliefTrue(FName(TEXT("Player")), FName(TEXT("Belief.Player.PoisonIsAconite")));
		const bool bExonerated = WS && WS->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated")));
		FString PerkLine = bKnowsPoison ? TEXT("✔ [毒理实证] 已掌握乌头碱投毒真相") : TEXT("• [未解之谜] 毒药成分尚待鉴明");
		if (bExonerated)
		{
			PerkLine += TEXT("   ✔ [特许通行]");
		}
		HUD->DrawText(PerkLine, bKnowsPoison ? FLinearColor(0.45f, 0.95f, 0.62f) : FLinearColor(0.72f, 0.78f, 0.86f),
			RightX + 24.0f, TraitY + 30.0f, nullptr, 0.78f);
	}

	// 底部操作提示放在 Footer 安全区，与底部金边保持净空
	HUD->DrawText(TEXT("[K] 关闭档案  ·  [I] 切换至随身行囊  ·  点击 [+提升] 分配成长点数"),
		CWUITheme::TextSecondary, Layout.ContentX + 4.0f, Layout.FooterY, nullptr, 0.84f);
}
