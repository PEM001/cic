#include "CompareDialog.h"

#include <QFileInfo>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QGroupBox>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>
#include <QScrollArea>
#include <QUrl>
#include <QSignalBlocker>
#include <QResizeEvent>
#include <QtMath>

CompareDialog::CompareDialog(CImage* image, const CompressionOptions& options, QWidget* parent)
    : QDialog(parent), sourceImage(image), previewOptions(options)
{
    setWindowTitle(tr("Compare compression"));
    resize(1240, 800);
    setMinimumSize(960, 620);
    setAcceptDrops(true);
    setStyleSheet("QDialog { background: #ffffff; color: #202733; }");

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(14);

    auto* previewColumn = new QVBoxLayout();
    previewColumn->setSpacing(10);
    imageLabel = new QLabel(tr("Drag an image here or choose one from Compression Settings"), this);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setMinimumSize(520, 420);
    imageLabel->setMouseTracking(true);
    imageLabel->installEventFilter(this);
    imageLabel->setStyleSheet("QLabel { background: #f2f4f7; color: #5b6470; border: 1px solid #cbd2dc; border-radius: 6px; }");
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
    settingsBox->setMinimumWidth(290);
    settingsBox->setStyleSheet("QGroupBox { font-weight: 600; border: 1px solid #dce1e8; border-radius: 6px; margin-top: 8px; padding-top: 8px; } QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }");
    auto* settings = new QFormLayout(settingsBox);
    settings->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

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
    const int initialQuality = previewOptions.format == 2 ? previewOptions.pngQuality : previewOptions.format == 3 ? previewOptions.webpQuality : previewOptions.jpegQuality;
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
    maxSizeRow = new QWidget(settingsBox);
    auto* maxSizeLayout = new QHBoxLayout(maxSizeRow);
    maxSizeLayout->setContentsMargins(0, 0, 0, 0);
    maxSizeLayout->addWidget(maxSizeSpin, 1);
    maxSizeLayout->addWidget(maxSizeUnitCombo);

    chromaCombo = new QComboBox(settingsBox);
    const auto chromaOptions = getChromaSubsamplingOptions();
    for (auto it = chromaOptions.cbegin(); it != chromaOptions.cend(); ++it) chromaCombo->addItem(it.value(), it.key());
    const int chromaIndex = chromaCombo->findData(previewOptions.jpegChromaSubsampling);
    if (chromaIndex >= 0) chromaCombo->setCurrentIndex(chromaIndex);
    progressiveCheck = new QCheckBox(tr("Progressive JPEG"), settingsBox);
    progressiveCheck->setChecked(previewOptions.jpegProgressive != 0);
    jpegOptionsRow = new QWidget(settingsBox);
    auto* jpegLayout = new QVBoxLayout(jpegOptionsRow);
    jpegLayout->setContentsMargins(0, 0, 0, 0);
    jpegLayout->addWidget(chromaCombo);
    jpegLayout->addWidget(progressiveCheck);

    pngOptimizationSpin = new QSpinBox(settingsBox);
    pngOptimizationSpin->setRange(1, 6);
    pngOptimizationSpin->setValue(previewOptions.pngOptimizationLevel);
    pngOptionsRow = new QWidget(settingsBox);
    auto* pngLayout = new QVBoxLayout(pngOptionsRow);
    pngLayout->setContentsMargins(0, 0, 0, 0);
    pngLayout->addWidget(pngOptimizationSpin);

    tiffMethodCombo = new QComboBox(settingsBox);
    tiffMethodCombo->addItems({tr("None"), tr("LZW"), tr("Deflate"), tr("PackBits")});
    tiffMethodCombo->setCurrentIndex(qBound(0, previewOptions.tiffMethod, tiffMethodCombo->count() - 1));
    tiffDeflateSpin = new QSpinBox(settingsBox);
    tiffDeflateSpin->setRange(1, 9);
    tiffDeflateSpin->setValue(qBound(1, previewOptions.tiffDeflateLevel, 9));
    tiffOptionsRow = new QWidget(settingsBox);
    auto* tiffLayout = new QVBoxLayout(tiffOptionsRow);
    tiffLayout->setContentsMargins(0, 0, 0, 0);
    tiffLayout->addWidget(tiffMethodCombo);
    tiffLayout->addWidget(tiffDeflateSpin);

    settings->addRow(tr("Mode"), modeCombo);
    settings->addRow(tr("Format"), formatCombo);
    settings->addRow(tr("Quality"), qualityRow);
    qualityLabel = qobject_cast<QLabel*>(settings->labelForField(qualityRow));
    settings->addRow(tr("Max output size"), maxSizeRow);
    maxSizeLabel = qobject_cast<QLabel*>(settings->labelForField(maxSizeRow));
    settings->addRow(tr("Resize"), resizeCombo);
    settings->addRow(tr("Width"), widthSpin);
    widthLabel = qobject_cast<QLabel*>(settings->labelForField(widthSpin));
    settings->addRow(tr("Height"), heightSpin);
    heightLabel = qobject_cast<QLabel*>(settings->labelForField(heightSpin));
    settings->addRow(QString(), doNotEnlargeCheck);
    settings->addRow(tr("JPEG options"), jpegOptionsRow);
    settings->addRow(tr("PNG optimization"), pngOptionsRow);
    settings->addRow(tr("TIFF options"), tiffOptionsRow);
    settings->addRow(QString(), losslessCheck);
    settings->addRow(QString(), metadataCheck);

    dropButton = new QPushButton(tr("Choose Image\nDrag & Drop an image here"), settingsBox);
    dropButton->setAcceptDrops(true);
    dropButton->setMinimumHeight(88);
    dropButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    dropButton->setStyleSheet("QPushButton { background: #f7f9fc; border: 2px dashed #aab5c3; border-radius: 6px; color: #3f4b5b; padding: 10px; } QPushButton:hover { background: #eef4fb; border-color: #5b91c9; }");
    dropButton->installEventFilter(this);
    settings->addRow(dropButton);

    auto* note = new QLabel(tr("Preview only. No compressed file is saved beside the original or in the selected folder."), settingsBox);
    note->setWordWrap(true);
    note->setStyleSheet("color: #657080; font-weight: normal;");
    settings->addRow(note);
    root->addWidget(settingsBox, 1);

    previewTimer.setSingleShot(true);
    previewTimer.setInterval(350);
    connect(&previewTimer, &QTimer::timeout, this, &CompareDialog::updatePreview);
    connect(dropButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Choose image"), QString(), tr("Images (*.jpg *.jpeg *.png *.webp *.tif *.tiff)"));
        if (!path.isEmpty()) chooseImage(path);
    });
    connect(compareSlider, &QSlider::valueChanged, this, &CompareDialog::updateComparison);
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, qualityRow](int value) {
        previewOptions.compressionMode = static_cast<CompressionMode>(modeCombo->itemData(value).toInt());
        const bool sizeMode = previewOptions.compressionMode == SIZE;
        maxSizeRow->setVisible(sizeMode);
        if (maxSizeLabel) maxSizeLabel->setVisible(sizeMode);
        qualityRow->setVisible(!sizeMode);
        if (qualityLabel) qualityLabel->setVisible(!sizeMode);
        schedulePreview();
    });
    connect(formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.format = value; updateFormatOptions(); schedulePreview(); });
    auto updateQuality = [this](int value) {
        const QString selected = formatCombo->currentIndex() == 0
            ? (sourceImage ? sourceImage->getFormat() : QString())
            : getOutputSupportedFormats().value(formatCombo->currentIndex()).toLower();
        if (selected == "jpg" || selected == "jpeg") previewOptions.jpegQuality = value;
        else if (selected == "png") previewOptions.pngQuality = value;
        else if (selected == "webp") previewOptions.webpQuality = value;
        const QSignalBlocker sliderBlocker(qualitySlider);
        const QSignalBlocker spinBlocker(qualitySpin);
        qualitySlider->setValue(value);
        qualitySpin->setValue(value);
    };
    connect(qualitySlider, &QSlider::valueChanged, this, updateQuality);
    connect(qualitySlider, &QSlider::sliderReleased, this, &CompareDialog::schedulePreview);
    connect(qualitySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, updateQuality](int value) {
        updateQuality(value);
        schedulePreview();
    });
    connect(losslessCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.lossless = value; schedulePreview(); });
    connect(metadataCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.keepMetadata = value; schedulePreview(); });
    connect(resizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) {
        previewOptions.fitTo = value;
        previewOptions.resize = value != NO_RESIZE;
        const bool showDimensions = value != NO_RESIZE;
        widthSpin->setVisible(showDimensions);
        heightSpin->setVisible(showDimensions);
        if (widthLabel) widthLabel->setVisible(showDimensions);
        if (heightLabel) heightLabel->setVisible(showDimensions);
        schedulePreview();
    });
    connect(widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.width = value; schedulePreview(); });
    connect(heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.height = value; schedulePreview(); });
    connect(widthSpin, &QSpinBox::editingFinished, this, &CompareDialog::schedulePreview);
    connect(heightSpin, &QSpinBox::editingFinished, this, &CompareDialog::schedulePreview);
    connect(doNotEnlargeCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.doNotEnlarge = value; schedulePreview(); });
    connect(maxSizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.maxOutputSize.maxOutputSize = static_cast<size_t>(value); schedulePreview(); });
    connect(maxSizeSpin, &QSpinBox::editingFinished, this, &CompareDialog::schedulePreview);
    connect(maxSizeUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.maxOutputSize.unit = static_cast<MaxOutputSizeUnit>(value); schedulePreview(); });
    connect(chromaCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.jpegChromaSubsampling = chromaCombo->itemData(value).toInt(); schedulePreview(); });
    connect(progressiveCheck, &QCheckBox::toggled, this, [this](bool value) { previewOptions.jpegProgressive = value ? 1 : 0; schedulePreview(); });
    connect(pngOptimizationSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.pngOptimizationLevel = value; schedulePreview(); });
    connect(pngOptimizationSpin, &QSpinBox::editingFinished, this, &CompareDialog::schedulePreview);
    connect(tiffMethodCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int value) { previewOptions.tiffMethod = value; schedulePreview(); });
    connect(tiffDeflateSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) { previewOptions.tiffDeflateLevel = value; schedulePreview(); });
    connect(tiffDeflateSpin, &QSpinBox::editingFinished, this, &CompareDialog::schedulePreview);

    const bool sizeMode = previewOptions.compressionMode == SIZE;
    maxSizeRow->setVisible(sizeMode);
    if (maxSizeLabel) maxSizeLabel->setVisible(sizeMode);
    qualityRow->setVisible(!sizeMode);
    if (qualityLabel) qualityLabel->setVisible(!sizeMode);
    const bool showDimensions = previewOptions.fitTo != NO_RESIZE;
    widthSpin->setVisible(showDimensions);
    heightSpin->setVisible(showDimensions);
    if (widthLabel) widthLabel->setVisible(showDimensions);
    if (heightLabel) heightLabel->setVisible(showDimensions);
    updateFormatOptions();
    if (sourceImage) updatePreview();
}

