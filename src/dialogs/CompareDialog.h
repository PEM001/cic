#ifndef COMPAREDIALOG_H
#define COMPAREDIALOG_H

#include <QDialog>
#include <QImage>
#include <QSlider>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QTemporaryDir>
#include <QEvent>
#include <memory>
#include "../models/CImage.h"

class CompareDialog : public QDialog {
    Q_OBJECT
public:
    explicit CompareDialog(CImage* image, const CompressionOptions& options, QWidget* parent = nullptr);
private:
    CImage* sourceImage;
    CompressionOptions previewOptions;
    QTemporaryDir previewDirectory;
    QLabel* imageLabel = nullptr;
    QSlider* compareSlider = nullptr;
    QLabel* originalSizeLabel = nullptr;
    QLabel* compressedSizeLabel = nullptr;
    QLabel* reductionLabel = nullptr;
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
    std::unique_ptr<CImage> uploadedImage;
    QImage originalImage;
    QImage compressedImage;
    QString previewPath;
    void updatePreview();
    void updateComparison();
    bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif
