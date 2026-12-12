#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"

class AFGHologram;

/** What the scroll wheel does at the current step of a curve, shown in the build gun's key hints. */
enum class ECurvedBeamsScrollHint : uint8
{
	Vanilla,        // the game's own text ("Rotate hologram")
	SegmentLength,  // after the 1st click
	ArcRadius       // after the 2nd click
};

/**
 * Key hints of the build gun (bottom of the screen).
 * The hint widgets keep the text they were given, but that text comes from the game's localization table:
 * replacing the table's entry for "Rotate hologram" while a curve is being placed changes what they show,
 * the same way switching the game's language does.
 */
class FCurvedBeamsHints
{
public:
	/** Sets the scroll wheel hint for the local player who owns this hologram. No-op on a dedicated server. */
	static void SetScrollHint(const AFGHologram* Hologram, ECurvedBeamsScrollHint Hint);

private:
	/** Reads, once per language, the game's own text and its source hash for the hint's entry. */
	static bool FindOriginal();
	static void ApplyText(const FString& Text);
	/** Puts the game's text back if the curve's hologram is gone without going back to its 1st step. */
	static bool CheckHologram(float DeltaTime);

	static FString OriginalLanguage;
	static FString Original;
	static uint32 SourceStringHash;
	static ECurvedBeamsScrollHint CurrentHint;
	static TWeakObjectPtr<const AFGHologram> HintHologram;
	static FTSTicker::FDelegateHandle TickerHandle;
};
