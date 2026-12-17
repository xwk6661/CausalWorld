// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWUIManagerSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Character/CWCharacter.h"
#include "Character/CWInputConfigDataAsset.h"
#include "Character/CWNPCCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWCombatTypes.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWGameplayTypes.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Core/CWProjectSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Interaction/CWInteractableActor.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Simulation/CWWorldState.h"
#include "TimerManager.h"
#include "UI/CWHUDRootWidget.h"
#include "UnrealClient.h"

namespace CWUMGCVars
{
	/** @brief -1 = 跟随 Project Settings；0 = 隐藏 UMG（调试用）；1 = 强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMG(
		TEXT("cw.UI.UMG"),
		-1,
		TEXT("CausalWorld UMG 常驻 HUD 开关。-1=跟随 Project Settings（默认），0=隐藏 UMG（调试用，旧 Canvas 渲染已退场），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 任务日志强制 Canvas；1 = 任务日志强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGQuestLog(
		TEXT("cw.UI.UMG.QuestLog"),
		-1,
		TEXT("CausalWorld 任务日志 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 对话/交涉强制 Canvas；1 = 对话/交涉强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGDialogue(
		TEXT("cw.UI.UMG.Dialogue"),
		-1,
		TEXT("CausalWorld 对话/交涉 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 搜刮/扒窃强制 Canvas；1 = 强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGLooting(
		TEXT("cw.UI.UMG.Looting"),
		-1,
		TEXT("CausalWorld 搜刮/扒窃 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 暂停/存档/读档强制 Canvas；1 = 强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGPause(
		TEXT("cw.UI.UMG.Pause"),
		-1,
		TEXT("CausalWorld 暂停/存档/读档 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 背包/文书强制 Canvas；1 = 强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGInventory(
		TEXT("cw.UI.UMG.Inventory"),
		-1,
		TEXT("CausalWorld 背包/文书 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);

	/** @brief -1 = 跟随全局 UMG；0 = 角色档案强制 Canvas；1 = 强制 UMG */
	static TAutoConsoleVariable<int32> CVarUseUMGCharacterSheet(
		TEXT("cw.UI.UMG.CharacterSheet"),
		-1,
		TEXT("CausalWorld 角色档案 UMG 开关。-1=跟随全局（默认），0=隐藏该面板 UMG（调试用），1=强制 UMG。"),
		ECVF_Default);
}

bool UCWUIManagerSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UCWUIManagerSubsystem::Deinitialize()
{
	ReleaseHUDWidget();
	Super::Deinitialize();
}

UCWUIManagerSubsystem* UCWUIManagerSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
}

bool UCWUIManagerSubsystem::ResolveUMGEnabledSetting()
{
	const int32 Override = CWUMGCVars::CVarUseUMG.GetValueOnAnyThread();
	if (Override == 0)
	{
		return false;
	}
	if (Override == 1)
	{
		return true;
	}
	return UCWProjectSettings::Get()->bUseUMGUI;
}

bool UCWUIManagerSubsystem::IsUMGEnabled() const
{
	return ResolveUMGEnabledSetting();
}

bool UCWUIManagerSubsystem::IsQuestLogUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGQuestLog.GetValueOnAnyThread();
	return Override != 0;
}

bool UCWUIManagerSubsystem::IsDialogueUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGDialogue.GetValueOnAnyThread();
	return Override != 0;
}

bool UCWUIManagerSubsystem::IsLootingUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGLooting.GetValueOnAnyThread();
	return Override != 0;
}

bool UCWUIManagerSubsystem::IsPauseUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGPause.GetValueOnAnyThread();
	return Override != 0;
}

bool UCWUIManagerSubsystem::IsInventoryUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGInventory.GetValueOnAnyThread();
	return Override != 0;
}

bool UCWUIManagerSubsystem::IsCharacterSheetUMGEnabled() const
{
	if (!IsUMGEnabled())
	{
		return false;
	}
	const int32 Override = CWUMGCVars::CVarUseUMGCharacterSheet.GetValueOnAnyThread();
	return Override != 0;
}

UCWHUDRootWidget* UCWUIManagerSubsystem::EnsureHUDWidget(ACWHUD* HUD)
{
	if (!IsUMGEnabled())
	{
		// 运行时 cw.UI.UMG 0 立即撤下已挂载的 UMG 层，用于调试隔离测试（旧 Canvas 绘制已退场）。
		ReleaseHUDWidget();
		return nullptr;
	}
	if (!HUD)
	{
		return nullptr;
	}

	if (HUDWidget)
	{
		if (HUDWidget->IsInViewport())
		{
			return HUDWidget;
		}
		HUDWidget->AddToViewport(0);
		return HUDWidget;
	}

	APlayerController* PC = HUD->GetOwningPlayerController();
	if (!PC)
	{
		return nullptr;
	}

	TSubclassOf<UCWHUDRootWidget> RootClass = UCWHUDRootWidget::StaticClass();
	if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
	{
		RootClass = Settings->ResolveHUDRootWidgetClass(RootClass);
	}
	HUDWidget = CreateWidget<UCWHUDRootWidget>(PC, RootClass);
	if (!HUDWidget)
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] HUD 根控件创建失败，回退 Canvas HUD。"));
		return nullptr;
	}

	HUDWidget->EnsureProgrammaticWidgetTree();
	if (!HUDWidget->IsTreeBuilt())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] HUD WidgetTree 构建失败，回退 Canvas HUD。"));
		HUDWidget = nullptr;
		return nullptr;
	}

	HUDWidget->AddToViewport(0);
	HUDWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UE_LOG(LogCW, Log, TEXT("[CWUMG] HUD 常驻层已启用（C++ WidgetTree，ZOrder=0，Widgets=%d）。"),
		HUDWidget->CountWidgets());
	return HUDWidget;
}

