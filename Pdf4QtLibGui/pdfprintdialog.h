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

#ifndef PDFPRINTDIALOG_H
#define PDFPRINTDIALOG_H

#include "pdfglobal.h"
#include "pdf4qtlibgui_export.h"

#include <QDialog>
#include <QPrinter>

#include <functional>
#include <vector>

class QLabel;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;
class QPushButton;
class QToolButton;

namespace pdfviewer
{
class PDFPrintPreviewWidget;

/// Print dialog with a preview. The dialog of the operating system can't display
/// the preview of the printed pages, so the settings are in our own dialog. The preview
/// and the print use the same functions.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFPrintDialog : public QDialog
{
    Q_OBJECT

public:
    using DrawPageFunction = std::function<void(QPainter*, const QRectF&, pdf::PDFInteger)>;

    struct Document
    {
        QString name;
        std::vector<QSizeF> pageSizes;      ///< Sizes of the pages in points
        pdf::PDFInteger currentPage = 0;    ///< Index of the page displayed to the user
        DrawPageFunction drawPage;          ///< Draws a page into the rectangle
    };

    enum class Orientation
    {
        Automatic,  ///< Orientation of the paper follows the orientation of each page
        Portrait,
        Landscape
    };

    enum class Scaling
    {
        FitPaper,       ///< The page fills the whole paper
        FitPrintable,   ///< The whole page is inside of the area, where the printer can print
        ActualSize
    };

    explicit PDFPrintDialog(Document document, QPrinter::PrinterMode printerMode, QWidget* parent);
    virtual ~PDFPrintDialog() override;

    /// Indices of the pages, which will be printed
    const std::vector<pdf::PDFInteger>& getPageIndices() const { return m_pageIndices; }

    QString getPrinterName() const;

    /// Prints the pages
    /// \param pagePrinted Function called for each printed page
    /// \returns False, if the document can't be printed
    bool print(const std::function<void()>& pagePrinted);

    /// Prints the pages with the current settings into a pdf file instead of the printer
    /// \param fileName File name
    /// \param pagePrinted Function called for each printed page
    bool printToFile(const QString& fileName, const std::function<void()>& pagePrinted);

    /// Parses list of pages written by the user, for example "1-3, 5" or "8-". Pages are
    /// returned in the order, in which they are written.
    /// \param text Text
    /// \param pageCount Number of pages of the document
    /// \returns Indices of the pages, or an empty vector, if the text isn't valid
    static std::vector<pdf::PDFInteger> parsePages(const QString& text, pdf::PDFInteger pageCount);

    /// Returns the area on the paper, into which is the page drawn. All sizes are
    /// in the same units.
    /// \param pageSize Size of the page
    /// \param paperRect Whole paper
    /// \param printableRect Area of the paper, where the printer can print
    /// \param scaling Scaling
    static QRectF getPageRectangle(QSizeF pageSize, QRectF paperRect, QRectF printableRect, Scaling scaling);

private:
    friend class PDFPrintPreviewWidget;

    void onPrinterChanged();
    void onSettingsChanged();
    void onWindowsSettings();
    void updatePreview();
    void setPreviewPosition(int position);

    /// Returns layout of the paper for the given page
    QPageLayout getPageLayout(pdf::PDFInteger pageIndex) const;

    Orientation getOrientation() const;
    Scaling getScaling() const;
    bool isGrayscale() const;

    Document m_document;
    QPrinter::PrinterMode m_printerMode;
    std::unique_ptr<QPrinter> m_printer;
    std::vector<pdf::PDFInteger> m_pageIndices;
    int m_previewPosition = 0;
    bool m_isUpdating = false;

    QComboBox* m_printerComboBox = nullptr;
    QSpinBox* m_copiesSpinBox = nullptr;
    QCheckBox* m_collateCheckBox = nullptr;
    QComboBox* m_pagesComboBox = nullptr;
    QLineEdit* m_pagesEdit = nullptr;
    QComboBox* m_paperComboBox = nullptr;
    QComboBox* m_orientationComboBox = nullptr;
    QComboBox* m_colorComboBox = nullptr;
    QComboBox* m_duplexComboBox = nullptr;
    QComboBox* m_scalingComboBox = nullptr;
    QLabel* m_messageLabel = nullptr;
    QLabel* m_previewLabel = nullptr;
    QToolButton* m_previousButton = nullptr;
    QToolButton* m_nextButton = nullptr;
    QPushButton* m_printButton = nullptr;
    PDFPrintPreviewWidget* m_previewWidget = nullptr;
};

}   // namespace pdfviewer

#endif // PDFPRINTDIALOG_H
