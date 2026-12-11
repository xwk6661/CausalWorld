// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDQuestLogOverlay.h"
#include "Core/CWHUD.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"

FString UCWHUDQuestLogOverlay::FormatObjectiveStateBadge(ECWQuestObjectiveState State)
{
	switch (State)
	{
	case ECWQuestObjectiveState::Active:                        return TEXT("[进行中]");
	case ECWQuestObjectiveState::Completed:                     return TEXT("[已完成]");
	case ECWQuestObjectiveState::Invalidated:                   return TEXT("[前提已破坏]");
	case ECWQuestObjectiveState::SkippedResolved:               return TEXT("[已跳过收束]");
	case ECWQuestObjectiveState::ActivePendingNarrativeCatchup: return TEXT("[待叙事补述]");
	default:                                                    return TEXT("[未激活]");
	}
}

FString UCWHUDQuestLogOverlay::FormatLifecycleBadge(ECWQuestLifecycle Lifecycle)
{
	switch (Lifecycle)
	{
	case ECWQuestLifecycle::Active:   return TEXT("活跃");
	case ECWQuestLifecycle::Resolved: return TEXT("已解决");
	case ECWQuestLifecycle::Failed:   return TEXT("已失败");
	default:                          return TEXT("潜伏");
	}
}

void UCWHUDQuestLogOverlay::DrawQuestSummaryStrip(
	ACWHUD* HUD,
	float CardX,
	float& InOutY,
	float CardW,
	const UCWQuestWebSubsystem* QuestWeb,
	const UCWWorldState* WS)
{
	if (!HUD || !QuestWeb || !WS)
	{
		return;
	}

	const TArray<FCWQuestRuntimeState> AllQuests = QuestWeb->GetAllQuestsSnapshot(WS);
	int32 ShownCount = 0;

	const float S = HUD->Canvas ? CWUITheme::ComputeUIScale(HUD->Canvas->ClipX, HUD->Canvas->ClipY) : 1.0f;

	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const FLinearColor ActiveCol = CWUITheme::CyanAccent;
	const FLinearColor DoneCol = CWUITheme::VitalAP;
	const FLinearColor WarnCol = CWUITheme::VitalDanger;

	for (const FCWQuestRuntimeState& Q : AllQuests)
	{
		if (Q.Lifecycle != ECWQuestLifecycle::Active && ShownCount > 0)
		{
			continue;
		}
		const FString Title = QuestWeb->GetQuestTitle(Q.QuestID);
		const FLinearColor HeaderCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved) ? DoneCol : GoldTitle;
		const FString LifeLabel = FormatLifecycleBadge(Q.Lifecycle);
		const FLinearColor PillCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? DoneCol
			: ((Q.Lifecycle == ECWQuestLifecycle::Failed) ? WarnCol : ActiveCol);

		// 任务名单独成行，使用标题字号；生命周期状态退到右侧胶囊，避免与任务名同级。
		const bool bQuestIcon = HUD->DrawUIKitIconSize(CWUIKitMap::QuestIcon(Q.QuestID), CardX + 14.0f * S, InOutY - 2.0f * S, 18.0f * S);
		const FString Header = bQuestIcon ? Title : FString::Printf(TEXT("◆ %s"), *Title);
		HUD->DrawShadowedText(Header, HeaderCol, CardX + (bQuestIcon ? 38.0f : 14.0f) * S, InOutY, 1.10f * S, 1.2f * S);
		HUD->DrawUIKitTagPill(LifeLabel, PillCol, CardX + CardW - 14.0f * S, InOutY + 10.0f * S, 18.0f * S, 0.68f * S, 48.0f * S);
		InOutY += 26.0f * S;

		FString BestObjPlain = Q.Lifecycle == ECWQuestLifecycle::Resolved
			? TEXT("所有关键因果已闭环收束")
			: TEXT("自由查证并推动局势变化");
		FString BestObjPrefix = Q.Lifecycle == ECWQuestLifecycle::Resolved ? TEXT("✓ ") : TEXT("• ");
		FLinearColor ObjCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved) ? DoneCol : ActiveCol;
		FName ObjBadge = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? FName(TEXT("UI_QuestObj_Completed"))
			: FName(TEXT("UI_QuestObj_Active"));

		for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
		{
			if (Obj.State == ECWQuestObjectiveState::Active ||
				Obj.State == ECWQuestObjectiveState::ActivePendingNarrativeCatchup)
			{
				BestObjPrefix = Obj.bIsDynamic ? TEXT("★ [动态] ") : TEXT("• ");
				BestObjPlain = Obj.LogSummary.ToString();
				ObjCol = Obj.bIsDynamic ? GoldTitle : ActiveCol;
				ObjBadge = FName(TEXT("UI_QuestObj_Active"));
				break;
			}
			if (Obj.State == ECWQuestObjectiveState::Invalidated)
			{
				BestObjPrefix = TEXT("! ");
				BestObjPlain = FString::Printf(TEXT("%s (%s)"),
					*Obj.LogSummary.ToString(), *FormatObjectiveStateBadge(Obj.State));
				ObjCol = WarnCol;
				ObjBadge = FName(TEXT("UI_QuestObj_Invalidated"));
			}
		}

		// 目标行缩进到任务名下方，并使用更小的正文层级；超出卡片宽度时自动截断。
		const bool bObjIcon = HUD->DrawUIKitIconSize(ObjBadge, CardX + 24.0f * S, InOutY + 1.0f * S, 14.0f * S);
		const float ObjX = CardX + (bObjIcon ? 44.0f : 24.0f) * S;
		const FString RawObjLine = bObjIcon
			? (BestObjPrefix.Contains(TEXT("[动态]")) ? FString::Printf(TEXT("[动态] %s"), *BestObjPlain) : BestObjPlain)
			: FString::Printf(TEXT("   %s%s"), *BestObjPrefix, *BestObjPlain);
		const FString DisplayObjLine = HUD->FitTextToWidth(RawObjLine, CardX + CardW - 14.0f * S - ObjX, 0.84f * S);
		HUD->DrawShadowedText(DisplayObjLine, ObjCol, ObjX, InOutY, 0.84f * S, 1.0f * S);
		InOutY += 20.0f * S;
		if (++ShownCount >= 2)
		{
			break;
		}
		InOutY += 6.0f * S;
	}
}

