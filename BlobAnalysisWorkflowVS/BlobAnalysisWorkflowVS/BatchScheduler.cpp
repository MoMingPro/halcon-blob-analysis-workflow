#include "BatchScheduler.h"

BatchScheduler::BatchScheduler(QObject* parent)
    : QThread(parent)
{
}

BatchScheduler::~BatchScheduler()
{
    cancel();
    wait();
}

void BatchScheduler::begin(int count, int intervalMs)
{
    if (count <= 0 || isRunning())
        return;

    {
        QMutexLocker locker(&m_mutex);
        m_count = count;
        m_intervalMs = intervalMs > 0 ? intervalMs : 1;
        m_cancelRequested = false;
    }

    start();
}

void BatchScheduler::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
    m_wakeCondition.wakeAll();
}

void BatchScheduler::run()
{
    bool cancelled = false;

    for (int i = 0; i < m_count; ++i)
    {
        {
            QMutexLocker locker(&m_mutex);
            if (m_cancelRequested)
            {
                cancelled = true;
                break;
            }
        }

        emit frameRequested(i);

        if (i + 1 >= m_count)
            break;

        QMutexLocker locker(&m_mutex);
        if (m_cancelRequested)
        {
            cancelled = true;
            break;
        }

        m_wakeCondition.wait(&m_mutex, static_cast<unsigned long>(m_intervalMs));

        if (m_cancelRequested)
        {
            cancelled = true;
            break;
        }
    }

    {
        QMutexLocker locker(&m_mutex);
        cancelled = cancelled || m_cancelRequested;
    }

    emit batchFinished(cancelled);
}
