#pragma once

#include <Tempest/Attachment>
#include <Tempest/CommandBuffer>
#include <Tempest/Encoder>
#include <Tempest/StorageImage>
#include <Tempest/Vec>
#include <Tempest/ZBuffer>

#include <memory>
#include <string>
#include <vector>

#include "game/constants.h"

// NVIDIA DLSS super resolution, Vulkan only; inactive in builds without the NGX SDK
class Dlss final {
  public:
    Dlss();
    ~Dlss();

    struct Inputs {
      const Tempest::Attachment*   color    = nullptr;
      const Tempest::ZBuffer*      depth    = nullptr;
      const Tempest::StorageImage* motion   = nullptr; // UV units, current to previous frame
      const Tempest::StorageImage* reactive = nullptr;
      Tempest::StorageImage*       output   = nullptr;
      Tempest::Vec2                jitter;             // render pixels
      bool                         reset    = false;
      };

    static void   requiredExtensions(std::vector<std::string>& instance, std::vector<std::string>& device);

    bool          isSupported() const;
    Tempest::Size renderSize(Tempest::Size output, DlssMode mode) const;
    void          evaluate(Tempest::Encoder<Tempest::CommandBuffer>& cmd, DlssMode mode, const Inputs& in);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
  };
