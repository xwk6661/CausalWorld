// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWDialogueWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CWNPCCharacter.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWGameplayTypes.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueTypes.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/CWInteractableActor.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "UI/CWDialogueChoiceWidget.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"

namespace CWDialogueWidgetDetail
{
	static bool IsStrongSentencePunctuation(TCHAR Ch)
	{
		return Ch == TEXT('。') || Ch == TEXT('！') || Ch == TEXT('？') || Ch == TEXT('…')
			|| Ch == TEXT('.') || Ch == TEXT('!') || Ch == TEXT('?');
	}

	static bool IsSoftPausePunctuation(TCHAR Ch)
	{
		return Ch == TEXT('，') || Ch == TEXT('、') || Ch == TEXT('；') || Ch == TEXT('：')
			|| Ch == TEXT('—') || Ch == TEXT(',') || Ch == TEXT(';') || Ch == TEXT(':');
	}

	static void ApplyFontSize(UTextBlock* TextWidget, float Size)
	{
		if (!TextWidget)
		{
			return;
		}
		FSlateFontInfo FontInfo = TextWidget->GetFont();
		FontInfo.Size = FMath::Max(6, FMath::RoundToInt(Size));
		TextWidget->SetFont(FontInfo);
	}

	static float GetTypewriterSpeedMultiplier()
	{
		if (const TConsoleVariableData<float>* CVar =
			IConsoleManager::Get().FindTConsoleVariableDataFloat(TEXT("cw.UI.TypewriterSpeed")))
		{
			return FMath::Max(0.0f, CVar->GetValueOnGameThread());
		}
		return 1.0f;
	}

