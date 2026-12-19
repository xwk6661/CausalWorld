// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWCharacterSheetViewModel.h"

class UCWSpecialStatsComponent;

namespace CWCharacterSheetModelBuilder
{
	void Fill(
		const UCWSpecialStatsComponent* Stats,
		int32 BountyAmount,
		int32 CoinsAmount,
		bool bKnowsPoison,
		bool bExonerated,
		FCWCharacterSheetViewModel& OutModel);

	inline void Fill(
		const UCWSpecialStatsComponent* Stats,
		int32 BountyAmount,
		FCWCharacterSheetViewModel& OutModel)
	{
		Fill(Stats, BountyAmount, 0, false, false, OutModel);
	}
}
