// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UCWBenchmarkRunner;
struct FCWBenchmarkSuiteReport;

class CAUSALWORLD_API UCWBenchmarkBlackRiverSuite
{
public:
	static bool RunBlackRiverSuite(UCWBenchmarkRunner* Runner, FCWBenchmarkSuiteReport& OutReport);
};