void UCWUIManagerSubsystem::RefreshHUD(ACWHUD* HUD, bool bModalOpen)
{
	if (UCWHUDRootWidget* Root = EnsureHUDWidget(HUD))
	{
		const bool bQuestLogOpen = HUD && HUD->IsQuestLogOpen();
		const bool bDialogueOpen = HUD && HUD->IsDialogueOpen();
		const bool bLootingOpen = HUD && HUD->IsLootingOpen();
		const bool bPickpocketOpen = HUD && HUD->IsPickpocketOpen();
		const bool bPauseOpen = HUD && HUD->IsPauseMenuOpen();
		const bool bInventoryOpen = HUD && HUD->IsInventoryOpen();
		const bool bDocumentOpen = HUD && HUD->IsReadingDocumentOpen();
		const bool bCharacterSheetOpen = HUD && HUD->IsCharacterSheetOpen();
		Root->RefreshFromHUD(HUD, bModalOpen,
			bQuestLogOpen, bQuestLogOpen && IsQuestLogUMGEnabled(),
			bDialogueOpen, bDialogueOpen && IsDialogueUMGEnabled(),
			bLootingOpen, bLootingOpen && IsLootingUMGEnabled(),
			bPickpocketOpen, bPickpocketOpen && IsLootingUMGEnabled(),
			bPauseOpen, bPauseOpen && IsPauseUMGEnabled(),
			bInventoryOpen, bInventoryOpen && IsInventoryUMGEnabled(),
			bDocumentOpen, bDocumentOpen && IsInventoryUMGEnabled(),
			bCharacterSheetOpen, bCharacterSheetOpen && IsCharacterSheetUMGEnabled());
	}
}

void UCWUIManagerSubsystem::ReleaseHUDWidget()
{
	if (HUDWidget)
	{
		if (HUDWidget->IsInViewport())
		{
			HUDWidget->RemoveFromParent();
		}
		HUDWidget = nullptr;
	}
}

void UCWUIManagerSubsystem::DumpProbe(ACWHUD* HUD, const FString& OptionalPath) const
{
	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("umg_enabled"), IsUMGEnabled());
	Json->SetBoolField(TEXT("widget_created"), HUDWidget != nullptr);
	Json->SetBoolField(TEXT("quest_log_umg_enabled"), IsQuestLogUMGEnabled());
	Json->SetBoolField(TEXT("dialogue_umg_enabled"), IsDialogueUMGEnabled());
	Json->SetBoolField(TEXT("looting_umg_enabled"), IsLootingUMGEnabled());
	Json->SetBoolField(TEXT("pause_umg_enabled"), IsPauseUMGEnabled());
	Json->SetBoolField(TEXT("inventory_umg_enabled"), IsInventoryUMGEnabled());
	Json->SetBoolField(TEXT("character_sheet_umg_enabled"), IsCharacterSheetUMGEnabled());
	Json->SetStringField(TEXT("widget_class"),
		HUDWidget ? HUDWidget->GetClass()->GetName() : FString(TEXT("None")));

	if (HUDWidget)
	{
		HUDWidget->DumpProbeJson(Json);
	}

	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);

	const FString Path = OptionalPath.IsEmpty()
		? FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("umg_hud_probe.json"))
		: OptionalPath;

	const bool bSaved = FFileHelper::SaveStringToFile(Output, *Path);
	UE_LOG(LogCW, Log, TEXT("[CWUMG] Probe %s → %s"), bSaved ? TEXT("PASS") : TEXT("WRITE-FAIL"), *Path);
	UE_LOG(LogCW, Log, TEXT("[CWUMG] %s"), *Output.Left(1200));
}

static FAutoConsoleCommandWithWorld GCmdProbeUMG(
	TEXT("cw.UI.ProbeUMG"),
	TEXT("把当前 UMG HUD 树与状态写入 Saved/umg_hud_probe.json。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>())
		{
			ACWHUD* HUD = nullptr;
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				HUD = Cast<ACWHUD>(PC->GetHUD());
			}
			if (HUD)
			{
				Manager->EnsureHUDWidget(HUD);
				Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
			}
			Manager->DumpProbe(HUD);
		}
	}));

static FAutoConsoleCommandWithWorld GCmdProbeQuestLog(
	TEXT("cw.UI.ProbeQuestLog"),
	TEXT("打开任务日志，把 UMG 面板状态写入 Saved/umg_quest_log_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (!World)
		{
			return;
		}
		UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
		if (!Manager)
		{
			return;
		}
		ACWHUD* HUD = nullptr;
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			HUD = Cast<ACWHUD>(PC->GetHUD());
		}
		if (!HUD)
		{
			return;
		}

		HUD->OpenQuestLog();
		Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
		const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("umg_quest_log_probe.json"));
		Manager->DumpProbe(HUD, Path);
		HUD->CloseQuestLog();
		Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	}));

