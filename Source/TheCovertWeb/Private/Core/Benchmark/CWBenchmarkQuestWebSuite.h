// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "CWBenchmarkQuestWebSuite.generated.h"

class UCWBenchmarkRunner;

/**
 * @class UCWBenchmarkQuestWebSuite
 * @brief WP-05 Pipeline A (UCWQuestArbiterService)、4D Gate、值级认知锚定与黑河商路极限破局测试套件
 */
UCLASS()
class THECOVERTWEB_API UCWBenchmarkQuestWebSuite : public UObject
{
	GENERATED_BODY()

public:
	static bool RunQuestWebSuite(UCWBenchmarkRunner* Runner);
};