void CompareDialog::updateFormatOptions()
{
    QString format = getOutputSupportedFormats().value(previewOptions.format).toLower();
    if (previewOptions.format == 0 && sourceImage) format = sourceImage->getFormat();
    const bool jpeg = format == "jpg" || format == "jpeg";
    const bool png = format == "png";
    const bool webp = format == "webp";
    const bool tiff = format == "tiff" || format == "tif";
    qualitySlider->setEnabled(jpeg || webp || png);
    qualitySpin->setEnabled(jpeg || webp || png);
    const int selectedQuality = jpeg ? previewOptions.jpegQuality : png ? previewOptions.pngQuality : webp ? previewOptions.webpQuality : 0;
    if (jpeg || png || webp) {
        const QSignalBlocker sliderBlocker(qualitySlider);
        const QSignalBlocker spinBlocker(qualitySpin);
        qualitySlider->setValue(selectedQuality);
        qualitySpin->setValue(selectedQuality);
    }
    jpegOptionsRow->setVisible(jpeg);
    pngOptionsRow->setVisible(png);
    tiffOptionsRow->setVisible(tiff);
}

void CompareDialog::chooseImage(const QString& path)
{
    try {
        auto candidate = std::make_unique<CImage>(path);
        uploadedImage = std::move(candidate);
        sourceImage = uploadedImage.get();
        updateFormatOptions();
        zoomFactor = 1.0;
        panOffset = QPointF();
        updatePreview();
    } catch (...) {
        QMessageBox::warning(this, tr("Compare"), tr("The selected image could not be opened."));
    }
}