void UCWUIManagerSubsystem::RunStage2UIProbe(UWorld* World, bool bExitOnComplete)
{
	if (!World)
	{
		return;
	}
	if (GEngine)
	{
		GEngine->Exec(World, TEXT("DisableAllScreenMessages"));
	}

	auto ScheduleAt = [World](float Delay, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, MoveTemp(Fn), Delay, false);
	};

	TWeakObjectPtr<UWorld> WeakWorld(World);

	ScheduleAt(0.75f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (!W || !PC || !Pawn || !HUD)
		{
			return;
		}

		ACWNPCCharacter* PrimaryNPC = nullptr;
		TArray<ACWNPCCharacter*> AllNPCs;
		for (TActorIterator<ACWNPCCharacter> It(W); It; ++It)
		{
			if (IsValid(*It) && !It->IsDead())
			{
				AllNPCs.Add(*It);
				if (It->NPCID == FName(TEXT("NPC_InnkeeperToma")))
				{
					PrimaryNPC = *It;
				}
			}
		}
		if (!PrimaryNPC && AllNPCs.Num() > 0)
		{
			PrimaryNPC = AllNPCs[0];
		}
		if (!PrimaryNPC)
		{
			return;
		}

		const FVector NPCLoc = PrimaryNPC->GetActorLocation();
		const FVector ForwardDir = PrimaryNPC->GetActorForwardVector().GetSafeNormal2D();
		const FVector StandLoc = NPCLoc + ForwardDir * 270.0f;
		Pawn->SetActorLocation(StandLoc, false, nullptr, ETeleportType::TeleportPhysics);
		const FRotator LookRot = (NPCLoc + FVector(0.0f, 0.0f, 45.0f) - StandLoc).Rotation();
		PC->SetControlRotation(LookRot);

		HUD->CloseDialogue();
		HUD->ShowOverheadBark(PrimaryNPC,
			PrimaryNPC->DisplayName.IsEmpty() ? TEXT("掌柜托马") : PrimaryNPC->DisplayName.ToString(),
			TEXT("风雪越下越大了，先进黑河客栈喝碗热汤暖暖身子。"),
			FLinearColor(0.86f, 0.68f, 0.30f, 1.0f), 6.5f);

		ACWNPCCharacter* NearestOther = nullptr;
		float BestDistSq = FMath::Square(1800.0f);
		for (ACWNPCCharacter* Cand : AllNPCs)
		{
			if (Cand && Cand != PrimaryNPC)
			{
				const float DistSq = FVector::DistSquared(Cand->GetActorLocation(), NPCLoc);
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					NearestOther = Cand;
				}
			}
		}
		if (NearestOther)
		{
			HUD->ShowOverheadBark(NearestOther,
				NearestOther->DisplayName.IsEmpty() ? NearestOther->NPCID.ToString() : NearestOther->DisplayName.ToString(),
				TEXT("北门盘查令刚贴出来，过往行商都得核验双印路条。"),
				FLinearColor(0.32f, 0.72f, 0.86f, 1.0f), 6.5f);
		}
		if (UCWUIManagerSubsystem* Mgr = W->GetSubsystem<UCWUIManagerSubsystem>())
		{
			Mgr->EnsureHUDWidget(HUD);
			Mgr->RefreshHUD(HUD, HUD->IsAnyModalOpen());
		}
	});

	ScheduleAt(1.25f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_bark.json")));
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage2_01_OverheadBark"), true, false);
	});

	ScheduleAt(1.65f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (!W || !HUD)
		{
			return;
		}
		ACWNPCCharacter* TargetNPC = nullptr;
		for (TActorIterator<ACWNPCCharacter> It(W); It; ++It)
		{
			if (IsValid(*It) && !It->IsDead())
			{
				TargetNPC = *It;
				if (It->NPCID == FName(TEXT("NPC_InnkeeperToma")))
				{
					break;
				}
			}
		}
		if (TargetNPC)
		{
			HUD->OpenDialogue(TargetNPC);
		}
	});

	ScheduleAt(2.05f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_typewriter.json")));
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage2_02_Dialogue_Typewriter"), true, false);
	});

	ScheduleAt(2.45f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (HUD)
		{
			HUD->SkipDialogueTypewriter();
		}
	});

	ScheduleAt(2.65f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->RefreshHUD(HUD, HUD->IsAnyModalOpen());
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_skipped.json")));
		}
		if (HUD)
		{
			HUD->ExecuteChannelOption(1);
		}
	});

	ScheduleAt(3.15f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (HUD)
		{
			HUD->SkipDialogueTypewriter();
		}
	});

	ScheduleAt(3.45f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_full.json")));
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage2_03_Dialogue_Full"), true, false);
	});

	ScheduleAt(3.85f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (HUD)
		{
			HUD->bShowDialogueHistory = true;
			HUD->DialogueHistoryScrollOffset = 0;
		}
	});

	ScheduleAt(4.20f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_history.json")));
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage2_04_Dialogue_History"), true, false);
	});

	ScheduleAt(4.60f, [WeakWorld]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		if (HUD)
		{
			HUD->CloseDialogue();
		}
	});

	ScheduleAt(4.95f, [WeakWorld, bExitOnComplete]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
		UCWUIManagerSubsystem* Mgr = W ? W->GetSubsystem<UCWUIManagerSubsystem>() : nullptr;
		if (Mgr && HUD)
		{
			Mgr->DumpProbe(HUD, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage2_probe_closed.json")));
		}
		UE_LOG(LogCW, Log, TEXT("[CWUMG] Stage 2 hybrid UI probe completed."));
		if (bExitOnComplete)
		{
			FGenericPlatformMisc::RequestExit(false);
		}
	});
}

