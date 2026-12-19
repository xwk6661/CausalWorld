// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CWUserWidget.generated.h"

/**
 * @class UCWUserWidget
 * @brief TheCovertWeb 现代 UMG 控件通用基类
 *
 * 仅提供模态开闭生命周期切片（OnModalOpened / OnModalClosed）；
 * 不暴露任何 Gameplay 后端对象获取接口，数据由 Controller 构建 ViewModel 注入。
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class THECOVERTWEB_API UCWUserWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCWUserWidget(const FObjectInitializer& ObjectInitializer);

	/** @brief 模态窗口激活时触发 */
	virtual void OnModalOpened();

	/** @brief 模态窗口关闭时触发 */
	virtual void OnModalClosed();

	/** @brief 蓝图可覆写的模态打开事件 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|UI", meta = (DisplayName = "On Modal Opened"))
	void BP_OnModalOpened();

	/** @brief 蓝图可覆写的模态关闭事件 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|UI", meta = (DisplayName = "On Modal Closed"))
	void BP_OnModalClosed();
};
