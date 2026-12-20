#include "CompareDialog.h"

#include <QFileInfo>
#include <QMouseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QGroupBox>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>

CompareDialog::CompareDialog(CImage* image, const CompressionOptions& options, QWidget* parent)
    : QDialog(parent), sourceImage(image), previewOptions(options)
{
    setWindowTitle(tr("Compare compression"));
    resize(1180, 760);
    setMinimumSize(900, 600);
    setStyleSheet("QDialog { background: palette(window); }");

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    auto* previewColumn = new QVBoxLayout();
    previewColumn->setSpacing(10);
    auto* uploadButton = new QPushButton(tr("Choose image..."), this);
    uploadButton->setToolTip(tr("Select an image to preview. No output file will be saved."));
    previewColumn->addWidget(uploadButton, 0, Qt::AlignLeft);

    imageLabel = new QLabel(tr("Choose an image to compare"), this);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setMinimumSize(500, 380);
    imageLabel->setMouseTracking(true);
    imageLabel->installEventFilter(this);
    imageLabel->setStyleSheet("QLabel { background: #f2f4f7; color: #5b6470; border: 1px solid #cbd2dc; }");
    previewColumn->addWidget(imageLabel, 1);

    compareSlider = new QSlider(Qt::Horizontal, this);
    compareSlider->setRange(0, 100);
    compareSlider->setValue(50);
    previewColumn->addWidget(compareSlider);

    auto* stats = new QHBoxLayout();
    originalSizeLabel = new QLabel(tr("Original Size\n—"), this);
    compressedSizeLabel = new QLabel(tr("Compressed Size\n—"), this);
    reductionLabel = new QLabel(tr("Reduction\n—"), this);
    for (QLabel* label : {originalSizeLabel, compressedSizeLabel, reductionLabel}) {
        label->setAlignment(Qt::AlignCenter);
        label->setMinimumHeight(58);
        label->setStyleSheet("QLabel { background: #f4f6f9; border: 1px solid #dce1e8; border-radius: 5px; padding: 8px; }");
        stats->addWidget(label, 1);
    }
    previewColumn->addLayout(stats);
    root->addLayout(previewColumn, 4);

    auto* settingsBox = new QGroupBox(tr("Compression Settings"), this);
    settingsBox->setMinimumWidth(270);
    auto* settings = new QFormLayout(settingsBox);
    modeCombo = new QComboBox(settingsBox);
    modeCombo->addItem(tr("Quality"), QUALITY);
    modeCombo->addItem(tr("Size"), SIZE);
    modeCombo->setCurrentIndex(previewOptions.compressionMode == SIZE ? 1 : 0);
    formatCombo = new QComboBox(settingsBox);
    formatCombo->addItems(getOutputSupportedFormats());
    formatCombo->setCurrentIndex(qBound(0, previewOptions.format, formatCombo->count() - 1));
    qualitySlider = new QSlider(Qt::Horizontal, settingsBox);
    qualitySlider->setRange(0, 100);
    qualitySpin = new QSpinBox(settingsBox);
    qualitySpin->setRange(0, 100);
    const int initialQuality = previewOptions.format == 1 ? previewOptions.pngQuality : previewOptions.format == 2 ? previewOptions.webpQuality : previewOptions.jpegQuality;
    qualitySlider->setValue(initialQuality);
    qualitySpin->setValue(initialQuality);
    auto* qualityRow = new QWidget(settingsBox);
    auto* qualityLayout = new QHBoxLayout(qualityRow);
    qualityLayout->setContentsMargins(0, 0, 0, 0);
    qualityLayout->addWidget(qualitySlider, 1);
    qualityLayout->addWidget(qualitySpin);
    losslessCheck = new QCheckBox(tr("Lossless"), settingsBox);
    losslessCheck->setChecked(previewOptions.lossless);
    metadataCheck = new QCheckBox(tr("Keep metadata"), settingsBox);
    metadataCheck->setChecked(previewOptions.keepMetadata);
    resizeCombo = new QComboBox(settingsBox);
    resizeCombo->addItems({tr("No resize"), tr("Dimensions"), tr("Percentage"), tr("Short edge"), tr("Long edge"), tr("Fixed width"), tr("Fixed height")});
    resizeCombo->setCurrentIndex(qBound(0, previewOptions.fitTo, resizeCombo->count() - 1));
    widthSpin = new QSpinBox(settingsBox);
    widthSpin->setRange(1, 99999);
    widthSpin->setValue(qMax(1, previewOptions.width));
    heightSpin = new QSpinBox(settingsBox);
    heightSpin->setRange(1, 99999);
    heightSpin->setValue(qMax(1, previewOptions.height));
    doNotEnlargeCheck = new QCheckBox(tr("Do not enlarge"), settingsBox);
    doNotEnlargeCheck->setChecked(previewOptions.doNotEnlarge);
    maxSizeSpin = new QSpinBox(settingsBox);
    maxSizeSpin->setRange(1, 999999);
    maxSizeSpin->setValue(qMax(1, static_cast<int>(previewOptions.maxOutputSize.maxOutputSize)));
    maxSizeUnitCombo = new QComboBox(settingsBox);
    maxSizeUnitCombo->addItems({tr("Bytes"), tr("KB"), tr("MB"), tr("%")});
    maxSizeUnitCombo->setCurrentIndex(static_cast<int>(previewOptions.maxOutputSize.unit));
    chromaCombo = new QComboBox(settingsBox);
    const auto chromaOptions = getChromaSubsamplingOptions();
    for (auto it = chromaOptions.cbegin(); it != chromaOptions.cend(); ++it) chromaCombo->addItem(it.value(), it.key());
    const int chromaIndex = chromaCombo->findData(previewOptions.jpegChromaSubsampling);
    if (chromaIndex >= 0) chromaCombo->setCurrentIndex(chromaIndex);
    progressiveCheck = new QCheckBox(tr("Progressive JPEG"), settingsBox);
    progressiveCheck->setChecked(previewOptions.jpegProgressive != 0);
    pngOptimizationSpin = new QSpinBox(settingsBox);
    pngOptimizationSpin->setRange(1, 6);
    pngOptimizationSpin->setValue(previewOptions.pngOptimizationLevel);
    tiffMethodCombo = new QComboBox(settingsBox);
    tiffMethodCombo->addItems({tr("None"), tr("LZW"), tr("Deflate"), tr("PackBits")});
    tiffMethodCombo->setCurrentIndex(qBound(0, previewOptions.tiffMethod, tiffMethodCombo->count() - 1));
    tiffDeflateSpin = new QSpinBox(settingsBox);
    tiffDeflateSpin->setRange(1, 9);
    tiffDeflateSpin->setValue(qBound(1, previewOptions.tiffDeflateLevel, 9));
    settings->addRow(tr("Mode"), modeCombo);
    settings->addRow(tr("Format"), formatCombo);
    settings->addRow(tr("Quality"), qualityRow);
    settings->addRow(tr("Resize"), resizeCombo);
    settings->addRow(tr("Width"), widthSpin);
    settings->addRow(tr("Height"), heightSpin);
    settings->addRow(QString(), doNotEnlargeCheck);
    auto* maxSizeRow = new QWidget(settingsBox);
    auto* maxSizeLayout = new QHBoxLayout(maxSizeRow);
    maxSizeLayout->setContentsMargins(0, 0, 0, 0);
    maxSizeLayout->addWidget(maxSizeSpin, 1);
    maxSizeLayout->addWidget(maxSizeUnitCombo);
    settings->addRow(tr("Max output size"), maxSizeRow);
    settings->addRow(tr("JPEG subsampling"), chromaCombo);
    settings->addRow(QString(), progressiveCheck);
    settings->addRow(tr("PNG optimization"), pngOptimizationSpin);
    settings->addRow(tr("TIFF compression"), tiffMethodCombo);
    settings->addRow(tr("TIFF deflate level"), tiffDeflateSpin);
    settings->addRow(QString(), losslessCheck);
    settings->addRow(QString(), metadataCheck);
    auto* refreshButton = new QPushButton(tr("Update preview"), settingsBox);
    settings->addRow(refreshButton);
    auto* note = new QLabel(tr("Preview only. The original image is never modified and no compressed file is placed beside it or in the selected folder."), settingsBox);
    note->setWordWrap(true);
    note->setStyleSheet("color: #657080;");
    settings->addRow(note);
    root->addWidget(settingsBox, 1);

    connect(uploadButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Choose image"), QString(), tr("Images (*.jpg *.jpeg *.png *.webp *.tif *.tiff)"));
        if (path.isEmpty()) return;
        try {
            uploadedImage = std::make_unique<CImage>(path);
            sourceImage = uploadedImage.get();
            updatePreview();
        } catch (...) {
            QMessageBox::warning(this, tr("Compare"), tr("The selected image could not be opened."));
        }
    });
    connect(compareSlider, &QSlider::valueChanged, this, &CompareDialog::updateComparison);
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.compressionMode = static_cast<CompressionMode>(value); });
    connect(formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.format = value; });
    auto updateQuality = [this](int value) {
        previewOptions.jpegQuality = value;
        previewOptions.pngQuality = value;
        previewOptions.webpQuality = value;
        if (qualitySlider->value() != value) qualitySlider->setValue(value);
        if (qualitySpin->value() != value) qualitySpin->setValue(value);
    };
    connect(qualitySlider, &QSlider::valueChanged, this, updateQuality);
    connect(qualitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, updateQuality);
    connect(losslessCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.lossless = value; });
    connect(metadataCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.keepMetadata = value; });
    connect(resizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.fitTo = value; previewOptions.resize = value != NO_RESIZE; });
    connect(widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.width = value; });
    connect(heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.height = value; });
    connect(doNotEnlargeCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.doNotEnlarge = value; });
    connect(maxSizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.maxOutputSize.maxOutputSize = static_cast<size_t>(value); });
    connect(maxSizeUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.maxOutputSize.unit = static_cast<MaxOutputSizeUnit>(value); });
    connect(chromaCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.jpegChromaSubsampling = chromaCombo->itemData(value).toInt(); });
    connect(progressiveCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.jpegProgressive = value ? 1 : 0; });
    connect(pngOptimizationSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.pngOptimizationLevel = value; });
    connect(tiffMethodCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.tiffMethod = value; });
    connect(tiffDeflateSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.tiffDeflateLevel = value; });
    connect(refreshButton, &QPushButton::clicked, this, &CompareDialog::updatePreview);

    updatePreview();
}

