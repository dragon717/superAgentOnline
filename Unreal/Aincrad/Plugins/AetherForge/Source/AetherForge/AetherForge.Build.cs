using System.IO;
using UnrealBuildTool;

public class AetherForge : ModuleRules
{
    public AetherForge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        CppStandard = CppStandardVersion.Cpp20;
        FPSemantics = FPSemanticsMode.Precise;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "GeometryCore", "GeometryFramework", "RenderCore", "RHI" });
        PrivateDependencyModuleNames.AddRange(new[] { "Projects", "Renderer" });
        PublicIncludePaths.Add(Path.Combine(PluginDirectory, "CoreLib", "include"));
        PrivateIncludePaths.Add(Path.Combine(PluginDirectory, "CoreLib", "src"));
        PrivateIncludePaths.Add(Path.Combine(PluginDirectory, "Examples"));
        string PatternRoot = Path.GetFullPath(Path.Combine(PluginDirectory,"..","..","Source","Aincrad","Wear"));
        PrivateIncludePaths.Add(PatternRoot);
        foreach (string FileName in Directory.GetFiles(Path.Combine(PatternRoot,"A02")))
            ExternalDependencies.Add(FileName);
        if (Target.Architecture == UnrealArch.Arm64)
        {
            PrivateDefinitions.Add("AF_NEON_BACKEND=1");
        }
        foreach (string Source in Directory.GetFiles(Path.Combine(PluginDirectory, "CoreLib"), "*", SearchOption.AllDirectories))
        {
            ExternalDependencies.Add(Source);
        }
        foreach (string Recipe in Directory.GetFiles(Path.Combine(PluginDirectory,"Examples"), "*.h"))
            ExternalDependencies.Add(Recipe);
    }
}
