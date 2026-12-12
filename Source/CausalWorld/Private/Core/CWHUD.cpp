// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "Core/HUD/CWHUDCompassRenderer.h"
#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/HUD/CWHUDQuestLogOverlay.h"
#include "Core/HUD/CWHUDInventoryOverlay.h"
#include "Core/HUD/CWHUDCharacterSheetOverlay.h"
#include "Core/HUD/CWHUDLootingOverlay.h"
#include "Core/HUD/CWHUDPauseOverlay.h"
#include "UI/CWInventoryWidget.h"
#include "UI/CWCharacterSheetWidget.h"
#include "UI/CWCausalTelemetryWidget.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUIManagerSubsystem.h"
#include "UI/CWHUDRootWidget.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"
#include "UI/CWUITheme.h"

void ACWHUD::DrawShadowedText(const FString& Text, const FLinearColor& Color, float X, float Y,
	float Scale, float ShadowOffset)
{
	if (Text.IsEmpty())
	{
		return;
	}
	// 1px 暗色投影：亮沙地/浅色背景下保证文字对比度，绘制顺序为先影后字。
	AHUD::DrawText(Text, CWUITheme::TextShadow, X + ShadowOffset, Y + ShadowOffset, nullptr, Scale);
	AHUD::DrawText(Text, Color, X, Y, nullptr, Scale);
}

void ACWHUD::DrawTextCentered(const FString& Text, const FLinearColor& Color,
	float RectX, float RectY, float RectW, float RectH, float Scale, bool bShadow)
{
	float TextW = 0.0f;
	float TextH = 0.0f;
	AHUD::GetTextSize(Text, TextW, TextH, nullptr, Scale);
	const float TextX = RectX + (RectW - TextW) * 0.5f;
	const float TextY = RectY + (RectH - TextH) * 0.5f;
	if (bShadow)
	{
		DrawShadowedText(Text, Color, TextX, TextY, Scale);
	}
	else
	{
		AHUD::DrawText(Text, Color, TextX, TextY, nullptr, Scale);
	}
}

void ACWHUD::DrawTextRightAligned(const FString& Text, const FLinearColor& Color,
	float RightX, float Y, float Scale, bool bShadow)
{
	float TextW = 0.0f;
	float TextH = 0.0f;
	AHUD::GetTextSize(Text, TextW, TextH, nullptr, Scale);
	if (bShadow)
	{
		DrawShadowedText(Text, Color, RightX - TextW, Y, Scale);
	}
	else
	{
		AHUD::DrawText(Text, Color, RightX - TextW, Y, nullptr, Scale);
	}
}

FString ACWHUD::FitTextToWidth(const FString& Text, float MaxWidth, float Scale, const FString& Ellipsis) const
{
	if (Text.IsEmpty() || MaxWidth <= 0.0f)
	{
		return Text;
	}

	float TextW = 0.0f;
	float TextH = 0.0f;
	AHUD::GetTextSize(Text, TextW, TextH, nullptr, Scale);
	if (TextW <= MaxWidth)
	{
		return Text;
	}

	float EllipsisW = 0.0f;
	AHUD::GetTextSize(Ellipsis, EllipsisW, TextH, nullptr, Scale);
	if (EllipsisW >= MaxWidth)
	{
		return Ellipsis;
	}

	// 逐字符回退，保证中英混排下不会截出半个字形宽度异常。
	int32 Len = Text.Len();
	while (Len > 0)
	{
		--Len;
		const FString Candidate = Text.Left(Len) + Ellipsis;
		AHUD::GetTextSize(Candidate, TextW, TextH, nullptr, Scale);
		if (TextW <= MaxWidth)
		{
			return Candidate;
		}
	}
	return Ellipsis;
}

ACWHUD::ACWHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	// 顶部 8 方位罗盘几何尺寸设定
	CompassWidth = 420.0f;
	CompassHeight = 32.0f;
	CompassTopOffset = 22.0f;
	CompassHalfFOV = 45.0f;
	bIsDialogueActive = false;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	CurrentDialogueNPC = nullptr;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
}

void ACWHUD::CloseAllModalStates()
{
	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsCharacterSheetActive = false;
	bIsQuestLogActive = false;
	bIsLootingActive = false;
	bIsPickpocketActive = false;
	bIsPauseMenuActive = false;
	bIsReadingDocument = false;
	CurrentDialogueNPC = nullptr;
	CurrentDialogueInteractable = nullptr;
	CurrentLootingNPC = nullptr;
	CurrentLootingInteractable = nullptr;
	SceneDialogueActionIDs.Empty();
	SceneDialogueActionLabels.Empty();
	SceneDialogueActionTags.Empty();

	if (ActiveInventoryWidget && ActiveInventoryWidget->IsInViewport())
	{
		ActiveInventoryWidget->OnModalClosed();
		ActiveInventoryWidget->RemoveFromParent();
	}
	if (ActiveCharacterSheetWidget && ActiveCharacterSheetWidget->IsInViewport())
	{
		ActiveCharacterSheetWidget->OnModalClosed();
		ActiveCharacterSheetWidget->RemoveFromParent();
	}
}

void ACWHUD::RegisterPOI(FName Name, const FVector& Location, FLinearColor Color)
{
	// 若已存在同名地标，更新其坐标与着色
	for (FCWCompassPOI& POI : TrackedPOIs)
	{
		if (POI.Name == Name)
		{
			POI.WorldLocation = Location;
			POI.MarkerColor = Color;
			return;
		}
	}

	// 否则注册新地标
	FCWCompassPOI NewPOI;
	NewPOI.Name = Name;
	NewPOI.WorldLocation = Location;
	NewPOI.MarkerColor = Color;
	TrackedPOIs.Add(NewPOI);
}

