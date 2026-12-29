#include "dlss.h"

#include <Tempest/Device>
#include <Tempest/Log>

#include "resources.h"

#if defined(OPENGOTHIC_WITH_DLSS)
#include <vulkan/vulkan.h>
#include <nvsdk_ngx_vk.h>
#include <nvsdk_ngx_helpers.h>
#include <nvsdk_ngx_helpers_vk.h>
#endif

using namespace Tempest;

#if defined(OPENGOTHIC_WITH_DLSS)
// random GUID, NGX asks custom engines for a project id instead of an NVIDIA application id
static const char* ProjectId = "4f0c6b3e-8a51-4d2b-9e77-2c1d5a9b6e10";

static void NVSDK_CONV ngxLog(const char* message, NVSDK_NGX_Logging_Level, NVSDK_NGX_Feature) {
  Log::i("NGX: ", message);
  }

static NVSDK_NGX_PerfQuality_Value toNgx(DlssMode m) {
  switch(m) {
    case DlssMode::Off:
    case DlssMode::Dlaa:             return NVSDK_NGX_PerfQuality_Value_DLAA;
    case DlssMode::Quality:          return NVSDK_NGX_PerfQuality_Value_MaxQuality;
    case DlssMode::Balanced:         return NVSDK_NGX_PerfQuality_Value_Balanced;
    case DlssMode::Performance:      return NVSDK_NGX_PerfQuality_Value_MaxPerf;
    case DlssMode::UltraPerformance: return NVSDK_NGX_PerfQuality_Value_UltraPerformance;
    }
  return NVSDK_NGX_PerfQuality_Value_DLAA;
  }

static NVSDK_NGX_Resource_VK toResource(const Texture2d& t, bool depth, bool readWrite) {
  const auto img   = Resources::device().nativeImage(t);
  const auto range = VkImageSubresourceRange{VkImageAspectFlags(depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT), 0, 1, 0, 1};
  return NVSDK_NGX_Create_ImageView_Resource_VK(VkImageView(img.view), VkImage(img.image), range, VkFormat(img.format),
                                                uint32_t(t.w()), uint32_t(t.h()), readWrite);
  }

struct Dlss::Impl {
  Impl() {
    const auto h = Resources::device().nativeHandles();
    if(h.device==nullptr)
      return;
    device = VkDevice(h.device);

    NVSDK_NGX_FeatureCommonInfo info = {};
    info.LoggingInfo.LoggingCallback     = ngxLog;
    info.LoggingInfo.MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF;

    auto ret = NVSDK_NGX_VULKAN_Init_with_ProjectID(ProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, "1.0", L".",
                                                    VkInstance(h.instance), VkPhysicalDevice(h.physicalDevice), device,
                                                    PFN_vkGetInstanceProcAddr(h.getInstanceProcAddr),
                                                    PFN_vkGetDeviceProcAddr(h.getDeviceProcAddr), &info);
    if(NVSDK_NGX_FAILED(ret)) {
      Log::i("DLSS: NGX init failed (", uint32_t(ret), ")");
      device = VK_NULL_HANDLE;
      return;
      }
    initialized = true;

    ret = NVSDK_NGX_VULKAN_GetCapabilityParameters(&params);
    int available = 0;
    if(NVSDK_NGX_SUCCEED(ret))
      NVSDK_NGX_Parameter_GetI(params, NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    supported = available!=0;
    Log::i("DLSS: ", supported ? "available" : "not available on this GPU or driver");
    }

  ~Impl() {
    if(!initialized)
      return;
    Resources::device().waitIdle();
    if(feature!=nullptr)
      NVSDK_NGX_VULKAN_ReleaseFeature(feature);
    if(params!=nullptr)
      NVSDK_NGX_VULKAN_DestroyParameters(params);
    NVSDK_NGX_VULKAN_Shutdown1(device);
    }

  void createFeature(VkCommandBuffer cmd, Size in, Size out, DlssMode mode) {
    if(feature!=nullptr) {
      Resources::device().waitIdle();
      NVSDK_NGX_VULKAN_ReleaseFeature(feature);
      feature = nullptr;
      }
    featureIn   = in;
    featureOut  = out;
    featureMode = mode;

    NVSDK_NGX_DLSS_Create_Params cp = {};
    cp.Feature.InWidth            = uint32_t(in.w);
    cp.Feature.InHeight           = uint32_t(in.h);
    cp.Feature.InTargetWidth      = uint32_t(out.w);
    cp.Feature.InTargetHeight     = uint32_t(out.h);
    cp.Feature.InPerfQualityValue = toNgx(mode);
    cp.InFeatureCreateFlags       = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                                    NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
    const auto ret = NGX_VULKAN_CREATE_DLSS_EXT1(device, cmd, 1, 1, &feature, params, &cp);
    if(NVSDK_NGX_FAILED(ret)) {
      Log::e("DLSS: feature creation failed (", uint32_t(ret), ")");
      feature = nullptr;
      }
    }

  NVSDK_NGX_Parameter* params      = nullptr;
  NVSDK_NGX_Handle*    feature     = nullptr;
  VkDevice             device      = VK_NULL_HANDLE;
  bool                 initialized = false;
  bool                 supported   = false;
  Size                 featureIn, featureOut;
  DlssMode             featureMode = DlssMode::Off;
  };

void Dlss::requiredExtensions(std::vector<std::string>& instance, std::vector<std::string>& device) {
  unsigned int instCount = 0, devCount = 0;
  const char** instExt = nullptr;
  const char** devExt  = nullptr;
  if(NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_RequiredExtensions(&instCount, &instExt, &devCount, &devExt)))
    return;
  for(unsigned int i=0; i<instCount; ++i)
    instance.emplace_back(instExt[i]);
  for(unsigned int i=0; i<devCount; ++i) {
    // the renderer enables the promoted KHR variant, both together are invalid
    if(std::string_view(devExt[i])==VK_EXT_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)
      continue;
    device.emplace_back(devExt[i]);
    }
  }

