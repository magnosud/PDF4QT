// MIT License
//
// Copyright (c) 2018-2026 Jakub Melka and Contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdfprintdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPageSize>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinterInfo>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include "pdfdbgheap.h"

namespace pdfviewer
{

/// Displays a single sheet of paper with the page
class PDFPrintPreviewWidget : public QWidget
{
public:
    explicit PDFPrintPreviewWidget(PDFPrintDialog* dialog) :
        QWidget(dialog),
        m_dialog(dialog)
    {
        setMinimumSize(380, 460);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void invalidate()
    {
        m_image = QImage();
        update();
    }

protected:
    virtual void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        m_image = QImage();
    }

    virtual void wheelEvent(QWheelEvent* event) override
    {
        if (event->angleDelta().y() != 0)
        {
            m_dialog->setPreviewPosition(m_dialog->m_previewPosition + (event->angleDelta().y() < 0 ? 1 : -1));
        }
        event->accept();
    }

    virtual void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.fillRect(rect(), palette().color(QPalette::Mid));

        if (m_dialog->m_pageIndices.empty())
        {
            painter.setPen(palette().color(QPalette::Text));
            painter.drawText(rect(), Qt::AlignCenter, PDFPrintDialog::tr("No pages to print"));
            return;
        }

        if (m_image.isNull())
        {
            renderPreview();
        }

        QRectF target(QPointF(), m_image.deviceIndependentSize());
        target.moveCenter(QRectF(rect()).center());
        painter.fillRect(target.translated(3, 3), QColor(0, 0, 0, 60));
        painter.drawImage(target.topLeft(), m_image);
        painter.setPen(QColor(0, 0, 0, 90));
        painter.drawRect(target);
    }

private:
    void renderPreview()
    {
        const pdf::PDFInteger pageIndex = m_dialog->m_pageIndices[m_dialog->m_previewPosition];
        const QPageLayout pageLayout = m_dialog->getPageLayout(pageIndex);
        const QSizeF paperSize = pageLayout.fullRect(QPageLayout::Point).size();
        const QMarginsF margins = pageLayout.margins(QPageLayout::Point);

        const QSizeF available = QSizeF(size()) - QSizeF(32, 32);
        const qreal scale = qMin(available.width() / paperSize.width(), available.height() / paperSize.height());
        const QSize imageSize = (paperSize * scale * devicePixelRatioF()).toSize().expandedTo(QSize(1, 1));

        m_image = QImage(imageSize, QImage::Format_ARGB32_Premultiplied);
        m_image.fill(Qt::white);

        const QRectF paperRect(QPointF(0, 0), QSizeF(imageSize));
        const qreal pixelsPerPoint = imageSize.width() / paperSize.width();
        const QRectF printableRect = paperRect.marginsRemoved(margins * pixelsPerPoint);

        {
            QPainter painter(&m_image);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);

            // The printer can't print at the edge of the paper, the page is cut off there
            painter.setClipRect(printableRect);
            const QSizeF pageSize = m_dialog->m_document.pageSizes[pageIndex] * pixelsPerPoint;
            m_dialog->m_document.drawPage(&painter, PDFPrintDialog::getPageRectangle(pageSize, paperRect, printableRect, m_dialog->getScaling()), pageIndex);
        }

        if (m_dialog->isGrayscale())
        {
            m_image = m_image.convertToFormat(QImage::Format_Grayscale8);
        }
        m_image.setDevicePixelRatio(devicePixelRatioF());
    }

    PDFPrintDialog* m_dialog;
    QImage m_image;
};

