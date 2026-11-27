// Copyright CausalWorld Project. All Rights Reserved.

#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "Simulation/CWWorldSimulation.h"
#include "Core/CWGameModeBase.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Core/CWLog.h"
#include "DrawDebugHelpers.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"

#if WITH_EDITOR
#include "Animation/BlendSpace.h"
#include "Animation/AnimBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "FileHelpers.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#endif


// 战斗戒备姿态维护、待机动画同步与编辑器 BlendSpace 校准

#include "Combat/CWCombatAnimationLibrary.h"

void UCWCombatAnimationLibrary::RefreshCombatStance(UCWCombatComponent* Combat, float Duration)
{
	if (!Combat) { return; }
	Combat->bIsInCombatStance = true;
	Combat->CombatStanceTimer = FMath::Max(Combat->CombatStanceTimer, Duration);
}

void UCWCombatAnimationLibrary::ExitCombatStance(UCWCombatComponent* Combat)
{
	if (!Combat) { return; }
	Combat->bIsInCombatStance = false;
	Combat->CombatStanceTimer = 0.0f;
}

void UCWCombatAnimationLibrary::UpdateWeaponIdleAnimation(UCWCombatComponent* Combat, float DeltaTime)
{
	if (!Combat) { return; }
	ACharacter* OwnerChar = Cast<ACharacter>(Combat->GetOwner());
	if (!OwnerChar || !OwnerChar->GetMesh())
	{
		return;
	}

	UAnimInstance* AnimInst = OwnerChar->GetMesh()->GetAnimInstance();
	if (!AnimInst)
	{
		return;
	}

	// 1. 潜行半蹲状态下由 ABP_Crouch 呈现潜行蹲伏姿态，严禁站立待战蒙太奇抢占
	if (ACWCharacter* CWChar = Cast<ACWCharacter>(OwnerChar))
	{
		if (CWChar->IsInStealthMode())
		{
			if (Combat->ActiveIdleMontage)
			{
				if (AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, Combat->ActiveIdleMontage);
				}
				Combat->ActiveIdleMontage = nullptr;
			}
			return;
		}
	}

	// 2. 判定是否处于战斗激活状态
	ACWNPCCharacter* NPCChar = Cast<ACWNPCCharacter>(OwnerChar);
	const bool bNPCCombat = NPCChar ? NPCChar->IsCombatActive() : false;
	const bool bInActiveCombat = Combat->bIsInCombatStance || bNPCCombat;

	UAnimSequenceBase* TargetIdleSeq = nullptr;

	if (bInActiveCombat)
	{
		// 处于战斗中：优先播放当前武器的战斗待战姿态（如持剑架势、双手巨剑蓄势、或徒手格斗架势 MM_Fighting_Idle）
		TargetIdleSeq = (Combat->CurrentWeapon && Combat->CurrentWeapon->IdleAnimSequence) ? Combat->CurrentWeapon->IdleAnimSequence.Get() : nullptr;
	}
	else if (NPCChar)
	{
		// 非战斗状态下的 NPC：根据阵营/身份选择自然沉浸的生活待机 (守卫哨兵站姿 MM_Standing_Idle_3，平民返回 nullptr)
		TargetIdleSeq = NPCChar->GetPeacefulIdleAnimation();
	}
	else
	{
		// 非战斗状态下的玩家：自然站立待机由 ABP_Unarmed (BS_Idle_Walk_Run 中的 MM_Idle) 原生接管
		// 不需要通过 DefaultSlot 动态蒙太奇强行覆盖，置空即可平滑回到纯粹的自然呼吸 MM_Idle
		TargetIdleSeq = nullptr;
	}

	const bool bIsStationary = OwnerChar->GetVelocity().SizeSquared2D() < 100.0f; // 速度 < 10 cm/s
	const bool bCanPlayIdle = (Combat->CurrentCombatState == ECWCombatActionState::Idle) && bIsStationary && (TargetIdleSeq != nullptr);

	if (bCanPlayIdle)
	{
		// 出招或受创中禁止待战姿态打断
		const bool bIsAttackOrOtherPlaying = (Combat->ActiveAttackMontage.IsValid() && AnimInst->Montage_IsPlaying(Combat->ActiveAttackMontage.Get())) ||
			(Combat->CurrentCombatState != ECWCombatActionState::Idle);

		if (!bIsAttackOrOtherPlaying)
		{
			// 如果当前未在播放待机蒙太奇，或者目标待机序列已发生变化（如从哨兵站姿切入战斗姿态），则平滑切换
			const bool bNeedsNewMontage = !Combat->ActiveIdleMontage || 
				!AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage) ||
				(Combat->CurrentPlayingIdleSeq != TargetIdleSeq);

			if (bNeedsNewMontage)
			{
				if (Combat->ActiveIdleMontage && AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, Combat->ActiveIdleMontage);
				}

				Combat->ActiveIdleMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					TargetIdleSeq,
					FName(TEXT("DefaultSlot")),
					0.35f, 0.25f, 1.0f,
					1
				);
				Combat->CurrentPlayingIdleSeq = TargetIdleSeq;

				if (Combat->ActiveIdleMontage && Combat->ActiveIdleMontage->CompositeSections.Num() > 0)
				{
					// 循环自连，实现无缝待战/站岗呼吸循环
					Combat->ActiveIdleMontage->CompositeSections[0].NextSectionName = Combat->ActiveIdleMontage->CompositeSections[0].SectionName;
				}
			}
		}
	}
	else
	{
		// 跑动、受创、出招或脱离战斗时平滑停止待战姿态蒙太奇，归还基础移动控制权与自然 MM_Idle
		if (Combat->ActiveIdleMontage)
		{
			if (AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
			{
				AnimInst->Montage_Stop(0.30f, Combat->ActiveIdleMontage);
			}
			Combat->ActiveIdleMontage = nullptr;
			Combat->CurrentPlayingIdleSeq = nullptr;
		}
	}
}