void CompareDialog::schedulePreview()
{
    if (sourceImage) previewTimer.start();
}

void CompareDialog::updatePreview()
{
    if (!sourceImage) return;
    if (previewDirectory.path().isEmpty()) {
        QMessageBox::warning(this, tr("Compare"), tr("A temporary preview folder could not be created."));
        return;
    }
    const QString outputFormat = getOutputSupportedFormats().value(previewOptions.format).toLower();
    previewPath = previewDirectory.filePath("compare-preview." + outputFormat);
    QFile::remove(previewPath);
    if (!sourceImage->previewToFile(previewOptions, previewPath)) {
        compressedImage = QImage();
        compressedSizeLabel->setText(tr("Compressed Size\nFailed"));
        reductionLabel->setText(tr("Reduction\n—"));
        updateComparison();
        return;
    }
    originalImage.load(sourceImage->getFullPath());
    compressedImage.load(previewPath);
    const qint64 originalSize = QFileInfo(sourceImage->getFullPath()).size();
    const qint64 compressedSize = QFileInfo(previewPath).size();
    originalSizeLabel->setText(tr("Original Size\n%1").arg(toHumanSize(originalSize)));
    compressedSizeLabel->setText(tr("Compressed Size\n%1").arg(toHumanSize(compressedSize)));
    const double reduction = originalSize > 0 ? 100.0 * (1.0 - static_cast<double>(compressedSize) / originalSize) : 0.0;
    reductionLabel->setText(tr("Reduction\n%1%").arg(QString::number(reduction, 'f', 1)));
    updateComparison();
}