	struct FChoiceTheme
	{
		bool bShowAccent = false;
		FLinearColor AccentColor = CWUITheme::GoldTitle;
		FLinearColor ButtonBgTint = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);
		FLinearColor HotkeyBgTint = FLinearColor(0.10f, 0.13f, 0.19f, 1.0f);
		FLinearColor HotkeyTextColor = CWUITheme::GoldTitle;
		FLinearColor BodyTextColor = FLinearColor(0.95f, 0.96f, 0.98f, 1.0f);
		FString TagLabel;
		FLinearColor TagBgColor = CWUITheme::ObsidianPanelBg;
		FLinearColor TagTextColor = FLinearColor(0.65f, 0.72f, 0.80f, 1.0f);
	};

	static FChoiceTheme ResolveChoiceTheme(
		const FCWDialogueChoice& Choice,
		bool bSceneMode,
		const FString& SceneCustomTag,
		bool bVisitedTopic,
		int32 Tier,
		int32 PlayerCoins,
		ACWHUD* HUD)
	{
		FChoiceTheme Theme;
		const bool bCanAfford = (Choice.EffectiveCoinCost <= 0) || (PlayerCoins >= Choice.EffectiveCoinCost);

		if (bSceneMode)
		{
			if (!SceneCustomTag.IsEmpty())
			{
				Theme.TagLabel = SceneCustomTag;
				const FString TagOpenContainer = UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Tag.OpenContainer")), TEXT("Container"));
				const FString TagBurn = UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Tag.Burn")), TEXT("DestroyEvidence"));
				if (SceneCustomTag == TagOpenContainer)
				{
					Theme.bShowAccent = true;
					Theme.AccentColor = FLinearColor(1.0f, 0.84f, 0.28f, 1.0f);
					Theme.ButtonBgTint = FLinearColor(1.08f, 1.02f, 0.88f, 1.0f);
					Theme.TagBgColor = FLinearColor(0.24f, 0.19f, 0.06f, 0.95f);
					Theme.TagTextColor = FLinearColor(1.0f, 0.88f, 0.36f, 1.0f);
				}
				else if (SceneCustomTag == TagBurn)
				{
					Theme.bShowAccent = true;
					Theme.AccentColor = FLinearColor(0.96f, 0.38f, 0.22f, 1.0f);
					Theme.ButtonBgTint = FLinearColor(1.12f, 0.88f, 0.84f, 1.0f);
					Theme.TagBgColor = FLinearColor(0.28f, 0.08f, 0.05f, 0.95f);
					Theme.TagTextColor = FLinearColor(1.0f, 0.54f, 0.34f, 1.0f);
				}
				else
				{
					Theme.bShowAccent = true;
					Theme.AccentColor = FLinearColor(0.32f, 0.88f, 0.96f, 1.0f);
					Theme.ButtonBgTint = FLinearColor(0.90f, 1.02f, 1.08f, 1.0f);
					Theme.TagBgColor = FLinearColor(0.06f, 0.19f, 0.24f, 0.95f);
					Theme.TagTextColor = FLinearColor(0.45f, 0.94f, 1.0f, 1.0f);
				}
			}
			return Theme;
		}

		if (Choice.bIsExit)
		{
			Theme.ButtonBgTint = FLinearColor(0.84f, 0.86f, 0.90f, 0.88f);
			Theme.HotkeyBgTint = FLinearColor(0.08f, 0.10f, 0.14f, 0.90f);
			Theme.HotkeyTextColor = FLinearColor(0.65f, 0.70f, 0.78f, 1.0f);
			Theme.BodyTextColor = FLinearColor(0.72f, 0.76f, 0.84f, 1.0f);
			return Theme;
		}

		const FString ChoiceStr = Choice.ChoiceID.ToString();
		const bool bHasSkillCheck = !Choice.RequiredStatName.IsNone() && (Choice.SkillCheckDC > 0 || Choice.RequiredMinStatValue > 0);
		const FString SkillCN = CWDialogueLocalization::ResolveSkillDisplayName(Choice.RequiredStatName);
		const int32 CheckTargetVal = (Choice.SkillCheckDC > 0) ? Choice.SkillCheckDC : Choice.RequiredMinStatValue;

		if (bHasSkillCheck || Choice.Channel == ECWInteractionChannel::Channel2_AttributeCheck)
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.95f, 0.72f, 0.26f, 1.0f);
			Theme.ButtonBgTint = bCanAfford ? FLinearColor(1.10f, 1.02f, 0.86f, 1.0f) : FLinearColor(0.96f, 0.82f, 0.82f, 0.92f);
			Theme.HotkeyBgTint = FLinearColor(0.24f, 0.18f, 0.06f, 1.0f);
			Theme.HotkeyTextColor = FLinearColor(1.0f, 0.84f, 0.36f, 1.0f);
			Theme.BodyTextColor = bCanAfford ? FLinearColor(0.99f, 0.95f, 0.84f, 1.0f) : FLinearColor(0.72f, 0.66f, 0.66f, 0.92f);
			if (!bCanAfford)
			{
				Theme.TagLabel = FString::Printf(TEXT("银币不足 (%d)"), Choice.EffectiveCoinCost);
				Theme.TagBgColor = FLinearColor(0.30f, 0.08f, 0.08f, 0.95f);
				Theme.TagTextColor = FLinearColor(1.0f, 0.48f, 0.44f, 1.0f);
			}
			else if (!SkillCN.IsEmpty() && CheckTargetVal > 0)
			{
				Theme.TagLabel = FString::Printf(TEXT("%s %d"), *SkillCN, CheckTargetVal);
				Theme.TagBgColor = FLinearColor(0.26f, 0.18f, 0.05f, 0.95f);
				Theme.TagTextColor = FLinearColor(1.0f, 0.82f, 0.34f, 1.0f);
			}
			else
			{
				Theme.TagLabel = TEXT("直接行动");
				Theme.TagBgColor = FLinearColor(0.24f, 0.17f, 0.06f, 0.95f);
				Theme.TagTextColor = FLinearColor(0.96f, 0.78f, 0.32f, 1.0f);
			}
		}
		else if (ChoiceStr.StartsWith(TEXT("Hook_")))
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.24f, 0.90f, 0.78f, 1.0f);
			Theme.ButtonBgTint = FLinearColor(0.88f, 1.06f, 1.04f, 1.0f);
			Theme.HotkeyBgTint = FLinearColor(0.06f, 0.22f, 0.20f, 1.0f);
			Theme.HotkeyTextColor = FLinearColor(0.42f, 0.98f, 0.88f, 1.0f);
			Theme.BodyTextColor = FLinearColor(0.98f, 0.95f, 0.80f, 1.0f);
			Theme.TagLabel = TEXT("关键推进");
			Theme.TagBgColor = FLinearColor(0.05f, 0.22f, 0.20f, 0.95f);
			Theme.TagTextColor = FLinearColor(0.42f, 0.96f, 0.86f, 1.0f);
		}
		else if (ChoiceStr.StartsWith(TEXT("Dyn_DealTerms_")) || Choice.EffectiveCoinCost > 0)
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = bCanAfford ? FLinearColor(0.96f, 0.82f, 0.32f, 1.0f) : FLinearColor(0.90f, 0.34f, 0.30f, 1.0f);
			Theme.ButtonBgTint = bCanAfford ? FLinearColor(1.08f, 1.04f, 0.88f, 1.0f) : FLinearColor(0.96f, 0.84f, 0.84f, 0.90f);
			Theme.HotkeyBgTint = FLinearColor(0.24f, 0.20f, 0.06f, 1.0f);
			Theme.BodyTextColor = bCanAfford ? FLinearColor(0.98f, 0.94f, 0.80f, 1.0f) : FLinearColor(0.70f, 0.64f, 0.64f, 0.90f);
			Theme.TagLabel = (Choice.EffectiveCoinCost > 0)
				? (bCanAfford
					? FString::Printf(TEXT("交易 %d 银币"), Choice.EffectiveCoinCost)
					: FString::Printf(TEXT("银币不足 (%d)"), Choice.EffectiveCoinCost))
				: TEXT("达成交易");
			Theme.TagBgColor = bCanAfford ? FLinearColor(0.24f, 0.20f, 0.06f, 0.95f) : FLinearColor(0.30f, 0.08f, 0.08f, 0.95f);
			Theme.TagTextColor = bCanAfford ? FLinearColor(1.0f, 0.88f, 0.38f, 1.0f) : FLinearColor(1.0f, 0.48f, 0.44f, 1.0f);
		}
		else if (ChoiceStr.StartsWith(TEXT("Dyn_Present_")))
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.32f, 0.86f, 0.56f, 1.0f);
			Theme.ButtonBgTint = FLinearColor(0.90f, 1.06f, 0.94f, 1.0f);
			Theme.HotkeyBgTint = FLinearColor(0.06f, 0.22f, 0.12f, 1.0f);
			Theme.HotkeyTextColor = FLinearColor(0.48f, 0.96f, 0.68f, 1.0f);
			Theme.TagLabel = TEXT("出示物证");
			Theme.TagBgColor = FLinearColor(0.06f, 0.22f, 0.12f, 0.95f);
			Theme.TagTextColor = FLinearColor(0.46f, 0.94f, 0.66f, 1.0f);
		}
		else if (ChoiceStr.StartsWith(TEXT("Dyn_Claim_")))
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.95f, 0.46f, 0.28f, 1.0f);
			Theme.ButtonBgTint = FLinearColor(1.10f, 0.92f, 0.88f, 1.0f);
			Theme.HotkeyBgTint = FLinearColor(0.28f, 0.10f, 0.06f, 1.0f);
			Theme.HotkeyTextColor = FLinearColor(1.0f, 0.62f, 0.42f, 1.0f);
			Theme.TagLabel = TEXT("当面质询");
			Theme.TagBgColor = FLinearColor(0.28f, 0.10f, 0.06f, 0.95f);
			Theme.TagTextColor = FLinearColor(1.0f, 0.62f, 0.42f, 1.0f);
		}
		else if (ChoiceStr.StartsWith(TEXT("Anchor_")))
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.38f, 0.68f, 0.96f, 1.0f);
			Theme.ButtonBgTint = FLinearColor(0.92f, 0.98f, 1.10f, 1.0f);
			Theme.HotkeyBgTint = FLinearColor(0.08f, 0.15f, 0.26f, 1.0f);
			Theme.HotkeyTextColor = FLinearColor(0.56f, 0.80f, 1.0f, 1.0f);
			Theme.BodyTextColor = FLinearColor(0.92f, 0.96f, 1.0f, 1.0f);
			Theme.TagLabel = TEXT("关键线索");
			Theme.TagBgColor = FLinearColor(0.08f, 0.16f, 0.28f, 0.95f);
			Theme.TagTextColor = FLinearColor(0.56f, 0.82f, 1.0f, 1.0f);
		}
		else if (ChoiceStr.StartsWith(TEXT("Dyn_Action_")))
		{
			Theme.bShowAccent = true;
			Theme.AccentColor = FLinearColor(0.92f, 0.70f, 0.30f, 1.0f);
			Theme.TagLabel = TEXT("直接行动");
			Theme.TagBgColor = FLinearColor(0.22f, 0.16f, 0.06f, 0.95f);
			Theme.TagTextColor = FLinearColor(0.96f, 0.78f, 0.36f, 1.0f);
		}
		else if (bVisitedTopic || Tier >= 2)
		{
			Theme.ButtonBgTint = FLinearColor(0.86f, 0.88f, 0.92f, 0.90f);
			Theme.HotkeyBgTint = FLinearColor(0.08f, 0.10f, 0.14f, 0.92f);
			Theme.HotkeyTextColor = FLinearColor(0.62f, 0.68f, 0.78f, 1.0f);
			Theme.BodyTextColor = bVisitedTopic
				? FLinearColor(0.58f, 0.64f, 0.74f, 0.95f)
				: FLinearColor(0.76f, 0.81f, 0.88f, 1.0f);
			if (bVisitedTopic)
			{
				Theme.TagLabel = TEXT("曾经谈过");
				Theme.TagBgColor = FLinearColor(0.10f, 0.12f, 0.16f, 0.90f);
				Theme.TagTextColor = FLinearColor(0.56f, 0.64f, 0.76f, 1.0f);
			}
		}

		return Theme;
	}
}

void UCWDialogueWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleCloseClicked);
	}
	if (HistoryToggleButton)
	{
		HistoryToggleButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryToggleClicked);
	}
	if (SpeechSkipButton)
	{
		SpeechSkipButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleSpeechSkipClicked);
	}
	if (ScrollUpButton)
	{
		ScrollUpButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleScrollUpClicked);
	}
	if (ScrollDownButton)
	{
		ScrollDownButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleScrollDownClicked);
	}
	if (HistoryUpButton)
	{
		HistoryUpButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryUpClicked);
	}
	if (HistoryDownButton)
	{
		HistoryDownButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryDownClicked);
	}

	EnsureChoicePool();
	EnsureHistoryPool();
}

void UCWDialogueWidget::EnsureChoicePool()
{
	if (!ChoicesContainer || ChoiceWidgetPool.Num() >= 4)
	{
		return;
	}

	if (!ChoiceWidgetClass)
	{
		if (!bLoggedMissingChoiceClass)
		{
			bLoggedMissingChoiceClass = true;
			UE_LOG(LogCW, Warning,
				TEXT("[CWDialogueWidget] ChoiceWidgetClass 未配置，请在 WBP_CWDialoguePanel 的 Class Defaults 中指定 WBP_CWDialogueChoice。"));
		}
		return;
	}

	ChoicesContainer->ClearChildren();
	ChoiceWidgetPool.Reserve(4);
	for (int32 i = 0; i < 4; ++i)
	{
		UCWDialogueChoiceWidget* ItemWidget = CreateWidget<UCWDialogueChoiceWidget>(this, ChoiceWidgetClass);
		if (!ItemWidget)
		{
			continue;
		}
		ItemWidget->OnChoiceSelected.AddUniqueDynamic(this, &UCWDialogueWidget::HandleChoiceSelected);
		ItemWidget->SetVisibility(ESlateVisibility::Collapsed);
		UPanelSlot* PanelSlot = ChoicesContainer->AddChild(ItemWidget);
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		}
		ChoiceWidgetPool.Add(ItemWidget);
	}
}

