#include "CurvedBeamsHints.h"

#include "CurvedBeams.h"
#include "CurvedBeamsText.h"
#include "Engine/World.h"
#include "FGBlueprintFunctionLibrary.h"
#include "GameFramework/Pawn.h"
#include "Hologram/FGHologram.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/Paths.h"

FString FCurvedBeamsHints::OriginalLanguage;
FString FCurvedBeamsHints::Original;
uint32 FCurvedBeamsHints::SourceStringHash = 0;
ECurvedBeamsScrollHint FCurvedBeamsHints::CurrentHint = ECurvedBeamsScrollHint::Vanilla;
TWeakObjectPtr<const AFGHologram> FCurvedBeamsHints::HintHologram;
FTSTicker::FDelegateHandle FCurvedBeamsHints::TickerHandle;

namespace
{
	/** The game's text of the scroll wheel hint while building ("Rotate hologram"). */
	const TCHAR* HintNamespace = TEXT("Player_UI");
	const TCHAR* HintKey = TEXT("BuildMenu/Keybindings/RotateHologram");

	FString GetHintText(ECurvedBeamsScrollHint Hint)
	{
		switch (Hint)
		{
		case ECurvedBeamsScrollHint::SegmentLength:
			return CurvedBeamsText::Get(TEXT("Change segment length"), TEXT("Modifier la longueur des segments")).ToString();
		case ECurvedBeamsScrollHint::ArcRadius:
			return CurvedBeamsText::Get(TEXT("Change arc radius"), TEXT("Modifier le rayon de l'arc")).ToString();
		default:
			return FString();
		}
	}

	bool IsLocalHologram(const AFGHologram* Hologram)
	{
		const UWorld* World = Hologram ? Hologram->GetWorld() : nullptr;
		if (!World || World->GetNetMode() == NM_DedicatedServer)
		{
			return false;
		}
		const APawn* Pawn = Hologram->GetConstructionInstigator();
		return Pawn && Pawn->IsLocallyControlled();
	}
}

bool FCurvedBeamsHints::FindOriginal()
{
	const FString Language = FInternationalization::Get().GetCurrentLanguage()->GetName();
	if (Language == OriginalLanguage)
	{
		return !Original.IsEmpty();
	}
	OriginalLanguage = Language;
	Original.Reset();

	const FTextId HintId(HintNamespace, HintKey);
	for (const FString& Culture : FInternationalization::Get().GetCurrentLanguage()->GetPrioritizedParentCultureNames())
	{
		FTextLocalizationResource Resource;
		if (!Resource.LoadFromFile(FPaths::ProjectContentDir() / FString::Printf(TEXT("Localization/AllStringTables/%s/AllStringTables.locres"), *Culture), 0))
		{
			continue;
		}
		if (const FTextLocalizationResource::FEntry* Entry = Resource.Entries.Find(HintId))
		{
			if (Entry->LocalizedString.IsValid())
			{
				Original = *Entry->LocalizedString;
				SourceStringHash = Entry->SourceStringHash;
				break;
			}
		}
	}
	if (Original.IsEmpty())
	{
		UE_LOG(LogCurvedBeams, Warning, TEXT("Scroll wheel hint text not found for language %s: key hints keep the game's text"), *Language);
	}
	return !Original.IsEmpty();
}

void FCurvedBeamsHints::ApplyText(const FString& Text)
{
	FTextLocalizationResource Override;
	Override.AddEntry(HintNamespace, HintKey, SourceStringHash, Text, 0);
	FTextLocalizationManager::Get().UpdateFromLocalizationResource(Override);
}

void FCurvedBeamsHints::SetScrollHint(const AFGHologram* Hologram, ECurvedBeamsScrollHint Hint)
{
	if (!IsLocalHologram(Hologram) || Hint == CurrentHint || !FindOriginal())
	{
		return;
	}
	ApplyText(Hint == ECurvedBeamsScrollHint::Vanilla ? Original : GetHintText(Hint));
	CurrentHint = Hint;
	HintHologram = Hologram;
	UFGBlueprintFunctionLibrary::NotifyKeyHintsChanged(const_cast<AFGHologram*>(Hologram));

	if (Hint != ECurvedBeamsScrollHint::Vanilla && !TickerHandle.IsValid())
	{
		TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&FCurvedBeamsHints::CheckHologram), 0.5f);
	}
}

bool FCurvedBeamsHints::CheckHologram(float DeltaTime)
{
	if (CurrentHint == ECurvedBeamsScrollHint::Vanilla)
	{
		TickerHandle.Reset();
		return false;
	}
	if (!HintHologram.IsValid())
	{
		ApplyText(Original);
		CurrentHint = ECurvedBeamsScrollHint::Vanilla;
		TickerHandle.Reset();
		return false;
	}
	return true;
}
