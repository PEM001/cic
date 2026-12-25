#include "CImageTreeItem.h"

#include <QMutex>
#include <QMutexLocker>

#include <QtConcurrent>
#include <QElapsedTimer>
#include <QThread>
#include <memory>
#include <algorithm>

CImageTreeItem::CImageTreeItem(CImage* cImage, CImageTreeItem* parent)
    : m_parentItem(parent)
{
    QStringList columnStrings = {
        cImage->getFileName(),
        cImage->getFormattedSize(),
        cImage->getResolution(),
        cImage->getFormattedSavedRatio()
    };

    this->setData(columnStrings);
    this->cImage = cImage;
}

CImageTreeItem::CImageTreeItem(const QVector<QVariant>& data, CImageTreeItem* parent)
    : m_itemData(data)
    , m_parentItem(parent)
{
    this->cImage = nullptr;
}

CImageTreeItem::~CImageTreeItem()
{
    delete cImage;
    qDeleteAll(m_childItems);
    qDeleteAll(compactImages);
}

bool operator==(const CImageTreeItem& c1, const CImageTreeItem& c2)
{
    return (c1.cImage->getFullPath() == c2.cImage->getFullPath());
}

bool operator!=(const CImageTreeItem& c1, const CImageTreeItem& c2)
{
    return !(c1 == c2);
}

void CImageTreeItem::appendChild(CImageTreeItem* item)
{
    m_childItems.append(item);
}

void CImageTreeItem::removeChildAt(int position)
{
    m_childItems.removeAt(position);
}

void CImageTreeItem::clearImages()
{
    qDeleteAll(m_childItems);
    m_childItems.clear();
    qDeleteAll(compactImages);
    compactImages.clear();
}

QVector<CImageTreeItem*> CImageTreeItem::takeChildItems()
{
    QVector<CImageTreeItem*> items;
    items.swap(m_childItems);
    return items;
}

QVector<CImage*> CImageTreeItem::takeCompactImages()
{
    QVector<CImage*> images;
    images.swap(compactImages);
    return images;
}

CImageTreeItem* CImageTreeItem::child(int row)
{
    if (row < 0 || row >= m_childItems.size())
        return nullptr;
    return m_childItems.at(row);
}

int CImageTreeItem::childCount() const
{
    return compactMode ? compactImages.count() : m_childItems.count();
}

int CImageTreeItem::row() const
{
    if (m_parentItem)
        return m_parentItem->m_childItems.indexOf(const_cast<CImageTreeItem*>(this));

    return 0;
}

int CImageTreeItem::columnCount() const
{
    return m_itemData.count();
}

QVariant CImageTreeItem::data(int column) const
{
    if (column < 0 || column >= m_itemData.size())
        return QVariant();
    return m_itemData.at(column);
}

CImageTreeItem* CImageTreeItem::parentItem()
{
    return m_parentItem;
}

QVector<CImageTreeItem*> CImageTreeItem::children()
{
    return compactMode ? QVector<CImageTreeItem*>() : m_childItems;
}

CImage* CImageTreeItem::takeCImage()
{
    CImage* image = cImage;
    cImage = nullptr;
    return image;
}

void CImageTreeItem::setCompactMode(bool enabled)
{
    if (compactMode == enabled) {
        return;
    }
    if (enabled) {
        compactImages.reserve(m_childItems.size());
        for (CImageTreeItem* item : m_childItems) {
            compactImages.append(item->takeCImage());
            delete item;
        }
        m_childItems.clear();
    } else {
        m_childItems.reserve(compactImages.size());
        for (CImage* image : compactImages) {
            m_childItems.append(new CImageTreeItem(image, this));
        }
        compactImages.clear();
    }
    compactMode = enabled;
}

bool CImageTreeItem::isCompactMode() const { return compactMode; }
int CImageTreeItem::imageCount() const { return compactMode ? compactImages.size() : m_childItems.size(); }
CImage* CImageTreeItem::imageAt(int index) const
{
    if (compactMode) return index >= 0 && index < compactImages.size() ? compactImages.at(index) : nullptr;
    return index >= 0 && index < m_childItems.size() ? m_childItems.at(index)->getCImage() : nullptr;
}
void CImageTreeItem::appendImages(const QList<CImage*>& images)
{
    if (compactMode) {
        compactImages.reserve(compactImages.size() + images.size());
        for (CImage* image : images) compactImages.append(image);
    } else {
        for (CImage* image : images) m_childItems.append(new CImageTreeItem(image, this));
    }
}
double CImageTreeItem::originalItemsSize() const
{
    double total = 0;
    for (int i = 0; i < imageCount(); ++i) if (CImage* image = imageAt(i)) total += image->getOriginalSize();
    return total;
}
double CImageTreeItem::compressedItemsSize() const
{
    double total = 0;
    for (int i = 0; i < imageCount(); ++i) if (CImage* image = imageAt(i)) total += image->getCompressedSize();
    return total;
}

