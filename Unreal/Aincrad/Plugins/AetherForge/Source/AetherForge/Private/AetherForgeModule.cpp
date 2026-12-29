#include "AetherForge.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"
#include "Modules/ModuleManager.h"

#if WITH_EDITOR
void CloseAetherForgePreview();
#endif
class FAetherForgeModule final:public IModuleInterface
{
public:
    void ShutdownModule() override {
#if WITH_EDITOR
        CloseAetherForgePreview();
#endif
    }
    void StartupModule() override {
        const TSharedPtr<IPlugin> Plugin=IPluginManager::Get().FindPlugin(TEXT("AetherForge"));
        if(Plugin.IsValid())AddShaderSourceDirectoryMapping(TEXT("/AetherForge"),FPaths::Combine(Plugin->GetBaseDir(),TEXT("Shaders")));
    }
};
IMPLEMENT_MODULE(FAetherForgeModule,AetherForge)
