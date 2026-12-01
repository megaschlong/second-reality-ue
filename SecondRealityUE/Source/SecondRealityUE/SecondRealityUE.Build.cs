using UnrealBuildTool;

public class SecondRealityUE : ModuleRules
{
	public SecondRealityUE(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"RenderCore",
			"RHI",
			"ProceduralMeshComponent",
			"ImageWrapper",
			"AudioMixer"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});
	}
}