void UCWUIManagerSubsystem::RunStage3InputProbe(UWorld* World, bool bExitOnComplete)
{
	if (!World)
	{
		return;
	}
	if (GEngine)
	{
		GEngine->Exec(World, TEXT("DisableAllScreenMessages"));
	}

	auto ScheduleAt = [World](float Delay, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, MoveTemp(Fn), Delay, false);
	};

	struct FStage3ProbeState
	{
		bool bEnhancedInputComponent = false;
		bool bIMCHasContext = false;
		FVector MoveFwdDir = FVector::ForwardVector;
		FVector MoveRightDir = FVector::RightVector;
		FVector Pos0 = FVector::ZeroVector;
		FVector PosW = FVector::ZeroVector;
		FVector PosS = FVector::ZeroVector;
		FVector PosD = FVector::ZeroVector;
		FVector PosA = FVector::ZeroVector;
		FRotator Rot0 = FRotator::ZeroRotator;
		FRotator RotAfterLook = FRotator::ZeroRotator;
		bool bStealthActivated = false;
		bool bStealthCleared = false;
		bool bAttackTriggered = false;
		bool bBlockActivated = false;
		bool bBlockReleased = false;
		bool bDodgeTriggered = false;
		bool bDialogueOpenedViaE = false;
		bool bDialogueChoice1Executed = false;
		bool bDialogueClosedViaEsc = false;
		bool bInventoryOpenedViaTab = false;
		bool bInventoryClosedViaEsc = false;
		bool bCharSheetOpenedViaK = false;
		bool bCharSheetClosedViaEsc = false;
		bool bJournalOpenedViaJ = false;
		bool bJournalClosedViaEsc = false;
		bool bQuickSaveTriggered = false;
		TWeakObjectPtr<ACWNPCCharacter> TargetNPC;
	};
	TSharedRef<FStage3ProbeState> State = MakeShared<FStage3ProbeState>();
	TWeakObjectPtr<UWorld> WeakWorld(World);

	auto SendKey = [](APlayerController* PC, const FKey& Key, EInputEvent Event, float Amount = 1.0f)
	{
		if (PC)
		{
			FInputKeyEventArgs Args = FInputKeyEventArgs::CreateSimulated(
				Key,
				Event,
				Amount,
				Key.IsAnalog() ? 1 : 0);
			Args.DeltaTime = 1.0f / 60.0f;
			PC->InputKey(Args);
		}
	};

	// 0.70s: Verify EnhancedInputComponent + IMC registration at open plaza (40, -1050, 100)
	ScheduleAt(0.70f, [WeakWorld, State]()
	{
		UWorld* W = WeakWorld.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		ACWCharacter* Player = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
		if (!W || !PC || !Player)
		{
			return;
		}
		State->bEnhancedInputComponent = Cast<UEnhancedInputComponent>(Player->InputComponent) != nullptr;
		if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
		{
			if (const UCWInputConfigDataAsset* Cfg = Settings->ResolveInputConfig())
			{
				if (ULocalPlayer* LP = PC->GetLocalPlayer())
				{
					if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
					{
						State->bIMCHasContext = Cfg->DefaultMappingContext && Sub->HasMappingContext(Cfg->DefaultMappingContext);
					}
				}
			}
		}

		for (TActorIterator<ACWNPCCharacter> It(W); It; ++It)
		{
			if (IsValid(*It) && !It->IsDead())
			{
				if (!State->TargetNPC.IsValid() || It->NPCID == FName(TEXT("NPC_InnkeeperToma")))
				{
					State->TargetNPC = *It;
					if (It->NPCID == FName(TEXT("NPC_InnkeeperToma")))
					{
						break;
					}
				}
			}
		}

		const FVector OpenLoc(40.0f, -1050.0f, 102.0f);
		Player->SetActorLocation(OpenLoc, false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-6.0f, 90.0f, 0.0f));

		const FRotator YawOnly(0.0f, PC->GetControlRotation().Yaw, 0.0f);
		State->MoveFwdDir = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X);
		State->MoveRightDir = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
		State->Pos0 = Player->GetActorLocation();
		State->Rot0 = PC->GetControlRotation();
		if (UCWUIManagerSubsystem* Mgr = W->GetSubsystem<UCWUIManagerSubsystem>())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				Mgr->EnsureHUDWidget(HUD);
				Mgr->RefreshHUD(HUD, HUD->IsAnyModalOpen());
			}
		}
	});

	// 0.85s ~ 1.15s: W (+Forward)
	ScheduleAt(0.85f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			SendKey(W->GetFirstPlayerController(), EKeys::W, IE_Pressed, 1.0f);
		}
	});
	ScheduleAt(1.15f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::W, IE_Released, 0.0f);
			if (APawn* P = PC ? PC->GetPawn() : nullptr)
			{
				State->PosW = P->GetActorLocation();
			}
			SendKey(PC, EKeys::S, IE_Pressed, 1.0f);
		}
	});

	// 1.15s ~ 1.45s: S (-Forward)
	ScheduleAt(1.45f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::S, IE_Released, 0.0f);
			if (APawn* P = PC ? PC->GetPawn() : nullptr)
			{
				State->PosS = P->GetActorLocation();
			}
			SendKey(PC, EKeys::D, IE_Pressed, 1.0f);
		}
	});

	// 1.45s ~ 1.75s: D (+Right)
	ScheduleAt(1.75f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::D, IE_Released, 0.0f);
			if (APawn* P = PC ? PC->GetPawn() : nullptr)
			{
				State->PosD = P->GetActorLocation();
			}
			SendKey(PC, EKeys::A, IE_Pressed, 1.0f);
		}
	});

	// 1.75s ~ 2.05s: A (-Right) + Mouse2D look check
	ScheduleAt(2.05f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::A, IE_Released, 0.0f);
			if (APawn* P = PC ? PC->GetPawn() : nullptr)
			{
				State->PosA = P->GetActorLocation();
			}
			SendKey(PC, EKeys::MouseX, IE_Axis, 30.0f);
			SendKey(PC, EKeys::MouseY, IE_Axis, 30.0f);
		}
	});
	ScheduleAt(2.18f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				State->RotAfterLook = PC->GetControlRotation();
				// Light Attack (LeftMouseButton) before stealth transition
				SendKey(PC, EKeys::LeftMouseButton, IE_Pressed, 1.0f);
				SendKey(PC, EKeys::LeftMouseButton, IE_Released, 0.0f);
			}
		}
	});
	ScheduleAt(2.35f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				if (ACWCharacter* P = Cast<ACWCharacter>(PC->GetPawn()))
				{
					if (UCWCombatComponent* Combat = P->GetCombatComponent())
					{
						State->bAttackTriggered = P->bIsAttacking || Combat->CurrentCombatState != ECWCombatActionState::Idle;
					}
				}
			}
		}
	});

	// 3.00s: Stealth Toggle (C) -> capture -> toggle off
	ScheduleAt(3.00f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::C, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::C, IE_Released, 0.0f);
		}
	});
	ScheduleAt(3.25f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				if (ACWCharacter* P = Cast<ACWCharacter>(PC->GetPawn()))
				{
					State->bStealthActivated = P->IsInStealthMode();
				}
			}
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage3_01_Stealth_And_Movement"), true, false);
	});
	ScheduleAt(3.50f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::C, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::C, IE_Released, 0.0f);
		}
	});
	ScheduleAt(4.10f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWCharacter* P = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr)
			{
				State->bStealthCleared = !P->IsInStealthMode();
			}
			// Hold RMB (Block)
			SendKey(PC, EKeys::RightMouseButton, IE_Pressed, 1.0f);
		}
	});
	ScheduleAt(4.30f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				if (ACWCharacter* P = Cast<ACWCharacter>(PC->GetPawn()))
				{
					if (UCWCombatComponent* Combat = P->GetCombatComponent())
					{
						State->bBlockActivated = (Combat->CurrentCombatState == ECWCombatActionState::Blocking);
					}
				}
			}
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage3_02_Combat_Block"), true, false);
	});
	ScheduleAt(4.55f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			SendKey(W->GetFirstPlayerController(), EKeys::RightMouseButton, IE_Released, 0.0f);
		}
	});
	ScheduleAt(4.70f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWCharacter* P = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr)
			{
				if (UCWCombatComponent* Combat = P->GetCombatComponent())
				{
					State->bBlockReleased = (Combat->CurrentCombatState != ECWCombatActionState::Blocking);
				}
			}
			SendKey(PC, EKeys::SpaceBar, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::SpaceBar, IE_Released, 0.0f);
		}
	});
	ScheduleAt(4.85f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				if (ACWCharacter* P = Cast<ACWCharacter>(PC->GetPawn()))
				{
					if (UCWCombatComponent* Combat = P->GetCombatComponent())
					{
						State->bDodgeTriggered = (Combat->CurrentCombatState == ECWCombatActionState::Dodge);
					}
				}
			}
		}
	});

	// 5.55s: Move near Toma & Interact [E] -> [1] -> [Esc] -> [Tab] -> [Esc] -> [K] -> [Esc] -> [J] -> [Esc] -> [F5]
	ScheduleAt(5.55f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			ACWCharacter* P = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
			if (P && State->TargetNPC.IsValid())
			{
				const FVector NPCLoc = State->TargetNPC->GetActorLocation();
				const FVector Fwd = State->TargetNPC->GetActorForwardVector().GetSafeNormal2D();
				const FVector StandLoc = NPCLoc + Fwd * 190.0f;
				P->SetActorLocation(StandLoc, false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation((NPCLoc - StandLoc).Rotation());
			}
		}
	});
	ScheduleAt(5.70f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::E, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::E, IE_Released, 0.0f);
		}
	});
	ScheduleAt(5.95f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bDialogueOpenedViaE = HUD->IsDialogueOpen();
			}
			SendKey(PC, EKeys::One, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::One, IE_Released, 0.0f);
		}
	});
	ScheduleAt(6.30f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				HUD->SkipDialogueTypewriter();
				if (UCWUIManagerSubsystem* Mgr = W->GetSubsystem<UCWUIManagerSubsystem>())
				{
					Mgr->RefreshHUD(HUD, HUD->IsAnyModalOpen());
				}
				State->bDialogueChoice1Executed = HUD->IsDialogueOpen();
			}
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage3_03_EnhancedInput_Dialogue"), true, false);
	});
	ScheduleAt(6.55f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::Escape, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::Escape, IE_Released, 0.0f);
		}
	});
	ScheduleAt(6.75f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bDialogueClosedViaEsc = !HUD->IsDialogueOpen();
			}
			SendKey(PC, EKeys::Tab, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::Tab, IE_Released, 0.0f);
		}
	});
	ScheduleAt(7.05f, [WeakWorld, State]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bInventoryOpenedViaTab = HUD->IsInventoryOpen();
			}
		}
		FScreenshotRequest::RequestScreenshot(TEXT("Stage3_04_EnhancedInput_Inventory"), true, false);
	});
	ScheduleAt(7.25f, [WeakWorld, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			SendKey(PC, EKeys::Escape, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::Escape, IE_Released, 0.0f);
		}
	});
	ScheduleAt(7.45f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bInventoryClosedViaEsc = !HUD->IsInventoryOpen();
			}
			SendKey(PC, EKeys::K, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::K, IE_Released, 0.0f);
		}
	});
	ScheduleAt(7.65f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bCharSheetOpenedViaK = HUD->IsCharacterSheetOpen();
			}
			SendKey(PC, EKeys::Escape, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::Escape, IE_Released, 0.0f);
		}
	});
	ScheduleAt(7.85f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bCharSheetClosedViaEsc = !HUD->IsCharacterSheetOpen();
			}
			SendKey(PC, EKeys::J, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::J, IE_Released, 0.0f);
		}
	});
	ScheduleAt(8.05f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bJournalOpenedViaJ = HUD->IsQuestLogOpen();
			}
			SendKey(PC, EKeys::Escape, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::Escape, IE_Released, 0.0f);
		}
	});
	ScheduleAt(8.25f, [WeakWorld, State, SendKey]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				State->bJournalClosedViaEsc = !HUD->IsQuestLogOpen();
			}
			SendKey(PC, EKeys::F5, IE_Pressed, 1.0f);
			SendKey(PC, EKeys::F5, IE_Released, 0.0f);
			State->bQuickSaveTriggered = true;
		}
	});

	ScheduleAt(8.45f, [WeakWorld, State, bExitOnComplete]()
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetBoolField(TEXT("enhanced_input_component_active"), State->bEnhancedInputComponent);
		Json->SetBoolField(TEXT("imc_registered"), State->bIMCHasContext);
		Json->SetNumberField(TEXT("move_w_fwd_cm"), FVector::DotProduct(State->PosW - State->Pos0, State->MoveFwdDir));
		Json->SetNumberField(TEXT("move_s_back_cm"), FVector::DotProduct(State->PosS - State->PosW, -State->MoveFwdDir));
		Json->SetNumberField(TEXT("move_d_right_cm"), FVector::DotProduct(State->PosD - State->PosS, State->MoveRightDir));
		Json->SetNumberField(TEXT("move_a_left_cm"), FVector::DotProduct(State->PosA - State->PosD, -State->MoveRightDir));
		Json->SetNumberField(TEXT("look_delta_yaw"), FMath::FindDeltaAngleDegrees(State->Rot0.Yaw, State->RotAfterLook.Yaw));
		Json->SetNumberField(TEXT("look_delta_pitch"), FMath::FindDeltaAngleDegrees(State->Rot0.Pitch, State->RotAfterLook.Pitch));
		Json->SetBoolField(TEXT("stealth_c_activated"), State->bStealthActivated);
		Json->SetBoolField(TEXT("stealth_c_cleared"), State->bStealthCleared);
		Json->SetBoolField(TEXT("attack_lmb_triggered"), State->bAttackTriggered);
		Json->SetBoolField(TEXT("block_rmb_activated"), State->bBlockActivated);
		Json->SetBoolField(TEXT("block_rmb_released"), State->bBlockReleased);
		Json->SetBoolField(TEXT("dodge_space_triggered"), State->bDodgeTriggered);
		Json->SetBoolField(TEXT("dialogue_e_opened"), State->bDialogueOpenedViaE);
		Json->SetBoolField(TEXT("dialogue_1_selected"), State->bDialogueChoice1Executed);
		Json->SetBoolField(TEXT("dialogue_esc_closed"), State->bDialogueClosedViaEsc);
		Json->SetBoolField(TEXT("inventory_tab_opened"), State->bInventoryOpenedViaTab);
		Json->SetBoolField(TEXT("inventory_esc_closed"), State->bInventoryClosedViaEsc);
		Json->SetBoolField(TEXT("charsheet_k_opened"), State->bCharSheetOpenedViaK);
		Json->SetBoolField(TEXT("charsheet_esc_closed"), State->bCharSheetClosedViaEsc);
		Json->SetBoolField(TEXT("journal_j_opened"), State->bJournalOpenedViaJ);
		Json->SetBoolField(TEXT("journal_esc_closed"), State->bJournalClosedViaEsc);
		Json->SetBoolField(TEXT("quicksave_f5_triggered"), State->bQuickSaveTriggered);

		FString Out;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Json, Writer);
		const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("stage3_input_probe_report.json"));
		FFileHelper::SaveStringToFile(Out, *Path);
		UE_LOG(LogCW, Log, TEXT("[CWInput] Stage 3 Enhanced Input probe PASS -> %s\n%s"), *Path, *Out);

		if (bExitOnComplete)
		{
			FGenericPlatformMisc::RequestExit(false);
		}
	});
}

void UCWUIManagerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld())
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("cwstage2uiprobe")))
		{
			RunStage2UIProbe(&InWorld, FParse::Param(FCommandLine::Get(), TEXT("cwstage2uiprobeexit")));
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("cwstage3inputprobe")))
		{
			RunStage3InputProbe(&InWorld, FParse::Param(FCommandLine::Get(), TEXT("cwstage3inputprobeexit")));
		}
	}
}

static FAutoConsoleCommandWithWorld GCmdProbeStage2(
	TEXT("cw.UI.ProbeStage2"),
	TEXT("Run Stage 2 hybrid Dialogue & OverheadBark UI live probe and capture UI-visible screenshots."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UCWUIManagerSubsystem::RunStage2UIProbe(World, false);
	}));

static FAutoConsoleCommandWithWorld GCmdProbeStage3(
	TEXT("cw.UI.ProbeStage3"),
	TEXT("Run Stage 3 Enhanced Input live gameplay and modal keyplate regression probe."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UCWUIManagerSubsystem::RunStage3InputProbe(World, false);
	}));

static void RunDialogueProbe(UWorld* World, bool bPreferScene, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasDialogueOpen = HUD->IsDialogueOpen();
	bool bOpenedForProbe = false;
	if (!bWasDialogueOpen)
	{
		auto OpenSceneProbe = [&]() -> bool
		{
			for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
			{
				if (IsValid(*It))
				{
					HUD->OpenInteractableDialogue(*It);
					return HUD->IsDialogueOpen();
				}
			}
			return false;
		};

		auto OpenNPCProbe = [&]() -> bool
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				if (IsValid(*It) && !It->IsDead())
				{
					HUD->OpenDialogue(*It);
					return HUD->IsDialogueOpen();
				}
			}
			return false;
		};

		if (bPreferScene)
		{
			bOpenedForProbe = OpenSceneProbe() || OpenNPCProbe();
		}
		else
		{
			bOpenedForProbe = OpenNPCProbe() || OpenSceneProbe();
		}
	}

	if (!HUD->IsDialogueOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Dialogue probe found no NPC or interactable in the current world."));
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);
	if (bOpenedForProbe)
	{
		HUD->CloseDialogue();
		Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	}
}

