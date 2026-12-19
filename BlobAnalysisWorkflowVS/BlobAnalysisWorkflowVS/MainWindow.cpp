#include "MainWindow.h"

#include "BatchScheduler.h"
#include "HalconView.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <stdexcept>

using namespace HalconCpp;

namespace
{
constexpr int kMaximumAreaValue = 999999999;
constexpr int kBatchIntervalMs = 2000;

QString halconErrorText(const HException& exception)
{
    QString message = QString::fromLocal8Bit(exception.ErrorMessage().Text()).trimmed();
    if (message.isEmpty())
        message = QString::fromLocal8Bit(exception.ProcName().Text()).trimmed();
    if (message.isEmpty())
        message = QStringLiteral("HALCON 返回未知错误。");
    return message;
}

QString exceptionText(const std::exception& exception)
{
    return QString::fromUtf8(exception.what());
}

int boundedEditValue(const QLineEdit* edit, int fallback, int minimum, int maximum)
{
    if (!edit)
        return qBound(minimum, fallback, maximum);

    bool ok = false;
    const int value = edit->text().toInt(&ok);
    if (!ok)
        return qBound(minimum, fallback, maximum);
    return qBound(minimum, value, maximum);
}

QString channelName(ImageChannel channel)
{
    switch (channel)
    {
    case ImageChannel::Gray:
        return QStringLiteral("灰度");
    case ImageChannel::Red:
        return QStringLiteral("R");
    case ImageChannel::Green:
        return QStringLiteral("G");
    case ImageChannel::Blue:
        return QStringLiteral("B");
    case ImageChannel::Hue:
        return QStringLiteral("H");
    case ImageChannel::Saturation:
        return QStringLiteral("S");
    case ImageChannel::Value:
        return QStringLiteral("V");
    }
    return {};
}

QString morphologyName(MorphologyOperation operation)
{
    switch (operation)
    {
    case MorphologyOperation::OpenCircle:
        return QStringLiteral("开(圆)");
    case MorphologyOperation::OpenRectangle:
        return QStringLiteral("开(矩形)");
    case MorphologyOperation::CloseCircle:
        return QStringLiteral("闭(圆)");
    case MorphologyOperation::CloseRectangle:
        return QStringLiteral("闭(矩形)");
    }
    return {};
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();
    placeInitialWindow();

    m_scheduler = new BatchScheduler(this);
    connect(m_scheduler, &BatchScheduler::frameRequested,
        this, &MainWindow::onBatchFrame, Qt::QueuedConnection);
    connect(m_scheduler, &BatchScheduler::batchFinished,
        this, &MainWindow::onBatchFinished, Qt::QueuedConnection);

    updateMorphologySummary();
    updateUiState();
    statusBar()->showMessage(QStringLiteral("请加载图像。"));

    // 某些 Windows 窗口管理器会在首次显示时忽略创建阶段的 move()，显示后再次居中。
    QTimer::singleShot(0, this, [this]() {
        placeInitialWindow();
    });
}

MainWindow::~MainWindow()
{
    if (m_scheduler)
    {
        m_scheduler->cancel();
        m_scheduler->wait();
    }
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("Blob 分析工作流"));
    setMinimumSize(900, 520);

    QWidget* central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWidget"));
    setCentralWidget(central);

    QHBoxLayout* rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(12);

    QFrame* imageFrame = new QFrame(central);
    imageFrame->setObjectName(QStringLiteral("imageFrame"));
    imageFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QVBoxLayout* imageLayout = new QVBoxLayout(imageFrame);
    imageLayout->setContentsMargins(1, 1, 1, 1);
    m_view = new HalconView(imageFrame);
    imageLayout->addWidget(m_view);
    rootLayout->addWidget(imageFrame, 3);

    QWidget* sideColumn = new QWidget(central);
    sideColumn->setObjectName(QStringLiteral("sideColumn"));
    sideColumn->setMinimumWidth(360);
    sideColumn->setMaximumWidth(390);
    QVBoxLayout* sideColumnLayout = new QVBoxLayout(sideColumn);
    sideColumnLayout->setContentsMargins(0, 0, 0, 0);
    sideColumnLayout->setSpacing(10);

    QScrollArea* scrollArea = new QScrollArea(sideColumn);
    scrollArea->setObjectName(QStringLiteral("sideScroll"));
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget* sidePanel = new QWidget(scrollArea);
    sidePanel->setObjectName(QStringLiteral("sidePanel"));
    QVBoxLayout* sideLayout = new QVBoxLayout(sidePanel);
    sideLayout->setContentsMargins(0, 0, 4, 0);
    sideLayout->setSpacing(10);
    sideLayout->addWidget(createSourceGroup());
    sideLayout->addWidget(createChannelGroup());
    sideLayout->addWidget(createBlobGroup());
    sideLayout->addStretch(1);

    scrollArea->setWidget(sidePanel);
    sideColumnLayout->addWidget(scrollArea, 1);
    sideColumnLayout->addWidget(createProcessGroup());
    rootLayout->addWidget(sideColumn, 0);

    statusBar()->setSizeGripEnabled(false);
}

