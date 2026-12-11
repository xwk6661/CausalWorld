// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDQuestLogOverlay.h"
#include "Core/CWHUD.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "UI/CWUIKitMap.h"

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

	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);
	const FLinearColor ActiveCol(0.45f, 0.85f, 1.0f, 1.0f);
	const FLinearColor DoneCol(0.42f, 0.96f, 0.58f, 1.0f);
	const FLinearColor WarnCol(1.0f, 0.55f, 0.28f, 1.0f);

	for (const FCWQuestRuntimeState& Q : AllQuests)
	{
		if (Q.Lifecycle != ECWQuestLifecycle::Active && ShownCount > 0)
		{
			continue;
		}
		const FString Title = QuestWeb->GetQuestTitle(Q.QuestID);
		const FString Header = FString::Printf(TEXT("◆ %s [%s]"), *Title, *FormatLifecycleBadge(Q.Lifecycle));
		const FLinearColor HeaderCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved) ? DoneCol : GoldTitle;
		// 2D-08 任务徽记（按 QuestID 映射）替换 ◆ 前缀的视觉锚点
		const bool bQuestIcon = HUD->DrawUIKitIconSize(CWUIKitMap::QuestIcon(Q.QuestID), CardX + 12.0f, InOutY - 3.0f, 18.0f);
		HUD->DrawText(Header, HeaderCol, CardX + (bQuestIcon ? 34.0f : 14.0f), InOutY, nullptr, 0.84f);
		InOutY += 20.0f;

		FString BestObjLine = Q.Lifecycle == ECWQuestLifecycle::Resolved
			? TEXT("   ✓ 所有关键因果已闭环收束")
			: TEXT("   • 自由查证并推动局势变化");
		FLinearColor ObjCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved) ? DoneCol : ActiveCol;

		for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
		{
			if (Obj.State == ECWQuestObjectiveState::Active ||
				Obj.State == ECWQuestObjectiveState::ActivePendingNarrativeCatchup)
			{
				BestObjLine = FString::Printf(TEXT("   %s %s"),
					Obj.bIsDynamic ? TEXT("★ [动态]") : TEXT("•"),
					*Obj.LogSummary.ToString());
				ObjCol = Obj.bIsDynamic ? GoldTitle : ActiveCol;
				break;
			}
			if (Obj.State == ECWQuestObjectiveState::Invalidated)
			{
				BestObjLine = FString::Printf(TEXT("   ! %s (%s)"),
					*Obj.LogSummary.ToString(), *FormatObjectiveStateBadge(Obj.State));
				ObjCol = WarnCol;
			}
		}

		// 目标行左侧状态微标（进行中/已完成/前提破坏）
		FName ObjBadge = FName(TEXT("UI_QuestObj_Active"));
		if (Q.Lifecycle == ECWQuestLifecycle::Resolved)
		{
			ObjBadge = FName(TEXT("UI_QuestObj_Completed"));
		}
		else if (ObjCol.Equals(WarnCol, 0.01f))
		{
			ObjBadge = FName(TEXT("UI_QuestObj_Invalidated"));
		}
		const bool bObjIcon = HUD->DrawUIKitIconSize(ObjBadge, CardX + 12.0f, InOutY - 1.0f, 15.0f);
		HUD->DrawText(BestObjLine, ObjCol, CardX + (bObjIcon ? 32.0f : 14.0f), InOutY, nullptr, 0.80f);
		InOutY += 20.0f;
		if (++ShownCount >= 2)
		{
			break;
		}
	}

	(void)CardW;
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

	const float ModalW = FMath::Min(760.0f, ScreenWidth - 80.0f);
	const float ModalH = FMath::Min(540.0f, ScreenHeight - 80.0f);
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH))
	{
		HUD->DrawRect(FLinearColor(0.020f, 0.028f, 0.044f, 0.96f), ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	HUD->DrawText(TEXT("因果任务图谱 · Dynamic Quest Web"), GoldTitle, ModalX + 20.0f, ModalY + 14.0f, nullptr, 1.15f);
	float Y = ModalY + 52.0f;

	for (const FCWQuestRuntimeState& Q : QuestWeb->GetAllQuestsSnapshot(GM->WorldState))
	{
		if (Y > ModalY + ModalH - 48.0f)
		{
			break;
		}
		const FString QLine = FString::Printf(TEXT("◆ %s  [%s]  (Epoch %d)"),
			*QuestWeb->GetQuestTitle(Q.QuestID), *FormatLifecycleBadge(Q.Lifecycle), Q.QuestEpoch);
		const bool bQIcon = HUD->DrawUIKitIconSize(CWUIKitMap::QuestIcon(Q.QuestID), ModalX + 20.0f, Y - 3.0f, 20.0f);
		HUD->DrawText(QLine, GoldTitle, ModalX + (bQIcon ? 46.0f : 20.0f), Y, nullptr, 0.98f);
		Y += 22.0f;

		for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
		{
			if (Y > ModalY + ModalH - 34.0f)
			{
				break;
			}
			const FLinearColor StateCol = (Obj.State == ECWQuestObjectiveState::Completed)
				? FLinearColor(0.42f, 0.96f, 0.58f)
				: ((Obj.State == ECWQuestObjectiveState::Invalidated)
					? FLinearColor(1.0f, 0.45f, 0.30f)
					: FLinearColor(0.84f, 0.90f, 0.96f));
			const FString ObjLine = FString::Printf(TEXT("    %s %s%s"),
				*FormatObjectiveStateBadge(Obj.State),
				Obj.bIsDynamic ? TEXT("[★动态] ") : TEXT(""),
				*Obj.LogSummary.ToString());
			// 2D-14 目标状态标：进行中/已完成/前提破坏三态
			FName ObjBadge = FName(TEXT("UI_QuestObj_Active"));
			if (Obj.State == ECWQuestObjectiveState::Completed) { ObjBadge = FName(TEXT("UI_QuestObj_Completed")); }
			else if (Obj.State == ECWQuestObjectiveState::Invalidated) { ObjBadge = FName(TEXT("UI_QuestObj_Invalidated")); }
			const bool bOIcon = HUD->DrawUIKitIconSize(ObjBadge, ModalX + 26.0f, Y, 15.0f);
			HUD->DrawText(ObjLine, StateCol, ModalX + (bOIcon ? 46.0f : 24.0f), Y, nullptr, 0.88f);
			Y += 19.0f;
		}
		Y += 8.0f;
	}
}
