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

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	// 与随身行囊 100% 共享的模态尺寸，切换零抖动
	const float ModalW = CWUITheme::SharedModalBaseW * S;
	const float ModalH = CWUITheme::SharedModalBaseH * S;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const FLinearColor SubPanelBg = CWUITheme::FallbackSubBg;

	const float HeaderH = 46.0f;
	const FCWModalChromeLayout Layout = FCWModalChromeLayout::Build(
		ModalX, ModalY, ModalW, ModalH, HeaderH, 24.0f, 24.0f, 44.0f, S);

	// 1. 全屏暗角与主体框体
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), ModalX + 7.0f * S, ModalY + 7.0f * S, ModalW, ModalH);
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// 2. 顶部导航栏（内嵌于安全区，不压左右角饰）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH, CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH);
		HUD->DrawLine(Layout.BannerX, Layout.BannerY + Layout.BannerH, Layout.BannerX + Layout.BannerW, Layout.BannerY + Layout.BannerH, GoldBorder, 1.5f);
	}

	// 顶栏双页签：固定文案、等宽、文字严格居中
	const float TabH = 28.0f * S;
	const float TabW = 150.0f * S;
	const float TabY = Layout.BannerY + (Layout.BannerH - TabH) * 0.5f;
	const float CharTabX = Layout.HeaderLeftX;
	const float InvTabX = CharTabX + TabW + 10.0f * S;

	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavActive"), CharTabX, TabY, TabW, TabH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), CharTabX, TabY, TabW, TabH);
		HUD->DrawLine(CharTabX, TabY, CharTabX + TabW, TabY, GoldTitle, 1.6f);
	}
	HUD->DrawTextCentered(TEXT("角色档案 [K]"), CWUITheme::TextPrimary, CharTabX, TabY, TabW, TabH, 0.94f * S, true);

	HUD->CharSheetSwitchToInventoryRect = FBox2D(FVector2D(InvTabX, TabY), FVector2D(InvTabX + TabW, TabY + TabH));
	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavInactive"), InvTabX, TabY, TabW, TabH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.08f, 0.11f, 0.17f, 0.94f), InvTabX, TabY, TabW, TabH);
		HUD->DrawLine(InvTabX, TabY, InvTabX + TabW, TabY, CWUITheme::HairlineDivider, 1.0f);
	}
	HUD->DrawTextCentered(TEXT("随身行囊 [I]"), CWUITheme::TextSecondary, InvTabX, TabY, TabW, TabH, 0.94f * S, true);

	// 关闭按钮（右对齐于 HeaderRightX）
	const float CloseW = 112.0f * S;
	const float CloseH = TabH;
	const float CloseX = Layout.HeaderRightX - CloseW;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, TabY), FVector2D(CloseX + CloseW, TabY + CloseH));
	const FName CloseSkin = HUD->bCloseButtonHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseSkin, CloseX, TabY, CloseW, CloseH, HUD->bCloseButtonHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.92f), CloseX, TabY, CloseW, CloseH);
	}
	HUD->DrawTextCentered(TEXT("✕ 关闭 [Esc]"), CWUITheme::TextPrimary, CloseX, TabY, CloseW, CloseH, 0.90f * S, true);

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
		HUD->DrawShadowedText(TEXT("未检测到角色属性组件"), CWUITheme::VitalDanger, ModalX + 40.0f * S, ModalY + 90.0f * S, 1.1f * S);
		return;
	}

	// 顶栏中央：等级 / 经验 + 极细经验暗槽
	const int32 MaxXP = FMath::Max(100, Stats->CharacterLevel * 100);
	const float LevelLeft = InvTabX + TabW + 16.0f * S;
	const float LevelRight = CloseX - 16.0f * S;
	if (LevelRight - LevelLeft > 120.0f * S)
	{
		const FString LevelText = FString::Printf(TEXT("LV.%d  流浪调查者 · 经验 %d / %d"),
			Stats->CharacterLevel, Stats->CurrentXP, MaxXP);
		HUD->DrawTextCentered(LevelText, GoldTitle, LevelLeft, TabY, LevelRight - LevelLeft, TabH - 5.0f * S, 0.92f * S, true);

		const float XPBarW = LevelRight - LevelLeft;
		const float XPBarY = TabY + TabH - 4.0f * S;
		const float XPRatio = FMath::Clamp(static_cast<float>(Stats->CurrentXP) / static_cast<float>(MaxXP), 0.0f, 1.0f);
		HUD->DrawRect(CWUITheme::FallbackSubBg, LevelLeft, XPBarY, XPBarW, 3.0f * S);
		HUD->DrawRect(CWUITheme::AntiqueBrass, LevelLeft, XPBarY, XPBarW * XPRatio, 3.0f * S);
	}

	const float BodyY = Layout.ContentY;
	const float ColH = Layout.ContentH;

	// ==============================================================
	// 左栏：角色立绘徽记 + 生存资源槽 + 战斗衍生概览
	// ==============================================================
	const float LeftX = Layout.ContentX;
	const float LeftW = 272.0f * S;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), LeftX, BodyY, LeftW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, LeftX, BodyY, LeftW, ColH);
		HUD->DrawLine(LeftX, BodyY, LeftX + LeftW, BodyY, GoldBorder, 1.2f);
	}

	const float CrestX = LeftX + 14.0f * S;
	const float CrestY = BodyY + 12.0f * S;
	const float CrestW = LeftW - 28.0f * S;
	const float CrestH = 114.0f * S;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CrestX, CrestY, CrestW, CrestH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, CrestX, CrestY, CrestW, CrestH);
		HUD->DrawLine(CrestX, CrestY, CrestX + CrestW, CrestY, CWUITheme::HairlineDivider, 1.0f);
		HUD->DrawLine(CrestX, CrestY + CrestH, CrestX + CrestW, CrestY + CrestH, CWUITheme::HairlineDivider, 1.0f);
	}

	// 肖像：先画立绘，再叠镂空 CMP_PortraitFrame_256，保证立绘完整落在框内
	const float AvatarSize = 68.0f * S;
	const float AvatarX = CrestX + 14.0f * S;
	const float AvatarY = CrestY + 26.0f * S;
	const bool bPortrait = HUD->DrawUIKitIcon(CWUIKitMap::PortraitForPlayer(), AvatarX + 3.0f * S, AvatarY + 3.0f * S,
		AvatarSize - 6.0f * S, AvatarSize - 6.0f * S);
	if (!bPortrait)
	{
		HUD->DrawRect(FLinearColor(0.18f, 0.24f, 0.34f, 0.95f), AvatarX, AvatarY, AvatarSize, AvatarSize);
		HUD->DrawTextCentered(TEXT("侠"), GoldTitle, AvatarX, AvatarY, AvatarSize, AvatarSize, 1.85f * S, true);
	}
	const bool bPortraitFrame = HUD->DrawUIKitIcon(TEXT("CMP_PortraitFrame_256"), AvatarX - 4.0f * S, AvatarY - 4.0f * S,
		AvatarSize + 8.0f * S, AvatarSize + 8.0f * S);
	if (!bPortraitFrame)
	{
		HUD->DrawLine(AvatarX, AvatarY, AvatarX + AvatarSize, AvatarY, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY + AvatarSize, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX, AvatarY, AvatarX, AvatarY + AvatarSize, GoldTitle, 1.6f);
		HUD->DrawLine(AvatarX + AvatarSize, AvatarY, AvatarX + AvatarSize, AvatarY + AvatarSize, GoldTitle, 1.6f);
	}

	const float NameX = AvatarX + AvatarSize + 14.0f * S;
	HUD->DrawShadowedText(TEXT("无名旅人"), GoldTitle, NameX, AvatarY + 4.0f * S, 1.10f * S, 1.2f * S);
	HUD->DrawUIKitIconSize(TEXT("UI_Fac_Neutral"), CrestX + CrestW - 30.0f * S, AvatarY + 2.0f * S, 22.0f * S,
		FLinearColor(1.0f, 1.0f, 1.0f, 0.92f));
	HUD->DrawShadowedText(FString::Printf(TEXT("等阶: Lv.%d 调查者"), Stats->CharacterLevel),
		CWUITheme::TextSecondary, NameX, AvatarY + 30.0f * S, 0.82f * S, 1.0f * S);
	const int32 CoinsCount = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
	HUD->DrawShadowedText(FString::Printf(TEXT("随身银币: %d 枚"), CoinsCount),
		GoldTitle, NameX, AvatarY + 50.0f * S, 0.80f * S, 1.0f * S);

	// 生存计量条：生命 / 行动力 / 负重（数值严格右对齐）
	float LeftY = CrestY + CrestH + 16.0f * S;
	auto DrawVitalBar = [&](const FString& Label, const TCHAR* VitalKey, float CurVal, float MaxVal,
		const TCHAR* Unit, const FLinearColor& FillCol)
	{
		const float IconSize = 15.0f * S;
		const bool bIcon = HUD->DrawUIKitIconSize(CWUIKitMap::VitalIcon(VitalKey), CrestX, LeftY - 2.0f * S, IconSize);
		const float LabelX = CrestX + (bIcon ? IconSize + 5.0f * S : 0.0f);
		HUD->DrawShadowedText(Label, CWUITheme::TextPrimary, LabelX, LeftY, 0.84f * S, 1.0f * S);

		const FString ValTxt = FString::Printf(TEXT("%.0f / %.0f %s"), CurVal, MaxVal, Unit);
		HUD->DrawTextRightAligned(ValTxt, CWUITheme::TextPrimary, CrestX + CrestW, LeftY, 0.80f * S, true);
		LeftY += 18.0f * S;

		const float Ratio = FMath::Clamp(CurVal / FMath::Max(1.0f, MaxVal), 0.0f, 1.0f);
		const float BarH = 12.0f * S;
		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), CrestX, LeftY, CrestW, BarH, Ratio, FillCol))
		{
			HUD->DrawRect(CWUITheme::FallbackSubBg, CrestX, LeftY, CrestW, BarH);
			// 比例极小时保留最小可见填充宽度
			HUD->DrawRect(FillCol, CrestX, LeftY, (CurVal > 0.0f) ? FMath::Max(4.0f * S, CrestW * Ratio) : 0.0f, BarH);
			HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, CWUITheme::HairlineDivider, 1.0f);
		}
		LeftY += 20.0f * S;
	};

	DrawVitalBar(TEXT("生命值 (HP)"), TEXT("HP"), Stats->CurrentHealth, Stats->GetMaxHealth(), TEXT(""), CWUITheme::VitalHP);
	DrawVitalBar(TEXT("行动力 / 耐力 (AP)"), TEXT("AP"), Stats->CurrentActionPoints, Stats->GetMaxActionPoints(), TEXT(""), CWUITheme::VitalAP);
	DrawVitalBar(TEXT("行囊负重"), TEXT("Carry"), Stats->CurrentCarryWeight, Stats->GetMaxCarryWeight(), TEXT("kg"),
		Stats->IsOverencumbered() ? CWUITheme::VitalDanger : CWUITheme::VitalCarry);

	LeftY += 6.0f * S;
	HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, CWUITheme::HairlineDivider, 1.0f);
	LeftY += 10.0f * S;
	HUD->DrawShadowedText(TEXT("◆ 战斗与防御衍生评估"), GoldTitle, CrestX, LeftY, 0.90f * S, 1.0f * S);
	LeftY += 4.0f * S;
	HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, CWUITheme::HairlineDivider, 1.0f);
	LeftY += 18.0f * S;

	HUD->DrawShadowedText(FString::Printf(TEXT("• 徒手/近战基础伤害:  %.0f"), Stats->GetMeleeDamage()),
		CWUITheme::TextPrimary, CrestX + 4.0f * S, LeftY, 0.80f * S, 1.0f * S);
	LeftY += 19.0f * S;
	HUD->DrawShadowedText(FString::Printf(TEXT("• 会心暴击几率 (Luck): %.1f%%"), Stats->GetCriticalChance()),
		CWUITheme::TextPrimary, CrestX + 4.0f * S, LeftY, 0.80f * S, 1.0f * S);
	LeftY += 19.0f * S;
	HUD->DrawShadowedText(Stats->IsOverencumbered() ? TEXT("• 机动状态: 超重迟缓 (禁止冲刺跳跃)") : TEXT("• 机动状态: 身轻如燕 (可翻滚疾奔)"),
		Stats->IsOverencumbered() ? CWUITheme::VitalDanger : CWUITheme::VitalAP,
		CrestX + 4.0f * S, LeftY, 0.78f * S, 1.0f * S);
	LeftY += 26.0f * S;

	// 通缉悬赏与社会声誉框
	int32 GuardBounty = 0;
	if (WS)
	{
		GuardBounty = WS->GetBounty(FName(TEXT("Player")));
	}
	const FName RepBoxAsset = GuardBounty > 0 ? FName(TEXT("UI_Box_AlertRed")) : FName(TEXT("UI_Box_InfoCyan"));
	const float ReputationH = 66.0f * S;
	if (!HUD->DrawUIKitBrush(RepBoxAsset, CrestX, LeftY, CrestW, ReputationH, CWUITheme::SpriteNormal, 12.0f * S))
	{
		HUD->DrawRect(GuardBounty > 0 ? FLinearColor(0.22f, 0.05f, 0.06f, 0.90f) : FLinearColor(0.05f, 0.11f, 0.14f, 0.90f), CrestX, LeftY, CrestW, ReputationH);
		HUD->DrawLine(CrestX, LeftY, CrestX + CrestW, LeftY, GuardBounty > 0 ? CWUITheme::VitalDanger : CWUITheme::MutedTeal, 1.0f);
	}
	HUD->DrawShadowedText(GuardBounty > 0 ? TEXT("通缉警示 · 法网追查") : TEXT("地区声誉 · 清白良民"),
		GuardBounty > 0 ? CWUITheme::VitalDanger : CWUITheme::MutedTeal, CrestX + 12.0f * S, LeftY + 8.0f * S, 0.86f * S, 1.0f * S);
	const FString ReputationLine = GuardBounty > 0
		? FString::Printf(TEXT("当前悬赏金：%d 枚银币（遇卫兵易被盘查）"), GuardBounty)
		: TEXT("无公开通缉悬赏，可自由通行公共区域。");
	HUD->DrawWrappedText(ReputationLine, CWUITheme::TextPrimary,
		CrestX + 12.0f * S, LeftY + 28.0f * S, CrestW - 24.0f * S, 18.0f * S, 0.76f * S);

	// ==============================================================
	// 中栏：7 维 S.P.E.C.I.A.L. 核心属性卡片
	// ==============================================================
	const float MidX = LeftX + LeftW + 12.0f * S;
	const float MidW = 378.0f * S;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), MidX, BodyY, MidW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, MidX, BodyY, MidW, ColH);
		HUD->DrawLine(MidX, BodyY, MidX + MidW, BodyY, GoldBorder, 1.2f);
	}

	HUD->DrawShadowedText(TEXT("S.P.E.C.I.A.L. 天赋属性"), GoldTitle, MidX + 16.0f * S, BodyY + 10.0f * S, 1.10f * S, 1.2f * S);
	if (Stats->UnassignedStatPoints > 0)
	{
		HUD->DrawUIKitTagPill(FString::Printf(TEXT("待分配属性点: %d"), Stats->UnassignedStatPoints),
			GoldTitle, MidX + MidW - 14.0f * S, BodyY + 21.0f * S, 22.0f * S, 0.78f * S, 118.0f * S);
	}
	else
	{
		HUD->DrawTextRightAligned(TEXT("待分配: 0 点"), CWUITheme::TextMuted, MidX + MidW - 14.0f * S, BodyY + 13.0f * S, 0.80f * S, false);
	}
	HUD->DrawLine(MidX + 16.0f * S, BodyY + 36.0f * S, MidX + MidW - 16.0f * S, BodyY + 36.0f * S, CWUITheme::HairlineDivider, 1.0f);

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

	float SpecY = BodyY + 42.0f * S;
	const float CardH = 58.0f * S;
	for (int32 i = 0; i < 7; ++i)
	{
		const float CX = MidX + 14.0f * S;
		const float CW = MidW - 28.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CX, SpecY, CW, CardH, CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, CX, SpecY, CW, CardH);
			HUD->DrawLine(CX, SpecY, CX + CW, SpecY, CWUITheme::HairlineDivider, 1.0f);
		}

		// 左侧 SPECIAL 属性图标；缺图回退字母方章
		if (!HUD->DrawUIKitIconSize(CWUIKitMap::AttributeIcon(AttrCodes[i][0]), CX + 8.0f * S, SpecY + 10.0f * S, 34.0f * S))
		{
			HUD->DrawRect(FLinearColor(0.14f, 0.22f, 0.34f, 0.95f), CX + 8.0f * S, SpecY + 10.0f * S, 34.0f * S, 34.0f * S);
			HUD->DrawTextCentered(AttrCodes[i], GoldTitle, CX + 8.0f * S, SpecY + 10.0f * S, 34.0f * S, 34.0f * S, 1.10f * S, true);
		}

		const bool bCanRaise = (Stats->UnassignedStatPoints > 0 && AttrVals[i] < 10);
		const float BtnW = 44.0f * S;
		const float BtnH = 22.0f * S;
		const float BtnX = CX + CW - BtnW - 8.0f * S;
		const float BtnY = SpecY + 20.0f * S;

		// 名称与 1~10 分值（分值严格右对齐；与 + 按钮保持 ≥12*S 间距）
		HUD->DrawShadowedText(AttrNames[i], CWUITheme::TextPrimary, CX + 52.0f * S, SpecY + 8.0f * S, 0.90f * S, 1.0f * S);
		const float ScoreRight = bCanRaise ? (BtnX - 12.0f * S) : (CX + CW - 10.0f * S);
		HUD->DrawTextRightAligned(FString::Printf(TEXT("%d / 10"), AttrVals[i]), GoldTitle, ScoreRight, SpecY + 8.0f * S, 0.90f * S, true);

		// 10 格分段计量条
		const float PipXStart = CX + 52.0f * S;
		const float PipY = SpecY + 29.0f * S;
		const float PipW = 19.0f * S;
		const float PipH = 8.0f * S;
		for (int32 Pip = 0; Pip < 10; ++Pip)
		{
			const float PX = PipXStart + Pip * (PipW + 3.0f * S);
			const bool bFilled = (Pip < AttrVals[i]);
			const FName PipSkin = bFilled ? FName(TEXT("UI_Pip_SpecialFull")) : FName(TEXT("UI_Pip_SpecialEmpty"));
			if (!HUD->DrawUIKitBrush(PipSkin, PX, PipY, PipW, PipH))
			{
				HUD->DrawRect(bFilled ? CWUITheme::GoldTitle : FLinearColor(0.08f, 0.10f, 0.15f, 0.95f), PX, PipY, PipW, PipH);
			}
		}

		// 效果说明
		HUD->DrawShadowedText(HUD->FitTextToWidth(AttrEffects[i], CW - 62.0f * S, 0.74f * S),
			CWUITheme::TextSecondary, CX + 52.0f * S, SpecY + 38.0f * S, 0.74f * S, 1.0f * S);

		// [+] 加点按钮（紧凑克制，文字居中）
		if (bCanRaise)
		{
			HUD->StatPlusButtonRects.Add(AttrKeys[i], FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
			const bool bHov = (HUD->HoveredStatPlusName == AttrKeys[i]);
			const FName PlusSkin = bHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive"));
			if (!HUD->DrawUIKitBrush(PlusSkin, BtnX, BtnY, BtnW, BtnH, bHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f * S))
			{
				HUD->DrawRect(bHov ? FLinearColor(0.55f, 0.42f, 0.14f, 0.96f) : FLinearColor(0.10f, 0.20f, 0.12f, 0.92f), BtnX, BtnY, BtnW, BtnH);
			}
			HUD->DrawTextCentered(TEXT("+"), bHov ? GoldTitle : CWUITheme::TextPrimary, BtnX, BtnY, BtnW, BtnH, 1.0f * S, true);
		}

		SpecY += CardH + 3.0f * S;
	}

	// ==============================================================
	// 右栏：7 大派生技能与经验特质记录
	// ==============================================================
	const float RightX = MidX + MidW + 12.0f * S;
	const float RightW = (Layout.ContentX + Layout.ContentW) - RightX;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), RightX, BodyY, RightW, ColH, CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, RightX, BodyY, RightW, ColH);
		HUD->DrawLine(RightX, BodyY, RightX + RightW, BodyY, GoldBorder, 1.2f);
	}

	HUD->DrawShadowedText(TEXT("核心博弈与探索技能"), GoldTitle, RightX + 16.0f * S, BodyY + 10.0f * S, 1.10f * S, 1.2f * S);
	if (Stats->UnassignedSkillPoints > 0)
	{
		HUD->DrawUIKitTagPill(FString::Printf(TEXT("技能点: %d"), Stats->UnassignedSkillPoints),
			CWUITheme::VitalAP, RightX + RightW - 14.0f * S, BodyY + 21.0f * S, 22.0f * S, 0.78f * S, 88.0f * S);
	}
	HUD->DrawLine(RightX + 16.0f * S, BodyY + 36.0f * S, RightX + RightW - 16.0f * S, BodyY + 36.0f * S, CWUITheme::HairlineDivider, 1.0f);

	const FName SkillKeys[] = {
		FName(TEXT("Speech")), FName(TEXT("Barter")), FName(TEXT("Sneak")),
		FName(TEXT("Lockpick")), FName(TEXT("Sleight")), FName(TEXT("Melee")), FName(TEXT("Observation"))
	};
	const TCHAR* SkillTitles[] = {
		TEXT("口才 · Speech"), TEXT("议价 · Barter"), TEXT("潜行 · Sneak"),
		TEXT("开锁 · Lockpick"), TEXT("妙手 · Sleight"), TEXT("近战 · Melee"), TEXT("侦测 · Observation")
	};
	const TCHAR* SkillFormulas[] = {
		TEXT("魅力 [C]"), TEXT("魅力 [C] + 智力 [I]"), TEXT("敏捷 [A]"),
		TEXT("感知 [P] + 敏捷 [A]"), TEXT("敏捷 [A] + 幸运 [L]"), TEXT("力量 [S] + 敏捷 [A]"), TEXT("感知 [P] + 智力 [I]")
	};

	float SkY = BodyY + 42.0f * S;
	const float SkH = 48.0f * S;
	for (int32 s = 0; s < 7; ++s)
	{
		const int32 SkVal = Stats->GetDerivedSkill(SkillKeys[s]);
		const float SX = RightX + 14.0f * S;
		const float SW = RightW - 28.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), SX, SkY, SW, SkH, CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, SX, SkY, SW, SkH);
			HUD->DrawLine(SX, SkY, SX + SW, SkY, CWUITheme::HairlineDivider, 1.0f);
		}

		const bool bCanRaise = (Stats->UnassignedSkillPoints > 0 && SkVal < 100);
		const float BtnW = 44.0f * S;
		const float BtnH = 22.0f * S;
		const float BtnX = SX + SW - BtnW - 8.0f * S;
		const float BtnY = SkY + 13.0f * S;

		// 技能图标 + 名称右移
		const float SkillIconSize = 26.0f * S;
		const bool bSkillIcon = HUD->DrawUIKitIconSize(CWUIKitMap::SkillIcon(SkillKeys[s].ToString()),
			SX + 8.0f * S, SkY + 6.0f * S, SkillIconSize);
		const float SkTextX = SX + (bSkillIcon ? SkillIconSize + 14.0f * S : 10.0f * S);

		HUD->DrawShadowedText(SkillTitles[s], CWUITheme::TextPrimary, SkTextX, SkY + 3.0f * S, 0.86f * S, 1.0f * S);
		const float ScoreRight = bCanRaise ? (BtnX - 12.0f * S) : (SX + SW - 10.0f * S);
		HUD->DrawTextRightAligned(FString::Printf(TEXT("%d / 100"), SkVal), CWUITheme::MutedTeal, ScoreRight, SkY + 3.0f * S, 0.84f * S, true);
		HUD->DrawShadowedText(SkillFormulas[s], CWUITheme::TextMuted, SkTextX, SkY + 21.0f * S, 0.74f * S, 1.0f * S);

		// 进度条距卡片底边保留 ≥6*S 净空
		const float BarW = SW - 20.0f * S;
		const float BarH = 6.0f * S;
		const float BarY = SkY + SkH - BarH - 6.0f * S;
		const float Ratio = FMath::Clamp(static_cast<float>(SkVal) / 100.0f, 0.0f, 1.0f);
		if (!HUD->DrawUIKitBar(TEXT("UI_Bar_TrackFrame"), TEXT("UI_Bar_FillSegment"), SX + 10.0f * S, BarY, BarW, BarH, Ratio, CWUITheme::SkillFill))
		{
			HUD->DrawRect(CWUITheme::FallbackSubBg, SX + 10.0f * S, BarY, BarW, BarH);
			HUD->DrawRect(CWUITheme::SkillFill, SX + 10.0f * S, BarY, BarW * Ratio, BarH);
		}

		if (bCanRaise)
		{
			HUD->SkillPlusButtonRects.Add(SkillKeys[s], FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
			const bool bHov = (HUD->HoveredSkillPlusName == SkillKeys[s]);
			const FName PlusSkin = bHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive"));
			if (!HUD->DrawUIKitBrush(PlusSkin, BtnX, BtnY, BtnW, BtnH, bHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f * S))
			{
				HUD->DrawRect(bHov ? FLinearColor(0.55f, 0.42f, 0.14f, 0.96f) : FLinearColor(0.10f, 0.20f, 0.12f, 0.92f), BtnX, BtnY, BtnW, BtnH);
			}
			HUD->DrawTextCentered(TEXT("+"), bHov ? GoldTitle : CWUITheme::TextPrimary, BtnX, BtnY, BtnW, BtnH, 1.0f * S, true);
		}

		SkY += SkH + 3.0f * S;
	}

	// 因果特质与已知专长摘要
	const float TraitY = SkY + 4.0f * S;
	const float TraitH = (BodyY + ColH) - TraitY - 10.0f * S;
	if (TraitH >= 44.0f * S)
	{
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), RightX + 14.0f * S, TraitY, RightW - 28.0f * S, TraitH, CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, RightX + 14.0f * S, TraitY, RightW - 28.0f * S, TraitH);
		}
		HUD->DrawShadowedText(TEXT("◆ 已觉醒因果认知特质"), GoldTitle, RightX + 24.0f * S, TraitY + 8.0f * S, 0.84f * S, 1.0f * S);
		const bool bKnowsPoison = WS && WS->IsNPCBeliefTrue(FName(TEXT("Player")), FName(TEXT("Belief.Player.PoisonIsAconite")));
		const bool bExonerated = WS && WS->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated")));
		FString PerkLine = bKnowsPoison ? TEXT("✔ [毒理实证] 已掌握乌头碱投毒真相") : TEXT("• [未解之谜] 毒药成分尚待鉴明");
		if (bExonerated)
		{
			PerkLine += TEXT("   ✔ [特许通行]");
		}
		HUD->DrawShadowedText(HUD->FitTextToWidth(PerkLine, RightW - 48.0f * S, 0.78f * S),
			bKnowsPoison ? CWUITheme::VitalAP : CWUITheme::TextSecondary,
			RightX + 24.0f * S, TraitY + 30.0f * S, 0.78f * S, 1.0f * S);
	}

	// 底部操作提示放在 Footer 安全区，与底部金边保持净空
	HUD->DrawShadowedText(TEXT("[K] 关闭档案  ·  [I] 切换至随身行囊  ·  点击 [+] 分配成长点数"),
		CWUITheme::TextSecondary, Layout.ContentX + 4.0f * S, Layout.FooterY, 0.82f * S, 1.0f * S);
}