void MainWindow::placeInitialWindow()
{
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;

    const QRect available = screen->availableGeometry();
    const QSize preferred(1180, 620);
    const QSize maximum(
        qMax(minimumWidth(), available.width() - 40),
        qMax(minimumHeight(), available.height() - 80));
    QSize target = preferred.boundedTo(maximum);
    target = target.expandedTo(minimumSize());

    resize(target);
    move(
        available.x() + (available.width() - target.width()) / 2,
        available.y() + (available.height() - target.height()) / 2);
}

QGroupBox* MainWindow::createSourceGroup()
{
    QGroupBox* group = new QGroupBox(QStringLiteral("1. 图像源"));
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setContentsMargins(8, 10, 8, 8);
    layout->setSpacing(8);

    QHBoxLayout* modeLayout = new QHBoxLayout();
    m_modeGroup = new QButtonGroup(this);
    m_singleModeButton = new QRadioButton(QStringLiteral("单图"));
    m_multiModeButton = new QRadioButton(QStringLiteral("多图"));
    m_singleModeButton->setToolTip(QStringLiteral("加载单张图片进行调试"));
    m_multiModeButton->setToolTip(QStringLiteral("加载图片文件夹并批量处理"));
    m_modeGroup->addButton(m_singleModeButton, 0);
    m_modeGroup->addButton(m_multiModeButton, 1);
    m_singleModeButton->setChecked(true);
    modeLayout->addWidget(m_singleModeButton);
    modeLayout->addWidget(m_multiModeButton);
    modeLayout->addStretch(1);
    layout->addLayout(modeLayout);

    QHBoxLayout* loadLayout = new QHBoxLayout();
    m_loadImageButton = new QPushButton(QStringLiteral("加载图像"));
    m_loadSetButton = new QPushButton(QStringLiteral("加载图像集"));
    m_loadImageButton->setToolTip(QStringLiteral("选择一张图片"));
    m_loadSetButton->setToolTip(QStringLiteral("选择一个图片文件夹"));
    loadLayout->addWidget(m_loadImageButton);
    loadLayout->addWidget(m_loadSetButton);
    layout->addLayout(loadLayout);

    QHBoxLayout* navigationLayout = new QHBoxLayout();
    m_previousButton = new QPushButton(QStringLiteral("上一张"));
    m_nextButton = new QPushButton(QStringLiteral("下一张"));
    navigationLayout->addWidget(m_previousButton);
    navigationLayout->addWidget(m_nextButton);
    layout->addLayout(navigationLayout);

    connect(m_modeGroup, &QButtonGroup::idToggled,
        this, &MainWindow::onModeToggled);
    connect(m_loadImageButton, &QPushButton::clicked,
        this, &MainWindow::onLoadImage);
    connect(m_loadSetButton, &QPushButton::clicked,
        this, &MainWindow::onLoadImageSet);
    connect(m_previousButton, &QPushButton::clicked,
        this, &MainWindow::onPreviousImage);
    connect(m_nextButton, &QPushButton::clicked,
        this, &MainWindow::onNextImage);

    return group;
}

QGroupBox* MainWindow::createChannelGroup()
{
    QGroupBox* group = new QGroupBox(QStringLiteral("2. 图像通道转换"));
    QGridLayout* grid = new QGridLayout(group);
    grid->setContentsMargins(8, 10, 8, 8);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);

    const QStringList labels = {
        QStringLiteral("灰度"),
        QStringLiteral("R"),
        QStringLiteral("G"),
        QStringLiteral("B"),
        QStringLiteral("H"),
        QStringLiteral("S"),
        QStringLiteral("V")
    };
    const QStringList tooltips = {
        QStringLiteral("灰度图"),
        QStringLiteral("红色通道"),
        QStringLiteral("绿色通道"),
        QStringLiteral("蓝色通道"),
        QStringLiteral("HSV 色相通道"),
        QStringLiteral("HSV 饱和度通道"),
        QStringLiteral("HSV 明度通道")
    };

    m_channelButtonGroup = new QButtonGroup(this);
    for (int i = 0; i < ImageChannels::ChannelCount; ++i)
    {
        QRadioButton* button = new QRadioButton(labels.at(i));
        button->setToolTip(tooltips.at(i));
        m_channelButtons[static_cast<size_t>(i)] = button;
        m_channelButtonGroup->addButton(button, i);
        grid->addWidget(button, i / 4, i % 4);
    }
    m_channelButtons[0]->setChecked(true);

    m_convertButton = new QPushButton(QStringLiteral("转换通道"));
    m_convertButton->setProperty("accent", true);
    m_convertButton->setToolTip(QStringLiteral("计算当前图像的全部可用通道"));
    grid->addWidget(m_convertButton, 2, 0, 1, 4);

    QLabel* hint = new QLabel(QStringLiteral("转换完成后可切换通道。"));
    hint->setObjectName(QStringLiteral("hintLabel"));
    grid->addWidget(hint, 3, 0, 1, 4);

    connect(m_channelButtonGroup, &QButtonGroup::idToggled,
        this, &MainWindow::onChannelToggled);
    connect(m_convertButton, &QPushButton::clicked,
        this, &MainWindow::onConvertChannels);

    return group;
}