bool ACWHUD::CalculateCompassPosition(
	float CenterX,
	float BarWidth,
	float HalfFOV,
	float CameraYaw,
	float TargetYaw,
	float& OutScreenX)
{
	// 计算摄像机朝向角与地标偏航角之间的标准化差值 [-180, 180]
	float DeltaYaw = FRotator::NormalizeAxis(TargetYaw - CameraYaw);
	if (FMath::Abs(DeltaYaw) > HalfFOV)
	{
		return false; // 超出罗盘半视场角，不渲染
	}

	// 映射到 [-1.0, 1.0] 空间并转换为屏幕像素坐标
	const float NormalizedOffset = DeltaYaw / HalfFOV;
	OutScreenX = CenterX + (NormalizedOffset * (BarWidth * 0.5f));
	return true;
}

// ======================================================================================
// 2D 素材接入（CWUIKit）
// --------------------------------------------------------------------------------------
// 素材由 Scripts/slice_blackriver_ui.py 切图、Scripts/import_blackriver_ui.py 导入，
// 落点 /Game/UI/BlackRiver/<Folder>/<ID>。此处统一走 UCWUIKitSubsystem 解析，
// 并保持"取不到就返回 false"的契约，让各 Overlay 无损回退到原有程序绘制。
// ======================================================================================

UTexture2D* ACWHUD::UIKitTexture(FName AssetId)
{
	UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this);
	return Kit ? Kit->Resolve(AssetId) : nullptr;
}

bool ACWHUD::HasUIKitTexture(FName AssetId)
{
	return UIKitTexture(AssetId) != nullptr;
}

int32 ACWHUD::GetUIKitLoadedCount() const
{
	UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this);
	return Kit ? Kit->GetLoadedCount() : 0;
}

bool ACWHUD::DrawUIKitTexture(FName AssetId, float X, float Y, float W, float H,
	const FLinearColor& Tint, float Rotation)
{
	UTexture2D* Texture = UIKitTexture(AssetId);
	if (!Texture || W <= 0.0f || H <= 0.0f)
	{
		return false;
	}
	// 像素对齐：整图像素对齐绘制，避免半像素采样造成的边缘模糊
	DrawTexture(Texture, FMath::RoundToFloat(X), FMath::RoundToFloat(Y),
		FMath::Max(1.0f, FMath::RoundToFloat(W)), FMath::Max(1.0f, FMath::RoundToFloat(H)),
		0.0f, 0.0f, 1.0f, 1.0f, Tint, BLEND_Translucent, 1.0f, false, Rotation);
	return true;
}

bool ACWHUD::DrawUIKitBrush(FName AssetId, float X, float Y, float W, float H,
	const FLinearColor& Tint, float MaxCornerPx)
{
	UTexture2D* Texture = UIKitTexture(AssetId);
	if (!Texture || W <= 0.0f || H <= 0.0f)
	{
		return false;
	}

	const float TexW = static_cast<float>(FMath::Max(1, Texture->GetSizeX()));
	const float TexH = static_cast<float>(FMath::Max(1, Texture->GetSizeY()));

	FVector4 Margins;
	UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this);
	if (!Kit || !Kit->GetNineSlice(AssetId, Margins))
	{
		// 无九宫格配置：整图拉伸
		DrawTexture(Texture, X, Y, W, H, 0.0f, 0.0f, 1.0f, 1.0f, Tint, BLEND_Translucent);
		return true;
	}

	// 九宫格几何：**角块统一缩放**（受限于较短边方向），边条只沿自身长度拉伸。
	const float ScaleX = W / TexW;
	const float ScaleY = H / TexH;
	float CornerScale = FMath::Min(ScaleX, ScaleY);
	CornerScale = FMath::Clamp(CornerScale, 0.02f, 1.0f);

	// 视觉像素上限：让宽屏大窗与窄高菜单保持一致的边框视觉厚度
	const float MaxMarginSrc = FMath::Max(FMath::Max(Margins.X, Margins.Z), FMath::Max(Margins.Y, Margins.W));
	if (MaxCornerPx > 0.0f && MaxMarginSrc > 0.0f)
	{
		CornerScale = FMath::Min(CornerScale, MaxCornerPx / MaxMarginSrc);
	}

	// 保护：四边边距合计不得超过 90%，否则小控件会退化成"只有四个角"
	if (Margins.X + Margins.Z > 0.0f)
	{
		CornerScale = FMath::Min(CornerScale, (0.9f * W) / (Margins.X + Margins.Z));
	}
	if (Margins.Y + Margins.W > 0.0f)
	{
		CornerScale = FMath::Min(CornerScale, (0.9f * H) / (Margins.Y + Margins.W));
	}

	const float UvL = Margins.X / TexW;
	const float UvT = Margins.Y / TexH;
	const float UvR = Margins.Z / TexW;
	const float UvB = Margins.W / TexH;

	const float L = Margins.X * CornerScale;
	const float R = Margins.Z * CornerScale;
	const float T = Margins.Y * CornerScale;
	const float B = Margins.W * CornerScale;

	const float DY[4] = { Y, Y + T, Y + H - B, Y + H };
	const float DH[3] = { T, H - T - B, B };
	const float DX[4] = { X, X + L, X + W - R, X + W };
	const float DW[3] = { L, W - L - R, R };
	const float U0[4] = { 0.0f, UvL, 1.0f - UvR, 1.0f };
	const float V0[4] = { 0.0f, UvT, 1.0f - UvB, 1.0f };

	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Col = 0; Col < 3; ++Col)
		{
			const float TileW = DW[Col];
			const float TileH = DH[Row];
			if (TileW <= 0.0f || TileH <= 0.0f)
			{
				continue;
			}
			const float UU = U0[Col];
			const float VV = V0[Row];
			const float UL = U0[Col + 1] - U0[Col];
			const float VL = V0[Row + 1] - V0[Row];
			DrawTexture(Texture, DX[Col], DY[Row], TileW, TileH, UU, VV, UL, VL, Tint, BLEND_Translucent);
		}
	}
	return true;
}

