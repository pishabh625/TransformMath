#include "Modules/ModuleManager.h"
#include "Framework/Docking/TabManager.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "Widgets/Docking/SDockTab.h"
#include "STransformMathPanel.h"
#include "TransformMathDetailsHook.h"

#define LOCTEXT_NAMESPACE "TransformMath"

class FTransformMathEditorModule : public IModuleInterface
{
	static inline const FName TabName = "TransformMath";

	virtual void StartupModule() override
	{
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
		{
			return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(STransformMathPanel) ];
		}))
		.SetDisplayName(LOCTEXT("TabTitle", "Transform Math"))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsMiscCategory());
		TransformMathDetailsHook::Register();
	}

	virtual void ShutdownModule() override
	{
		TransformMathDetailsHook::Unregister();
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
	}
};

IMPLEMENT_MODULE(FTransformMathEditorModule, TransformMathEditor)

#undef LOCTEXT_NAMESPACE