QGroupBox* MainWindow::createBlobGroup()
{
    QGroupBox* group = new QGroupBox(QStringLiteral("3. Blob 分析"));
    group->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    m_analysisGroup = group;

    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setContentsMargins(8, 10, 8, 8);
    layout->setSpacing(8);

    QGroupBox* thresholdGroup = new QGroupBox(QStringLiteral("全局阈值分割"));
    QGridLayout* thresholdGrid = new QGridLayout(thresholdGroup);
    thresholdGrid->setContentsMargins(8, 10, 8, 8);
    thresholdGrid->setHorizontalSpacing(8);
    thresholdGrid->setVerticalSpacing(6);

    m_lowSlider = new QSlider(Qt::Horizontal);
    m_lowSlider->setRange(0, 255);
    m_lowSlider->setValue(0);
    m_highSlider = new QSlider(Qt::Horizontal);
    m_highSlider->setRange(0, 255);
    m_highSlider->setValue(255);

    m_lowEdit = new QLineEdit(QStringLiteral("0"));
    m_highEdit = new QLineEdit(QStringLiteral("255"));
    m_lowEdit->setValidator(new QIntValidator(0, 255, m_lowEdit));
    m_highEdit->setValidator(new QIntValidator(0, 255, m_highEdit));
    m_lowEdit->setAlignment(Qt::AlignCenter);
    m_highEdit->setAlignment(Qt::AlignCenter);
    m_lowEdit->setMaximumWidth(52);
    m_highEdit->setMaximumWidth(52);
    m_lowEdit->setToolTip(QStringLiteral("灰度下限，范围 0-255"));
    m_highEdit->setToolTip(QStringLiteral("灰度上限，范围 0-255"));

    thresholdGrid->addWidget(new QLabel(QStringLiteral("低阈值:")), 0, 0);
    thresholdGrid->addWidget(m_lowSlider, 0, 1);
    thresholdGrid->addWidget(m_lowEdit, 0, 2);
    thresholdGrid->addWidget(new QLabel(QStringLiteral("高阈值:")), 1, 0);
    thresholdGrid->addWidget(m_highSlider, 1, 1);
    thresholdGrid->addWidget(m_highEdit, 1, 2);
    thresholdGrid->setColumnStretch(1, 1);

    QGridLayout* morphologyLayout = new QGridLayout();
    morphologyLayout->setHorizontalSpacing(6);
    morphologyLayout->setVerticalSpacing(6);
    QPushButton* openCircleButton = new QPushButton(QStringLiteral("开运算(圆)"));
    QPushButton* openRectangleButton = new QPushButton(QStringLiteral("开运算(矩形)"));
    QPushButton* closeCircleButton = new QPushButton(QStringLiteral("闭运算(圆)"));
    QPushButton* closeRectangleButton = new QPushButton(QStringLiteral("闭运算(矩形)"));
    morphologyLayout->addWidget(openCircleButton, 0, 0);
    morphologyLayout->addWidget(openRectangleButton, 0, 1);
    morphologyLayout->addWidget(closeCircleButton, 1, 0);
    morphologyLayout->addWidget(closeRectangleButton, 1, 1);
    thresholdGrid->addLayout(morphologyLayout, 2, 0, 1, 3);

    m_morphologyLabel = new QLabel(QStringLiteral("形态学处理：无"));
    m_morphologyLabel->setObjectName(QStringLiteral("hintLabel"));
    m_morphologyLabel->setWordWrap(true);
    thresholdGrid->addWidget(m_morphologyLabel, 3, 0, 1, 3);

    layout->addWidget(thresholdGroup);

    QGroupBox* filterGroup = new QGroupBox(QStringLiteral("特征筛选"));
    QGridLayout* filterGrid = new QGridLayout(filterGroup);
    filterGrid->setContentsMargins(8, 10, 8, 8);
    filterGrid->setHorizontalSpacing(8);
    filterGrid->setVerticalSpacing(6);

    m_areaLowEdit = new QLineEdit(QStringLiteral("0"));
    m_areaHighEdit = new QLineEdit(QStringLiteral("0"));
    m_areaLowEdit->setValidator(new QIntValidator(0, kMaximumAreaValue, m_areaLowEdit));
    m_areaHighEdit->setValidator(new QIntValidator(0, kMaximumAreaValue, m_areaHighEdit));
    m_areaLowEdit->setAlignment(Qt::AlignCenter);
    m_areaHighEdit->setAlignment(Qt::AlignCenter);
    m_areaLowEdit->setMaximumWidth(96);
    m_areaHighEdit->setMaximumWidth(96);
    m_areaLowEdit->setToolTip(QStringLiteral("面积下限，0 表示不限制"));
    m_areaHighEdit->setToolTip(QStringLiteral("面积上限，0 表示不限制"));

    m_resetFiltersButton = new QPushButton(QStringLiteral("重置筛选"));
    m_resetFiltersButton->setToolTip(
        QStringLiteral("清空形态学步骤、面积筛选和孔洞填充，重新回到阈值结果"));

    filterGrid->addWidget(new QLabel(QStringLiteral("面积下限:")), 0, 0);
    filterGrid->addWidget(m_areaLowEdit, 0, 1);
    filterGrid->addWidget(m_resetFiltersButton, 0, 2, 2, 1);
    filterGrid->addWidget(new QLabel(QStringLiteral("面积上限:")), 1, 0);
    filterGrid->addWidget(m_areaHighEdit, 1, 1);

    QLabel* areaHint = new QLabel(QStringLiteral("面积单位为像素，0 表示不限制。"));
    areaHint->setObjectName(QStringLiteral("hintLabel"));
    areaHint->setWordWrap(true);
    filterGrid->addWidget(areaHint, 2, 0, 1, 3);

    m_fillHolesCheck = new QCheckBox(QStringLiteral("填充孔洞"));
    m_fillHolesCheck->setToolTip(QStringLiteral("对面积筛选后的区域执行孔洞填充"));
    filterGrid->addWidget(m_fillHolesCheck, 3, 0, 1, 3);

    layout->addWidget(filterGroup);

    connect(m_lowSlider, &QSlider::valueChanged,
        this, &MainWindow::onLowSliderMoved);
    connect(m_highSlider, &QSlider::valueChanged,
        this, &MainWindow::onHighSliderMoved);
    connect(m_lowEdit, &QLineEdit::editingFinished,
        this, &MainWindow::onLowThresholdCommitted);
    connect(m_highEdit, &QLineEdit::editingFinished,
        this, &MainWindow::onHighThresholdCommitted);
    connect(m_areaLowEdit, &QLineEdit::editingFinished,
        this, &MainWindow::onLowAreaCommitted);
    connect(m_areaHighEdit, &QLineEdit::editingFinished,
        this, &MainWindow::onHighAreaCommitted);
    connect(m_fillHolesCheck, &QCheckBox::toggled,
        this, &MainWindow::onFillHolesToggled);
    connect(m_resetFiltersButton, &QPushButton::clicked,
        this, &MainWindow::onResetFilters);

    connect(openCircleButton, &QPushButton::clicked, this, [this]() {
        onMorphology(MorphologyOperation::OpenCircle);
    });
    connect(openRectangleButton, &QPushButton::clicked, this, [this]() {
        onMorphology(MorphologyOperation::OpenRectangle);
    });
    connect(closeCircleButton, &QPushButton::clicked, this, [this]() {
        onMorphology(MorphologyOperation::CloseCircle);
    });
    connect(closeRectangleButton, &QPushButton::clicked, this, [this]() {
        onMorphology(MorphologyOperation::CloseRectangle);
    });

    return group;
}

