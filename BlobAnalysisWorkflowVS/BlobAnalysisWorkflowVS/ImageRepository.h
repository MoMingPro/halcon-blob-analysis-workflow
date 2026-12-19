#pragma once

#include <QString>
#include <QStringList>

// 管理单张图片或图片文件夹的路径列表与当前游标。
class ImageRepository
{
public:
    static QStringList supportedNameFilters();
    static QString fileDialogFilter();

    void clear();
    bool setSingle(const QString& filePath);
    int setFolder(const QString& folderPath);

    bool isEmpty() const;
    int count() const;
    int currentIndex() const;
    QString currentPath() const;
    QString pathAt(int index) const;

    bool setCurrentIndex(int index);
    bool moveToPrevious();
    bool moveToNext();
    bool canGoPrevious() const;
    bool canGoNext() const;

private:
    QStringList m_paths;
    int m_index = -1;
};