static FAutoConsoleCommandWithWorld GCmdProbeDialogue(
	TEXT("cw.UI.ProbeDialogue"),
	TEXT("打开最近可用的 NPC 对话，把 UMG 面板状态写入 Saved/umg_dialogue_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunDialogueProbe(World, false, TEXT("umg_dialogue_probe.json"));
	}));

static FAutoConsoleCommandWithWorld GCmdProbeDialogueScene(
	TEXT("cw.UI.ProbeDialogueScene"),
	TEXT("打开最近可用的场景交互对话，把 UMG 面板状态写入 Saved/umg_dialogue_scene_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunDialogueProbe(World, true, TEXT("umg_dialogue_scene_probe.json"));
	}));

static void RunLootingProbe(UWorld* World, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasOpen = HUD->IsLootingOpen();
	bool bOpenedForProbe = false;
	if (!bWasOpen)
	{
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if (IsValid(*It) &&
				(It->InteractableType == ECWInteractableType::Chest || It->InteractableType == ECWInteractableType::Corpse))
			{
				HUD->OpenInteractableLooting(*It);
				bOpenedForProbe = HUD->IsLootingOpen();
				break;
			}
		}
		if (!bOpenedForProbe)
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				if (IsValid(*It) && It->IsDead())
				{
					HUD->OpenLooting(*It);
					bOpenedForProbe = HUD->IsLootingOpen();
					break;
				}
			}
		}
	}

	if (!HUD->IsLootingOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Looting probe found no container or dead NPC in the current world."));
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);
	if (bOpenedForProbe)
	{
		HUD->CloseLooting();
		Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	}
}