QGroupBox* MainWindow::createProcessGroup()
{
    QGroupBox* group = new QGroupBox(QStringLiteral("4. 流程管理"));
    QHBoxLayout* layout = new QHBoxLayout(group);
    layout->setContentsMargins(8, 10, 8, 8);
    layout->setSpacing(6);

    m_singleProcessButton = new QPushButton(QStringLiteral("单图处理"));
    m_singleProcessButton->setProperty("accent", true);
    m_startBatchButton = new QPushButton(QStringLiteral("多图处理"));
    m_startBatchButton->setProperty("accent", true);
    m_stopBatchButton = new QPushButton(QStringLiteral("任务结束"));

    m_singleProcessButton->setToolTip(QStringLiteral("对当前图片执行完整 Blob 流程"));
    m_startBatchButton->setToolTip(QStringLiteral("从第一张开始批量处理图像集"));
    m_stopBatchButton->setToolTip(QStringLiteral("停止正在运行的批量任务"));

    layout->addWidget(m_singleProcessButton);
    layout->addWidget(m_startBatchButton);
    layout->addWidget(m_stopBatchButton);

    connect(m_singleProcessButton, &QPushButton::clicked,
        this, &MainWindow::onSingleProcess);
    connect(m_startBatchButton, &QPushButton::clicked,
        this, &MainWindow::onStartBatch);
    connect(m_stopBatchButton, &QPushButton::clicked,
        this, &MainWindow::onStopBatch);

    return group;
}

bool MainWindow::readImageFile(const QString& path, HObject* image, QString* error) const
{
    try
    {
        *image = m_view->readImage(path);
        return true;
    }
    catch (const HException& exception)
    {
        if (error)
            *error = halconErrorText(exception);
    }
    catch (const std::exception& exception)
    {
        if (error)
            *error = exceptionText(exception);
    }
    catch (...)
    {
        if (error)
            *error = QStringLiteral("未知错误。");
    }

    return false;
}

void MainWindow::setSourceImage(const HObject& image, const QString& statusText)
{
    m_sourceImage = image;
    m_hasSource = true;
    invalidateChannel();

    m_view->setToolTip(QString());
    try
    {
        m_view->showImage(image);
    }
    catch (const HException& exception)
    {
        reportError(QStringLiteral("显示图像失败"), halconErrorText(exception), true);
    }
    catch (const std::exception& exception)
    {
        reportError(QStringLiteral("显示图像失败"), exceptionText(exception), true);
    }

    statusBar()->showMessage(statusText);
    updateUiState();
}

void MainWindow::invalidateChannel()
{
    m_channels.clear();
    m_workingImage.Clear();
    m_channelReady = false;
}

QString MainWindow::initialDirectory() const
{
    if (!m_lastDirectory.isEmpty() && QDir(m_lastDirectory).exists())
        return m_lastDirectory;

    const QString pictures = QStandardPaths::writableLocation(
        QStandardPaths::PicturesLocation);
    if (!pictures.isEmpty())
        return pictures;

    return QDir::homePath();
}

