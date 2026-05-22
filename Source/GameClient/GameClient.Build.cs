using System.IO;
using UnrealBuildTool;

public class GameClient : ModuleRules
{
    public GameClient(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
            "Sockets", "Networking"
        });

        PrivateDependencyModuleNames.AddRange(new string[] { });

        // ── Protobuf ThirdParty ───────────────────────────────────────────────
        string ThirdPartyDir = Path.Combine(ModuleDirectory, "..", "ThirdParty", "protobuf");
        string IncludeDir    = Path.Combine(ThirdPartyDir, "include");
        string LibDir        = Path.Combine(ThirdPartyDir, "lib", "Mac");

        PublicIncludePaths.Add(IncludeDir);

        // protobuf must be linked first — it references abseil symbols
        PublicAdditionalLibraries.Add(Path.Combine(LibDir, "libprotobuf.a"));
        PublicAdditionalLibraries.Add(Path.Combine(LibDir, "libutf8_range.a"));
        PublicAdditionalLibraries.Add(Path.Combine(LibDir, "libutf8_validity.a"));

        // abseil libs
        foreach (string lib in Directory.GetFiles(LibDir, "libabsl_*.a"))
        {
            PublicAdditionalLibraries.Add(lib);
        }

        // Protobuf / abseil build flags
        PublicDefinitions.Add("PROTOBUF_USE_DLLS=0");
        PublicDefinitions.Add("PROTOBUF_ENABLE_DEBUG_LOGGING_MAY_LEAK_PII=0");
        PublicDefinitions.Add("GOOGLE_PROTOBUF_NO_RTTI=0");
        bEnableExceptions = true;
        bUseUnity = false;
        CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;

        if (Target.Platform == UnrealTargetPlatform.Mac)
        {
            PublicDefinitions.Add("ABSL_HAVE_STD_IS_TRIVIALLY_RELOCATABLE=1");
        }
    }
}