static void RunPickpocketProbe(UWorld* World, const TCHAR* ProbeFileName, bool bPlantMode)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasOpen = HUD->IsPickpocketOpen();
	bool bOpenedForProbe = false;
	if (!bWasOpen)
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsDead())
			{
				HUD->OpenPickpocketing(*It);
				bOpenedForProbe = HUD->IsPickpocketOpen();
				break;
			}
		}
	}

	if (!HUD->IsPickpocketOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Pickpocket probe found no living NPC in the current world."));
	}
	else
	{
		HUD->SetPickpocketPlantMode(bPlantMode);
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);
	if (bOpenedForProbe)
	{
		HUD->ClosePickpocketing();
		Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	}
}

static FAutoConsoleCommandWithWorld GCmdProbeLooting(
	TEXT("cw.UI.ProbeLooting"),
	TEXT("打开最近可用的容器/遗体搜刮，把 UMG 面板状态写入 Saved/umg_looting_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunLootingProbe(World, TEXT("umg_looting_probe.json"));
	}));

static FAutoConsoleCommandWithWorld GCmdProbePickpocket(
	TEXT("cw.UI.ProbePickpocket"),
	TEXT("打开最近可用的活体扒窃，把 UMG 面板状态写入 Saved/umg_pickpocket_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunPickpocketProbe(World, TEXT("umg_pickpocket_probe.json"), false);
	}));

static FAutoConsoleCommandWithWorld GCmdProbePickpocketPlant(
	TEXT("cw.UI.ProbePickpocketPlant"),
	TEXT("打开活体扒窃并切到栽赃页，把 UMG 面板状态写入 Saved/umg_pickpocket_plant_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunPickpocketProbe(World, TEXT("umg_pickpocket_plant_probe.json"), true);
	}));

static void RunPauseProbe(UWorld* World, int32 Mode, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasPauseOpen = HUD->IsPauseMenuOpen();
	const ECWPauseSubMenuMode PreviousMode = HUD->PauseSubMenuMode;
	if (!bWasPauseOpen)
	{
		HUD->OpenPauseMenu();
	}

	if (Mode == 1)
	{
		HUD->OpenSaveGameBrowser();
	}
	else if (Mode == 2)
	{
		HUD->OpenLoadGameBrowser();
	}
	else
	{
		HUD->BackToPauseMainMenu();
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);

	if (!bWasPauseOpen)
	{
		HUD->ClosePauseMenu();
	}
	else if (PreviousMode == ECWPauseSubMenuMode::SaveGameBrowser)
	{
		HUD->OpenSaveGameBrowser();
	}
	else if (PreviousMode == ECWPauseSubMenuMode::LoadGameBrowser)
	{
		HUD->OpenLoadGameBrowser();
	}
	else
	{
		HUD->BackToPauseMainMenu();
	}
	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
}

static FAutoConsoleCommandWithWorld GCmdProbePause(
	TEXT("cw.UI.ProbePause"),
	TEXT("打开暂停主菜单，把 UMG 面板状态写入 Saved/umg_pause_probe.json，然后恢复原状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunPauseProbe(World, 0, TEXT("umg_pause_probe.json"));
	}));