void MainWindow::reportError(const QString& title, const QString& detail, bool modal)
{
    const QString message = detail.trimmed().isEmpty()
        ? title
        : title + QStringLiteral("：") + detail.trimmed();

    statusBar()->showMessage(message.simplified());

    if (modal)
        QMessageBox::warning(this, title, message);
}

void MainWindow::onModeToggled(int id, bool checked)
{
    if (m_updatingUi || !checked || m_batchRunning)
        return;

    const SourceMode newMode = id == 0 ? SourceMode::Single : SourceMode::Multi;
    if (newMode == m_sourceMode)
        return;

    m_sourceMode = newMode;
    m_repository.clear();
    m_sourceImage.Clear();
    m_hasSource = false;
    m_view->clearView();
    m_view->setToolTip(QString());
    invalidateChannel();

    updateUiState();
    statusBar()->showMessage(
        m_sourceMode == SourceMode::Single
            ? QStringLiteral("单图模式：请加载一张图像。")
            : QStringLiteral("多图模式：请加载一个图像文件夹。"));
}

void MainWindow::onLoadImage()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Single)
        return;

    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("加载图像"),
        initialDirectory(),
        ImageRepository::fileDialogFilter());
    if (path.isEmpty())
        return;

    HObject image;
    QString error;
    if (!readImageFile(path, &image, &error))
    {
        reportError(
            QStringLiteral("读取图像失败"),
            QFileInfo(path).fileName() + QStringLiteral("\n") + error,
            true);
        return;
    }

    m_lastDirectory = QFileInfo(path).absolutePath();
    m_repository.setSingle(path);
    setSourceImage(
        image,
        QStringLiteral("已加载图像：") + QFileInfo(path).fileName());
}

void MainWindow::onLoadImageSet()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Multi)
        return;

    const QString directory = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("加载图像集"),
        initialDirectory());
    if (directory.isEmpty())
        return;

    ImageRepository candidate;
    const int count = candidate.setFolder(directory);
    if (count == 0)
    {
        QMessageBox::information(
            this,
            QStringLiteral("加载图像集"),
            QStringLiteral("该文件夹中没有找到支持的图像文件。"));
        return;
    }

    bool found = false;
    HObject firstImage;
    QString lastError;
    for (int index = 0; index < candidate.count(); ++index)
    {
        QString error;
        if (readImageFile(candidate.pathAt(index), &firstImage, &error))
        {
            candidate.setCurrentIndex(index);
            found = true;
            break;
        }
        lastError = error;
    }

    if (!found)
    {
        reportError(
            QStringLiteral("读取图像集失败"),
            QStringLiteral("文件夹中的图像均无法读取。\n") + lastError,
            true);
        return;
    }

    m_lastDirectory = directory;
    m_repository = candidate;
    setSourceImage(
        firstImage,
        QStringLiteral("已加载图像集：%1 张，当前第 %2 张。")
            .arg(count)
            .arg(m_repository.currentIndex() + 1));
}

void MainWindow::onPreviousImage()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Multi)
        return;

    const int target = m_repository.currentIndex() - 1;
    if (target < 0)
        return;

    const QString path = m_repository.pathAt(target);
    HObject image;
    QString error;
    if (!readImageFile(path, &image, &error))
    {
        reportError(
            QStringLiteral("读取图像失败"),
            QFileInfo(path).fileName() + QStringLiteral("\n") + error,
            true);
        return;
    }

    m_repository.setCurrentIndex(target);
    setSourceImage(
        image,
        QStringLiteral("图像 %1 / %2：%3")
            .arg(m_repository.currentIndex() + 1)
            .arg(m_repository.count())
            .arg(QFileInfo(path).fileName()));
}

void MainWindow::onNextImage()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Multi)
        return;

    const int target = m_repository.currentIndex() + 1;
    if (target >= m_repository.count())
        return;

    const QString path = m_repository.pathAt(target);
    HObject image;
    QString error;
    if (!readImageFile(path, &image, &error))
    {
        reportError(
            QStringLiteral("读取图像失败"),
            QFileInfo(path).fileName() + QStringLiteral("\n") + error,
            true);
        return;
    }

    m_repository.setCurrentIndex(target);
    setSourceImage(
        image,
        QStringLiteral("图像 %1 / %2：%3")
            .arg(m_repository.currentIndex() + 1)
            .arg(m_repository.count())
            .arg(QFileInfo(path).fileName()));
}

bool MainWindow::convertChannels()
{
    if (!m_hasSource)
        return false;

    ImageChannels built;
    built.build(m_sourceImage);

    ImageChannel channel = m_selectedChannel;
    if (!built.supports(channel))
        channel = ImageChannel::Gray;

    const HObject working = built.channel(channel);
    m_view->showImage(working);
    m_view->setToolTip(QString());

    m_channels = built;
    m_selectedChannel = channel;
    m_workingImage = working;
    m_channelReady = true;
    checkChannel(channel);
    updateUiState();
    return true;
}