#if WITH_EDITOR
static bool BypassControlRigInAnimBP(const TCHAR* Path, TArray<UPackage*>& OutPackagesToSave)
{
	UAnimBlueprint* AnimBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, Path));
	if (!AnimBP)
	{
		UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load AnimBlueprint: %s"), Path);
		return false;
	}

	bool bModified = false;
	TArray<UEdGraph*> Graphs;
	AnimBP->GetAllGraphs(Graphs);

	for (UEdGraph* Graph : Graphs)
	{
		TArray<UEdGraphNode*> NodesToRemove;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node) continue;
			
			// Detect ControlRig node
			if (Node->GetClass()->GetName().Contains(TEXT("ControlRig")))
			{
				UE_LOG(LogCW, Warning, TEXT("[Animation] Found ControlRig Node '%s' in Graph '%s' of %s"),
					*Node->GetName(), *Graph->GetName(), Path);

				UEdGraphPin* PoseInputPin = nullptr;
				UEdGraphPin* PoseOutputPin = nullptr;

				for (UEdGraphPin* Pin : Node->Pins)
				{
					if (!Pin) continue;
					if (Pin->Direction == EGPD_Input && (Pin->PinName == FName(TEXT("SourcePose")) || Pin->PinName == FName(TEXT("ComponentPose")) || Pin->PinName == FName(TEXT("Pose"))))
					{
						PoseInputPin = Pin;
					}
					else if (Pin->Direction == EGPD_Output && (Pin->PinName == FName(TEXT("Pose")) || Pin->PinName == FName(TEXT("ComponentPose"))))
					{
						PoseOutputPin = Pin;
					}
				}

				if (!PoseInputPin || !PoseOutputPin)
				{
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (!Pin) continue;
						if (Pin->Direction == EGPD_Input && !PoseInputPin && Pin->PinType.PinCategory == TEXT("struct"))
						{
							PoseInputPin = Pin;
						}
						else if (Pin->Direction == EGPD_Output && !PoseOutputPin && Pin->PinType.PinCategory == TEXT("struct"))
						{
							PoseOutputPin = Pin;
						}
					}
				}

				if (PoseInputPin && PoseOutputPin)
				{
					UE_LOG(LogCW, Warning, TEXT("[Animation] PoseInputPin: %s (Linked: %d), PoseOutputPin: %s (Linked: %d)"),
						*PoseInputPin->PinName.ToString(), PoseInputPin->LinkedTo.Num(),
						*PoseOutputPin->PinName.ToString(), PoseOutputPin->LinkedTo.Num());

					if (PoseInputPin->LinkedTo.Num() > 0 && PoseOutputPin->LinkedTo.Num() > 0)
					{
						UEdGraphPin* UpstreamPin = PoseInputPin->LinkedTo[0];
						TArray<UEdGraphPin*> DownstreamPins = PoseOutputPin->LinkedTo;

						UE_LOG(LogCW, Warning, TEXT("[Animation] Bypassing ControlRig: Linking Upstream [%s:%s] directly to Downstream [%s:%s]"),
							*UpstreamPin->GetOwningNode()->GetName(), *UpstreamPin->PinName.ToString(),
							*DownstreamPins[0]->GetOwningNode()->GetName(), *DownstreamPins[0]->PinName.ToString());

						Node->BreakAllNodeLinks();

						for (UEdGraphPin* DownstreamPin : DownstreamPins)
						{
							UpstreamPin->MakeLinkTo(DownstreamPin);
						}

						NodesToRemove.Add(Node);
						bModified = true;
					}
				}
			}
		}

		for (UEdGraphNode* NodeToRemove : NodesToRemove)
		{
			Graph->RemoveNode(NodeToRemove);
		}
	}

	if (bModified)
	{
		FBlueprintEditorUtils::MarkBlueprintAsModified(AnimBP);
		FKismetEditorUtilities::CompileBlueprint(AnimBP);
		AnimBP->MarkPackageDirty();
		OutPackagesToSave.Add(AnimBP->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] Successfully bypassed ControlRig and recompiled %s"), Path);
	}

	return bModified;
}

