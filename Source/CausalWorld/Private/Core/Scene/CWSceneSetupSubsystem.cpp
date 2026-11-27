// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Scene/CWSceneSetupSubsystem.h"
#include "Core/Scene/CWTownSceneBuilder.h"
#include "Core/Scene/CWArenaSceneBuilder.h"
#include "Core/Scene/CWMirehavenSceneBuilder.h"

void UCWSceneSetupSubsystem::SetupTownSandbox(ACWGameModeBase* GM) { UCWTownSceneBuilder::BuildTownScene(GM); }
void UCWSceneSetupSubsystem::SetupCombatArena(ACWGameModeBase* GM) { UCWArenaSceneBuilder::BuildArenaScene(GM); }
void UCWSceneSetupSubsystem::SetupMirehavenAbbey(ACWGameModeBase* GM) { UCWMirehavenSceneBuilder::BuildMirehavenScene(GM); }
