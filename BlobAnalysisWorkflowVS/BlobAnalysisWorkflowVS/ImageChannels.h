#pragma once

#include "HalconCpp.h"

enum class ImageChannel
{
    Gray = 0,
    Red,
    Green,
    Blue,
    Hue,
    Saturation,
    Value
};

// 从原图生成并缓存灰度、RGB 与 HSV 通道。
class ImageChannels
{
public:
    static constexpr int ChannelCount = 7;

    ImageChannels() = default;

    void build(const HalconCpp::HObject& image);
    void clear();

    bool isBuilt() const;
    bool supports(ImageChannel channel) const;
    const HalconCpp::HObject& channel(ImageChannel channel) const;

private:
    HalconCpp::HObject m_gray;
    HalconCpp::HObject m_red;
    HalconCpp::HObject m_green;
    HalconCpp::HObject m_blue;
    HalconCpp::HObject m_hue;
    HalconCpp::HObject m_saturation;
    HalconCpp::HObject m_value;

    bool m_built = false;
    bool m_color = false;
};
