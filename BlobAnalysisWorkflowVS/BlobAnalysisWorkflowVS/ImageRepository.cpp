#include "ImageRepository.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>

QStringList ImageRepository::supportedNameFilters()
{
    return {
        QStringLiteral("*.jpg"),
        QStringLiteral("*.jpeg"),
        QStringLiteral("*.png"),
        QStringLiteral("*.bmp"),
        QStringLiteral("*.gif"),
        QStringLiteral("*.tif"),
        QStringLiteral("*.tiff")
    };
}

QString ImageRepository::fileDialogFilter()
{
    return QStringLiteral("Images (*.jpg *.jpeg *.png *.bmp *.gif *.tif *.tiff)");
}

void ImageRepository::clear()
{
    m_paths.clear();
    m_index = -1;
}

bool ImageRepository::setSingle(const QString& filePath)
{
    clear();
    if (filePath.isEmpty())
        return false;

    m_paths.append(QFileInfo(filePath).absoluteFilePath());
    m_index = 0;
    return true;
}

int ImageRepository::setFolder(const QString& folderPath)
{
    clear();

    QDir dir(folderPath);
    if (!dir.exists())
        return 0;

    const QFileInfoList files = dir.entryInfoList(
        supportedNameFilters(),
        QDir::Files | QDir::Readable,
        QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo& file : files)
        m_paths.append(file.absoluteFilePath());

    if (!m_paths.isEmpty())
        m_index = 0;

    return m_paths.size();
}

bool ImageRepository::isEmpty() const
{
    return m_paths.isEmpty();
}

int ImageRepository::count() const
{
    return m_paths.size();
}

int ImageRepository::currentIndex() const
{
    return m_index;
}

QString ImageRepository::currentPath() const
{
    return pathAt(m_index);
}

QString ImageRepository::pathAt(int index) const
{
    if (index < 0 || index >= m_paths.size())
        return {};
    return m_paths.at(index);
}

bool ImageRepository::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_paths.size())
        return false;

    m_index = index;
    return true;
}

bool ImageRepository::moveToPrevious()
{
    return setCurrentIndex(m_index - 1);
}

bool ImageRepository::moveToNext()
{
    return setCurrentIndex(m_index + 1);
}

bool ImageRepository::canGoPrevious() const
{
    return m_index > 0 && m_index < m_paths.size();
}

bool ImageRepository::canGoNext() const
{
    return m_index >= 0 && m_index + 1 < m_paths.size();
}