bool ACWHUD::DrawUIKitIcon(FName AssetId, float X, float Y, float W, float H,
	const FLinearColor& Tint)
{
	UTexture2D* Texture = UIKitTexture(AssetId);
	if (!Texture || W <= 0.0f || H <= 0.0f)
	{
		return false;
	}
	const float TexW = static_cast<float>(FMath::Max(1, Texture->GetSizeX()));
	const float TexH = static_cast<float>(FMath::Max(1, Texture->GetSizeY()));
	const float SrcAspect = TexW / TexH;
	const float DstAspect = W / H;

	// 等比内接居中，避免纹章/头像被拉伸
	float DrawW = W;
	float DrawH = H;
	if (SrcAspect > DstAspect)
	{
		DrawH = W / SrcAspect;
	}
	else
	{
		DrawW = H * SrcAspect;
	}
	const float OffsetX = X + (W - DrawW) * 0.5f;
	const float OffsetY = Y + (H - DrawH) * 0.5f;

	// 像素对齐：避免半像素采样导致图标边缘发虚/闪烁（UI 图标为静态元素，可安全取整）
	DrawTexture(Texture, FMath::RoundToFloat(OffsetX), FMath::RoundToFloat(OffsetY),
		FMath::Max(1.0f, FMath::RoundToFloat(DrawW)), FMath::Max(1.0f, FMath::RoundToFloat(DrawH)),
		0.0f, 0.0f, 1.0f, 1.0f, Tint, BLEND_Translucent);
	return true;
}

bool ACWHUD::DrawUIKitIconSize(FName AssetId, float X, float Y, float Size,
	const FLinearColor& Tint)
{
	return DrawUIKitIcon(AssetId, X, Y, Size, Size, Tint);
}

bool ACWHUD::DrawUIKitBar(FName TrackId, FName FillId, float X, float Y, float W, float H,
	float Percent, const FLinearColor& FillTint)
{
	if (!HasUIKitTexture(TrackId) || !HasUIKitTexture(FillId))
	{
		return false;
	}

	// 1. 深色内腔底色（配合高清透明镂空 TrackFrame）
	const float InsetX = FMath::Clamp(H * 0.28f, 3.0f, 6.0f);
	const float InsetY = FMath::Clamp(H * 0.22f, 2.0f, 4.0f);
	const float InnerW = FMath::Max(2.0f, W - InsetX * 2.0f);
	const float InnerH = FMath::Max(2.0f, H - InsetY * 2.0f);
	DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.94f), X + InsetX, Y + InsetY, InnerW, InnerH);

	// 2. 新版透明渐变 FillSegment 在镂空 TrackFrame 下方按实际百分比绘制。
	const float ClampedPct = FMath::Clamp(Percent, 0.0f, 1.0f);
	if (ClampedPct > 0.0f)
	{
		const float FillW = FMath::Max(1.0f, InnerW * ClampedPct);
		if (!DrawUIKitBrush(FillId, X + InsetX, Y + InsetY, FillW, InnerH, FillTint,
				FMath::Min(10.0f, InnerH * 0.5f)))
		{
			DrawRect(FillTint, X + InsetX, Y + InsetY, FillW, InnerH);
		}
	}

	// 3. 顶层叠加镂空金框底槽，确保四边与端帽始终清晰锐利
	DrawUIKitBrush(TrackId, X, Y, W, H, FLinearColor::White, FMath::Min(14.0f, H * 0.9f));
	return true;
}

void ACWHUD::DrawUIKitTagPill(const FString& Label, const FLinearColor& TextColor,
	float RightX, float CenterY, float Height, float Scale, float MinWidth)
{
	if (Label.IsEmpty())
	{
		return;
	}
	float TextW = 0.0f;
	float TextH = 0.0f;
	GetTextSize(Label, TextW, TextH, nullptr, Scale);
	const float PillW = FMath::Max(MinWidth, TextW + 20.0f * Scale);
	const float PillX = RightX - PillW;
	const float PillY = CenterY - Height * 0.5f;
	const float MaxCornerPx = FMath::Min(10.0f, Height * 0.45f);

	if (!DrawUIKitBrush(TEXT("UI_Pill_Tag"), PillX, PillY, PillW, Height, FLinearColor::White, MaxCornerPx))
	{
		DrawRect(CWUITheme::ObsidianPanelBg, PillX, PillY, PillW, Height);
		DrawLine(PillX, PillY, PillX + PillW, PillY, CWUITheme::AntiqueBrass, 1.0f);
		DrawLine(PillX, PillY + Height, PillX + PillW, PillY + Height, CWUITheme::AntiqueBrass, 1.0f);
	}

	DrawTextCentered(Label, TextColor, PillX, PillY, PillW, Height, Scale, true);
}

int32 ACWHUD::DrawWrappedText(
	const FString& InText,
	const FLinearColor& Color,
	float StartX,
	float StartY,
	float MaxWidth,
	float LineSpacing,
	float Scale,
	UFont* InFont)
{
	if (InText.IsEmpty() || MaxWidth <= 0.0f)
	{
		return 0;
	}

	TArray<FString> SourceParagraphs;
	InText.ParseIntoArrayLines(SourceParagraphs, false);

	float CurrentY = StartY;
	int32 LineCount = 0;

	// 逐段逐字贪心断行算法，完美兼容 CJK 宽字符与标点
	for (const FString& Paragraph : SourceParagraphs)
	{
		if (Paragraph.IsEmpty())
		{
			CurrentY += LineSpacing;
			LineCount++;
			continue;
		}

		FString CurrentLine = TEXT("");
		for (int32 CharIdx = 0; CharIdx < Paragraph.Len(); ++CharIdx)
		{
			FString TestLine = CurrentLine + Paragraph.Mid(CharIdx, 1);
			float TestW = 0.f, TestH = 0.f;
			GetTextSize(TestLine, TestW, TestH, InFont, Scale);

			if (TestW > MaxWidth && !CurrentLine.IsEmpty())
			{
				DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
				CurrentY += LineSpacing;
				LineCount++;
				CurrentLine = Paragraph.Mid(CharIdx, 1);
			}
			else
			{
				CurrentLine = TestLine;
			}
		}

		if (!CurrentLine.IsEmpty())
		{
			DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
			CurrentY += LineSpacing;
			LineCount++;
		}
	}

	return LineCount;
}

