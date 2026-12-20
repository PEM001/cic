#ifndef CIMAGETREEITEM_H
#define CIMAGETREEITEM_H

#include <QFuture>
#include <QVariant>
#include <QVector>
#include <atomic>

#include "CImage.h"

class CImageTreeItem {
public:
    explicit CImageTreeItem(CImage* cImage, CImageTreeItem* parentItem = nullptr);
    explicit CImageTreeItem(const QVector<QVariant>& data, CImageTreeItem* parentItem = nullptr);
    ~CImageTreeItem();

    friend bool operator==(const CImageTreeItem& c1, const CImageTreeItem& c2);
    friend bool operator!=(const CImageTreeItem& c1, const CImageTreeItem& c2);

    void appendChild(CImageTreeItem* child);
    void removeChildAt(int position);
    void clearImages();
    QVector<CImageTreeItem*> takeChildItems();
    QVector<CImage*> takeCompactImages();

    CImageTreeItem* child(int row);
    int childCount() const;
    int columnCount() const;
    QVariant data(int column) const;
    int row() const;
    CImageTreeItem* parentItem();
    QVector<CImageTreeItem*> children();

    CImage* getCImage() const;
    QFuture<void> compress(const CompressionOptions& compressionOptions);
    QFuture<void> compressOnlyFailed(const CompressionOptions& compressionOptions);
    void setCompressionCanceled(bool canceled);
    CImage* takeCImage();
    void setCompactMode(bool enabled);
    bool isCompactMode() const;
    int imageCount() const;
    CImage* imageAt(int index) const;
    void appendImages(const QList<CImage*>& images);
    double originalItemsSize() const;
    double compressedItemsSize() const;

    void setData(QStringList data);

private:
    QVector<CImageTreeItem*> m_childItems;
    QVector<QVariant> m_itemData;
    CImage* cImage;
    CImageTreeItem* m_parentItem;
    std::atomic_bool compressionCanceled { false };
    bool compactMode = false;
    QVector<CImage*> compactImages;

    QFuture<void> performCompression(const CompressionOptions& compressionOptions, bool onlyFailed = false);
};

#endif // CIMAGETREEITEM_H
