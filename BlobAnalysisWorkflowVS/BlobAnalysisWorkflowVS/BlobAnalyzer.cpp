#include "BlobAnalyzer.h"

#include <algorithm>
#include <numeric>

using namespace HalconCpp;

namespace
{
bool hasNonEmptyRegion(const HObject& regions)
{
    HTuple area;
    HTuple row;
    HTuple column;
    AreaCenter(regions, &area, &row, &column);

    for (Hlong i = 0; i < area.TupleLength(); ++i)
    {
        if (area[i].D() > 0.0)
            return true;
    }
    return false;
}

void applyMorphology(const HObject& input, MorphologyOperation operation, HObject* output)
{
    switch (operation)
    {
    case MorphologyOperation::OpenCircle:
        OpeningCircle(input, output, 3.0);
        break;
    case MorphologyOperation::OpenRectangle:
        OpeningRectangle1(input, output, 3, 3);
        break;
    case MorphologyOperation::CloseCircle:
        ClosingCircle(input, output, 3.0);
        break;
    case MorphologyOperation::CloseRectangle:
        ClosingRectangle1(input, output, 3, 3);
        break;
    }
}
}

BlobResult BlobAnalyzer::analyze(const HObject& image, const BlobSettings& settings)
{
    BlobResult result;

    const HTuple minGray = settings.minGray;
    const HTuple maxGray = settings.maxGray;

    HObject mask;

    Threshold(image, &mask, minGray, maxGray);

    if (!hasNonEmptyRegion(mask))
        return result;

    // 形态学处理作用在二值区域上，开/闭运算分别包含完整的腐蚀与膨胀过程。
    for (const MorphologyOperation operation : settings.morphology)
    {
        HObject next;
        applyMorphology(mask, operation, &next);
        mask = next;
        if (!hasNonEmptyRegion(mask))
            return result;
    }

    HObject connected;
    Connection(mask, &connected);
    if (!hasNonEmptyRegion(connected))
        return result;

    const double minArea = std::max(0.0, settings.minArea);
    const double maxArea = settings.maxArea > 0.0
        ? settings.maxArea
        : 1.0e15;
    const double effectiveMaxArea = std::max(minArea, maxArea);

    HObject selected;
    SelectShape(
        connected,
        &selected,
        "area",
        "and",
        HTuple(minArea),
        HTuple(effectiveMaxArea));

    if (!hasNonEmptyRegion(selected))
        return result;

    HObject finalRegions = selected;
    if (settings.fillHoles)
    {
        HObject filled;
        FillUp(selected, &filled);
        finalRegions = filled;
    }

    if (!hasNonEmptyRegion(finalRegions))
        return result;

    HTuple areaTuple;
    HTuple rowTuple;
    HTuple columnTuple;
    AreaCenter(finalRegions, &areaTuple, &rowTuple, &columnTuple);

    const Hlong count = areaTuple.TupleLength();
    result.areas.reserve(static_cast<size_t>(count));
    result.rows.reserve(static_cast<size_t>(count));
    result.columns.reserve(static_cast<size_t>(count));

    for (Hlong i = 0; i < count; ++i)
    {
        const double area = areaTuple[i].D();
        if (area <= 0.0)
            continue;

        result.areas.push_back(area);
        result.rows.push_back(rowTuple[i].D());
        result.columns.push_back(columnTuple[i].D());
    }

    if (result.areas.empty())
        return BlobResult{};

    // 面积列表按从小到大展示；中心和面积保持相同的排序。
    std::vector<size_t> order(result.areas.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&result](size_t left, size_t right) {
        return result.areas[left] < result.areas[right];
    });

    std::vector<double> sortedAreas;
    std::vector<double> sortedRows;
    std::vector<double> sortedColumns;
    sortedAreas.reserve(order.size());
    sortedRows.reserve(order.size());
    sortedColumns.reserve(order.size());

    for (const size_t index : order)
    {
        sortedAreas.push_back(result.areas[index]);
        sortedRows.push_back(result.rows[index]);
        sortedColumns.push_back(result.columns[index]);
    }

    result.areas = std::move(sortedAreas);
    result.rows = std::move(sortedRows);
    result.columns = std::move(sortedColumns);
    result.regions = finalRegions;

    return result;
}