void UCWHUDQuestLogOverlay::DrawQuestLogPanel(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD)
	{
		return;
	}
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);
	if (!GM || !GM->WorldState || !QuestWeb)
	{
		return;
	}

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	const float ModalW = FMath::Min(780.0f * S, ScreenWidth - 80.0f * S);
	const float ModalH = FMath::Min(540.0f * S, ScreenHeight - 80.0f * S);
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		ModalX, ModalY, ModalW, ModalH, 46.0f, 26.0f, 24.0f, 40.0f, S);

	// 1. 全屏暗角 + 统一金框主模态底板
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.0f, 0.0f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
	}

	// 2. 顶部标题横幅（退入安全区，不撞左上角饰）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, CWUITheme::GoldBorder, 1.4f);
	}
	HUD->DrawShadowedText(TEXT("因果任务图谱"), CWUITheme::GoldTitle,
		L.HeaderLeftX, L.BannerY + 10.0f * S, 1.22f * S, 1.2f * S);
	HUD->DrawTextRightAligned(TEXT("Dynamic Quest Web"), CWUITheme::TextMuted,
		L.HeaderRightX, L.BannerY + 16.0f * S, 0.78f * S, false);

	// 3. 主体任务列表子容器
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), L.ContentX, L.ContentY, L.ContentW, L.ContentH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackSubBg, L.ContentX, L.ContentY, L.ContentW, L.ContentH);
		HUD->DrawLine(L.ContentX, L.ContentY, L.ContentX + L.ContentW, L.ContentY, CWUITheme::GoldBorder, 1.0f);
	}

	float Y = L.ContentY + 12.0f * S;
	const float MaxY = L.ContentY + L.ContentH - 14.0f * S;
	const float CardX = L.ContentX + 10.0f * S;
	const float CardW = L.ContentW - 20.0f * S;

	for (const FCWQuestRuntimeState& Q : QuestWeb->GetAllQuestsSnapshot(GM->WorldState))
	{
		if (Y + 30.0f * S > MaxY)
		{
			break;
		}

		// 每条任务一张分组卡片，消除纯文本罗列感
		const int32 ObjCount = FMath::Min(Q.Objectives.Num(), 4);
		const float CardH = 34.0f * S + ObjCount * 21.0f * S + 6.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CardX, Y, CardW, CardH,
				CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, CardX, Y, CardW, CardH);
			HUD->DrawLine(CardX, Y, CardX + CardW, Y, CWUITheme::HairlineDivider, 1.0f);
		}

		const bool bQIcon = HUD->DrawUIKitIconSize(CWUIKitMap::QuestIcon(Q.QuestID), CardX + 10.0f * S, Y + 5.0f * S, 20.0f * S);
		const FString QTitle = QuestWeb->GetQuestTitle(Q.QuestID);
		const FString QLine = bQIcon ? QTitle : FString::Printf(TEXT("◆ %s"), *QTitle);
		const float QTitleX = CardX + (bQIcon ? 36.0f : 12.0f) * S;
		const FLinearColor QTitleCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? CWUITheme::VitalAP
			: ((Q.Lifecycle == ECWQuestLifecycle::Failed) ? CWUITheme::VitalDanger : CWUITheme::GoldTitle);
		HUD->DrawShadowedText(QLine, QTitleCol, QTitleX, Y + 8.0f * S, 1.10f * S, 1.0f * S);

		float QTitleW = 0.0f;
		float QTitleH = 0.0f;
		HUD->GetTextSize(QLine, QTitleW, QTitleH, nullptr, 1.10f * S);
		HUD->DrawText(FString::Printf(TEXT("Epoch %d"), Q.QuestEpoch), CWUITheme::TextMuted,
			QTitleX + QTitleW + 10.0f * S, Y + 11.0f * S, nullptr, 0.76f * S);

		const FLinearColor PillCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? CWUITheme::VitalAP
			: ((Q.Lifecycle == ECWQuestLifecycle::Failed) ? CWUITheme::VitalDanger : CWUITheme::CyanAccent);
		HUD->DrawUIKitTagPill(FormatLifecycleBadge(Q.Lifecycle), PillCol,
			CardX + CardW - 12.0f * S, Y + 18.0f * S, 20.0f * S, 0.74f * S, 54.0f * S);
		Y += 32.0f * S;

		for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
		{
			if (Y + 21.0f * S > MaxY)
			{
				break;
			}
			const FLinearColor StateCol = (Obj.State == ECWQuestObjectiveState::Completed)
				? CWUITheme::VitalAP
				: ((Obj.State == ECWQuestObjectiveState::Invalidated)
					? CWUITheme::VitalDanger
					: CWUITheme::TextPrimary);

			FName ObjBadge = FName(TEXT("UI_QuestObj_Active"));
			if (Obj.State == ECWQuestObjectiveState::Completed) { ObjBadge = FName(TEXT("UI_QuestObj_Completed")); }
			else if (Obj.State == ECWQuestObjectiveState::Invalidated) { ObjBadge = FName(TEXT("UI_QuestObj_Invalidated")); }

			const bool bOIcon = HUD->DrawUIKitIconSize(ObjBadge, CardX + 24.0f * S, Y + 1.0f * S, 15.0f * S);
			const FString ObjLine = FString::Printf(TEXT("%s %s%s"),
				*FormatObjectiveStateBadge(Obj.State),
				Obj.bIsDynamic ? TEXT("[★动态] ") : TEXT(""),
				*Obj.LogSummary.ToString());
			const float ObjX = CardX + (bOIcon ? 46.0f : 26.0f) * S;
			HUD->DrawShadowedText(HUD->FitTextToWidth(ObjLine, CardX + CardW - 12.0f * S - ObjX, 0.86f * S),
				StateCol, ObjX, Y, 0.86f * S, 1.0f * S);
			Y += 21.0f * S;
		}
		Y += 10.0f * S;
	}

	// 4. 底部操作提示（置于安全区净空内，不压底金边）
	HUD->DrawShadowedText(TEXT("[J / Esc] 关闭任务日志"), CWUITheme::TextSecondary,
		L.ContentX + 4.0f * S, L.FooterY, 0.82f * S, 1.0f * S);
}
