#include "CurvedBeams.h"
#include "CurvedBeamsConfig.h"
#include "CurvedBeamsHooks.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogCurvedBeams);

void FCurvedBeamsModule::StartupModule()
{
	// Hooks only make sense in the real game: in the editor the FactoryGame functions are empty stubs.
#if !WITH_EDITOR
	FCurvedBeamsHooks::Register();

	// The mod's settings (Mods > Configuration), for game instances started from now on and any already running
	FWorldDelegates::OnStartGameInstance.AddLambda([](UGameInstance* GameInstance)
	{
		UCurvedBeamsConfig::RegisterFor(GameInstance);
	});
	if (GEngine)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UCurvedBeamsConfig::RegisterFor(Context.OwningGameInstance);
		}
	}
#endif
}

void FCurvedBeamsModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FCurvedBeamsModule, CurvedBeams)
