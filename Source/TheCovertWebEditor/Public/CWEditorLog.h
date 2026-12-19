// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * 编辑器期工具日志分类（与 Runtime 的 LogCW 分离）：
 *   - 便于在编辑器中单独过滤/静音资产修复与图谱校验输出；
 *   - 避免跨 DLL 直接引用未导出的 Runtime 日志符号（LNK2001）。
 */
DECLARE_LOG_CATEGORY_EXTERN(LogCWEditor, Log, All);
