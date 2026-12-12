#include "CurvedBeams.h"
#include "CurvedBeamsHooks.h"

DEFINE_LOG_CATEGORY(LogCurvedBeams);

void FCurvedBeamsModule::StartupModule()
{
	// Hooks only make sense in the real game: in the editor the FactoryGame functions are empty stubs.
#if !WITH_EDITOR
	FCurvedBeamsHooks::Register();
#endif
}

void FCurvedBeamsModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FCurvedBeamsModule, CurvedBeams)