void MainWindow::onConvertChannels()
{
    if (m_batchRunning || !m_hasSource)
        return;

    const ImageChannel requested = m_selectedChannel;

    try
    {
        if (!convertChannels())
            return;

        if (requested != m_selectedChannel)
        {
            statusBar()->showMessage(
                QStringLiteral("当前图像不支持所选通道，已切换为灰度通道。"));
        }
        else
        {
            statusBar()->showMessage(QStringLiteral("通道转换完成。"));
        }
    }
    catch (const HException& exception)
    {
        invalidateChannel();
        updateUiState();
        reportError(QStringLiteral("通道转换失败"), halconErrorText(exception), true);
    }
    catch (const std::exception& exception)
    {
        invalidateChannel();
        updateUiState();
        reportError(QStringLiteral("通道转换失败"), exceptionText(exception), true);
    }
    catch (...)
    {
        invalidateChannel();
        updateUiState();
        reportError(
            QStringLiteral("通道转换失败"),
            QStringLiteral("未知错误。"),
            true);
    }
}

void MainWindow::onChannelToggled(int id, bool checked)
{
    if (m_updatingUi || !checked || !m_channelReady || m_batchRunning)
        return;

    const ImageChannel channel = static_cast<ImageChannel>(id);
    if (!m_channels.supports(channel))
        return;

    try
    {
        const HObject working = m_channels.channel(channel);
        m_view->showImage(working);
        m_view->setToolTip(QString());
        m_workingImage = working;
        m_selectedChannel = channel;
        statusBar()->showMessage(
            QStringLiteral("当前通道：") + channelName(channel));
    }
    catch (const HException& exception)
    {
        checkChannel(m_selectedChannel);
        reportError(QStringLiteral("通道切换失败"), halconErrorText(exception), true);
    }
    catch (const std::exception& exception)
    {
        checkChannel(m_selectedChannel);
        reportError(QStringLiteral("通道切换失败"), exceptionText(exception), true);
    }
}

bool MainWindow::runBlob(bool finalView, bool modalErrors)
{
    if (!m_channelReady)
        return false;

    try
    {
        const BlobResult result = BlobAnalyzer::analyze(m_workingImage, m_settings);
        renderResult(m_workingImage, result, finalView);

        statusBar()->showMessage(
            finalView
                ? QStringLiteral("单图处理完成，目标数：%1").arg(result.count())
                : QStringLiteral("目标数：%1").arg(result.count()));
        return true;
    }
    catch (const HException& exception)
    {
        reportError(QStringLiteral("Blob 分析失败"), halconErrorText(exception), modalErrors);
    }
    catch (const std::exception& exception)
    {
        reportError(QStringLiteral("Blob 分析失败"), exceptionText(exception), modalErrors);
    }
    catch (...)
    {
        reportError(QStringLiteral("Blob 分析失败"), QStringLiteral("未知错误。"), modalErrors);
    }

    return false;
}

QStringList MainWindow::summaryLines(const BlobResult& result) const
{
    QStringList lines;
    lines.append(QStringLiteral("Blobs: %1").arg(result.count()));

    if (result.count() > 0)
    {
        QStringList areas;
        areas.reserve(result.count());
        for (const double area : result.areas)
            areas.append(QString::number(qRound64(area)));

        lines.append(QStringLiteral("Areas(px): ") + areas.join(QStringLiteral(", ")));
    }

    return lines;
}

QStringList MainWindow::overlaySummaryLines(const BlobResult& result) const
{
    constexpr int kMaximumOverlayAreas = 12;

    QStringList lines;
    lines.append(QStringLiteral("Blobs: %1").arg(result.count()));

    if (result.count() > 0)
    {
        const int shownCount = qMin(result.count(), kMaximumOverlayAreas);
        QStringList areas;
        areas.reserve(shownCount);

        for (int i = 0; i < shownCount; ++i)
            areas.append(QString::number(qRound64(result.areas[static_cast<size_t>(i)])));

        QString line = QStringLiteral("Areas(px): ") + areas.join(QStringLiteral(", "));
        if (result.count() > shownCount)
            line += QStringLiteral(" ... (+%1)").arg(result.count() - shownCount);
        lines.append(line);
    }

    return lines;
}

void MainWindow::renderResult(const HObject& image, const BlobResult& result, bool finalView)
{
    m_view->showImage(image);

    if (result.count() > 0)
    {
        if (finalView)
        {
            m_view->showRegions(result.regions, false, QColor(220, 38, 38));
            m_view->showCenters(result.rows, result.columns, 24.0, QColor(22, 163, 74));
        }
        else
        {
            m_view->showRegions(result.regions, true, QColor(220, 38, 38));
        }
    }

    const QStringList overlayLines = overlaySummaryLines(result);
    m_view->showSummary(overlayLines);
    m_view->setToolTip(summaryLines(result).join(QLatin1Char('\n')));
}

void MainWindow::updateMorphologySummary()
{
    if (!m_morphologyLabel)
        return;

    if (m_settings.morphology.empty())
    {
        m_morphologyLabel->setText(QStringLiteral("形态学处理：无"));
        m_morphologyLabel->setToolTip(QStringLiteral("当前没有形态学步骤。"));
        return;
    }

    QStringList steps;
    for (const MorphologyOperation operation : m_settings.morphology)
        steps.append(morphologyName(operation));

    const QString text = QStringLiteral("形态学处理：") + steps.join(QStringLiteral(" → "));
    m_morphologyLabel->setText(text);
    m_morphologyLabel->setToolTip(text);
}

