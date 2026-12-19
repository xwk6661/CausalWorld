// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWUserWidget.h"

UCWUserWidget::UCWUserWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWUserWidget::OnModalOpened()
{
	BP_OnModalOpened();
}

void UCWUserWidget::OnModalClosed()
{
	BP_OnModalClosed();
}