void CompareDialog::updatePreview()
{
    if (!sourceImage) return;
    if (previewDirectory.path().isEmpty()) {
        QMessageBox::warning(this, tr("Compare"), tr("A temporary preview folder could not be created."));
        return;
    }
    previewPath = previewDirectory.filePath("compare-preview." + getOutputSupportedFormats().at(qBound(0, previewOptions.format, getOutputSupportedFormats().size() - 1)).toLower());
    QFile::remove(previewPath);
    if (!sourceImage->previewToFile(previewOptions, previewPath)) {
        QMessageBox::warning(this, tr("Compare"), tr("The compression preview could not be generated."));
        return;
    }
    originalImage.load(sourceImage->getFullPath());
    compressedImage.load(previewPath);
    originalSizeLabel->setText(tr("Original Size\n%1").arg(toHumanSize(QFileInfo(sourceImage->getFullPath()).size())));
    const qint64 compressedSize = QFileInfo(previewPath).size();
    compressedSizeLabel->setText(tr("Compressed Size\n%1").arg(toHumanSize(compressedSize)));
    const double reduction = QFileInfo(sourceImage->getFullPath()).size() > 0
        ? 100.0 * (1.0 - static_cast<double>(compressedSize) / QFileInfo(sourceImage->getFullPath()).size()) : 0.0;
    reductionLabel->setText(tr("Reduction\n%1%").arg(QString::number(reduction, 'f', 1)));
    updateComparison();
}

