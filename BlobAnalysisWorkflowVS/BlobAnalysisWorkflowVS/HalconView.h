#pragma once

#include <QColor>
#include <QStringList>
#include <QWidget>
#include <vector>

#include "HalconCpp.h"

class QResizeEvent;
class QShowEvent;

// HALCON 窗口封装：负责把 HALCON 窗口嵌入 Qt 控件，并完成图像、区域、中心点和文字的叠加显示。
class HalconView : public QWidget
{
public:
    explicit HalconView(QWidget* parent = nullptr);
    ~HalconView() override;

    HalconCpp::HObject readImage(const QString& path) const;

    void showImage(const HalconCpp::HObject& image);
    void clearView();

    void showRegions(const HalconCpp::HObject& regions, bool filled, const QColor& color);
    void showCenters(const std::vector<double>& rows,
                     const std::vector<double>& columns,
                     double size,
                     const QColor& color);
    void showSummary(const QStringList& lines);

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void ensureWindow();
    void requireWindow();
    void configureWindow();
    void syncWindowExtents();
    int textWidth(const QString& text) const;
    QStringList wrapLines(const QStringList& lines, int maxWidth) const;

    HalconCpp::HTuple m_window;
    bool m_windowValid = false;
};
