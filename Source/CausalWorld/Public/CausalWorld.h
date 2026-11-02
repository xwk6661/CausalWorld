// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

// Backward compatibility alias
#ifndef AIWORLD_API
#define AIWORLD_API CAUSALWORLD_API
#endif

class FCausalWorldModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