Dlss::Dlss()
  :impl(std::make_unique<Impl>()) {
  }

Dlss::~Dlss() {
  }

bool Dlss::isSupported() const {
  return impl->supported;
  }

Size Dlss::renderSize(Size output, DlssMode mode) const {
  if(!impl->supported || mode==DlssMode::Off || mode==DlssMode::Dlaa)
    return output;

  uint32_t w = 0, h = 0, maxW = 0, maxH = 0, minW = 0, minH = 0;
  float    sharpness = 0;
  const auto ret = NGX_DLSS_GET_OPTIMAL_SETTINGS(impl->params, uint32_t(output.w), uint32_t(output.h), toNgx(mode),
                                                 &w, &h, &maxW, &maxH, &minW, &minH, &sharpness);
  if(NVSDK_NGX_FAILED(ret) || w==0 || h==0)
    return output;
  return Size(int(w), int(h));
  }

void Dlss::evaluate(Encoder<CommandBuffer>& cmd, DlssMode mode, const Inputs& in) {
  if(!impl->supported)
    return;

  const Size inSz  = in.color->size();
  const Size outSz = in.output->size();
  cmd.nativeCall([&](void* nativeCmd) {
    auto vkCmd = VkCommandBuffer(nativeCmd);
    if(impl->feature==nullptr || impl->featureIn!=inSz || impl->featureOut!=outSz || impl->featureMode!=mode)
      impl->createFeature(vkCmd, inSz, outSz, mode);
    if(impl->feature==nullptr)
      return;

    auto color    = toResource(textureCast<const Texture2d&>(*in.color),    false, false);
    auto depth    = toResource(textureCast<const Texture2d&>(*in.depth),    true,  false);
    auto motion   = toResource(textureCast<const Texture2d&>(*in.motion),   false, false);
    auto reactive = toResource(textureCast<const Texture2d&>(*in.reactive), false, false);
    auto output   = toResource(textureCast<const Texture2d&>(*in.output),   false, true);

    NVSDK_NGX_VK_DLSS_Eval_Params ep = {};
    ep.Feature.pInColor            = &color;
    ep.Feature.pInOutput           = &output;
    ep.pInDepth                    = &depth;
    ep.pInMotionVectors            = &motion;
    ep.pInBiasCurrentColorMask     = &reactive;
    ep.InJitterOffsetX             = in.jitter.x;
    ep.InJitterOffsetY             = in.jitter.y;
    ep.InRenderSubrectDimensions   = {uint32_t(inSz.w), uint32_t(inSz.h)};
    ep.InReset                     = in.reset ? 1 : 0;
    ep.InMVScaleX                  = float(inSz.w);
    ep.InMVScaleY                  = float(inSz.h);
    const auto ret = NGX_VULKAN_EVALUATE_DLSS_EXT(vkCmd, impl->feature, impl->params, &ep);
    if(NVSDK_NGX_FAILED(ret)) {
      static bool once = false;
      if(!once)
        Log::e("DLSS: evaluation failed (", uint32_t(ret), ")");
      once = true;
      }
    });
  }

#else

struct Dlss::Impl {};

void Dlss::requiredExtensions(std::vector<std::string>&, std::vector<std::string>&) {
  }

Dlss::Dlss() {
  }

Dlss::~Dlss() {
  }

bool Dlss::isSupported() const {
  return false;
  }

Size Dlss::renderSize(Size output, DlssMode) const {
  return output;
  }

void Dlss::evaluate(Encoder<CommandBuffer>&, DlssMode, const Inputs&) {
  }

#endif
