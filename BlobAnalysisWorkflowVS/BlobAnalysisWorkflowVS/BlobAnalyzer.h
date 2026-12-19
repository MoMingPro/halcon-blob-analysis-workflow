#pragma once

#include <vector>

#include "HalconCpp.h"

enum class MorphologyOperation
{
    OpenCircle,
    OpenRectangle,
    CloseCircle,
    CloseRectangle
};

struct BlobSettings
{
    int minGray = 0;
    int maxGray = 255;
    double minArea = 0.0;
    double maxArea = 0.0; // 0 表示不限制上限
    bool fillHoles = false;
    std::vector<MorphologyOperation> morphology;
};

struct BlobResult
{
    HalconCpp::HObject regions;
    std::vector<double> areas;
    std::vector<double> rows;
    std::vector<double> columns;

    int count() const { return static_cast<int>(areas.size()); }
};

class BlobAnalyzer
{
public:
    // 完成整条流程：阈值分割 -> 形态学 -> 连通域 -> 面积筛选 -> 孔洞填充 -> 特征统计。
    static BlobResult analyze(const HalconCpp::HObject& image, const BlobSettings& settings);
};