void ACWHUD::BeginPlay()
{
	Super::BeginPlay();

	// 无头/暂停/模态场景下 DrawHUD 可能不派发，UMG 常驻层在 BeginPlay 先建立，
	// 保证 cw.UI.ProbeUMG 等诊断命令随时可读。
	if (UCWUIManagerSubsystem* UIManager = UCWUIManagerSubsystem::Get(this))
	{
		UIManager->EnsureHUDWidget(this);
	}
}

void ACWHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const float ScreenWidth = Canvas->ClipX;
	const float ScreenHeight = Canvas->ClipY;
	const float CenterX = ScreenWidth * 0.5f;
	const float CenterY = ScreenHeight * 0.5f;
	const float UIScale = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	UCWUIManagerSubsystem* UIManager = UCWUIManagerSubsystem::Get(this);
	UCWHUDRootWidget* UMGRoot = UIManager ? UIManager->EnsureHUDWidget(this) : nullptr;
	const bool bUMGActive = UIManager && UIManager->IsUMGEnabled() && UMGRoot != nullptr;
	const bool bQuestLogUMGActive = bUMGActive && UIManager->IsQuestLogUMGEnabled();
	bDialogueUMGActive = bUMGActive && bIsDialogueActive && UIManager->IsDialogueUMGEnabled();
	bLootingUMGActive = bUMGActive && bIsLootingActive && UIManager->IsLootingUMGEnabled();
	bPickpocketUMGActive = bUMGActive && bIsPickpocketActive && UIManager->IsLootingUMGEnabled();
	bPauseUMGActive = bUMGActive && bIsPauseMenuActive && UIManager->IsPauseUMGEnabled();
	bInventoryUMGActive = bUMGActive && bIsInventoryActive && UIManager->IsInventoryUMGEnabled();
	bDocumentUMGActive = bUMGActive && bIsReadingDocument && UIManager->IsInventoryUMGEnabled();
	bCharacterSheetUMGActive =
		bUMGActive && bIsCharacterSheetActive && UIManager->IsCharacterSheetUMGEnabled();
	if (bUMGActive)
	{
		UIManager->RefreshHUD(this, IsAnyModalOpen());
	}

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const float CameraYaw = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	const FVector PawnLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	if (bIsPauseMenuActive)
	{
		if (!bPauseUMGActive)
		{
			float MouseX = 0.f, MouseY = 0.f;
			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);

				if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
				{
					HoveredPauseMenuItem = -1;
					for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
					{
						if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
						{
							HoveredPauseMenuItem = i;
							break;
						}
					}
				}
				else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
				{
					bSaveCreateNewHovered = SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos);
					bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
					HoveredSaveSlotIndex = -1;
					for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
					{
						if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
						{
							HoveredSaveSlotIndex = i;
							break;
						}
					}
				}
				else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
				{
					bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
					HoveredSaveSlotIndex = -1;
					HoveredSaveAction = -1;
					for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
					{
						if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
						{
							HoveredSaveSlotIndex = i;
							HoveredSaveAction = 0; // Load
							break;
						}
						if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
						{
							HoveredSaveSlotIndex = i;
							HoveredSaveAction = 1; // Delete
							break;
						}
						if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
						{
							HoveredSaveSlotIndex = i;
							HoveredSaveAction = 0; // Default click row = Load
							break;
						}
					}
				}
			}

			if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
			{
				DrawPauseMenuModal(ScreenWidth, ScreenHeight);
			}
			else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
			{
				DrawSaveGameBrowserModal(ScreenWidth, ScreenHeight);
			}
			else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
			{
				DrawLoadGameBrowserModal(ScreenWidth, ScreenHeight);
			}
		}
	}
	else if (bIsReadingDocument)
	{
		if (!bDocumentUMGActive)
		{
			float MouseX = 0.f, MouseY = 0.f;
			bDocumentCloseHovered = false;
			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				bDocumentCloseHovered = DocumentCloseButtonRect.bIsValid && DocumentCloseButtonRect.IsInside(MousePos);
			}
			DrawDocumentReaderModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsLootingActive)
	{
		if (!bLootingUMGActive)
		{
			// Update Looting Hover State
			float MouseX = 0.f, MouseY = 0.f;
			HoveredLootItemIndex = -1;
			bLootTakeAllHovered = false;
			bLootCloseHovered = false;

			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				bLootTakeAllHovered = LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos);
				bLootCloseHovered = LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos);

				for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
				{
					if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
					{
						HoveredLootItemIndex = i;
						break;
					}
				}
			}

			DrawLootingModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsPickpocketActive)
	{
		if (!bPickpocketUMGActive)
		{
			// Update Pickpocketing Hover State
			float MouseX = 0.f, MouseY = 0.f;
			HoveredStealItemIndex = -1;
			bPickpocketCloseHovered = false;

			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				bPickpocketCloseHovered = PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos);

				for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
				{
					if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
					{
						HoveredStealItemIndex = i;
						break;
					}
				}
			}

			DrawPickpocketingModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsDialogueActive)
	{
		if (!bDialogueUMGActive)
		{
			// Update mouse hover states
			float MouseX = 0.f, MouseY = 0.f;
			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				HoveredOptionIndex = -1;
				for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
				{
					if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
					{
						HoveredOptionIndex = i + 1;
						break;
					}
				}
				if (HoveredOptionIndex == -1)
				{
					for (int32 i = 0; i < 3; ++i)
					{
						if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
						{
							HoveredOptionIndex = i + 1;
							break;
						}
					}
				}
				bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);
			}

			// Draw Dialogue Modal ONLY
			DrawDialogueNegotiationModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsCharacterSheetActive)
	{
		if (!bCharacterSheetUMGActive)
		{
			float MouseX = 0.f, MouseY = 0.f;
			bCloseButtonHovered = false;
			HoveredStatPlusName = NAME_None;
			HoveredSkillPlusName = NAME_None;

			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);
				for (const auto& Pair : StatPlusButtonRects)
				{
					if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
					{
						HoveredStatPlusName = Pair.Key;
						break;
					}
				}
				for (const auto& Pair : SkillPlusButtonRects)
				{
					if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
					{
						HoveredSkillPlusName = Pair.Key;
						break;
					}
				}
			}

			DrawCharacterSheetModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsInventoryActive)
	{
		if (!bInventoryUMGActive)
		{
			// Update close button hover and item grid / inspector buttons hover
			float MouseX = 0.f, MouseY = 0.f;
			bCloseButtonHovered = false;
			HoveredDropItemIndex = -1;
			HoveredUseItemIndex = -1;
			HoveredInventorySlotIndex = -1;

			if (PC && PC->GetMousePosition(MouseX, MouseY))
			{
				const FVector2D MousePos(MouseX, MouseY);
				bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);

				for (int32 i = 0; i < InventorySlotRects.Num(); ++i)
				{
					if (InventorySlotRects[i].bIsValid && InventorySlotRects[i].IsInside(MousePos))
					{
						HoveredInventorySlotIndex = i;
						break;
					}
				}

				if (InventoryInspectorUseRect.bIsValid && InventoryInspectorUseRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
				{
					HoveredUseItemIndex = InventoryInspectorSlotIndex;
				}
				if (InventoryInspectorDropRect.bIsValid && InventoryInspectorDropRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
				{
					HoveredDropItemIndex = InventoryInspectorSlotIndex;
				}
			}

			// Draw Commercial RPG Inventory Grid + Inspector
			DrawCharacterInventoryModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsQuestLogActive)
	{
		if (!bQuestLogUMGActive)
		{
			// Draw the full causal quest graph (J): lifecycle, epoch and every objective state
			UCWHUDQuestLogOverlay::DrawQuestLogPanel(this, ScreenWidth, ScreenHeight);
		}
	}
	else
	{
		if (!bUMGActive)
		{
			// 1. Compass Bar
			DrawCompassBar(CenterX, CompassTopOffset * UIScale, CameraYaw, PawnLoc);

			// Draw Crosshair
			DrawCrosshair(CenterX, CenterY);

			// Draw Stealth Reticle (if in stealth)
			DrawStealthReticle(CenterX, CenterY);

			// Draw Interaction Prompts
			DrawInteractionPrompt(CenterX, CenterY);

			// Draw Controls Guide (Bottom-Left) - Toggleable, default OFF for clean immersion
			if (bShowControlsHelp)
			{
				DrawControlsHelp(ScreenWidth, ScreenHeight);
			}

			// Draw Top-Right Situation Briefing Widget
			DrawSituationWidget(ScreenWidth, ScreenHeight);

			// Draw Combat HUD (HP, AP, Hit Feedback & Floating Numbers)
			DrawCombatHUD(ScreenWidth, ScreenHeight);
		}
	}

	// Always overlay notifications at top center
	if (!bUMGActive)
	{
		DrawNotifications(CenterX, (CompassTopOffset + CompassHeight + 16.0f) * UIScale);
	}
}

void ACWHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCWUIManagerSubsystem* UIManager = UCWUIManagerSubsystem::Get(this))
	{
		UIManager->ReleaseHUDWidget();
	}
	Super::EndPlay(EndPlayReason);
}