void MainWindow::updateUiState()
{
    const bool busy = m_batchRunning;
    const bool single = m_sourceMode == SourceMode::Single;
    const bool hasSource = m_hasSource;
    const bool channelReady = m_channelReady;

    m_singleModeButton->setEnabled(!busy);
    m_multiModeButton->setEnabled(!busy);

    m_loadImageButton->setEnabled(!busy && single);
    m_loadSetButton->setEnabled(!busy && !single);
    m_previousButton->setEnabled(
        !busy && !single && m_repository.canGoPrevious());
    m_nextButton->setEnabled(
        !busy && !single && m_repository.canGoNext());

    m_convertButton->setEnabled(!busy && hasSource);

    for (int i = 0; i < ImageChannels::ChannelCount; ++i)
    {
        QRadioButton* button = m_channelButtons[static_cast<size_t>(i)];
        button->setEnabled(
            !busy && channelReady && m_channels.supports(static_cast<ImageChannel>(i)));
    }

    m_analysisGroup->setEnabled(!busy && channelReady);

    m_singleProcessButton->setEnabled(
        !busy && single && hasSource && channelReady);
    m_startBatchButton->setEnabled(
        !busy && !single && hasSource && channelReady && m_repository.count() > 0);
    m_stopBatchButton->setEnabled(busy && !m_batchStopping);
}

void MainWindow::checkChannel(ImageChannel channel)
{
    const int id = static_cast<int>(channel);
    if (id < 0 || id >= ImageChannels::ChannelCount)
        return;

    const bool previousGuard = m_updatingUi;
    m_updatingUi = true;
    QSignalBlocker blocker(m_channelButtonGroup);
    m_channelButtons[static_cast<size_t>(id)]->setChecked(true);
    m_updatingUi = previousGuard;
}

void MainWindow::setThresholdControls(int low, int high)
{
    QSignalBlocker lowBlocker(m_lowSlider);
    QSignalBlocker highBlocker(m_highSlider);
    m_lowSlider->setValue(low);
    m_highSlider->setValue(high);
    m_lowEdit->setText(QString::number(low));
    m_highEdit->setText(QString::number(high));
}

void MainWindow::setAreaControls(int low, int high)
{
    m_areaLowEdit->setText(QString::number(low));
    m_areaHighEdit->setText(QString::number(high));
}

void MainWindow::applyThreshold(int low, int high)
{
    m_settings.minGray = low;
    m_settings.maxGray = high;
    setThresholdControls(low, high);

    if (m_channelReady)
        runBlob(false, false);
}

void MainWindow::applyAreaRange(int low, int high)
{
    m_settings.minArea = low;
    m_settings.maxArea = high;
    setAreaControls(low, high);

    if (m_channelReady)
        runBlob(false, false);
}

void MainWindow::onLowSliderMoved(int value)
{
    if (m_updatingUi)
        return;

    int high = m_highSlider->value();
    if (value > high)
        high = value;
    applyThreshold(value, high);
}

void MainWindow::onHighSliderMoved(int value)
{
    if (m_updatingUi)
        return;

    int low = m_lowSlider->value();
    if (value < low)
        low = value;
    applyThreshold(low, value);
}

void MainWindow::onLowThresholdCommitted()
{
    if (m_updatingUi)
        return;

    const int low = boundedEditValue(m_lowEdit, m_settings.minGray, 0, 255);
    int high = boundedEditValue(m_highEdit, m_settings.maxGray, 0, 255);
    if (low > high)
        high = low;

    applyThreshold(low, high);
}

void MainWindow::onHighThresholdCommitted()
{
    if (m_updatingUi)
        return;

    int low = boundedEditValue(m_lowEdit, m_settings.minGray, 0, 255);
    const int high = boundedEditValue(m_highEdit, m_settings.maxGray, 0, 255);
    if (high < low)
        low = high;

    applyThreshold(low, high);
}

void MainWindow::onLowAreaCommitted()
{
    if (m_updatingUi)
        return;

    const int low = boundedEditValue(
        m_areaLowEdit, static_cast<int>(m_settings.minArea), 0, kMaximumAreaValue);
    int high = boundedEditValue(
        m_areaHighEdit, static_cast<int>(m_settings.maxArea), 0, kMaximumAreaValue);
    if (high > 0 && low > high)
        high = low;

    applyAreaRange(low, high);
}

void MainWindow::onHighAreaCommitted()
{
    if (m_updatingUi)
        return;

    int low = boundedEditValue(
        m_areaLowEdit, static_cast<int>(m_settings.minArea), 0, kMaximumAreaValue);
    const int high = boundedEditValue(
        m_areaHighEdit, static_cast<int>(m_settings.maxArea), 0, kMaximumAreaValue);
    if (low > 0 && high > 0 && high < low)
        low = high;

    applyAreaRange(low, high);
}

void MainWindow::onMorphology(MorphologyOperation operation)
{
    if (m_updatingUi || !m_channelReady || m_batchRunning)
        return;

    m_settings.morphology.push_back(operation);
    updateMorphologySummary();

    if (m_channelReady)
        runBlob(false, false);
}