void CompareDialog::updateComparison()
{
    if (originalImage.isNull() || compressedImage.isNull() || !imageLabel) return;
    const QSize target = imageLabel->size();
    QImage before = originalImage.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage after = compressedImage.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage canvas(target, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(QColor("#f2f4f7"));
    const QRect rect((target.width() - before.width()) / 2, (target.height() - before.height()) / 2, before.width(), before.height());
    QPainter painter(&canvas);
    painter.drawImage(rect, before);
    const int split = rect.left() + rect.width() * compareSlider->value() / 100;
    painter.save();
    painter.setClipRect(QRect(split, rect.top(), rect.right() - split + 1, rect.height()));
    painter.drawImage(rect, after);
    painter.restore();
    painter.setPen(QPen(Qt::white, 2));
    painter.drawLine(split, rect.top(), split, rect.bottom());
    painter.setBrush(QColor("#168b68"));
    painter.setPen(QPen(Qt::white, 2));
    painter.drawEllipse(QPoint(split, rect.center().y()), 13, 13);
    painter.setPen(Qt::white);
    painter.drawText(QRect(split - 10, rect.center().y() - 8, 20, 16), Qt::AlignCenter, "↔");
    painter.end();
    imageLabel->setPixmap(QPixmap::fromImage(canvas));
}

bool CompareDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == imageLabel && (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonPress)) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (event->type() == QEvent::MouseButtonPress || (mouse->buttons() & Qt::LeftButton)) {
            const int value = qBound(0, mouse->pos().x() * 100 / qMax(1, imageLabel->width()), 100);
            compareSlider->setValue(value);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
