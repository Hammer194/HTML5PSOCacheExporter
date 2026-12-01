using System.IO;
using UnrealBuildTool;

public class HTML5PSOCacheExporter : ModuleRules
{
	public HTML5PSOCacheExporter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core"
		});

		// Strip runtime dependencies in Shipping builds to minimize binary size
		if (Target.Platform == UnrealTargetPlatform.HTML5 && Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"CoreUObject",
				"Engine",
				"RHI"
			});
		}
	}
}