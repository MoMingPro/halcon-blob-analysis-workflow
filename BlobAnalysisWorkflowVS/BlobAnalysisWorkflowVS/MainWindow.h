#pragma once

#include <QMainWindow>

#include <array>

#include "BlobAnalyzer.h"
#include "HalconCpp.h"
#include "ImageChannels.h"
#include "ImageRepository.h"

class BatchScheduler;
class HalconView;
class QButtonGroup;
class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QSlider;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    enum class SourceMode
    {
        Single,
        Multi
    };

    void buildUi();
    void placeInitialWindow();
    QGroupBox* createSourceGroup();
    QGroupBox* createChannelGroup();
    QGroupBox* createBlobGroup();
    QGroupBox* createProcessGroup();

    bool readImageFile(const QString& path, HalconCpp::HObject* image, QString* error) const;
    void setSourceImage(const HalconCpp::HObject& image, const QString& statusText);
    void invalidateChannel();

    bool convertChannels();
    bool runBlob(bool finalView, bool modalErrors);
    void renderResult(const HalconCpp::HObject& image, const BlobResult& result, bool finalView);
    QStringList summaryLines(const BlobResult& result) const;
    QStringList overlaySummaryLines(const BlobResult& result) const;

    void updateUiState();
    void updateMorphologySummary();
    void checkChannel(ImageChannel channel);

    void applyThreshold(int low, int high);
    void applyAreaRange(int low, int high);
    void setThresholdControls(int low, int high);
    void setAreaControls(int low, int high);

    void reportError(const QString& title, const QString& detail, bool modal);
    QString initialDirectory() const;

    void onModeToggled(int id, bool checked);
    void onChannelToggled(int id, bool checked);
    void onConvertChannels();
    void onLowSliderMoved(int value);
    void onHighSliderMoved(int value);
    void onLowThresholdCommitted();
    void onHighThresholdCommitted();
    void onLowAreaCommitted();
    void onHighAreaCommitted();
    void onMorphology(MorphologyOperation operation);
    void onResetFilters();
    void onFillHolesToggled(bool checked);
    void onLoadImage();
    void onLoadImageSet();
    void onPreviousImage();
    void onNextImage();
    void onSingleProcess();
    void onStartBatch();
    void onStopBatch();
    void onBatchFrame(int index);
    void onBatchFinished(bool cancelled);

private:
    HalconView* m_view = nullptr;
    BatchScheduler* m_scheduler = nullptr;

    SourceMode m_sourceMode = SourceMode::Single;
    ImageRepository m_repository;
    ImageChannels m_channels;
    HalconCpp::HObject m_sourceImage;
    HalconCpp::HObject m_workingImage;
    bool m_hasSource = false;
    bool m_channelReady = false;

    ImageChannel m_selectedChannel = ImageChannel::Gray;
    BlobSettings m_settings;

    bool m_updatingUi = false;

    bool m_batchRunning = false;
    bool m_batchStopping = false;
    int m_batchTotal = 0;
    int m_batchHandled = 0;
    int m_batchSucceeded = 0;
    int m_batchFailed = 0;
    ImageChannel m_batchChannel = ImageChannel::Gray;
    BlobSettings m_batchSettings;

    QString m_lastDirectory;

    QGroupBox* m_analysisGroup = nullptr;
    QButtonGroup* m_modeGroup = nullptr;
    QButtonGroup* m_channelButtonGroup = nullptr;
    std::array<QRadioButton*, ImageChannels::ChannelCount> m_channelButtons{};

    QRadioButton* m_singleModeButton = nullptr;
    QRadioButton* m_multiModeButton = nullptr;
    QPushButton* m_loadImageButton = nullptr;
    QPushButton* m_loadSetButton = nullptr;
    QPushButton* m_previousButton = nullptr;
    QPushButton* m_nextButton = nullptr;
    QPushButton* m_convertButton = nullptr;

    QSlider* m_lowSlider = nullptr;
    QSlider* m_highSlider = nullptr;
    QLineEdit* m_lowEdit = nullptr;
    QLineEdit* m_highEdit = nullptr;
    QLineEdit* m_areaLowEdit = nullptr;
    QLineEdit* m_areaHighEdit = nullptr;
    QCheckBox* m_fillHolesCheck = nullptr;
    QPushButton* m_resetFiltersButton = nullptr;
    QLabel* m_morphologyLabel = nullptr;

    QPushButton* m_singleProcessButton = nullptr;
    QPushButton* m_startBatchButton = nullptr;
    QPushButton* m_stopBatchButton = nullptr;
};
