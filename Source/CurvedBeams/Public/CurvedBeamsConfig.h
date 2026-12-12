#pragma once

#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "CurvedBeamsConfig.generated.h"

class UGameInstance;

/** The mod's settings, shown in the game's Mods > Configuration menu. */
UCLASS()
class CURVEDBEAMS_API UCurvedBeamsConfig : public UModConfiguration
{
	GENERATED_BODY()

public:
	UCurvedBeamsConfig();

	/** Registers the settings with SML for a game instance. */
	static void RegisterFor(UGameInstance* GameInstance);

	/** Rotation step of beams, in degrees, set by the player (15 by default). */
	static int32 GetRotationStepDegrees(const UObject* WorldContext);

	/** Sets the settings' texts in the game's current language (English for languages other than French). */
	static void ApplyTexts(class UConfigPropertySection* Section);

	static constexpr int32 DefaultRotationStep = 15;
	static constexpr int32 MinRotationStep = 1;
	static constexpr int32 MaxRotationStep = 90;
};