void CompareDialog::updateComparison()
{
    if (!imageLabel) return;
    const QSize target = imageLabel->size();
    QImage canvas(target, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(QColor("#f2f4f7"));
    if (originalImage.isNull() || compressedImage.isNull()) {
        imageLabel->setPixmap(QPixmap::fromImage(canvas));
        return;
    }

    const QSize fitted = originalImage.size().scaled(target, Qt::KeepAspectRatio);
    const QSizeF renderedSize(fitted.width() * zoomFactor, fitted.height() * zoomFactor);
    const QPointF topLeft((target.width() - renderedSize.width()) / 2.0 + panOffset.x(),
                          (target.height() - renderedSize.height()) / 2.0 + panOffset.y());
    const QRectF imageRect(topLeft, renderedSize);
    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(imageRect, originalImage);
    // The comparison divider belongs to the viewport, not the zoomed image.
    const qreal split = target.width() * compareSlider->value() / 100.0;
    painter.save();
    painter.setClipRect(QRectF(split, 0, target.width() - split, target.height()));
    painter.drawImage(imageRect, compressedImage);
    painter.restore();
    painter.setPen(QPen(Qt::white, 2));
    painter.drawLine(QPointF(split, 0), QPointF(split, target.height()));
    painter.setBrush(QColor("#168b68"));
    painter.drawEllipse(QPointF(split, target.height() / 2.0), 14, 14);
    painter.setPen(Qt::white);
    painter.drawText(QRectF(split - 12, target.height() / 2.0 - 9, 24, 18), Qt::AlignCenter, "↔");
    painter.end();
    imageLabel->setPixmap(QPixmap::fromImage(canvas));
}

void CompareDialog::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
    else QDialog::dragEnterEvent(event);
}

void CompareDialog::dropEvent(QDropEvent* event)
{
    if (!event->mimeData()->hasUrls()) return;
    for (const QUrl& url : event->mimeData()->urls()) {
        if (url.isLocalFile()) {
            chooseImage(url.toLocalFile());
            event->acceptProposedAction();
            return;
        }
    }
}

void CompareDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    updateComparison();
}

bool CompareDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == dropButton) {
        if (event->type() == QEvent::DragEnter) {
            auto* drag = static_cast<QDragEnterEvent*>(event);
            if (drag->mimeData()->hasUrls()) { drag->acceptProposedAction(); return true; }
        }
        if (event->type() == QEvent::Drop) {
            auto* drop = static_cast<QDropEvent*>(event);
            if (drop->mimeData()->hasUrls()) {
                for (const QUrl& url : drop->mimeData()->urls()) if (url.isLocalFile()) { chooseImage(url.toLocalFile()); drop->acceptProposedAction(); return true; }
            }
        }
    }

    if (watched == imageLabel) {
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const QPointF cursor = wheel->position();
#else
            const QPointF cursor = wheel->pos();
#endif
            const qreal oldZoom = zoomFactor;
            qreal nextZoom = oldZoom * (wheel->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15);
            nextZoom = qBound(0.25, nextZoom, 8.0);
            const qreal stops[] = {1.0, 2.0, 3.0};
            for (qreal stop : stops) if (qAbs(nextZoom - stop) < 0.09) nextZoom = stop;
            const QPointF center(imageLabel->width() / 2.0, imageLabel->height() / 2.0);
            panOffset = cursor - center - (cursor - center - panOffset) * (nextZoom / oldZoom);
            zoomFactor = nextZoom;
            compareSlider->setValue(50);
            updateComparison();
            wheel->accept();
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                const qreal split = imageLabel->width() * compareSlider->value() / 100.0;
                draggingDivider = !originalImage.isNull() && qAbs(mouse->pos().x() - split) <= 22;
                panning = !draggingDivider;
                lastPanPosition = mouse->pos();
                return true;
            }
        }
        if (event->type() == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if ((mouse->buttons() & Qt::LeftButton) && draggingDivider) {
                const int value = imageLabel->width() > 0
                    ? static_cast<int>(mouse->pos().x() * 100.0 / imageLabel->width()) : 50;
                compareSlider->setValue(qBound(0, value, 100));
                return true;
            }
            if (panning && (mouse->buttons() & Qt::LeftButton)) {
                panOffset += mouse->pos() - lastPanPosition;
                lastPanPosition = mouse->pos();
                updateComparison();
                return true;
            }
        }
        if (event->type() == QEvent::MouseButtonRelease) {
            panning = false;
            draggingDivider = false;
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
