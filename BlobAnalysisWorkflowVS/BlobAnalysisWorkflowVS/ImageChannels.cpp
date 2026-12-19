#include "ImageChannels.h"

#include <stdexcept>

using namespace HalconCpp;

void ImageChannels::build(const HObject& image)
{
    clear();

    HTuple channelCount;
    CountChannels(image, &channelCount);
    const Hlong channels = channelCount[0].L();

    if (channels == 1)
    {
        m_gray = image;
        m_color = false;
        m_built = true;
        return;
    }

    if (channels != 3)
    {
        throw std::runtime_error(
            "仅支持单通道灰度图或三通道彩色图。");
    }

    Rgb1ToGray(image, &m_gray);
    Decompose3(image, &m_red, &m_green, &m_blue);
    TransFromRgb(m_red, m_green, m_blue, &m_hue, &m_saturation, &m_value, "hsv");

    m_color = true;
    m_built = true;
}

void ImageChannels::clear()
{
    m_gray.Clear();
    m_red.Clear();
    m_green.Clear();
    m_blue.Clear();
    m_hue.Clear();
    m_saturation.Clear();
    m_value.Clear();
    m_built = false;
    m_color = false;
}

bool ImageChannels::isBuilt() const
{
    return m_built;
}

bool ImageChannels::supports(ImageChannel channel) const
{
    if (!m_built)
        return false;
    if (channel == ImageChannel::Gray)
        return true;
    return m_color;
}

const HObject& ImageChannels::channel(ImageChannel channel) const
{
    if (!supports(channel))
        throw std::logic_error("该通道不可用。");

    switch (channel)
    {
    case ImageChannel::Gray:
        return m_gray;
    case ImageChannel::Red:
        return m_red;
    case ImageChannel::Green:
        return m_green;
    case ImageChannel::Blue:
        return m_blue;
    case ImageChannel::Hue:
        return m_hue;
    case ImageChannel::Saturation:
        return m_saturation;
    case ImageChannel::Value:
        return m_value;
    }

    throw std::logic_error("未知图像通道。");
}