void UCWDialogueWidget::EnsureHistoryPool()
{
	if (!HistoryListContainer || !WidgetTree || HistoryRowTextPool.Num() >= 6)
	{
		return;
	}

	HistoryListContainer->ClearChildren();
	HistoryRowTextPool.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		UTextBlock* RowText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("DialogueHistoryEntry_%d"), i));
		if (!RowText)
		{
			continue;
		}
		RowText->SetAutoWrapText(true);
		RowText->SetVisibility(ESlateVisibility::Collapsed);
		UPanelSlot* PanelSlot = HistoryListContainer->AddChild(RowText);
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 6.0f));
		}
		HistoryRowTextPool.Add(RowText);
	}
}

bool UCWDialogueWidget::ApplyUIKitTexture(UImage* TargetImage, FName AssetId, const FLinearColor& FallbackTint) const
{
	if (!TargetImage || AssetId.IsNone())
	{
		return false;
	}
	if (UCWUIKitSubsystem* UIKit = UCWUIKitSubsystem::Get(this))
	{
		if (UTexture2D* Tex = UIKit->Resolve(AssetId))
		{
			TargetImage->SetBrushFromTexture(Tex, false);
			TargetImage->SetColorAndOpacity(FLinearColor::White);
			return true;
		}
	}
	TargetImage->SetColorAndOpacity(FallbackTint);
	return false;
}

ACWHUD* UCWDialogueWidget::ResolveHUD() const
{
	if (ACWHUD* OwningHUD = GetCWHUD())
	{
		return OwningHUD;
	}
	return CachedHUD.Get();
}