void ACWHUD::HandleMouseClick()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	// UMG 对话按钮已接管命中与点击；避免同一次左键在 Slate 与 Canvas 命中表各执行一次。
	if (bIsDialogueActive && bDialogueUMGActive)
	{
		return;
	}

	if ((bIsLootingActive && bLootingUMGActive) || (bIsPickpocketActive && bPickpocketUMGActive))
	{
		return;
	}

	if (bIsPauseMenuActive && bPauseUMGActive)
	{
		return;
	}

	if ((bIsInventoryActive && bInventoryUMGActive) ||
		(bIsReadingDocument && bDocumentUMGActive))
	{
		return;
	}

	if (bIsCharacterSheetActive && bCharacterSheetUMGActive)
	{
		return;
	}

	float MouseX = 0.f, MouseY = 0.f;
	if (!PC->GetMousePosition(MouseX, MouseY))
	{
		return;
	}
	const FVector2D MousePos(MouseX, MouseY);

	// Case 1: Pause Menu is active
	if (bIsPauseMenuActive)
	{
		UCWSaveManager* SaveMgr = UCWSaveManager::Get(this);
		ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

		if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
		{
			int32 ClickedItem = HoveredPauseMenuItem;
			if (ClickedItem < 0)
			{
				for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
				{
					if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
					{
						ClickedItem = i;
						break;
					}
				}
			}

			if (ClickedItem >= 0)
			{
				switch (ClickedItem)
				{
				case 0: // 继续游戏 (Resume)
					ClosePauseMenu();
					break;
				case 1: // 角色属性 (Character Sheet [K])
					ClosePauseMenu();
					OpenCharacterSheet();
					break;
				case 2: // 随身行囊 (Inventory [I])
					ClosePauseMenu();
					OpenInventory();
					break;
				case 3: // 储存游戏 (Save Game Browser)
					OpenSaveGameBrowser();
					break;
				case 4: // 读取进度 (Load Game Browser)
					OpenLoadGameBrowser();
					break;
				case 5: // 快速保存 (Quick Save)
					if (SaveMgr)
					{
						SaveMgr->QuickSave();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickSaveGame();
					}
					break;
				case 6: // 快速读取 (Quick Load)
					ClosePauseMenu();
					if (SaveMgr)
					{
						SaveMgr->QuickLoad();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickLoadGame();
					}
					break;
				case 7: // 退出游戏 (Quit Game)
					UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
					break;
				default:
					break;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			if (bSaveCreateNewHovered || (SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos)))
			{
				if (SaveMgr)
				{
					FString NewSlot = SaveMgr->GenerateNewManualSlotName();
					SaveMgr->SaveGame(NewSlot, ECWSaveSlotType::Manual);
					RefreshSaveSlotList();
				}
				return;
			}
			for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
			{
				if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (CachedSaveSlots.IsValidIndex(i) && SaveMgr)
					{
						SaveMgr->SaveGame(CachedSaveSlots[i].SlotName, CachedSaveSlots[i].SaveType, CachedSaveSlots[i].DisplayName);
						RefreshSaveSlotList();
					}
					return;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
			{
				// Load button check
				if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
				// Delete button check
				if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						SaveMgr->DeleteSaveSlot(CachedSaveSlots[i].SlotName);
						RefreshSaveSlotList();
					}
					return;
				}
				// Direct row click -> Load
				if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
			}
			return;
		}
	}

	// Case 2: Corpse Looting is active (Skyrim-style)
	if (bIsLootingActive)
	{
		// 1. Close button check
		if (bLootCloseHovered || (LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos)))
		{
			CloseLooting();
			return;
		}

		// 2. Take All button check
		if (bLootTakeAllHovered || (LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos)))
		{
			LootAllItems();
			return;
		}

		// 3. Single Item pickup check
		if (HoveredLootItemIndex >= 0)
		{
			LootItem(HoveredLootItemIndex);
			return;
		}

		for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
		{
			if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
			{
				LootItem(i);
				return;
			}
		}
		return;
	}

	// Case 3: Pickpocketing is active (含双向窃取 / 潜行栽赃)
	if (bIsPickpocketActive)
	{
		// 1. Close button check
		if (bPickpocketCloseHovered || (PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos)))
		{
			ClosePickpocketing();
			return;
		}

		// 1.5 Steal / Plant tab toggle check
		if (PickpocketStealTabRect.bIsValid && PickpocketStealTabRect.IsInside(MousePos))
		{
			bPickpocketPlantTab = false;
			return;
		}
		if (PickpocketPlantTabRect.bIsValid && PickpocketPlantTabRect.IsInside(MousePos))
		{
			bPickpocketPlantTab = true;
			return;
		}

		if (bPickpocketPlantTab)
		{
			for (int32 i = 0; i < PickpocketPlantButtonRects.Num(); ++i)
			{
				if (PickpocketPlantButtonRects[i].bIsValid && PickpocketPlantButtonRects[i].IsInside(MousePos) &&
					PickpocketPlantPlayerIndices.IsValidIndex(i))
				{
					PlantItem(PickpocketPlantPlayerIndices[i]);
					return;
				}
			}
			return;
		}

		// 2. Single Item steal check
		if (HoveredStealItemIndex >= 0)
		{
			StealItem(HoveredStealItemIndex);
			return;
		}

		for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
		{
			if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
			{
				StealItem(i);
				return;
			}
		}
		return;
	}

	// Case 2.5: Document reading modal is open
	if (bIsReadingDocument)
	{
		CloseDocumentReader();
		return;
	}

	// Case 2.8: Independent Character Sheet is open ([K])
	if (bIsCharacterSheetActive)
	{
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseCharacterSheet();
			return;
		}
		if (CharSheetSwitchToInventoryRect.bIsValid && CharSheetSwitchToInventoryRect.IsInside(MousePos))
		{
			OpenInventory();
			return;
		}
		for (const auto& Pair : StatPlusButtonRects)
		{
			if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
			{
				if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
				{
					if (UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>())
					{
						if (Stats->AllocateStatPoint(Pair.Key))
						{
							ShowNotification(FString::Printf(TEXT("【属性提升】%s 属性已提升！剩余属性点: %d"),
								*Pair.Key.ToString(), Stats->UnassignedStatPoints),
								FLinearColor(1.0f, 0.88f, 0.25f), 2.5f);
							return;
						}
					}
				}
			}
		}
		for (const auto& Pair : SkillPlusButtonRects)
		{
			if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
			{
				if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
				{
					if (UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>())
					{
						if (Stats->AllocateSkillPoint(Pair.Key))
						{
							ShowNotification(FString::Printf(TEXT("【技能强化】%s 技能已提升至 %d！剩余技能点: %d"),
								*Pair.Key.ToString(), Stats->GetDerivedSkill(Pair.Key), Stats->UnassignedSkillPoints),
								FLinearColor(0.2f, 0.9f, 0.45f), 2.5f);
							return;
						}
					}
				}
			}
		}
		return;
	}

	// Case 3: Commercial Inventory is open ([I] / [Tab])
	if (bIsInventoryActive)
	{
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseInventory();
			return;
		}

		if (InventorySwitchToCharSheetRect.bIsValid && InventorySwitchToCharSheetRect.IsInside(MousePos))
		{
			OpenCharacterSheet();
			return;
		}

		for (int32 i = 0; i < InventoryCategoryTabRects.Num(); ++i)
		{
			if (InventoryCategoryTabRects[i].bIsValid && InventoryCategoryTabRects[i].IsInside(MousePos))
			{
				InventoryCategoryFilter = i;
				SelectedInventorySlotIndex = 0;
				return;
			}
		}

		for (int32 i = 0; i < InventorySlotRects.Num(); ++i)
		{
			if (InventorySlotRects[i].bIsValid && InventorySlotRects[i].IsInside(MousePos))
			{
				if (InventorySlotBackingIndices.IsValidIndex(i) && InventorySlotBackingIndices[i] != INDEX_NONE)
				{
					SelectedInventorySlotIndex = InventorySlotBackingIndices[i];
				}
				return;
			}
		}

		if (InventoryInspectorUseRect.bIsValid && InventoryInspectorUseRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
		{
			UseInventoryItem(InventoryInspectorSlotIndex);
			return;
		}

		if (InventoryInspectorDropRect.bIsValid && InventoryInspectorDropRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
		{
			DropInventoryItem(InventoryInspectorSlotIndex);
			return;
		}
		return;
	}

	// Case 4: Dialogue is open
	if (bIsDialogueActive)
	{
		// 1. Close button check
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseDialogue();
			return;
		}

		// 1.2 Dialogue History Drawer Toggle
		if (DialogueHistoryToggleRect.bIsValid && DialogueHistoryToggleRect.IsInside(MousePos))
		{
			bShowDialogueHistory = !bShowDialogueHistory;
			DialogueHistoryScrollOffset = 0;
			return;
		}

		// 1.3 When History Drawer is open, handle history scrolling and swallow clicks
		if (bShowDialogueHistory)
		{
			if (DialogueHistoryUpRect.bIsValid && DialogueHistoryUpRect.IsInside(MousePos))
			{
				DialogueHistoryScrollOffset = FMath::Max(0, DialogueHistoryScrollOffset - 1);
				return;
			}
			if (DialogueHistoryDownRect.bIsValid && DialogueHistoryDownRect.IsInside(MousePos))
			{
				DialogueHistoryScrollOffset++;
				return;
			}
			return;
		}

		// 1.4 Click speech box to skip typewriter immediately if still typing
		if (!bDialogueTypewriterComplete && DialogueSpeechBoxRect.bIsValid && DialogueSpeechBoxRect.IsInside(MousePos))
		{
			SkipDialogueTypewriter();
			return;
		}

		// 2. Scroll Up/Down arrow button check
		if (DialogueScrollUpRect.bIsValid && DialogueScrollUpRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(-1);
			return;
		}
		if (DialogueScrollDownRect.bIsValid && DialogueScrollDownRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(1);
			return;
		}

		// 3. Dynamic options check (1-based index)
		for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
		{
			if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}

		// 3. Fallback fixed 3 options
		for (int32 i = 0; i < 3; ++i)
		{
			if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}
		return;
	}
}

