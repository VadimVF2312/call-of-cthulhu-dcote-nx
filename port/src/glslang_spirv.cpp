// HLSL to SPIR-V for the Vulkan renderer, as gpu/spirv.cpp does it with DXC on Windows: here with glslang, which is
// linked in. Both number the interface between the stages in declaration order, which the renderer builds on.
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>

#include <d3dcompiler.h>

#include <cstring>
#include <mutex>
#include <vector>

#include "gpu/spirv.h"

using Microsoft::WRL::ComPtr;

namespace gpu {

ComPtr<ID3DBlob> CompileSpirv(const std::string& src, const std::string& entry, const std::string& profile,
                              std::string& errors) {
    static std::once_flag init;
    std::call_once(init, [] { glslang::InitializeProcess(); });
    EShLanguage lang = profile[0] == 'v' ? EShLangVertex : profile[0] == 'g' ? EShLangGeometry : EShLangFragment;
    glslang::TShader sh(lang);
    const char* text = src.c_str();
    sh.setStrings(&text, 1);
    // every module's entry point is main, whatever the HLSL calls it
    sh.setEntryPoint("main");
    sh.setSourceEntryPoint(entry.c_str());
    sh.setEnvInput(glslang::EShSourceHlsl, lang, glslang::EShClientVulkan, 100);
    sh.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_2);
    sh.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_5);
    sh.setHlslIoMapping(true);
    sh.setAutoMapLocations(true);
    sh.setShiftBinding(glslang::EResTexture, kSpirvTextureBinding);
    sh.setShiftBinding(glslang::EResSampler, kSpirvSamplerBinding);
    auto messages = EShMessages(EShMsgSpvRules | EShMsgVulkanRules | EShMsgReadHlsl | EShMsgHlslOffsets);
    if (!sh.parse(GetDefaultResources(), 100, false, messages)) {
        errors = sh.getInfoLog();
        return nullptr;
    }
    glslang::TProgram prog;
    prog.addShader(&sh);
    if (!prog.link(messages) || !prog.mapIO()) {
        errors = prog.getInfoLog();
        return nullptr;
    }
    std::vector<unsigned> words;
    glslang::SpvOptions opt;
    opt.disableOptimizer = true;
    glslang::GlslangToSpv(*prog.getIntermediate(lang), words, &opt);
    ComPtr<ID3DBlob> code;
    if (words.empty() || FAILED(D3DCreateBlob(words.size() * 4, &code))) {
        errors = "no SPIR-V out";
        return nullptr;
    }
    std::memcpy(code->GetBufferPointer(), words.data(), words.size() * 4);
    return code;
}

}  // namespace gpu