CImage* CImageTreeItem::getCImage() const
{
    return cImage;
}

QFuture<void> CImageTreeItem::compress(const CompressionOptions& compressionOptions)
{
    return this->performCompression(compressionOptions, false);
}

QFuture<void> CImageTreeItem::compressOnlyFailed(const CompressionOptions& compressionOptions)
{
    return this->performCompression(compressionOptions, true);
}

QFuture<void> CImageTreeItem::performCompression(const CompressionOptions& compressionOptions, bool onlyFailed)
{
    auto restTimer = std::make_shared<QElapsedTimer>();
    auto processedImages = std::make_shared<int>(0);
    auto restMutex = std::make_shared<QMutex>();
    restTimer->start();

    const auto shouldTakeRest = [compressionOptions, restTimer, processedImages, restMutex]() {
        QMutexLocker locker(restMutex.get());
        if (compressionOptions.restMode == 1
            && restTimer->elapsed() >= compressionOptions.restInterval * 1000LL) {
            restTimer->restart();
            return true;
        }
        if (compressionOptions.restMode == 2
            && ++(*processedImages) >= compressionOptions.restInterval) {
            *processedImages = 0;
            return true;
        }
        return false;
    };

    if (compactMode) {
        return QtConcurrent::map(compactImages, [compressionOptions, onlyFailed, this, shouldTakeRest](CImage* image) {
            if (this->compressionCanceled.load(std::memory_order_relaxed) || !image) return;
            if (onlyFailed && image->getStatus() != CImageStatus::ERROR) return;

            image->setStatus(CImageStatus::COMPRESSING);
            const bool result = image->compress(compressionOptions);
            if (!result) image->setStatus(CImageStatus::ERROR);
            else if (image->getStatus() == CImageStatus::COMPRESSING) image->setStatus(CImageStatus::COMPRESSED);

            if (shouldTakeRest()) {
                int remainingMs = compressionOptions.restDuration * 1000;
                while (remainingMs > 0 && !this->compressionCanceled.load(std::memory_order_relaxed)) {
                    const unsigned long sliceMs = static_cast<unsigned long>((std::min)(remainingMs, 100));
                    QThread::msleep(sliceMs);
                    remainingMs -= static_cast<int>(sliceMs);
                }
            }
        });
    }

    return QtConcurrent::map(m_childItems, [compressionOptions, onlyFailed, this, shouldTakeRest](const CImageTreeItem* item) {
        if (!item || item->compressionCanceled.load(std::memory_order_relaxed)
            || this->compressionCanceled.load(std::memory_order_relaxed)) {
            return;
        }

        CImage* image = item->getCImage();
        if (!image || (onlyFailed && image->getStatus() != CImageStatus::ERROR)) return;

        image->setStatus(CImageStatus::COMPRESSING);
        const bool result = image->compress(compressionOptions);
        if (!result) image->setStatus(CImageStatus::ERROR);
        else if (image->getStatus() == CImageStatus::COMPRESSING) image->setStatus(CImageStatus::COMPRESSED);

        if (shouldTakeRest()) {
            int remainingMs = compressionOptions.restDuration * 1000;
            while (remainingMs > 0
                   && !item->compressionCanceled.load(std::memory_order_relaxed)
                   && !this->compressionCanceled.load(std::memory_order_relaxed)) {
                const unsigned long sliceMs = static_cast<unsigned long>((std::min)(remainingMs, 100));
                QThread::msleep(sliceMs);
                remainingMs -= static_cast<int>(sliceMs);
            }
        }
    });
}

void CImageTreeItem::setData(QStringList data)
{
    QVector<QVariant> columnData;
    columnData.reserve(data.count());
    for (const QString& columnString : data) {
        columnData << columnString;
    }
    this->m_itemData = columnData;
}

void CImageTreeItem::setCompressionCanceled(bool canceled)
{
    this->compressionCanceled.store(canceled, std::memory_order_relaxed);
}
