using UnrealBuildTool;

public class TransformMathEditor : ModuleRules
{
	public TransformMathEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "InputCore", "ApplicationCore", "UnrealEd", "PropertyEditor", "DetailCustomizations", "WorkspaceMenuStructure" });
	}
}
