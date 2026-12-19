#include "HalconView.h"

#include <QDebug>
#include <QDir>
#include <QResizeEvent>
#include <QShowEvent>

#include <cmath>
#include <stdexcept>

using namespace HalconCpp;

namespace
{
HTuple toHtuple(const QString& text)
{
    const QByteArray bytes = text.toLocal8Bit();
    return HTuple(bytes.constData());
}

QString colorName(const QColor& color)
{
    return color.name(QColor::HexRgb);
}
}

HalconView::HalconView(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_NativeWindow, true);
    setMinimumSize(420, 300);
    setObjectName(QStringLiteral("halconView"));
}

HalconView::~HalconView()
{
    if (m_windowValid)
    {
        try
        {
            CloseWindow(m_window);
        }
        catch (...)
        {
        }
        m_windowValid = false;
    }
}

HObject HalconView::readImage(const QString& path) const
{
    HObject image;
    const QString nativePath = QDir::toNativeSeparators(path);
    ReadImage(&image, toHtuple(nativePath));
    return image;
}

void HalconView::ensureWindow()
{
    if (m_windowValid)
        return;

    const qreal ratio = devicePixelRatioF();
    const int pixelWidth = qMax(1, qRound(width() * ratio));
    const int pixelHeight = qMax(1, qRound(height() * ratio));
    const Hlong parentHandle = static_cast<Hlong>(winId());

    try
    {
        OpenWindow(
            0,
            0,
            pixelWidth,
            pixelHeight,
            parentHandle,
            "visible",
            "",
            &m_window);
        m_windowValid = true;
        configureWindow();
        syncWindowExtents();
    }
    catch (const HException& exception)
    {
        m_windowValid = false;
        qWarning() << "Unable to create HALCON window:" << exception.ErrorMessage().Text();
    }
}

void HalconView::requireWindow()
{
    ensureWindow();
    if (!m_windowValid)
        throw std::runtime_error("HALCON 显示窗口初始化失败。");
}

void HalconView::configureWindow()
{
    try
    {
        SetWindowParam(m_window, "background_color", "black");
    }
    catch (...)
    {
    }

    try
    {
        SetFont(m_window, "-Consolas-14-*-0-*-*-1-");
    }
    catch (...)
    {
    }

    SetDraw(m_window, "margin");
    SetColor(m_window, "#16a34a");
    SetLineWidth(m_window, 4);
}

void HalconView::syncWindowExtents()
{
    if (!m_windowValid)
        return;

    const qreal ratio = devicePixelRatioF();
    const int pixelWidth = qMax(1, qRound(width() * ratio));
    const int pixelHeight = qMax(1, qRound(height() * ratio));

    try
    {
        SetWindowExtents(m_window, 0, 0, pixelWidth, pixelHeight);
    }
    catch (const HException& exception)
    {
        qWarning() << "Unable to resize HALCON window:" << exception.ErrorMessage().Text();
    }
}

void HalconView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    ensureWindow();
    syncWindowExtents();
}

void HalconView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_windowValid)
        syncWindowExtents();
}

void HalconView::showImage(const HObject& image)
{
    requireWindow();

    ClearWindow(m_window);

    HTuple width;
    HTuple height;
    GetImageSize(image, &width, &height);

    SetPart(m_window, 0, 0, height - 1, width - 1);
    SetDraw(m_window, "margin");
    SetColor(m_window, "#16a34a");
    SetLineWidth(m_window, 4);
    DispObj(image, m_window);
}

void HalconView::clearView()
{
    if (!m_windowValid)
        return;

    try
    {
        ClearWindow(m_window);
    }
    catch (const HException& exception)
    {
        qWarning() << "Unable to clear HALCON window:" << exception.ErrorMessage().Text();
    }
}

void HalconView::showRegions(const HObject& regions, bool filled, const QColor& color)
{
    requireWindow();

    SetColor(m_window, toHtuple(colorName(color)));
    SetLineWidth(m_window, 4);
    SetDraw(m_window, filled ? "fill" : "margin");
    DispObj(regions, m_window);
    SetDraw(m_window, "margin");
}

void HalconView::showCenters(const std::vector<double>& rows,
                             const std::vector<double>& columns,
                             double size,
                             const QColor& color)
{
    requireWindow();

    if (rows.empty() || rows.size() != columns.size())
        return;

    const Hlong count = static_cast<Hlong>(rows.size());
    std::vector<double> rowValues = rows;
    std::vector<double> columnValues = columns;

    const HTuple rowTuple(rowValues.data(), count);
    const HTuple columnTuple(columnValues.data(), count);

    SetColor(m_window, toHtuple(colorName(color)));
    SetLineWidth(m_window, 3);
    DispCross(m_window, rowTuple, columnTuple, size, 0);
}