bool UCWCombatAnimationLibrary::FixupLocomotionBlendSpaces()
{
	UE_LOG(LogCW, Warning, TEXT("=================================================="));
	UE_LOG(LogCW, Warning, TEXT("[Animation] Starting FixupLocomotionBlendSpaces..."));
	UE_LOG(LogCW, Warning, TEXT("=================================================="));

	TArray<UPackage*> PackagesToSave;

	auto LoadAnim = [](const TCHAR* Path) -> UAnimSequence*
	{
		UAnimSequence* Anim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, Path));
		if (!Anim)
		{
			UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load AnimSequence: %s"), Path);
		}
		return Anim;
	};

	auto LoadBS = [](const TCHAR* Path) -> UBlendSpace*
	{
		UBlendSpace* BS = Cast<UBlendSpace>(StaticLoadObject(UBlendSpace::StaticClass(), nullptr, Path));
		if (!BS)
		{
			UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load BlendSpace: %s"), Path);
		}
		return BS;
	};

	// 1. Sword Locomotion
	UAnimSequence* SwordIdle = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Idle_4.MM_Sword_And_Shield_Idle_4"));
	UAnimSequence* SwordWalk = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Walk.MM_Sword_And_Shield_Walk"));
	UAnimSequence* SwordRun  = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Run.MM_Sword_And_Shield_Run"));
	UBlendSpace* BSSword     = LoadBS(TEXT("/Game/Combat/Animations/Sword/BS_Sword_Locomotion.BS_Sword_Locomotion"));

	if (BSSword && SwordIdle && SwordWalk && SwordRun)
	{
		const int32 NumSamples = BSSword->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSSword->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSSword->ReplaceSampleAnimation(i, SwordIdle);
			}
			else if (Speed < 450.0f)
			{
				BSSword->ReplaceSampleAnimation(i, SwordWalk);
			}
			else
			{
				BSSword->ReplaceSampleAnimation(i, SwordRun);
			}
		}
		BSSword->ValidateSampleData();
		BSSword->ResampleData();
		BSSword->MarkPackageDirty();
		PackagesToSave.Add(BSSword->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_Sword_Locomotion updated with %d samples."), NumSamples);
	}

	// 2. GreatSword Locomotion
	UAnimSequence* GSIdle = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Idle.MM_Great_Sword_Idle"));
	UAnimSequence* GSWalk = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Walk.MM_Great_Sword_Walk"));
	UAnimSequence* GSRun  = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Run.MM_Great_Sword_Run"));
	UBlendSpace* BSGS     = LoadBS(TEXT("/Game/Combat/Animations/GreatSword/BS_GreatSword_Locomotion.BS_GreatSword_Locomotion"));

	if (BSGS && GSIdle && GSWalk && GSRun)
	{
		const int32 NumSamples = BSGS->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSGS->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSGS->ReplaceSampleAnimation(i, GSIdle);
			}
			else if (Speed < 450.0f)
			{
				BSGS->ReplaceSampleAnimation(i, GSWalk);
			}
			else
			{
				BSGS->ReplaceSampleAnimation(i, GSRun);
			}
		}
		BSGS->ValidateSampleData();
		BSGS->ResampleData();
		BSGS->MarkPackageDirty();
		PackagesToSave.Add(BSGS->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_GreatSword_Locomotion updated with %d samples."), NumSamples);
	}

	// 3. Crouch Locomotion (100% 纯正空手自然蹲伏待机与 Sneaking Forward 潜行步态，坚决根除持枪姿态与骨盆位移闪现)
	UAnimSequence* CrouchIdle     = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle"));
	UAnimSequence* CrouchSneak    = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Sneaking_Forward.MM_Sneaking_Forward"));
	if (!CrouchSneak)
	{
		CrouchSneak = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking.MM_Crouch_Walking"));
	}
	UAnimSequence* CrouchWalkFwd  = CrouchSneak;
	UAnimSequence* CrouchWalkBwd  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking_Backwards.MM_Crouch_Walking_Backwards"));
	UAnimSequence* CrouchStrafeL  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Left.MM_Crouch_Walk_Strafe_Left"));
	UAnimSequence* CrouchStrafeR  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Right.MM_Crouch_Walk_Strafe_Right"));
	UBlendSpace* BSCrouch         = LoadBS(TEXT("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion.BS_Crouch_Locomotion"));

	auto EnsureInPlaceAnim = [&PackagesToSave](UAnimSequence* Anim)
	{
		if (Anim)
		{
			Anim->bForceRootLock = true;
			Anim->bEnableRootMotion = false;
			Anim->RootMotionRootLock = ERootMotionRootLock::RefPose;
			Anim->MarkPackageDirty();
			PackagesToSave.Add(Anim->GetPackage());
		}
	};
	EnsureInPlaceAnim(CrouchIdle);
	EnsureInPlaceAnim(CrouchSneak);
	EnsureInPlaceAnim(CrouchWalkFwd);
	EnsureInPlaceAnim(CrouchWalkBwd);
	EnsureInPlaceAnim(CrouchStrafeL);
	EnsureInPlaceAnim(CrouchStrafeR);

	if (BSCrouch && CrouchIdle && CrouchSneak && CrouchWalkFwd && CrouchWalkBwd && CrouchStrafeL && CrouchStrafeR)
	{
		const int32 NumSamples = BSCrouch->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			float Speed = BSCrouch->GetBlendSample(i).SampleValue.Y;
			const float Direction = BSCrouch->GetBlendSample(i).SampleValue.X;

			if (FMath::IsNearlyEqual(Speed, 150.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 218.0f, 5.0f))
			{
				Speed = 218.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}
			else if (FMath::IsNearlyEqual(Speed, 300.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 320.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 600.0f, 5.0f))
			{
				Speed = 320.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}

			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSCrouch->ReplaceSampleAnimation(i, CrouchIdle);
			}
			else
			{
				if (FMath::Abs(Direction) <= 22.5f)
				{
					BSCrouch->ReplaceSampleAnimation(i, (Speed < 450.0f) ? CrouchSneak : CrouchWalkFwd);
				}
				else if (FMath::Abs(Direction) >= 135.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchWalkBwd);
				}
				else if (Direction < 0.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeL);
				}
				else
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeR);
				}
			}
		}
		BSCrouch->ValidateSampleData();
		BSCrouch->ResampleData();
		BSCrouch->MarkPackageDirty();
		PackagesToSave.Add(BSCrouch->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_Crouch_Locomotion updated with %d samples."), NumSamples);
	}

	// 4. Bypass FootIK Control Rig on retargeted Mixamo AnimBPs (removes 45-degree lean, foot-pinning, and rubber-band stretching)
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Sword/ABP_Sword.ABP_Sword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/GreatSword/ABP_GreatSword.ABP_GreatSword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch"), PackagesToSave);

	// 5. Replace any remaining standing MM_Idle in ABP_Crouch with MM_Crouch_Idle
	{
		const TCHAR* CrouchAnimBPPath = TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch");
		UAnimBlueprint* CrouchBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, CrouchAnimBPPath));
		UAnimSequence* TargetCrouchIdle = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle")));
		if (CrouchBP && TargetCrouchIdle)
		{
			bool bCrouchBPModified = false;
			TArray<UEdGraph*> AllGraphs;
			CrouchBP->GetAllGraphs(AllGraphs);
			for (UEdGraph* Graph : AllGraphs)
			{
				for (UEdGraphNode* Node : Graph->Nodes)
				{
					if (UAnimGraphNode_SequencePlayer* SeqPlayerNode = Cast<UAnimGraphNode_SequencePlayer>(Node))
					{
						if (SeqPlayerNode->Node.GetSequence() && SeqPlayerNode->Node.GetSequence()->GetName().Contains(TEXT("MM_Idle")))
						{
							UE_LOG(LogCW, Warning, TEXT("[Animation] Replacing standing Idle in ABP_Crouch node '%s' with MM_Crouch_Idle"), *SeqPlayerNode->GetName());
							SeqPlayerNode->Node.SetSequence(TargetCrouchIdle);
							bCrouchBPModified = true;
						}
					}
				}
			}
			if (bCrouchBPModified)
			{
				FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(CrouchBP);
				FKismetEditorUtilities::CompileBlueprint(CrouchBP);
				PackagesToSave.Add(CrouchBP->GetPackage());
			}
		}
	}

	bool bSaved = false;
	FSavePackageArgs SaveArgs;
	for (UPackage* Pkg : PackagesToSave)
	{
		if (Pkg)
		{
			FString PkgFilename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
			UObject* MainAsset = Pkg->FindAssetInPackage();
			if (UPackage::SavePackage(Pkg, MainAsset, *PkgFilename, SaveArgs))
			{
				bSaved = true;
				UE_LOG(LogCW, Display, TEXT("[Animation] UPackage::SavePackage saved: %s"), *PkgFilename);
			}
		}
	}
	UE_LOG(LogCW, Warning, TEXT("[Animation] Direct Package Save result: %s (Processed %d packages)"),
		bSaved ? TEXT("SUCCESS") : TEXT("PARTIAL/NONE"), PackagesToSave.Num());

	return bSaved;
}
#endif
