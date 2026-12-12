#pragma once

#include "CoreMinimal.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"

/** The mod's few texts: French when the game is in French, English otherwise. */
namespace CurvedBeamsText
{
	inline bool IsFrench()
	{
		return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("fr");
	}

	inline FText Get(const TCHAR* English, const TCHAR* French)
	{
		return FText::FromString(IsFrench() ? French : English);
	}
}