// HUD 子渲染器与模态覆层薄转发

void ACWHUD::DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	UCWHUDCompassRenderer::DrawCompassBar(this, CenterX, TopY, CameraYaw, PawnLoc);
}

void ACWHUD::DrawCrosshair(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawCrosshair(this, CenterX, CenterY);
}

void ACWHUD::DrawInteractionPrompt(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawInteractionPrompt(this, CenterX, CenterY);
}

void ACWHUD::DrawControlsHelp(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawControlsHelp(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawSituationWidget(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawSituationWidget(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::AddFloatingDamage(float InDamage, bool bInCrit, const FVector& InWorldLoc)
{
	UCWHUDCompassRenderer::AddFloatingDamage(this, InDamage, bInCrit, InWorldLoc);
}

void ACWHUD::DrawCombatHUD(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawCombatHUD(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ShowNotification(const FString& Message, FLinearColor Color, float Duration)
{
	UCWHUDCompassRenderer::ShowNotification(this, Message, Color, Duration);
}

void ACWHUD::DrawNotifications(float CenterX, float TopY)
{
	UCWHUDCompassRenderer::DrawNotifications(this, CenterX, TopY);
}

void ACWHUD::DrawStealthReticle(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawStealthReticle(this, CenterX, CenterY);
}

void ACWHUD::OpenDialogue(ACWNPCCharacter* InNPC)
{
	UCWHUDDialogueOverlay::OpenDialogue(this, InNPC);
}

void ACWHUD::OpenInteractableDialogue(ACWInteractableActor* InInteractable)
{
	UCWHUDDialogueOverlay::OpenInteractableDialogue(this, InInteractable);
}

void ACWHUD::CloseDialogue()
{
	UCWHUDDialogueOverlay::CloseDialogue(this);
}

void ACWHUD::ScrollDialogueOptions(int32 Delta)
{
	UCWHUDDialogueOverlay::ScrollDialogueOptions(this, Delta);
}

void ACWHUD::ExecuteChannelOption(int32 OptionIndex)
{
	UCWHUDDialogueOverlay::ExecuteChannelOption(this, OptionIndex);
}

void ACWHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDDialogueOverlay::DrawDialogueNegotiationModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenPickpocketing(ACWNPCCharacter* InNPC)
{
	UCWHUDLootingOverlay::OpenPickpocketing(this, InNPC);
}

void ACWHUD::ClosePickpocketing()
{
	UCWHUDLootingOverlay::ClosePickpocketing(this);
}

void ACWHUD::StealItem(int32 ItemIndex)
{
	UCWHUDLootingOverlay::StealItem(this, ItemIndex);
}

void ACWHUD::PlantItem(int32 PlayerInvIndex)
{
	UCWHUDLootingOverlay::PlantItem(this, PlayerInvIndex);
}

void ACWHUD::DrawPickpocketingModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDLootingOverlay::DrawPickpocketingModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ToggleInventory()
{
	UCWHUDInventoryOverlay::ToggleInventory(this);
}

void ACWHUD::OpenInventory()
{
	UCWHUDInventoryOverlay::OpenInventory(this);
}

void ACWHUD::DropInventoryItem(int32 ItemIndex)
{
	UCWHUDInventoryOverlay::DropInventoryItem(this, ItemIndex);
}

void ACWHUD::UseInventoryItem(int32 ItemIndex)
{
	UCWHUDInventoryOverlay::UseInventoryItem(this, ItemIndex);
}

void ACWHUD::CloseInventory()
{
	UCWHUDInventoryOverlay::CloseInventory(this);
}

void ACWHUD::DrawCharacterInventoryModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDInventoryOverlay::DrawCharacterInventoryModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ToggleCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::ToggleCharacterSheet(this);
}

void ACWHUD::ToggleQuestLog()
{
	if (bIsQuestLogActive)
	{
		CloseQuestLog();
	}
	else
	{
		OpenQuestLog();
	}
}

void ACWHUD::OpenQuestLog()
{
	// 任务图谱为只读模态：打开前先收起其它模态，避免输入与暂停状态互相污染
	CloseAllModalStates();
	bIsQuestLogActive = true;
}

void ACWHUD::CloseQuestLog()
{
	bIsQuestLogActive = false;
}

void ACWHUD::OpenCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::OpenCharacterSheet(this);
}

void ACWHUD::CloseCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::CloseCharacterSheet(this);
}

void ACWHUD::DrawCharacterSheetModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCharacterSheetOverlay::DrawCharacterSheetModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenDocumentReader(const FText& InTitle, const FText& InBody)
{
	UCWHUDInventoryOverlay::OpenDocumentReader(this, InTitle, InBody);
}

void ACWHUD::CloseDocumentReader()
{
	UCWHUDInventoryOverlay::CloseDocumentReader(this);
}

void ACWHUD::DrawDocumentReaderModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDInventoryOverlay::DrawDocumentReaderModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenLooting(ACWNPCCharacter* InNPC)
{
	UCWHUDLootingOverlay::OpenLooting(this, InNPC);
}

void ACWHUD::OpenInteractableLooting(ACWInteractableActor* InInteractable)
{
	UCWHUDLootingOverlay::OpenInteractableLooting(this, InInteractable);
}

void ACWHUD::CloseLooting()
{
	UCWHUDLootingOverlay::CloseLooting(this);
}

void ACWHUD::LootItem(int32 ItemIndex)
{
	UCWHUDLootingOverlay::LootItem(this, ItemIndex);
}

void ACWHUD::LootAllItems()
{
	UCWHUDLootingOverlay::LootAllItems(this);
}

void ACWHUD::DrawLootingModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDLootingOverlay::DrawLootingModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenPauseMenu()
{
	UCWHUDPauseOverlay::OpenPauseMenu(this);
}

void ACWHUD::ClosePauseMenu()
{
	UCWHUDPauseOverlay::ClosePauseMenu(this);
}

void ACWHUD::TogglePauseMenu()
{
	UCWHUDPauseOverlay::TogglePauseMenu(this);
}

void ACWHUD::OpenSaveGameBrowser()
{
	UCWHUDPauseOverlay::OpenSaveGameBrowser(this);
}

void ACWHUD::OpenLoadGameBrowser()
{
	UCWHUDPauseOverlay::OpenLoadGameBrowser(this);
}

void ACWHUD::BackToPauseMainMenu()
{
	UCWHUDPauseOverlay::BackToPauseMainMenu(this);
}

void ACWHUD::RefreshSaveSlotList()
{
	UCWHUDPauseOverlay::RefreshSaveSlotList(this);
}

void ACWHUD::DrawPauseMenuModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawPauseMenuModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawSaveGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawSaveGameBrowserModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawLoadGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawLoadGameBrowserModal(this, ScreenWidth, ScreenHeight);
}

static FAutoConsoleCommandWithWorldAndArgs GCmdToggleCausalTelemetry(
	TEXT("cw.Telemetry.Toggle"),
	TEXT("Toggle the v3.0 Causal Telemetry Diagnostic HUD widget"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				HUD->ToggleCausalTelemetry();
			}
		}
	}));