void UCWDialogueWidget::RefreshFromHUD(ACWHUD* HUD, bool bOpen, float UIScale, float DeltaSeconds)
{
	if (!HUD)
	{
		return;
	}
	CachedHUD = HUD;

	ProbeSnapshot.bVisible = bOpen;
	ProbeSnapshot.Scale = UIScale;

	SetVisibility(bOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bOpen)
	{
		if (bWasVisible)
		{
			bWasVisible = false;
			BP_OnDialogueClosed();
		}
		ProbeSnapshot.ChoiceCount = 0;
		ProbeSnapshot.VisibleChoiceCount = 0;
		ProbeSnapshot.HistoryCount = 0;
		ProbeSnapshot.Speaker.Empty();
		ProbeSnapshot.Subtitle.Empty();
		ProbeSnapshot.BodyPreview.Empty();
		ProbeSnapshot.bSceneMode = false;
		ProbeSnapshot.bHistoryOpen = false;
		ProbeSnapshot.bTypewriterComplete = true;
		return;
	}

	EnsureChoicePool();
	EnsureHistoryPool();

	auto FillTemplate = [](const FString& Template, const FString& Arg)
	{
		FString Out = Template;
		Out.ReplaceInline(TEXT("%d"), *Arg);
		Out.ReplaceInline(TEXT("%s"), *Arg);
		return Out;
	};

	const float SafeScale = FMath::Clamp(UIScale, 0.5f, 2.5f);
	ACWNPCCharacter* NPC = HUD->CurrentDialogueNPC;
	ACWInteractableActor* SceneTarget = HUD->CurrentDialogueInteractable;
	const bool bSceneMode = SceneTarget != nullptr;
	UCWDialogueSession* Session = NPC ? NPC->DialogueSession : nullptr;

	FString BadgeChar = TEXT("民");
	FString DisplayTitle;
	FString SubtitleStr;
	FName CrestId = NAME_None;
	FName PortraitId = NAME_None;

	if (bSceneMode)
	{
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		const int32 RemItems = SceneTarget->GetRemainingContainerItemCount(GM ? GM->WorldState : nullptr);
		DisplayTitle = SceneTarget->DisplayName.IsEmpty()
			? SceneTarget->InteractableID.ToString()
			: SceneTarget->DisplayName.ToString();
		CrestId = CWUIKitMap::CrestForInteractable();

		if (SceneTarget->InteractableType == ECWInteractableType::Corpse)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Corpse")), TEXT("C"));
			SubtitleStr = RemItems > 0
				? FillTemplate(UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Corpse.Remain")),
					TEXT("On-site inspection · %d item(s) to search")), FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Corpse.Empty")), TEXT("On-site inspection · empty"));
		}
		else if (SceneTarget->InteractableType == ECWInteractableType::Fireplace)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Fireplace")), TEXT("F"));
			SubtitleStr = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.FireplaceSubtitle")), TEXT("Facility · Evidence may be burned"));
		}
		else
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Container")), TEXT("B"));
			SubtitleStr = RemItems > 0
				? FillTemplate(UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Container.Remain")),
					TEXT("Container search · %d item(s) inside")), FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Container.Empty")), TEXT("Container search · empty"));
		}
	}
	else if (NPC)
	{
		FString FactionName = TEXT("平民");
		const FName FactionID = NPC->SpecialStats ? NPC->SpecialStats->RoleName : NAME_None;
		if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD))
		{
			if (const FCWContentFactionSpec* FactionSpec = Registry->FindFactionSpec(FactionID))
			{
				if (!FactionSpec->DisplayName.IsEmpty())
				{
					FactionName = FactionSpec->DisplayName;
				}
			}
		}

		if (NPC->RoleTags.Contains(FName(TEXT("Role.Authority"))) || FactionID == FName(TEXT("Faction.Guard")))
		{
			BadgeChar = TEXT("执");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Clergy"))) || FactionID == FName(TEXT("Faction.Clergy")))
		{
			BadgeChar = TEXT("教");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Merchant"))) || FactionID == FName(TEXT("Faction.Merchant")))
		{
			BadgeChar = TEXT("商");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Outlaw"))) || FactionID == FName(TEXT("Faction.Outlaw")))
		{
			BadgeChar = TEXT("帮");
		}

		DisplayTitle = NPC->DisplayName.IsEmpty() ? NPC->NPCID.ToString() : NPC->DisplayName.ToString();
		FString EmotionStr = TEXT("神色平静");
		if (Session && Session->bHasActiveTopicResponse)
		{
			switch (Session->ActiveTopicEmotion)
			{
			case ECWEmotion::Rage: EmotionStr = TEXT("怒火中烧"); break;
			case ECWEmotion::Alert: EmotionStr = TEXT("严加戒备"); break;
			case ECWEmotion::Suspicious: EmotionStr = TEXT("心存疑虑"); break;
			case ECWEmotion::Panic: EmotionStr = TEXT("惊慌动摇"); break;
			case ECWEmotion::Greed: EmotionStr = TEXT("贪婪试探"); break;
			case ECWEmotion::Fearful: EmotionStr = TEXT("神情惶恐"); break;
			case ECWEmotion::Cooperative: EmotionStr = TEXT("愿意配合"); break;
			default: EmotionStr = TEXT("神色平静"); break;
			}
		}
		SubtitleStr = FString::Printf(TEXT("%s  ·  %s"), *FactionName, *EmotionStr);

		CrestId = CWUIKitMap::CrestForFaction(FactionID);
		if (CrestId == FName(TEXT("UI_Fac_Neutral")))
		{
			CrestId = CWUIKitMap::CrestForBadgeChar(BadgeChar);
		}
		PortraitId = CWUIKitMap::PortraitForNPC(NPC->NPCID);
	}
	else
	{
		DisplayTitle = TEXT("对话");
		SubtitleStr = TEXT("对方正打量着你");
	}

	if (!bWasVisible)
	{
		bWasVisible = true;
		BP_OnDialogueOpened(FText::FromString(DisplayTitle), bSceneMode);
	}

	if (TitleText)
	{
		TitleText->SetText(FText::FromString(DisplayTitle));
		CWDialogueWidgetDetail::ApplyFontSize(TitleText, 18.0f * SafeScale);
	}
	if (SubtitleText)
	{
		SubtitleText->SetText(FText::FromString(SubtitleStr));
		CWDialogueWidgetDetail::ApplyFontSize(SubtitleText, 11.0f * SafeScale);
	}

	bool bPortraitDrawn = false;
	if (PortraitImage)
	{
		if (!bSceneMode && NPC)
		{
			bPortraitDrawn = ApplyUIKitTexture(PortraitImage, PortraitId, CWUITheme::GoldTitle);
		}
		PortraitImage->SetVisibility(bPortraitDrawn ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	bool bCrestDrawn = false;
	if (CrestImage)
	{
		bCrestDrawn = ApplyUIKitTexture(CrestImage, CrestId, CWUITheme::GoldTitle);
		CrestImage->SetVisibility(bCrestDrawn ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (HeaderBadgeBorder)
	{
		const bool bShowFallbackBadge = !bPortraitDrawn && !bCrestDrawn;
		HeaderBadgeBorder->SetVisibility(bShowFallbackBadge ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowFallbackBadge && HeaderBadgeText)
		{
			HeaderBadgeText->SetText(FText::FromString(BadgeChar));
		}
	}

	if (EmotionIcon)
	{
		const bool bEmotionDrawn = (!bSceneMode && Session)
			? ApplyUIKitTexture(EmotionIcon, CWUIKitMap::EmotionIcon(Session->ActiveTopicEmotion), CWUITheme::TextSecondary)
			: false;
		EmotionIcon->SetVisibility(bEmotionDrawn ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	const TArray<FCWDialogueHistoryEntry>& ActiveHistory =
		(!bSceneMode && Session) ? Session->ConversationHistory : HUD->FallbackDialogueHistory;
	if (HistoryToggleText)
	{
		HistoryToggleText->SetText(FText::FromString(FString::Printf(TEXT("记录 (%d)"), ActiveHistory.Num())));
		HistoryToggleText->SetColorAndOpacity(FSlateColor(HUD->bShowDialogueHistory ? CWUITheme::GoldTitle : CWUITheme::TextPrimary));
	}

	FLinearColor AccentBarCol = CWUITheme::GoldBorder;
	FLinearColor BodyCol = FLinearColor(0.95f, 0.96f, 0.98f);
	FString NarrativeCue;
	FString FullBody;
	if (bSceneMode)
	{
		NarrativeCue = HUD->SceneDialogueCueText;
		FullBody = HUD->SceneDialogueBodyText;
		AccentBarCol = (SceneTarget->InteractableType == ECWInteractableType::Fireplace)
			? FLinearColor(1.0f, 0.48f, 0.18f)
			: FLinearColor(0.92f, 0.76f, 0.30f);
	}
	else if (Session && !Session->bIsEnded)
	{
		FullBody = Session->GetCurrentDialogueFullText();
		const ECWEmotion CurEmotion = Session->ActiveTopicEmotion;
		if (CurEmotion == ECWEmotion::Panic || CurEmotion == ECWEmotion::Fearful)
		{
			AccentBarCol = FLinearColor(1.0f, 0.82f, 0.25f);
			BodyCol = FLinearColor(1.0f, 0.94f, 0.72f);
		}
		else if (CurEmotion == ECWEmotion::Rage || CurEmotion == ECWEmotion::Hostile)
		{
			AccentBarCol = FLinearColor(0.95f, 0.30f, 0.30f);
			BodyCol = FLinearColor(1.0f, 0.72f, 0.72f);
		}
		else if (CurEmotion == ECWEmotion::Cooperative)
		{
			AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
			BodyCol = FLinearColor(0.82f, 1.0f, 0.86f);
		}
	}
	else
	{
		FullBody = TEXT("对方正打量着你，等待你开口。");
	}

	if (SpeechAccentBar)
	{
		SpeechAccentBar->SetColorAndOpacity(AccentBarCol);
	}

	const float TypewriterSpeedMul = CWDialogueWidgetDetail::GetTypewriterSpeedMultiplier();
	if (FullBody != HUD->DialogueTypewriterFullText)
	{
		HUD->DialogueTypewriterFullText = FullBody;
		HUD->DialogueTypewriterVisibleCount = (TypewriterSpeedMul <= 0.01f) ? FullBody.Len() : 0;
		HUD->DialogueTypewriterLastTickTime = FPlatformTime::Seconds();
		HUD->DialogueTypewriterCharBudget = 0.0f;
		HUD->DialogueTypewriterPauseTimer = 0.0f;
		HUD->bDialogueTypewriterComplete = FullBody.IsEmpty() || (TypewriterSpeedMul <= 0.01f);
		bWasTypewriterComplete = HUD->bDialogueTypewriterComplete;
	}
	else if (!HUD->bDialogueTypewriterComplete)
	{
		if (TypewriterSpeedMul <= 0.01f)
		{
			HUD->SkipDialogueTypewriter();
		}
		else
		{
			const float SafeDt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
			if (HUD->DialogueTypewriterPauseTimer > 0.0f)
			{
				HUD->DialogueTypewriterPauseTimer = FMath::Max(0.0f, HUD->DialogueTypewriterPauseTimer - SafeDt);
			}
			else
			{
				const TCHAR NextCh = FullBody.IsValidIndex(HUD->DialogueTypewriterVisibleCount)
					? FullBody[HUD->DialogueTypewriterVisibleCount]
					: TEXT(' ');
				const float BaseRate = (NextCh <= 0x007F) ? 58.0f : 34.0f;
				HUD->DialogueTypewriterCharBudget += SafeDt * BaseRate * TypewriterSpeedMul;
				const float PauseScale = 1.0f / FMath::Max(0.75f, TypewriterSpeedMul);

				while (HUD->DialogueTypewriterCharBudget >= 1.0f &&
					HUD->DialogueTypewriterVisibleCount < FullBody.Len())
				{
					const TCHAR RevealedCh = FullBody[HUD->DialogueTypewriterVisibleCount];
					++HUD->DialogueTypewriterVisibleCount;
					HUD->DialogueTypewriterCharBudget -= 1.0f;

					const TCHAR PeekNext = FullBody.IsValidIndex(HUD->DialogueTypewriterVisibleCount)
						? FullBody[HUD->DialogueTypewriterVisibleCount]
						: 0;
					if (RevealedCh == TEXT('\n'))
					{
						HUD->DialogueTypewriterPauseTimer = 0.20f * PauseScale;
						break;
					}
					if (CWDialogueWidgetDetail::IsStrongSentencePunctuation(RevealedCh) &&
						!CWDialogueWidgetDetail::IsStrongSentencePunctuation(PeekNext))
					{
						HUD->DialogueTypewriterPauseTimer = 0.16f * PauseScale;
						break;
					}
					if (CWDialogueWidgetDetail::IsSoftPausePunctuation(RevealedCh))
					{
						HUD->DialogueTypewriterPauseTimer = 0.08f * PauseScale;
						break;
					}
				}

				if (HUD->DialogueTypewriterVisibleCount >= FullBody.Len())
				{
					HUD->bDialogueTypewriterComplete = true;
				}
			}
		}
	}

	if (HUD->bDialogueTypewriterComplete && !bWasTypewriterComplete)
	{
		bWasTypewriterComplete = true;
		BP_OnTypewriterCompleted();
	}

	const FString RenderedBody = HUD->bDialogueTypewriterComplete
		? FullBody
		: FullBody.Left(HUD->DialogueTypewriterVisibleCount);

	if (CueText)
	{
		const bool bHasCue = !NarrativeCue.IsEmpty();
		CueText->SetVisibility(bHasCue ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasCue)
		{
			CueText->SetText(FText::FromString(NarrativeCue));
			CWDialogueWidgetDetail::ApplyFontSize(CueText, 12.0f * SafeScale);
		}
	}

	if (BodyText)
	{
		BodyText->SetText(FText::FromString(RenderedBody));
		BodyText->SetColorAndOpacity(FSlateColor(BodyCol));
		CWDialogueWidgetDetail::ApplyFontSize(BodyText, 14.0f * SafeScale);
	}

	const bool bShowHistory = HUD->bShowDialogueHistory;
	if (SkipHintText)
	{
		SkipHintText->SetVisibility((!bShowHistory && !HUD->bDialogueTypewriterComplete)
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (SpeechSkipButton)
	{
		SpeechSkipButton->SetVisibility(bShowHistory ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}

	TArray<FCWDialogueChoice> Choices;
	TArray<FString> CustomTags;
	TArray<int32> ChoiceTiers;
	TArray<bool> VisitedFlags;
	if (bSceneMode)
	{
		UCWHUDDialogueOverlay::RefreshSceneDialogueOptions(HUD);
		for (int32 i = 0; i < HUD->SceneDialogueActionLabels.Num(); ++i)
		{
			FCWDialogueChoice SceneChoice;
			SceneChoice.ChoiceID = HUD->SceneDialogueActionIDs.IsValidIndex(i)
				? HUD->SceneDialogueActionIDs[i] : NAME_None;
			SceneChoice.ChoiceText = FText::FromString(HUD->SceneDialogueActionLabels[i]);
			Choices.Add(SceneChoice);
			CustomTags.Add(HUD->SceneDialogueActionTags.IsValidIndex(i)
				? HUD->SceneDialogueActionTags[i] : FString());
			ChoiceTiers.Add(0);
			VisitedFlags.Add(false);
		}
	}
	else if (Session && !Session->bIsEnded)
	{
		TArray<int32> UnusedIndices;
		UCWHUDDialogueOverlay::GetOrderedExecutableChoices(
			Session, Choices, UnusedIndices, ChoiceTiers, VisitedFlags);
	}

	if (Choices.Num() == 0)
	{
		FCWDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("转身离开"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
		CustomTags.Add(FString());
		ChoiceTiers.Add(5);
		VisitedFlags.Add(false);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset, 0, MaxScrollOffset);
	const bool bNeedScrollBar = TotalChoices > MaxVisible;
	const int32 VisibleCount = FMath::Min(TotalChoices - HUD->DialogueScrollOffset, MaxVisible);

	int32 PlayerCoins = 0;
	if (UWorld* World = HUD->GetWorld())
	{
		if (const ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldState)
			{
				PlayerCoins = GM->WorldState->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")));
			}
		}
	}

	if (ChoicesContainer)
	{
		ChoicesContainer->SetVisibility(bShowHistory ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	for (int32 SlotIndex = 0; SlotIndex < ChoiceWidgetPool.Num(); ++SlotIndex)
	{
		UCWDialogueChoiceWidget* ChoiceWidget = ChoiceWidgetPool[SlotIndex];
		if (!ChoiceWidget)
		{
			continue;
		}
		const int32 ChoiceIndex = HUD->DialogueScrollOffset + SlotIndex;
		const bool bValid = !bShowHistory && SlotIndex < VisibleCount && Choices.IsValidIndex(ChoiceIndex);
		ChoiceWidget->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			continue;
		}

		const FCWDialogueChoice& Choice = Choices[ChoiceIndex];
		const bool bVisitedTopic = VisitedFlags.IsValidIndex(ChoiceIndex) && VisitedFlags[ChoiceIndex];
		const int32 Tier = ChoiceTiers.IsValidIndex(ChoiceIndex) ? ChoiceTiers[ChoiceIndex] : 1;
		const FString SceneTag = (bSceneMode && CustomTags.IsValidIndex(ChoiceIndex)) ? CustomTags[ChoiceIndex] : FString();
		const CWDialogueWidgetDetail::FChoiceTheme Theme = CWDialogueWidgetDetail::ResolveChoiceTheme(
			Choice, bSceneMode, SceneTag, bVisitedTopic, Tier, PlayerCoins, HUD);

		ChoiceWidget->BindChoiceVisual(
			SlotIndex,
			Choice.ChoiceText,
			Theme.BodyTextColor,
			Theme.ButtonBgTint,
			Theme.bShowAccent,
			Theme.AccentColor,
			Theme.HotkeyBgTint,
			Theme.HotkeyTextColor,
			Theme.TagLabel,
			Theme.TagBgColor,
			Theme.TagTextColor,
			SafeScale);
	}

	const bool bShowScrollControls = bNeedScrollBar && !bShowHistory;
	if (ScrollUpButton)
	{
		ScrollUpButton->SetVisibility(bShowScrollControls ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (ScrollDownButton)
	{
		ScrollDownButton->SetVisibility(bShowScrollControls ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (ScrollHintText)
	{
		ScrollHintText->SetVisibility(bShowScrollControls ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowScrollControls)
		{
			ScrollHintText->SetText(FText::FromString(FString::Printf(
				TEXT("滚轮 / ▲▼ 查看更多 (%d/%d)"), HUD->DialogueScrollOffset + 1, MaxScrollOffset + 1)));
		}
	}

	if (HistoryPanel)
	{
		HistoryPanel->SetVisibility(bShowHistory ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bShowHistory)
	{
		const int32 MaxHistShow = FMath::Max(1, HistoryRowTextPool.Num());
		const int32 MaxHistOffset = FMath::Max(0, ActiveHistory.Num() - MaxHistShow);
		HUD->DialogueHistoryScrollOffset = FMath::Clamp(HUD->DialogueHistoryScrollOffset, 0, MaxHistOffset);

		if (HistoryEmptyText)
		{
			HistoryEmptyText->SetVisibility(ActiveHistory.Num() == 0
				? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
		for (int32 RowIndex = 0; RowIndex < HistoryRowTextPool.Num(); ++RowIndex)
		{
			UTextBlock* RowText = HistoryRowTextPool[RowIndex];
			if (!RowText)
			{
				continue;
			}
			const int32 EntryIndex = HUD->DialogueHistoryScrollOffset + RowIndex;
			if (!ActiveHistory.IsValidIndex(EntryIndex))
			{
				RowText->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}
			const FCWDialogueHistoryEntry& Entry = ActiveHistory[EntryIndex];
			RowText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			RowText->SetText(FText::FromString(FString::Printf(TEXT("[%s] %s"), *Entry.SpeakerName, *Entry.LineText)));
			RowText->SetColorAndOpacity(FSlateColor(Entry.bIsPlayerLine
				? FLinearColor(0.96f, 0.93f, 0.84f)
				: FLinearColor(0.88f, 0.91f, 0.96f)));
			CWDialogueWidgetDetail::ApplyFontSize(RowText, 12.0f * SafeScale);
		}
	}

	ProbeSnapshot.Speaker = DisplayTitle;
	ProbeSnapshot.Subtitle = SubtitleStr;
	ProbeSnapshot.BodyPreview = FullBody.Left(120);
	ProbeSnapshot.ChoiceCount = TotalChoices;
	ProbeSnapshot.VisibleChoiceCount = VisibleCount;
	ProbeSnapshot.HistoryCount = ActiveHistory.Num();
	ProbeSnapshot.bSceneMode = bSceneMode;
	ProbeSnapshot.bHistoryOpen = bShowHistory;
	ProbeSnapshot.bTypewriterComplete = HUD->bDialogueTypewriterComplete;
}

void UCWDialogueWidget::HandleCloseClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->CloseDialogue();
	}
}

void UCWDialogueWidget::HandleHistoryToggleClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->bShowDialogueHistory = !HUD->bShowDialogueHistory;
		HUD->DialogueHistoryScrollOffset = 0;
	}
}

void UCWDialogueWidget::HandleSpeechSkipClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		if (!HUD->bDialogueTypewriterComplete)
		{
			HUD->SkipDialogueTypewriter();
		}
	}
}

void UCWDialogueWidget::HandleScrollUpClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->ScrollDialogueOptions(-1);
	}
}

void UCWDialogueWidget::HandleScrollDownClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->ScrollDialogueOptions(1);
	}
}

void UCWDialogueWidget::HandleHistoryUpClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->DialogueHistoryScrollOffset = FMath::Max(0, HUD->DialogueHistoryScrollOffset - 1);
	}
}

void UCWDialogueWidget::HandleHistoryDownClicked()
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		++HUD->DialogueHistoryScrollOffset;
	}
}

void UCWDialogueWidget::HandleChoiceSelected(int32 SlotIndex)
{
	if (ACWHUD* HUD = ResolveHUD())
	{
		HUD->ExecuteChannelOption(SlotIndex + 1);
	}
}
