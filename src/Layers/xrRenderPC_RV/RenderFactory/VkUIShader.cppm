module;
#include <vulkan_main.hpp>
#include <FS.h>
#include <LocatorAPI.h>
#include <UIShader.h>
#include <glm_main.hpp>

export module RenderFactory.UIShader;
import RenderFactory.RenderDeviceRender;
import RV.ResourceManager;
import xr.Core;
import RV.Utils;
import RV.HW;
import xr.RV;

// TODO: use json for default pipeline configs.
// TODO: use ktx2 metadata for storing the framerate.
// TODO: fix framerate
static constexpr uint32_t animationSpeed = 3;
export class vkUIShader : public IUIShader {
  friend class vkDebugRender;

public:
  virtual ~vkUIShader() { ; }
  virtual void Copy(IUIShader &_in);
  virtual void create(LPCSTR sh, LPCSTR tex = 0);
  virtual bool inited() { return isInited; }
  virtual void destroy();

  auto OnFrame() -> void;

  bool isAnimation;
  uint32_t framerate;
  uint32_t frame{0};
  uint32_t textureLayer{0};

  bool isInited{false};
  std::shared_ptr<RV::Resources::RenderPass> renderPass;
  std::shared_ptr<RV::Resources::Texture> texture;
  std::string shaderName;
  std::string textureName;
};

static constexpr std::string defaultShader = "hud/default";
static constexpr std::string errorTexture = "error_tex";
static constexpr RV::Resources::RenderPass::PipelineConfig defaultPipelineConfig{
    .blend = RV::Resources::RenderPass::PipelineBlend::None,
    .zTest = false,
    .zWrite = false,
};
// TODO: remove when RV::CreateRenderPass presets will be implemented
static const std::map<std::string_view, RV::Resources::RenderPass::PipelineConfig> uiConfigMap{
    {"hud\\default",
     {.blend = RV::Resources::RenderPass::PipelineBlend::AlphaBlend, .zTest = false, .zWrite = false}},
    {"hud\\cursor",
     {.blend = RV::Resources::RenderPass::PipelineBlend::AlphaBlend, .zTest = false, .zWrite = false}},
    {"effects\\wallmark",
     {.blend = RV::Resources::RenderPass::PipelineBlend::Addictive, .zTest = true, .zWrite = false}},
};

void vkUIShader::Copy(IUIShader &_in) { *this = *((vkUIShader *)&_in); }

auto vkUIShader::OnFrame() -> void {
  if (!isAnimation)
    return;

  frame++;

  if (frame == framerate) {
    textureLayer++;
    textureLayer = textureLayer % texture->data.layersCount;
  }

  frame = frame % framerate;
}

void vkUIShader::create(LPCSTR sh, LPCSTR tex) {
  if (auto rp = RImplementation.GetRenderPass(sh); rp) {
    renderPass = rp;
  } else {
    DescriptorLayoutBuilder layoutBuilder;
    layoutBuilder.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER);

    RV::Resources::RenderPass::PipelineInput pipelineInput = {
        .descriptorLayouts =
            {
                layoutBuilder.build(HW.device, VK_SHADER_STAGE_FRAGMENT_BIT),
            },
        .pcRanges = {
            VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
                                .offset = 0,
                                .size = sizeof(GPU_UIPC)},
        }};

    RV::Resources::RenderPass::PipelineConfig config;

    if (auto configItt = uiConfigMap.find(sh); configItt != uiConfigMap.end()) {
      config = configItt->second;
    } else {
      Msg("[RV][ERR]: Found no optimal blenging for the shader: %s", sh);
      config = {
          .blend = RV::Resources::RenderPass::PipelineBlend::AlphaBlend,
          .zTest = false,
          .zWrite = false,
      };
    }
    auto shader = RImplementation.CreateShader(sh);
    if (!shader->isLoaded) {
      Msg("[RV][ERR]: failed to found shader %s", sh);
      return;
    }

    renderPass =
        RImplementation.CreateRenderPass(sh, shader, pipelineInput, config);

    // TODO: move to RV::CreateTexture
    // check if it's an animation
    std::fs::path texPath;
    if (FS.exist(texPath, "$game_textures$", tex, ".seq")) {
      char buffer[256];
      IReader *_fs = FS.r_open(texPath.c_str());

      _fs->r_string(buffer, sizeof(buffer));
      auto fps = atoi(buffer);

      this->framerate = animationSpeed; // 1000 / fps;
      this->isAnimation = true;
      FS.r_close(_fs);
    }

    if (!renderPass->isLoaded) {
      Msg("[RV][ERR]: RenderPass not created: %s. Using default", sh);
      auto ds = RImplementation.CreateShader(defaultShader);
      renderPass = RImplementation.CreateRenderPass(
          defaultShader, ds, pipelineInput, defaultPipelineConfig);
      if (!renderPass)
        Msg("[RV][ERR]: Default shader fault too. Stange.");
    }
  }

  texture = RImplementation.CreateTexture(tex);

  if (!texture->isLoaded) {
    Msg("[RV][ERR]: Texture not created: %s. Using default", tex);
    // TODO: std::string
    texture = RImplementation.CreateTexture(std::string(errorTexture));
  }

  shaderName = sh;
  textureName = tex;
  isInited = true;
}

void vkUIShader::destroy() {}
