// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Character/CWCharacterAnimSetDataAsset.h"

// 纯数据资产：无运行时逻辑，全部字段由编辑器面板或迁移脚本填充。
// 解析（软引用 → 硬引用）统一由消费者在 BeginPlay 一次性完成，避免构造期同步加载。
