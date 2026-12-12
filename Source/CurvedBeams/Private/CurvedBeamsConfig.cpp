#include "CurvedBeamsConfig.h"

#include "CurvedBeamsText.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/WidgetExtension/CP_Integer.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Internationalization/Internationalization.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* RotationStepKey = TEXT("RotationStep");

	FConfigId GetConfigId()
	{
		FConfigId Id;
		Id.ModReference = TEXT("CurvedBeams");
		return Id;
	}
}

UCurvedBeamsConfig::UCurvedBeamsConfig()
{
	ConfigId = GetConfigId();
	DisplayName = FText::FromString(TEXT("Curved Beams"));

	// SML's menu only shows properties of its Blueprint classes (they create the editor widgets)
	static ConstructorHelpers::FClassFinder<UConfigPropertySection> SectionClass(
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection"));
	static ConstructorHelpers::FClassFinder<UConfigPropertyInteger> IntegerClass(
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyInteger"));

	RootSection = Cast<UConfigPropertySection>(CreateDefaultSubobject(TEXT("RootSection"),
		UConfigPropertySection::StaticClass(), SectionClass.Succeeded() ? SectionClass.Class.Get() : UConfigPropertySection::StaticClass(), true, false));

	// Properties listed one under the other, like the other mods (SML lays sections out horizontally by default)
	if (UCP_Section* Section = Cast<UCP_Section>(RootSection))
	{
		Section->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
	}

	UConfigPropertyInteger* RotationStep = Cast<UConfigPropertyInteger>(CreateDefaultSubobject(TEXT("RotationStep"),
		UConfigPropertyInteger::StaticClass(), IntegerClass.Succeeded() ? IntegerClass.Class.Get() : UConfigPropertyInteger::StaticClass(), true, false));
	RotationStep->DefaultValue = DefaultRotationStep;
	RotationStep->Value = DefaultRotationStep;

	// SML widget: 1 to 90, as a box the mouse drags (the number can still be typed)
	if (UCP_Integer* Widget = Cast<UCP_Integer>(RotationStep))
	{
		Widget->MinValue = MinRotationStep;
		Widget->MaxValue = MaxRotationStep;
		Widget->WidgetType = ECP_IntegerWidgetType::CPI_Spinbox;
	}

	RootSection->SectionProperties.Add(RotationStepKey, RotationStep);
	ApplyTexts(RootSection);
}

void UCurvedBeamsConfig::ApplyTexts(UConfigPropertySection* Section)
{
	const TObjectPtr<UConfigProperty>* Property = Section ? Section->SectionProperties.Find(RotationStepKey) : nullptr;
	UConfigProperty* RotationStep = Property ? Property->Get() : nullptr;
	if (!RotationStep)
	{
		return;
	}
	RotationStep->DisplayName = CurvedBeamsText::Get(TEXT("Beam rotation step (degrees)"), TEXT("Pas de rotation des poutres (degrés)"));
	RotationStep->Tooltip = CurvedBeamsText::Get(
		TEXT("How many degrees a beam turns around its own axis for each scroll wheel notch, in Curve mode before the first click. Between 1 and 90."),
		TEXT("De combien de degrés une poutre tourne sur elle-même à chaque cran de molette, en mode Courbe avant le premier clic. Entre 1 et 90."));
}

void UCurvedBeamsConfig::RegisterFor(UGameInstance* GameInstance)
{
	UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!ConfigManager)
	{
		return;
	}
	ConfigManager->RegisterModConfiguration(StaticClass());
	ApplyTexts(GetMutableDefault<UCurvedBeamsConfig>()->RootSection);
	ApplyTexts(ConfigManager->GetConfigurationRootSection(GetConfigId()));

	// The texts follow the game's language when it is changed
	static bool bCultureBound = false;
	if (!bCultureBound)
	{
		bCultureBound = true;
		TWeakObjectPtr<UConfigManager> WeakManager(ConfigManager);
		FInternationalization::Get().OnCultureChanged().AddLambda([WeakManager]()
		{
			ApplyTexts(GetMutableDefault<UCurvedBeamsConfig>()->RootSection);
			if (UConfigManager* Manager = WeakManager.Get())
			{
				ApplyTexts(Manager->GetConfigurationRootSection(GetConfigId()));
			}
		});
	}
}

int32 UCurvedBeamsConfig::GetRotationStepDegrees(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const UConfigPropertySection* Root = ConfigManager ? ConfigManager->GetConfigurationRootSection(GetConfigId()) : nullptr;
	if (Root)
	{
		if (const TObjectPtr<UConfigProperty>* Property = Root->SectionProperties.Find(RotationStepKey))
		{
			if (const UConfigPropertyInteger* Step = Cast<UConfigPropertyInteger>(Property->Get()))
			{
				return FMath::Clamp(Step->Value, MinRotationStep, MaxRotationStep);
			}
		}
	}
	return DefaultRotationStep;
}