void ACWHUD::ToggleCausalTelemetry()
{
	SetCausalTelemetryVisible(!bIsCausalTelemetryVisible);
}

void ACWHUD::SetCausalTelemetryVisible(bool bVisible)
{
	bIsCausalTelemetryVisible = bVisible;
	APlayerController* PC = GetOwningPlayerController();

	if (bIsCausalTelemetryVisible)
	{
		TSubclassOf<UCWCausalTelemetryWidget> WidgetCls = CausalTelemetryWidgetClass
			? CausalTelemetryWidgetClass
			: TSubclassOf<UCWCausalTelemetryWidget>(UCWCausalTelemetryWidget::StaticClass());

		if (!ActiveCausalTelemetryWidget && PC && WidgetCls)
		{
			ActiveCausalTelemetryWidget = CreateWidget<UCWCausalTelemetryWidget>(PC, WidgetCls);
		}
		if (ActiveCausalTelemetryWidget)
		{
			if (!ActiveCausalTelemetryWidget->IsInViewport())
			{
				ActiveCausalTelemetryWidget->AddToViewport(50);
			}
			ActiveCausalTelemetryWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			ActiveCausalTelemetryWidget->ActivateTelemetryOverlay();
		}
	}
	else if (ActiveCausalTelemetryWidget)
	{
		ActiveCausalTelemetryWidget->DeactivateTelemetryOverlay();
		if (ActiveCausalTelemetryWidget->IsInViewport())
		{
			ActiveCausalTelemetryWidget->RemoveFromParent();
		}
	}
}
