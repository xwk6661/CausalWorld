// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWUIManagerSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWGameplayTypes.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Core/CWProjectSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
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

void UCWUIManagerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("cwstage2uiprobe")))
	{
		RunStage2UIProbe(&InWorld, FParse::Param(FCommandLine::Get(), TEXT("cwstage2uiprobeexit")));
	}
}

static FAutoConsoleCommandWithWorld GCmdProbeStage2(
	TEXT("cw.UI.ProbeStage2"),
	TEXT("Run Stage 2 hybrid Dialogue & OverheadBark UI live probe and capture UI-visible screenshots."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UCWUIManagerSubsystem::RunStage2UIProbe(World, false);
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