PDFPrintDialog::PDFPrintDialog(Document document, QPrinter::PrinterMode printerMode, QWidget* parent) :
    QDialog(parent),
    m_document(std::move(document)),
    m_printerMode(printerMode)
{
    setWindowTitle(!m_document.name.isEmpty() ? tr("Print - %1").arg(m_document.name) : tr("Print"));
    resize(920, 680);

    m_printerComboBox = new QComboBox(this);
    m_printerComboBox->setObjectName("printerComboBox");
    const QString defaultPrinter = QPrinterInfo::defaultPrinterName();
    for (const QString& printerName : QPrinterInfo::availablePrinterNames())
    {
        m_printerComboBox->addItem(printerName);
        if (printerName == defaultPrinter)
        {
            m_printerComboBox->setCurrentIndex(m_printerComboBox->count() - 1);
        }
    }
    m_printerComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_printerComboBox->setMinimumContentsLength(20);

    m_copiesSpinBox = new QSpinBox(this);
    m_copiesSpinBox->setObjectName("copiesSpinBox");
    m_copiesSpinBox->setRange(1, 999);
    m_collateCheckBox = new QCheckBox(tr("Collate"), this);
    m_collateCheckBox->setToolTip(tr("Print the whole document before the next copy"));
    m_collateCheckBox->setChecked(true);

    m_pagesComboBox = new QComboBox(this);
    m_pagesComboBox->setObjectName("pagesComboBox");
    m_pagesComboBox->addItem(tr("All pages"));
    m_pagesComboBox->addItem(tr("Current page (%1)").arg(m_document.currentPage + 1));
    m_pagesComboBox->addItem(tr("Choose pages"));
    m_pagesEdit = new QLineEdit(this);
    m_pagesEdit->setObjectName("pagesEdit");
    m_pagesEdit->setPlaceholderText(tr("For example 1-3, 5"));

    m_paperComboBox = new QComboBox(this);
    m_paperComboBox->setObjectName("paperComboBox");
    m_paperComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_paperComboBox->setMinimumContentsLength(20);

    m_orientationComboBox = new QComboBox(this);
    m_orientationComboBox->setObjectName("orientationComboBox");
    m_orientationComboBox->addItem(tr("Automatic"), int(Orientation::Automatic));
    m_orientationComboBox->addItem(tr("Portrait"), int(Orientation::Portrait));
    m_orientationComboBox->addItem(tr("Landscape"), int(Orientation::Landscape));

    m_colorComboBox = new QComboBox(this);
    m_colorComboBox->setObjectName("colorComboBox");
    m_duplexComboBox = new QComboBox(this);

    m_scalingComboBox = new QComboBox(this);
    m_scalingComboBox->setObjectName("scalingComboBox");
    m_scalingComboBox->addItem(tr("Fit the paper"), int(Scaling::FitPaper));
    m_scalingComboBox->addItem(tr("Shrink to printable area"), int(Scaling::FitPrintable));
    m_scalingComboBox->addItem(tr("Actual size (100 %)"), int(Scaling::ActualSize));

    QHBoxLayout* copiesLayout = new QHBoxLayout();
    copiesLayout->addWidget(m_copiesSpinBox, 1);
    copiesLayout->addWidget(m_collateCheckBox);

    QFormLayout* formLayout = new QFormLayout();
    formLayout->setRowWrapPolicy(QFormLayout::WrapAllRows);
    formLayout->addRow(tr("Printer"), m_printerComboBox);
    formLayout->addRow(tr("Copies"), copiesLayout);
    formLayout->addRow(tr("Pages"), m_pagesComboBox);
    formLayout->addRow(m_pagesEdit);
    formLayout->addRow(tr("Paper"), m_paperComboBox);
    formLayout->addRow(tr("Orientation"), m_orientationComboBox);
    formLayout->addRow(tr("Color"), m_colorComboBox);
    formLayout->addRow(tr("Sides"), m_duplexComboBox);
    formLayout->addRow(tr("Size"), m_scalingComboBox);

    QPushButton* windowsSettingsButton = new QPushButton(tr("More printer settings..."), this);
    windowsSettingsButton->setAutoDefault(false);
    windowsSettingsButton->setEnabled(m_printerComboBox->count() > 0);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setObjectName("messageLabel");
    m_messageLabel->setWordWrap(true);

    QVBoxLayout* settingsLayout = new QVBoxLayout();
    settingsLayout->addLayout(formLayout);
    settingsLayout->addWidget(windowsSettingsButton);
    settingsLayout->addWidget(m_messageLabel);
    settingsLayout->addStretch(1);

    m_previewWidget = new PDFPrintPreviewWidget(this);
    m_previousButton = new QToolButton(this);
    m_previousButton->setObjectName("previousButton");
    m_previousButton->setArrowType(Qt::LeftArrow);
    m_previousButton->setToolTip(tr("Previous page"));
    m_nextButton = new QToolButton(this);
    m_nextButton->setObjectName("nextButton");
    m_nextButton->setArrowType(Qt::RightArrow);
    m_nextButton->setToolTip(tr("Next page"));
    m_previewLabel = new QLabel(this);
    m_previewLabel->setObjectName("previewLabel");
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setMinimumWidth(200);

    QHBoxLayout* previewButtonsLayout = new QHBoxLayout();
    previewButtonsLayout->addStretch(1);
    previewButtonsLayout->addWidget(m_previousButton);
    previewButtonsLayout->addWidget(m_previewLabel);
    previewButtonsLayout->addWidget(m_nextButton);
    previewButtonsLayout->addStretch(1);

    QVBoxLayout* previewLayout = new QVBoxLayout();
    previewLayout->addWidget(m_previewWidget, 1);
    previewLayout->addLayout(previewButtonsLayout);

    QHBoxLayout* mainLayout = new QHBoxLayout();
    mainLayout->setSpacing(18);
    mainLayout->addLayout(settingsLayout);
    mainLayout->addLayout(previewLayout, 1);

    m_printButton = new QPushButton(tr("Print"), this);
    m_printButton->setObjectName("printButton");
    m_printButton->setDefault(true);
    m_printButton->setMinimumWidth(120);
    QPushButton* cancelButton = new QPushButton(tr("Cancel"), this);
    cancelButton->setAutoDefault(false);
    cancelButton->setMinimumWidth(100);
    QHBoxLayout* buttonsLayout = new QHBoxLayout();
    buttonsLayout->addStretch(1);
    buttonsLayout->addWidget(cancelButton);
    buttonsLayout->addWidget(m_printButton);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addLayout(mainLayout, 1);
    layout->addLayout(buttonsLayout);

    onPrinterChanged();

    connect(m_printerComboBox, &QComboBox::currentIndexChanged, this, &PDFPrintDialog::onPrinterChanged);
    for (QComboBox* comboBox : { m_pagesComboBox, m_paperComboBox, m_orientationComboBox, m_colorComboBox, m_duplexComboBox, m_scalingComboBox })
    {
        connect(comboBox, &QComboBox::currentIndexChanged, this, &PDFPrintDialog::onSettingsChanged);
    }
    connect(m_pagesComboBox, &QComboBox::activated, this, [this](int index)
    {
        if (index == 2)
        {
            m_pagesEdit->setFocus();
        }
    });
    connect(m_pagesEdit, &QLineEdit::textChanged, this, &PDFPrintDialog::onSettingsChanged);
    connect(m_copiesSpinBox, &QSpinBox::valueChanged, this, &PDFPrintDialog::onSettingsChanged);
    connect(m_collateCheckBox, &QCheckBox::toggled, this, &PDFPrintDialog::onSettingsChanged);
    connect(windowsSettingsButton, &QPushButton::clicked, this, &PDFPrintDialog::onWindowsSettings);
    connect(m_previousButton, &QToolButton::clicked, this, [this]() { setPreviewPosition(m_previewPosition - 1); });
    connect(m_nextButton, &QToolButton::clicked, this, [this]() { setPreviewPosition(m_previewPosition + 1); });
    connect(m_printButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
}

PDFPrintDialog::~PDFPrintDialog() = default;

QString PDFPrintDialog::getPrinterName() const
{
    return m_printer->printerName();
}

std::vector<pdf::PDFInteger> PDFPrintDialog::parsePages(const QString& text, pdf::PDFInteger pageCount)
{
    static const QRegularExpression expression("^(\\d*)\\s*(-?)\\s*(\\d*)$");

    std::vector<pdf::PDFInteger> result;
    for (const QString& part : text.split(QRegularExpression("[,;]"), Qt::SkipEmptyParts))
    {
        const QRegularExpressionMatch match = expression.match(part.trimmed());
        const QString firstText = match.captured(1);
        const QString lastText = match.captured(3);
        const bool isRange = !match.captured(2).isEmpty();
        if (!match.hasMatch() || (firstText.isEmpty() && lastText.isEmpty()) || (!isRange && !lastText.isEmpty()))
        {
            return {};
        }

        const pdf::PDFInteger first = !firstText.isEmpty() ? firstText.toLongLong() : 1;
        const pdf::PDFInteger last = !isRange ? first : (!lastText.isEmpty() ? lastText.toLongLong() : pageCount);
        if (first < 1 || last < first || last > pageCount)
        {
            return {};
        }

        for (pdf::PDFInteger page = first; page <= last; ++page)
        {
            result.push_back(page - 1);
        }
    }
    return result;
}

QRectF PDFPrintDialog::getPageRectangle(QSizeF pageSize, QRectF paperRect, QRectF printableRect, Scaling scaling)
{
    const QRectF area = scaling == Scaling::FitPrintable ? printableRect : paperRect;
    const QSizeF size = scaling == Scaling::ActualSize ? pageSize : pageSize.scaled(area.size(), Qt::KeepAspectRatio);
    QRectF result(QPointF(0, 0), size);
    result.moveCenter(area.center());
    return result;
}

PDFPrintDialog::Orientation PDFPrintDialog::getOrientation() const
{
    return static_cast<Orientation>(m_orientationComboBox->currentData().toInt());
}

PDFPrintDialog::Scaling PDFPrintDialog::getScaling() const
{
    return static_cast<Scaling>(m_scalingComboBox->currentData().toInt());
}

bool PDFPrintDialog::isGrayscale() const
{
    return m_printer->colorMode() == QPrinter::GrayScale;
}

QPageLayout PDFPrintDialog::getPageLayout(pdf::PDFInteger pageIndex) const
{
    bool isLandscape = getOrientation() == Orientation::Landscape;
    if (getOrientation() == Orientation::Automatic)
    {
        const QSizeF pageSize = m_document.pageSizes[pageIndex];
        isLandscape = pageSize.width() > pageSize.height();
    }

    // Copy of the printer knows margins of the paper in both orientations
    QPageLayout pageLayout = m_printer->pageLayout();
    if ((pageLayout.orientation() == QPageLayout::Landscape) != isLandscape)
    {
        const QMarginsF margins = pageLayout.minimumMargins();
        pageLayout.setOrientation(isLandscape ? QPageLayout::Landscape : QPageLayout::Portrait);
        pageLayout.setMinimumMargins(isLandscape ? QMarginsF(margins.bottom(), margins.left(), margins.top(), margins.right())
                                                 : QMarginsF(margins.top(), margins.right(), margins.bottom(), margins.left()));
    }
    pageLayout.setMode(QPageLayout::StandardMode);
    pageLayout.setMargins(pageLayout.minimumMargins());
    return pageLayout;
}

void PDFPrintDialog::onPrinterChanged()
{
    const QPrinterInfo printerInfo = QPrinterInfo::printerInfo(m_printerComboBox->currentText());
    m_printer = !printerInfo.isNull() ? std::make_unique<QPrinter>(printerInfo, m_printerMode) : std::make_unique<QPrinter>(m_printerMode);
    m_printer->setFullPage(true);

    m_isUpdating = true;

    m_paperComboBox->clear();
    const QPageSize currentPageSize = m_printer->pageLayout().pageSize();
    for (const QPageSize& pageSize : printerInfo.supportedPageSizes())
    {
        m_paperComboBox->addItem(pageSize.name(), QVariant::fromValue(pageSize));
        if (pageSize.isEquivalentTo(currentPageSize) && m_paperComboBox->currentData().value<QPageSize>() != currentPageSize)
        {
            m_paperComboBox->setCurrentIndex(m_paperComboBox->count() - 1);
        }
    }
    m_paperComboBox->setEnabled(m_paperComboBox->count() > 0);

    const QList<QPrinter::ColorMode> colorModes = printerInfo.supportedColorModes();
    m_colorComboBox->clear();
    if (colorModes.isEmpty() || colorModes.contains(QPrinter::Color))
    {
        m_colorComboBox->addItem(tr("Color"), int(QPrinter::Color));
    }
    m_colorComboBox->addItem(tr("Black and white"), int(QPrinter::GrayScale));
    m_colorComboBox->setCurrentIndex(qMax(0, m_colorComboBox->findData(int(m_printer->colorMode()))));

    const QList<QPrinter::DuplexMode> duplexModes = printerInfo.supportedDuplexModes();
    m_duplexComboBox->clear();
    m_duplexComboBox->addItem(tr("One side"), int(QPrinter::DuplexNone));
    if (duplexModes.contains(QPrinter::DuplexLongSide))
    {
        m_duplexComboBox->addItem(tr("Both sides"), int(QPrinter::DuplexLongSide));
    }
    if (duplexModes.contains(QPrinter::DuplexShortSide))
    {
        m_duplexComboBox->addItem(tr("Both sides, flip on short edge"), int(QPrinter::DuplexShortSide));
    }
    m_duplexComboBox->setCurrentIndex(qMax(0, m_duplexComboBox->findData(int(m_printer->duplex()))));
    m_duplexComboBox->setEnabled(m_duplexComboBox->count() > 1);

    m_isUpdating = false;
    onSettingsChanged();
}

void PDFPrintDialog::onSettingsChanged()
{
    if (m_isUpdating)
    {
        return;
    }

    if (m_paperComboBox->currentIndex() >= 0)
    {
        m_printer->setPageSize(m_paperComboBox->currentData().value<QPageSize>());
    }
    m_printer->setColorMode(static_cast<QPrinter::ColorMode>(m_colorComboBox->currentData().toInt()));
    m_printer->setDuplex(static_cast<QPrinter::DuplexMode>(m_duplexComboBox->currentData().toInt()));
    m_printer->setCopyCount(m_copiesSpinBox->value());
    m_printer->setCollateCopies(m_collateCheckBox->isChecked());

    const pdf::PDFInteger pageCount = pdf::PDFInteger(m_document.pageSizes.size());
    m_pageIndices.clear();
    switch (m_pagesComboBox->currentIndex())
    {
        case 0:
            m_pageIndices = parsePages("1-", pageCount);
            break;

        case 1:
            m_pageIndices.push_back(m_document.currentPage);
            break;

        default:
            m_pageIndices = parsePages(m_pagesEdit->text(), pageCount);
            break;
    }
    m_pagesEdit->setVisible(m_pagesComboBox->currentIndex() == 2);
    m_collateCheckBox->setEnabled(m_copiesSpinBox->value() > 1);

    const bool hasPrinter = m_printerComboBox->count() > 0;
    QString message;
    if (!hasPrinter)
    {
        message = tr("No printer is installed in this computer.");
    }
    else if (m_pageIndices.empty() && !m_pagesEdit->text().isEmpty())
    {
        message = tr("Write pages from 1 to %1, for example 1-3, 5.").arg(pageCount);
    }
    m_messageLabel->setText(message);
    m_printButton->setEnabled(hasPrinter && !m_pageIndices.empty());

    updatePreview();
}

void PDFPrintDialog::onWindowsSettings()
{
    // Special settings of the printer (quality, tray, borderless print) are only in
    // the dialog of the operating system. Our dialog is updated, when it is confirmed.
    QPrintDialog* dialog = new QPrintDialog(m_printer.get(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("More printer settings"));
    dialog->setOptions(QAbstractPrintDialog::PrintShowPageSize | QAbstractPrintDialog::PrintCollateCopies);
    connect(dialog, &QDialog::accepted, this, [this]()
    {
        m_isUpdating = true;
        m_printerComboBox->blockSignals(true);
        m_printerComboBox->setCurrentText(m_printer->printerName());
        m_printerComboBox->blockSignals(false);
        for (int i = 0; i < m_paperComboBox->count(); ++i)
        {
            if (m_paperComboBox->itemData(i).value<QPageSize>().isEquivalentTo(m_printer->pageLayout().pageSize()))
            {
                m_paperComboBox->setCurrentIndex(i);
                break;
            }
        }
        m_colorComboBox->setCurrentIndex(qMax(0, m_colorComboBox->findData(int(m_printer->colorMode()))));
        m_duplexComboBox->setCurrentIndex(qMax(0, m_duplexComboBox->findData(int(m_printer->duplex()))));
        m_copiesSpinBox->setValue(m_printer->copyCount());
        m_isUpdating = false;
        onSettingsChanged();
    });
    dialog->open();
}

void PDFPrintDialog::setPreviewPosition(int position)
{
    position = qBound(0, position, qMax(0, int(m_pageIndices.size()) - 1));
    if (position != m_previewPosition)
    {
        m_previewPosition = position;
        updatePreview();
    }
}

void PDFPrintDialog::updatePreview()
{
    const int count = int(m_pageIndices.size());
    m_previewPosition = qBound(0, m_previewPosition, qMax(0, count - 1));
    m_previousButton->setEnabled(m_previewPosition > 0);
    m_nextButton->setEnabled(m_previewPosition + 1 < count);
    m_previewLabel->setText(count > 0 ? tr("Page %1 (sheet %2 of %3)").arg(m_pageIndices[m_previewPosition] + 1).arg(m_previewPosition + 1).arg(count) : QString());
    m_previewWidget->invalidate();
}

bool PDFPrintDialog::printToFile(const QString& fileName, const std::function<void()>& pagePrinted)
{
    m_printer->setOutputFormat(QPrinter::PdfFormat);
    m_printer->setOutputFileName(fileName);
    m_printer->setFullPage(true);
    return print(pagePrinted);
}

bool PDFPrintDialog::print(const std::function<void()>& pagePrinted)
{
    if (m_pageIndices.empty())
    {
        return false;
    }

    m_printer->setDocName(!m_document.name.isEmpty() ? m_document.name : tr("Document"));
    m_printer->setPageOrientation(getPageLayout(m_pageIndices.front()).orientation());

    QPainter painter;
    if (!painter.begin(m_printer.get()))
    {
        return false;
    }

    for (size_t i = 0; i < m_pageIndices.size(); ++i)
    {
        const pdf::PDFInteger pageIndex = m_pageIndices[i];
        const QPageLayout pageLayout = getPageLayout(pageIndex);
        if (i > 0)
        {
            m_printer->setPageOrientation(pageLayout.orientation());
            if (!m_printer->newPage())
            {
                return false;
            }
        }

        const int resolution = m_printer->resolution();
        const QRectF paperRect = pageLayout.fullRectPixels(resolution);
        const QRectF printableRect = pageLayout.paintRectPixels(resolution);
        const QSizeF pageSize = m_document.pageSizes[pageIndex] * (resolution / 72.0);
        m_document.drawPage(&painter, getPageRectangle(pageSize, paperRect, printableRect, getScaling()), pageIndex);

        if (pagePrinted)
        {
            pagePrinted();
        }
    }

    return painter.end();
}

}   // namespace pdfviewer