void MainWindow::onResetFilters()
{
    if (m_updatingUi || m_batchRunning)
        return;

    m_settings.minArea = 0;
    m_settings.maxArea = 0;
    m_settings.fillHoles = false;
    m_settings.morphology.clear();

    m_updatingUi = true;
    setAreaControls(0, 0);
    m_fillHolesCheck->setChecked(false);
    updateMorphologySummary();
    m_updatingUi = false;

    if (m_channelReady)
        runBlob(false, false);
}

void MainWindow::onFillHolesToggled(bool checked)
{
    if (m_updatingUi)
        return;

    m_settings.fillHoles = checked;
    if (m_channelReady)
        runBlob(false, false);
}

void MainWindow::onSingleProcess()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Single || !m_channelReady)
        return;

    runBlob(true, true);
}

void MainWindow::onStartBatch()
{
    if (m_batchRunning || m_sourceMode != SourceMode::Multi)
        return;
    if (!m_hasSource || !m_channelReady || m_repository.count() == 0)
        return;
    if (m_scheduler->isRunning())
        return;

    m_batchSettings = m_settings;
    m_batchChannel = m_selectedChannel;
    m_batchTotal = m_repository.count();
    m_batchHandled = 0;
    m_batchSucceeded = 0;
    m_batchFailed = 0;
    m_batchRunning = true;
    m_batchStopping = false;

    updateUiState();
    statusBar()->showMessage(
        QStringLiteral("开始批量处理，共 %1 张。").arg(m_batchTotal));

    m_scheduler->begin(m_batchTotal, kBatchIntervalMs);
}

void MainWindow::onStopBatch()
{
    if (!m_batchRunning || m_batchStopping)
        return;

    m_batchStopping = true;
    m_stopBatchButton->setEnabled(false);
    m_scheduler->cancel();
    statusBar()->showMessage(QStringLiteral("正在结束批量处理…"));
}

void MainWindow::onBatchFrame(int index)
{
    if (!m_batchRunning || m_batchStopping)
        return;
    if (index < 0 || index >= m_repository.count())
    {
        ++m_batchFailed;
        ++m_batchHandled;
        return;
    }

    m_repository.setCurrentIndex(index);
    const QString path = m_repository.pathAt(index);

    statusBar()->showMessage(
        QStringLiteral("批量处理：%1 / %2").arg(index + 1).arg(m_batchTotal));

    HObject source;
    QString error;
    if (!readImageFile(path, &source, &error))
    {
        m_sourceImage.Clear();
        m_hasSource = false;
        invalidateChannel();
        m_view->clearView();
        m_view->setToolTip(QString());
        ++m_batchFailed;
        ++m_batchHandled;
        return;
    }

    try
    {
        ImageChannels channels;
        channels.build(source);

        if (!channels.supports(m_batchChannel))
            throw std::runtime_error("当前图像不支持所选通道。");

        const HObject working = channels.channel(m_batchChannel);
        const BlobResult result = BlobAnalyzer::analyze(working, m_batchSettings);

        renderResult(working, result, true);

        m_sourceImage = source;
        m_channels = channels;
        m_workingImage = working;
        m_selectedChannel = m_batchChannel;
        m_channelReady = true;
        m_hasSource = true;

        ++m_batchSucceeded;
        ++m_batchHandled;

        statusBar()->showMessage(
            QStringLiteral("批量处理：%1 / %2，目标数：%3")
                .arg(index + 1)
                .arg(m_batchTotal)
                .arg(result.count()));
    }
    catch (const HException&)
    {
        m_sourceImage = source;
        m_hasSource = true;
        invalidateChannel();
        try
        {
            m_view->showImage(source);
        }
        catch (...)
        {
        }
        m_view->setToolTip(QString());
        ++m_batchFailed;
        ++m_batchHandled;
    }
    catch (const std::exception&)
    {
        m_sourceImage = source;
        m_hasSource = true;
        invalidateChannel();
        try
        {
            m_view->showImage(source);
        }
        catch (...)
        {
        }
        m_view->setToolTip(QString());
        ++m_batchFailed;
        ++m_batchHandled;
    }
    catch (...)
    {
        m_sourceImage = source;
        m_hasSource = true;
        invalidateChannel();
        try
        {
            m_view->showImage(source);
        }
        catch (...)
        {
        }
        m_view->setToolTip(QString());
        ++m_batchFailed;
        ++m_batchHandled;
    }
}

void MainWindow::onBatchFinished(bool cancelled)
{
    if (!m_batchRunning)
        return;

    if (m_scheduler->isRunning())
        m_scheduler->wait();

    const bool stopped = cancelled || m_batchStopping;
    const int handled = m_batchHandled;
    const int succeeded = m_batchSucceeded;
    const int failed = m_batchFailed;

    m_batchRunning = false;
    m_batchStopping = false;
    updateUiState();

    QString message;
    if (stopped)
    {
        message = QStringLiteral("任务已结束。已处理 %1 张，成功 %2 张，失败 %3 张。")
            .arg(handled)
            .arg(succeeded)
            .arg(failed);
    }
    else
    {
        message = QStringLiteral("批量处理完成。共 %1 张，成功 %2 张，失败 %3 张。")
            .arg(handled)
            .arg(succeeded)
            .arg(failed);
    }

    statusBar()->showMessage(message);
    QMessageBox::information(this, QStringLiteral("批量处理"), message);
}
