#pragma once

#include <QMutex>
#include <QThread>
#include <QWaitCondition>

// 批量处理的节拍器。只负责在后台线程中按间隔发帧，图像处理仍在界面线程完成。
class BatchScheduler : public QThread
{
    Q_OBJECT

public:
    explicit BatchScheduler(QObject* parent = nullptr);
    ~BatchScheduler() override;

    void begin(int count, int intervalMs);
    void cancel();

signals:
    void frameRequested(int index);
    void batchFinished(bool cancelled);

protected:
    void run() override;

private:
    QMutex m_mutex;
    QWaitCondition m_wakeCondition;
    int m_count = 0;
    int m_intervalMs = 2000;
    bool m_cancelRequested = true;
};