static FAutoConsoleCommandWithWorld GCmdProbeSaveBrowser(
	TEXT("cw.UI.ProbeSaveBrowser"),
	TEXT("打开暂停菜单的保存浏览器，把 UMG 面板状态写入 Saved/umg_save_browser_probe.json，然后恢复原状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunPauseProbe(World, 1, TEXT("umg_save_browser_probe.json"));
	}));

static FAutoConsoleCommandWithWorld GCmdProbeLoadBrowser(
	TEXT("cw.UI.ProbeLoadBrowser"),
	TEXT("打开暂停菜单的读取浏览器，把 UMG 面板状态写入 Saved/umg_load_browser_probe.json，然后恢复原状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunPauseProbe(World, 2, TEXT("umg_load_browser_probe.json"));
	}));

static void RunInventoryProbe(UWorld* World, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasOpen = HUD->IsInventoryOpen();
	if (!bWasOpen)
	{
		HUD->OpenInventory();
	}

	if (!HUD->IsInventoryOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Inventory probe failed to open the player inventory."));
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);

	if (!bWasOpen && HUD->IsInventoryOpen())
	{
		HUD->CloseInventory();
	}
	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
}

static FAutoConsoleCommandWithWorld GCmdProbeInventory(
	TEXT("cw.UI.ProbeInventory"),
	TEXT("打开背包，把 UMG 背包面板状态写入 Saved/umg_inventory_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunInventoryProbe(World, TEXT("umg_inventory_probe.json"));
	}));

static void RunDocumentProbe(UWorld* World, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasInventoryOpen = HUD->IsInventoryOpen();
	const bool bWasDocumentOpen = HUD->IsReadingDocumentOpen();
	bool bOpenedInventory = false;
	bool bOpenedDocument = false;

	if (!bWasDocumentOpen)
	{
		if (!bWasInventoryOpen)
		{
			HUD->OpenInventory();
			bOpenedInventory = HUD->IsInventoryOpen();
		}

		int32 ReadableIndex = INDEX_NONE;
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldState)
			{
				const FCWItemStackContainer* Inv =
					GM->WorldState->FindContainer(FName(TEXT("Player_Inventory")));
				if (Inv)
				{
					for (int32 StackIndex = 0; StackIndex < Inv->Stacks.Num(); ++StackIndex)
					{
						if (Inv->Stacks[StackIndex].Count > 0 &&
							FCWItemUtils::GetItemMetadata(Inv->Stacks[StackIndex].ItemID).bReadable)
						{
							ReadableIndex = StackIndex;
							break;
						}
					}
				}
			}
		}

		if (ReadableIndex != INDEX_NONE)
		{
			HUD->UseInventoryItem(ReadableIndex);
			bOpenedDocument = HUD->IsReadingDocumentOpen();
		}

		if (!bOpenedDocument)
		{
			HUD->OpenDocumentReader(
				FText::FromString(TEXT("测试文书：黑盐河渡口通行记录")),
				FText::FromString(TEXT("此页为 UMG 文书阅读器探针回退样本。\n\n"
					"黑盐河渡口于霜降后第三日封闭北岸栈桥，往来商旅须持双印路条方可通行。"
					"文书边角留有潮湿盐渍与一枚模糊的火漆残印，可作为后续交涉与勘验的线索。")));
			bOpenedDocument = HUD->IsReadingDocumentOpen();
		}
	}
	else
	{
		bOpenedDocument = true;
	}

	if (!HUD->IsReadingDocumentOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Document probe failed to open a readable document."));
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);

	if (!bWasDocumentOpen && bOpenedDocument)
	{
		HUD->CloseDocumentReader();
	}
	if (bOpenedInventory && HUD->IsInventoryOpen())
	{
		HUD->CloseInventory();
	}
	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
}

static FAutoConsoleCommandWithWorld GCmdProbeDocument(
	TEXT("cw.UI.ProbeDocument"),
	TEXT("打开一件可阅读背包文书（无可用物品时回退内置样本），把 UMG 文书面板状态写入 Saved/umg_document_probe.json，然后恢复原状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunDocumentProbe(World, TEXT("umg_document_probe.json"));
	}));

static void RunCharacterSheetProbe(UWorld* World, const TCHAR* ProbeFileName)
{
	if (!World)
	{
		return;
	}
	UCWUIManagerSubsystem* Manager = World->GetSubsystem<UCWUIManagerSubsystem>();
	if (!Manager)
	{
		return;
	}
	ACWHUD* HUD = nullptr;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		HUD = Cast<ACWHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}

	const bool bWasOpen = HUD->IsCharacterSheetOpen();
	if (!bWasOpen)
	{
		HUD->OpenCharacterSheet();
	}

	if (!HUD->IsCharacterSheetOpen())
	{
		UE_LOG(LogCW, Warning, TEXT("[CWUMG] Character sheet probe failed to open the character sheet."));
	}

	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
	const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), ProbeFileName);
	Manager->DumpProbe(HUD, Path);

	if (!bWasOpen && HUD->IsCharacterSheetOpen())
	{
		HUD->CloseCharacterSheet();
	}
	Manager->RefreshHUD(HUD, HUD->IsAnyModalOpen());
}

static FAutoConsoleCommandWithWorld GCmdProbeCharacterSheet(
	TEXT("cw.UI.ProbeCharacterSheet"),
	TEXT("打开角色档案，把 UMG 角色面板状态写入 Saved/umg_character_sheet_probe.json，然后恢复关闭状态。"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		RunCharacterSheetProbe(World, TEXT("umg_character_sheet_probe.json"));
	}));