void HalconView::showSummary(const QStringList& lines)
{
    requireWindow();

    if (lines.isEmpty())
        return;

    HTuple windowRow;
    HTuple windowColumn;
    HTuple windowWidthTuple;
    HTuple windowHeightTuple;
    GetWindowExtents(
        m_window,
        &windowRow,
        &windowColumn,
        &windowWidthTuple,
        &windowHeightTuple);

    const int windowWidth = static_cast<int>(windowWidthTuple[0].L());
    const int windowHeight = static_cast<int>(windowHeightTuple[0].L());
    if (windowWidth < 80 || windowHeight < 40)
        return;

    const int margin = 12;
    const int padding = 8;
    const int maxTextWidth = qMax(40, windowWidth - 2 * margin - 2 * padding);
    const QStringList wrapped = wrapLines(lines, maxTextWidth);

    HTuple maxAscent;
    HTuple maxDescent;
    HTuple maxWidth;
    HTuple maxHeight;
    GetFontExtents(m_window, &maxAscent, &maxDescent, &maxWidth, &maxHeight);

    const int lineHeight = qMax(
        1,
        static_cast<int>(std::ceil(maxHeight[0].D())) + 3);

    int textBoxWidth = 0;
    for (const QString& line : wrapped)
        textBoxWidth = qMax(textBoxWidth, textWidth(line));

    const int boxWidth = qMin(
        windowWidth - 2 * margin,
        textBoxWidth + 2 * padding);
    const int boxHeight = static_cast<int>(wrapped.size()) * lineHeight + 2 * padding;

    HTuple oldRow1;
    HTuple oldColumn1;
    HTuple oldRow2;
    HTuple oldColumn2;
    GetPart(m_window, &oldRow1, &oldColumn1, &oldRow2, &oldColumn2);

    SetPart(m_window, 0, 0, windowHeight - 1, windowWidth - 1);

    SetColor(m_window, "#f8fafc");
    SetDraw(m_window, "fill");
    DispRectangle1(
        m_window,
        margin,
        margin,
        margin + boxHeight,
        margin + boxWidth);

    SetColor(m_window, "#94a3b8");
    SetDraw(m_window, "margin");
    SetLineWidth(m_window, 1);
    DispRectangle1(
        m_window,
        margin,
        margin,
        margin + boxHeight,
        margin + boxWidth);

    int textRow = margin + padding;
    for (int i = 0; i < wrapped.size(); ++i)
    {
        SetColor(m_window, i == 0 ? "#b91c1c" : "#166534");
        SetTposition(m_window, textRow, margin + padding);
        WriteString(m_window, toHtuple(wrapped.at(i)));
        textRow += lineHeight;
    }

    SetPart(m_window, oldRow1, oldColumn1, oldRow2, oldColumn2);
    SetDraw(m_window, "margin");
    SetColor(m_window, "#16a34a");
    SetLineWidth(m_window, 4);
}

int HalconView::textWidth(const QString& text) const
{
    HTuple ascent;
    HTuple descent;
    HTuple width;
    HTuple height;
    GetStringExtents(
        m_window,
        toHtuple(text),
        &ascent,
        &descent,
        &width,
        &height);
    return width.TupleLength() > 0 ? static_cast<int>(width[0].L()) : 0;
}

QStringList HalconView::wrapLines(const QStringList& lines, int maxWidth) const
{
    QStringList wrapped;

    for (const QString& line : lines)
    {
        const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (tokens.isEmpty())
        {
            wrapped.append(QString());
            continue;
        }

        QString current;

        for (const QString& token : tokens)
        {
            const QString candidate = current.isEmpty()
                ? token
                : current + QLatin1Char(' ') + token;

            if (textWidth(candidate) <= maxWidth)
            {
                current = candidate;
                continue;
            }

            if (!current.isEmpty())
            {
                wrapped.append(current);
                current.clear();
            }

            if (textWidth(token) <= maxWidth)
            {
                current = token;
                continue;
            }

            QString piece;
            for (const QChar character : token)
            {
                const QString next = piece + character;
                if (!piece.isEmpty() && textWidth(next) > maxWidth)
                {
                    wrapped.append(piece);
                    piece = character;
                }
                else
                {
                    piece = next;
                }
            }
            current = piece;
        }

        if (!current.isEmpty() || wrapped.isEmpty())
            wrapped.append(current);
    }

    return wrapped;
}
