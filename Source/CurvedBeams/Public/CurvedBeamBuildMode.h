#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGHologramBuildModeDescriptor.h"
#include "CurvedBeamBuildMode.generated.h"

/** Build gun mode "Curve" added to every beam hologram. */
UCLASS()
class CURVEDBEAMS_API UCurvedBeamBuildMode : public UFGHologramBuildModeDescriptor
{
	GENERATED_BODY()
public:
	UCurvedBeamBuildMode();
};
