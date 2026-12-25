#ifndef COMPAREDIALOG_H
#define COMPAREDIALOG_H

#include <QDialog>
#include <QImage>
#include <QSlider>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QPointF>
#include <QTemporaryDir>
#include <QEvent>
#include <QTimer>
#include <memory>
#include "../models/CImage.h"

class CompareDialog : public QDialog {
    Q_OBJECT
public:
    explicit CompareDialog(CImage* image, const CompressionOptions& options, QWidget* parent = nullptr);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    CImage* sourceImage = nullptr;
    CompressionOptions previewOptions;
    QTemporaryDir previewDirectory;
    QLabel* imageLabel = nullptr;
    QSlider* compareSlider = nullptr;
    QLabel* originalSizeLabel = nullptr;
    QLabel* compressedSizeLabel = nullptr;
    QLabel* reductionLabel = nullptr;
    QPushButton* dropButton = nullptr;
    QComboBox* modeCombo = nullptr;
    QComboBox* formatCombo = nullptr;
    QSlider* qualitySlider = nullptr;
    QSpinBox* qualitySpin = nullptr;
    QCheckBox* losslessCheck = nullptr;
    QCheckBox* metadataCheck = nullptr;
    QComboBox* resizeCombo = nullptr;
    QSpinBox* widthSpin = nullptr;
    QSpinBox* heightSpin = nullptr;
    QCheckBox* doNotEnlargeCheck = nullptr;
    QSpinBox* maxSizeSpin = nullptr;
    QComboBox* maxSizeUnitCombo = nullptr;
    QComboBox* chromaCombo = nullptr;
    QCheckBox* progressiveCheck = nullptr;
    QSpinBox* pngOptimizationSpin = nullptr;
    QComboBox* tiffMethodCombo = nullptr;
    QSpinBox* tiffDeflateSpin = nullptr;
    QWidget* maxSizeRow = nullptr;
    QLabel* qualityLabel = nullptr;
    QLabel* maxSizeLabel = nullptr;
    QLabel* widthLabel = nullptr;
    QLabel* heightLabel = nullptr;
    QWidget* jpegOptionsRow = nullptr;
    QWidget* pngOptionsRow = nullptr;
    QWidget* tiffOptionsRow = nullptr;
    std::unique_ptr<CImage> uploadedImage;
    QImage originalImage;
    QImage compressedImage;
    QString previewPath;
    QTimer previewTimer;
    qreal zoomFactor = 1.0;
    QPointF panOffset;
    QPoint lastPanPosition;
    bool panning = false;
    bool draggingDivider = false;
    void chooseImage(const QString& path);
    void schedulePreview();
    void updatePreview();
    void updateComparison();
    void updateFormatOptions();
    bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif
