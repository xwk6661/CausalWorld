// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldNPCCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SpecialStatsComponent.h"
#include "SmartObjectComponent.h"
#include "Runtime/AIWorldDialogueTypes.h"

AAIWorldNPCCharacter::AAIWorldNPCCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	AvatarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AvatarMesh"));
	AvatarMesh->SetupAttachment(RootComponent);
	AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
	AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.92f));
	AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		AvatarMesh->SetStaticMesh(CylinderFinder.Object);
	}

	SpecialStats = CreateDefaultSubobject<USpecialStatsComponent>(TEXT("SpecialStats"));
	SpecialStats->NPCGuid = FGuid::NewGuid();
	SpecialStats->RoleName = FName(TEXT("Faction.Guard"));
	SpecialStats->Strength = 7;
	SpecialStats->Endurance = 6;
	SpecialStats->Charisma = 4;
	SpecialStats->Intelligence = 4;
	SpecialStats->Agility = 5;
	SpecialStats->Luck = 4;
	SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

	SmartObject = CreateDefaultSubobject<USmartObjectComponent>(TEXT("SmartObject"));
	SmartObject->SmartObjectID = FName(TEXT("SmartObject_Guard_Greg"));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Talk.Routine")), false));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Guard.Bribe")), false));

	DisplayName = FText::FromString(TEXT("北门哨卡守卫·格雷格"));
	BaseNegotiationDifficulty = 60;
}

void AAIWorldNPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	InitializeDialogue();

	// Guard color: Deep navy / steel blue
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 0.28f, 0.65f));
		}
	}
}

void AAIWorldNPCCharacter::InitializeDialogue()
{
	DialogueScript = NewObject<UDialogueScriptAsset>(this);
	bool bLoaded = DialogueScript->LoadFromFile(DialogueScriptRelativePath);
	if (!bLoaded)
	{
		// Fallback in-memory script if external file is missing
		const FString FallbackDSL = TEXT(
			":Greeting\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: ALERT\n"
			"Text: 此地通往北境荒原，目前全城处于戒严状态。请出示合规通行凭证或特别手谕，否则一律禁止擅自放行。\n"
			"Tail: 别怪我没提醒你，私闯关卡可是掉脑袋的罪过。\n"
			"  * 【日常交涉】询问哨卡戒严指令与通行规矩\n"
			"    [channel 1]\n"
			"    [goto ExplainMartialLaw]\n"
			"  * 【威慑施压】凭借兵刃与强硬气场强令守卫放行 (需 力量>=6)\n"
			"    [channel 2]\n"
			"    [stat Strength 6]\n"
			"    [goto ThreatenSuccess]\n"
			"  * 【凭证出示】出示【领主银质烛台】\n"
			"    [channel 3]\n"
			"    [require Item_Silver_Candlestick]\n"
			"    [goto PresentCandlestick]\n"
			"  * 告辞离开\n"
			"    [goto end]\n"
			":ExplainMartialLaw\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: CALM\n"
			"Text: 昨夜领主府失窃了重要宝物，全城封锁排查。只有领主手谕或关键证物方可放行。\n"
			"Tail: 你要是知道什么线索，最好早点交代。\n"
			"  * 我明白了，还有其他事情要问。\n"
			"    [goto Greeting]\n"
			"  * 告辞。\n"
			"    [goto end]\n"
			":ThreatenSuccess\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: PANIC\n"
			"Text: 好……好强的气场！看你气度不凡，这次就网开一面放你过去，切勿在关外生事！\n"
			"Tail: 动作快点，趁别人没看见！\n"
			"[event Act.Gate.Open]\n"
			"  * 【通过哨卡】收起武器离开\n"
			"    [goto end]\n"
			":ThreatenFailed\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: RAGE\n"
			"Text: 少跟我来这套虚张声势！凭你这点底气也敢在北门哨卡吆五喝六？立即退后，否则当场缉拿！\n"
			"Tail: 哼，算你识相。\n"
			"  * 换个话题……\n"
			"    [goto Greeting]\n"
			"  * 告辞。\n"
			"    [goto end]\n"
			":PresentCandlestick\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: PANIC\n"
			"Text: 这……这居然是领主府的贴身秘物？！你怎么会有这个……快收起来！赶紧走，千万别跟任何人提起在北门见过我！\n"
			"Tail: 算我今天倒霉，赶紧走！\n"
			"[event Act.Gate.Open]\n"
			"  * 【通过哨卡】收起凭据离开\n"
			"    [goto end]\n"
			":GateAlreadyOpen\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: CALM\n"
			"Text: 哨卡大门已为您打开，荒原凶险，祝您一路顺风！\n"
			"Tail: 路上多保重。\n"
			"  * 告辞\n"
			"    [goto end]\n"
		);
		DialogueScript->ParseScriptText(FallbackDSL);
	}

	DialogueSession = NewObject<UDialogueSession>(this);
}

FVector AAIWorldNPCCharacter::GetOverheadPromptLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 115.f);
}
