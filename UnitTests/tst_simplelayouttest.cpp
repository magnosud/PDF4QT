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

#include "pdfdrawspacecontroller.h"
#include "pdfdrawwidget.h"
#include "pdfeditormainwindow.h"
#include "pdfpagecontenteditorwidget.h"
#include "pdfpagecontentelements.h"
#include "pdfprintdialog.h"
#include "pdfprogramcontroller.h"
#include "pdfsimplelayout.h"
#include "signaturelibrary.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPdfWriter>
#include <QPrinter>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTabWidget>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest>

#include <cmath>

/// Tests of the simple layout with the real main window and plugins. Screenshots of the
/// window are stored, when PDF4QT_SIMPLE_LAYOUT_SCREENSHOTS is set to a directory.
class SimpleLayoutTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void themeIsReadable_data();
    void themeIsReadable();
    void printPages_data();
    void printPages();
    void printPageRectangle();
    void printDialogPreview();
    void printToFile();
    void homePage();
    void switchingModesDoesNotModifyDocument();
    void fillAndSignIsSaved();
    void typedTextIsNotLost();
    void editModeIsRestoredAfterSave();
    void signatureImages();
    void signatureIsPlaced();
    void accentColorIsStored();
    void modesAreDisplayed();

private:
    static QString createDocument(const QString& fileName);
    void openDocument();
    void screenshot(QWidget* widget, const QString& name);
    QToolButton* job(pdfviewer::PDFSimpleLayout::Mode mode) const;
    QAction* action(const QString& name) const;
    void clickTool(const QString& text);
    pdf::PDFPageContentScene* scene() const;
    QPoint pagePoint(double x, double y) const;
    void clickPage(double x, double y);
    bool isTextVisible(double x, double y) const;
    size_t getContentStreamCount() const;

    QTemporaryDir m_directory;
    QString m_fileName;
    std::unique_ptr<pdfviewer::PDFEditorMainWindow> m_window;
};

void SimpleLayoutTest::initTestCase()
{
    QVERIFY(m_directory.isValid());
    QCoreApplication::setOrganizationName("MelkaJ");
    QCoreApplication::setApplicationName("UnitTestsSimpleLayout");
    QApplication::setApplicationDisplayName("KlipPDF");
    QApplication::setWindowIcon(QIcon(":/app-icon.png"));
    QStandardPaths::setTestModeEnabled(true);
    QDir(pdfplugin::SignatureLibrary::getDirectory()).removeRecursively();
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_directory.path());

    // Instances of the plugins are shared by the process, so there is a single window as in the application
    m_window = std::make_unique<pdfviewer::PDFEditorMainWindow>();
    m_window->setAttribute(Qt::WA_DontShowOnScreen);
    m_window->resize(1400, 860);
    m_window->show();
    QVERIFY(m_window->getSimpleLayout());
}

void SimpleLayoutTest::init()
{
    m_fileName = createDocument(m_directory.filePath("Sample form.pdf"));
}

void SimpleLayoutTest::cleanup()
{
    // Unsaved changes are discarded
    m_window->getProgramController()->closeDocument();
    QTRY_VERIFY(m_window->getSimpleLayout()->isHomeVisible());
}

void SimpleLayoutTest::cleanupTestCase()
{
    m_window.reset();
    QDir(pdfplugin::SignatureLibrary::getDirectory()).removeRecursively();
}

QString SimpleLayoutTest::createDocument(const QString& fileName)
{
    QPdfWriter writer(fileName);
    writer.setPageSize(QPageSize(QPageSize::Letter));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    writer.setResolution(72);

    QPainter painter(&writer);
    QFont font("Arial");
    font.setPixelSize(26);
    painter.setFont(font);
    painter.drawText(60, 80, "Membership form");
    font.setPixelSize(13);
    painter.setFont(font);
    int y = 130;
    for (const char* text : { "Full name", "Street", "City", "Date", "Signature" })
    {
        painter.drawText(60, y, text);
        painter.drawLine(160, y + 3, 480, y + 3);
        y += 42;
    }
    painter.drawRect(60, y, 14, 14);
    painter.drawText(84, y + 12, "I accept the rules");
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.newPage();
    painter.drawText(60, 80, "Second page");
    painter.fillRect(60, 120, 300, 100, QColor(200, 60, 40));
    painter.end();
    return fileName;
}

void SimpleLayoutTest::openDocument()
{
    m_window->getProgramController()->openDocument(m_fileName);
    QTRY_VERIFY(m_window->getProgramController()->getDocument());
    QTRY_VERIFY(!m_window->getProgramController()->isDocumentBeingOpened());
    QTRY_VERIFY(!m_window->getSimpleLayout()->isHomeVisible());
}

void SimpleLayoutTest::screenshot(QWidget* widget, const QString& name)
{
    const QString directory = qEnvironmentVariable("PDF4QT_SIMPLE_LAYOUT_SCREENSHOTS");
    if (!directory.isEmpty())
    {
        QTest::qWait(700);
        QVERIFY(widget->grab().save(QString("%1/%2.png").arg(directory, name)));
    }
}

QToolButton* SimpleLayoutTest::job(pdfviewer::PDFSimpleLayout::Mode mode) const
{
    return m_window->findChild<QToolButton*>(QString("simpleJob%1").arg(int(mode)));
}

QAction* SimpleLayoutTest::action(const QString& name) const
{
    for (QAction* action : m_window->actions())
    {
        if (action->objectName() == name)
        {
            return action;
        }
    }

    qFatal("Action '%s' was not found", qPrintable(name));
    return nullptr;
}

void SimpleLayoutTest::clickTool(const QString& text)
{
    for (pdf::PDFPageContentEditorWidget* toolbox : m_window->findChildren<pdf::PDFPageContentEditorWidget*>())
    {
        for (QToolButton* button : toolbox->findChildren<QToolButton*>("simpleTile"))
        {
            if (button->text() == text)
            {
                QVERIFY(button->isEnabled());
                button->click();
                return;
            }
        }
    }
    QFAIL(qPrintable(text));
}

pdf::PDFPageContentScene* SimpleLayoutTest::scene() const
{
    for (pdf::PDFPageContentEditorWidget* toolbox : m_window->findChildren<pdf::PDFPageContentEditorWidget*>())
    {
        if (toolbox->scene() && toolbox->scene()->isActive())
        {
            return toolbox->scene();
        }
    }
    return nullptr;
}

QPoint SimpleLayoutTest::pagePoint(double x, double y) const
{
    pdf::PDFDrawWidgetProxy* proxy = m_window->getProgramController()->getPdfWidget()->getDrawWidgetProxy();
    const pdf::PDFWidgetSnapshot snapshot = proxy->getSnapshot();
    for (const pdf::PDFWidgetSnapshot::SnapshotItem& item : snapshot.items)
    {
        if (item.pageIndex == 0)
        {
            return item.pageToDeviceMatrix.map(QPointF(x, y)).toPoint();
        }
    }
    return QPoint();
}

void SimpleLayoutTest::clickPage(double x, double y)
{
    QWidget* widget = m_window->getProgramController()->getPdfWidget()->getDrawWidget()->getWidget();

    // Toolbox changes size of the page
    QTest::qWait(100);
    const QPoint point = pagePoint(x, y);
    QVERIFY(widget->rect().contains(point));

    // Real cursor is not moved by the test
    QMouseEvent moveEvent(QEvent::MouseMove, QPointF(point), QPointF(widget->mapToGlobal(point)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(widget, &moveEvent);
    QTest::mouseClick(widget, Qt::LeftButton, Qt::NoModifier, point);
}

void SimpleLayoutTest::themeIsReadable_data()
{
    QTest::addColumn<QColor>("accent");
    for (const char* name : { "#000000", "#ffffff", "#ffff00", "#0f6b70", "#808080", "#ff0000", "#00ff00", "#0000ff", "#ffc0cb" })
    {
        QTest::newRow(name) << QColor(QLatin1String(name));
    }
}

void SimpleLayoutTest::themeIsReadable()
{
    using Theme = pdfviewer::PDFSimpleLayoutTheme;
    QFETCH(QColor, accent);

    for (const bool isDark : { false, true })
    {
        const Theme theme(accent, isDark ? QColor(32, 32, 32) : QColor(243, 243, 243), isDark ? QColor(45, 45, 45) : QColor(Qt::white), isDark ? QColor(Qt::white) : QColor(Qt::black));
        QVERIFY(Theme::getContrastRatio(theme.accentText, theme.accent) >= 4.5);
        QVERIFY(Theme::getContrastRatio(theme.accentReadable, theme.accentTint) >= 4.5);
        QVERIFY(Theme::getContrastRatio(theme.headerText, theme.header) >= 4.5);
        QVERIFY(Theme::getContrastRatio(theme.text, theme.surface) >= 4.5);
        QVERIFY(Theme::getContrastRatio(theme.mutedText, theme.window) >= 4.5);
        QVERIFY(!theme.getStyleSheet().contains('@'));
    }
}

void SimpleLayoutTest::printPages_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<std::vector<pdf::PDFInteger>>("pages");

    using Pages = std::vector<pdf::PDFInteger>;
    QTest::newRow("single") << "2" << Pages{ 1 };
    QTest::newRow("range and page") << " 1 - 3, 5" << Pages{ 0, 1, 2, 4 };
    QTest::newRow("order") << "5;1" << Pages{ 4, 0 };
    QTest::newRow("open end") << "4-" << Pages{ 3, 4 };
    QTest::newRow("open start") << "-2" << Pages{ 0, 1 };
    QTest::newRow("empty") << "" << Pages{ };
    QTest::newRow("zero") << "0" << Pages{ };
    QTest::newRow("too high") << "1-6" << Pages{ };
    QTest::newRow("reversed") << "3-1" << Pages{ };
    QTest::newRow("text") << "1, a" << Pages{ };
    QTest::newRow("dash") << "-" << Pages{ };
    QTest::newRow("missing comma") << "1 2" << Pages{ };
    QTest::newRow("overflow") << "99999999999999999999" << Pages{ };
}

void SimpleLayoutTest::printPages()
{
    QFETCH(QString, text);
    QFETCH(std::vector<pdf::PDFInteger>, pages);
    QCOMPARE(pdfviewer::PDFPrintDialog::parsePages(text, 5), pages);
}

void SimpleLayoutTest::printPageRectangle()
{
    using Dialog = pdfviewer::PDFPrintDialog;
    const QRectF paper(0, 0, 100, 200);
    const QRectF printable(10, 10, 80, 180);
    QCOMPARE(Dialog::getPageRectangle(QSizeF(50, 100), paper, printable, Dialog::Scaling::FitPaper), QRectF(0, 0, 100, 200));
    QCOMPARE(Dialog::getPageRectangle(QSizeF(50, 100), paper, printable, Dialog::Scaling::FitPrintable), QRectF(10, 20, 80, 160));
    QCOMPARE(Dialog::getPageRectangle(QSizeF(50, 100), paper, printable, Dialog::Scaling::ActualSize), QRectF(25, 50, 50, 100));
}

void SimpleLayoutTest::printDialogPreview()
{
    openDocument();
    action("actionPrint")->trigger();
    pdfviewer::PDFPrintDialog* dialog = nullptr;
    QTRY_VERIFY((dialog = m_window->findChild<pdfviewer::PDFPrintDialog*>()) != nullptr);
    QCOMPARE(dialog->getPageIndices(), (std::vector<pdf::PDFInteger>{ 0, 1 }));
    screenshot(dialog, "print-1");

    dialog->findChild<QToolButton*>("nextButton")->click();
    QVERIFY(!dialog->findChild<QToolButton*>("nextButton")->isEnabled());
    screenshot(dialog, "print-2");

    dialog->findChild<QComboBox*>("pagesComboBox")->setCurrentIndex(2);
    dialog->findChild<QLineEdit*>("pagesEdit")->setText("7");
    QVERIFY(dialog->getPageIndices().empty());
    QVERIFY(!dialog->findChild<QPushButton*>("printButton")->isEnabled());
    dialog->findChild<QLineEdit*>("pagesEdit")->setText("1");
    QCOMPARE(dialog->getPageIndices(), (std::vector<pdf::PDFInteger>{ 0 }));
    dialog->reject();
}

void SimpleLayoutTest::homePage()
{
    QVERIFY(m_window->getSimpleLayout()->isHomeVisible());
    QCOMPARE(m_window->findChildren<QToolButton*>("simpleCard").size(), 6);
    QVERIFY(!job(pdfviewer::PDFSimpleLayout::Edit)->isEnabled());
    screenshot(m_window.get(), "home");
    openDocument();
    QVERIFY(job(pdfviewer::PDFSimpleLayout::Edit)->isEnabled());
    screenshot(m_window.get(), "read");
}

void SimpleLayoutTest::switchingModesDoesNotModifyDocument()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    const pdf::PDFDocument* document = m_window->getProgramController()->getDocument();
    for (Layout::Mode mode : { Layout::Edit, Layout::FillSign, Layout::Comment, Layout::Pages, Layout::Protect, Layout::Edit, Layout::Read })
    {
        job(mode)->click();
        QCOMPARE(m_window->getSimpleLayout()->getMode(), mode);
        QVERIFY(job(mode)->isChecked());
        QTest::qWait(50);
        QVERIFY2(m_window->getProgramController()->getDocument() == document, qPrintable(QString("Mode %1").arg(int(mode))));
    }
    QVERIFY(!m_window->windowTitle().contains('*'));
}

void SimpleLayoutTest::fillAndSignIsSaved()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    QFile file(m_fileName);
    QVERIFY(file.open(QFile::ReadOnly));
    const QByteArray originalContent = file.readAll();
    file.close();

    job(Layout::FillSign)->click();
    QVERIFY(scene());

    clickTool("Check");
    clickPage(67, 792 - 347);
    QCOMPARE(int(scene()->getElementIds().size()), 1);

    clickTool("Date");
    clickPage(165, 792 - 250);
    QCOMPARE(int(scene()->getElementIds().size()), 2);
    screenshot(m_window.get(), "fill");

    action("actionSave")->trigger();
    QVERIFY(file.open(QFile::ReadOnly));
    QVERIFY(file.readAll() != originalContent);
    file.close();

    // The job continues and the marks are a part of the document
    QCOMPARE(m_window->getSimpleLayout()->getMode(), Layout::FillSign);
    QTRY_VERIFY(scene());
    QVERIFY(scene()->isEmpty());
    QVERIFY(!m_window->windowTitle().contains('*'));
}

void SimpleLayoutTest::typedTextIsNotLost()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    job(Layout::FillSign)->click();
    clickTool("Text");
    clickPage(165, 792 - 128);
    QWidget* widget = m_window->getProgramController()->getPdfWidget()->getDrawWidget()->getWidget();
    QTest::keyClicks(widget, "Alex");
    QVERIFY(scene()->isEmpty());

    // Other tool is chosen, while the text is being typed
    clickTool("Check");
    QCOMPARE(int(scene()->getElementIds().size()), 1);

    // Document is switched to other job, while other text is being typed
    clickTool("Text");
    clickPage(165, 792 - 170);
    QTest::keyClicks(widget, "Street");
    const pdf::PDFDocument* document = m_window->getProgramController()->getDocument();
    job(Layout::Read)->click();
    QVERIFY(m_window->getProgramController()->getDocument() != document);
    screenshot(m_window.get(), "typed");

    // Content of the page created by Qt doesn't restore the flipped coordinate system
    QTRY_VERIFY(isTextVisible(165, 792 - 128));
    QVERIFY(isTextVisible(165, 792 - 170));
    QVERIFY(!isTextVisible(165, 792 - 212));
    const size_t streamCount = getContentStreamCount();

    // Other text is added to the same page
    job(Layout::FillSign)->click();
    clickTool("Text");
    clickPage(165, 792 - 212);
    QTest::keyClicks(widget, "City");
    job(Layout::Read)->click();
    QTRY_VERIFY(isTextVisible(165, 792 - 212));
    QVERIFY(isTextVisible(165, 792 - 128));
    QCOMPARE(getContentStreamCount(), streamCount + 1);
}

bool SimpleLayoutTest::isTextVisible(double x, double y) const
{
    QWidget* widget = m_window->getProgramController()->getPdfWidget()->getDrawWidget()->getWidget();
    const QPoint topLeft = pagePoint(x, y + 5);
    const QPoint bottomRight = pagePoint(x + 20, y - 4);
    const QImage image = widget->grab(QRect(topLeft, bottomRight)).toImage();
    int count = 0;
    for (int i = 0; i < image.height(); ++i)
    {
        for (int j = 0; j < image.width(); ++j)
        {
            count += qGray(image.pixel(j, i)) < 100 ? 1 : 0;
        }
    }
    return count > 10;
}

size_t SimpleLayoutTest::getContentStreamCount() const
{
    const pdf::PDFDocument* document = m_window->getProgramController()->getDocument();
    const pdf::PDFObject& contents = document->getObject(document->getCatalog()->getPage(0)->getContents());
    return contents.isArray() ? contents.getArray()->getCount() : 1;
}

void SimpleLayoutTest::editModeIsRestoredAfterSave()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    job(Layout::Edit)->click();
    QTRY_VERIFY(scene());
    clickTool("X");
    const size_t count = scene()->getElementIds().size();
    clickPage(300, 300);
    QCOMPARE(scene()->getElementIds().size(), count + 1);
    action("actionSave")->trigger();
    QTRY_VERIFY(scene());
    QCOMPARE(m_window->getSimpleLayout()->getMode(), Layout::Edit);
    QVERIFY(job(Layout::Edit)->isChecked());
}

void SimpleLayoutTest::signatureImages()
{
    using Library = pdfplugin::SignatureLibrary;
    QVERIFY(Library::createImageFromStrokes({ }).isEmpty());
    QVERIFY(Library::createImageFromText("  ", QFont("Arial")).isEmpty());
    QVERIFY(Library::createImageFromPicture(QImage()).isEmpty());

    const QByteArray strokes = Library::createImageFromStrokes({ QPolygonF({ QPointF(10, 10), QPointF(60, 40), QPointF(110, 10) }), QPolygonF({ QPointF(50, 50) }) });
    QVERIFY(strokes.startsWith("<svg"));
    QVERIFY(!Library::toPicture(strokes, QSize(100, 100)).isNull());
    const QSizeF size = Library::getPageSize(strokes);
    QVERIFY(size.width() <= 150.01 && size.height() <= 42.01 && size.width() > 10);
    QVERIFY(!Library::toPicture(Library::createImageFromText("Alex <&> Doe", QFont("Arial")), QSize(100, 100)).isNull());

    // Paper of a scanned signature is transparent and empty borders are cut off
    QImage scan(400, 200, QImage::Format_RGB32);
    scan.fill(QColor(235, 232, 228));
    QVERIFY(Library::createImageFromPicture(scan).isEmpty());
    QPainter painter(&scan);
    painter.fillRect(100, 50, 80, 20, QColor(20, 20, 90));
    painter.end();
    const QImage signature = QImage::fromData(Library::createImageFromPicture(scan));
    QCOMPARE(signature.size(), QSize(80, 20));
    QCOMPARE(qAlpha(signature.pixel(40, 10)), 255);
}

void SimpleLayoutTest::signatureIsPlaced()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    job(Layout::FillSign)->click();
    clickTool("+ Add signature");

    QDialog* dialog = nullptr;
    for (QDialog* candidate : m_window->findChildren<QDialog*>())
    {
        dialog = candidate->isVisible() ? candidate : dialog;
    }
    QVERIFY(dialog);
    QTabWidget* tabs = dialog->findChild<QTabWidget*>();
    QVERIFY(tabs);
    QWidget* drawWidget = tabs->widget(0)->layout()->itemAt(0)->widget();
    QTest::mousePress(drawWidget, Qt::LeftButton, Qt::NoModifier, QPoint(60, 120));
    for (int i = 1; i <= 60; ++i)
    {
        QMouseEvent moveEvent(QEvent::MouseMove, QPointF(60 + i * 6, 110 + 45 * std::sin(i * 0.45)), QPointF(), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(drawWidget, &moveEvent);
    }
    QTest::mouseRelease(drawWidget, Qt::LeftButton, Qt::NoModifier, QPoint(420, 120));
    screenshot(dialog, "signature-draw");
    tabs->setCurrentIndex(1);
    dialog->findChild<QLineEdit*>()->setText("Alex Morgan");
    screenshot(dialog, "signature-type");
    tabs->setCurrentIndex(0);
    dialog->accept();

    QCOMPARE(int(pdfplugin::SignatureLibrary::load().size()), 1);
    clickPage(250, 792 - 290);
    QCOMPARE(int(scene()->getElementIds().size()), 1);
    screenshot(m_window.get(), "signature");
    job(Layout::Read)->click();
    QTRY_VERIFY(!scene());
}

void SimpleLayoutTest::accentColorIsStored()
{
    m_window->getSimpleLayout()->setAccentColor(QColor(112, 64, 176));
    QCOMPARE(pdfviewer::PDFSimpleLayout::getStoredAccentColor(), QColor(112, 64, 176));
    screenshot(m_window.get(), "home-purple");
    m_window->getSimpleLayout()->setAccentColor(pdfviewer::PDFSimpleLayoutTheme::getDefaultAccentColor());
}

void SimpleLayoutTest::modesAreDisplayed()
{
    using Layout = pdfviewer::PDFSimpleLayout;
    openDocument();
    for (const auto& [mode, name] : std::vector<std::pair<Layout::Mode, QString>>{ { Layout::Edit, "edit" }, { Layout::Comment, "comment" }, { Layout::Pages, "pages" }, { Layout::Protect, "protect" } })
    {
        job(mode)->click();
        QTest::qWait(50);
        QVERIFY(m_window->findChildren<QToolButton*>("simpleTile").size() >= 6);
        screenshot(m_window.get(), name);
    }
}

void SimpleLayoutTest::printToFile()
{
    using Dialog = pdfviewer::PDFPrintDialog;
    Dialog::Document document;
    document.pageSizes = { QSizeF(612, 792), QSizeF(792, 612) };
    std::vector<pdf::PDFInteger> pages;
    std::vector<QRectF> rectangles;
    document.drawPage = [&](QPainter*, const QRectF& rectangle, pdf::PDFInteger page) { pages.push_back(page); rectangles.push_back(rectangle); };
    Dialog dialog(document, QPrinter::HighResolution, nullptr);
    QCOMPARE(dialog.getPageIndices().size(), size_t(2));

    const QString fileName = m_directory.filePath("print.pdf");
    dialog.findChild<QComboBox*>("orientationComboBox")->setCurrentIndex(0);
    int printedPages = 0;
    QVERIFY(dialog.printToFile(fileName, [&printedPages]() { ++printedPages; }));
    QCOMPARE(printedPages, 2);
    QCOMPARE(pages, (std::vector<pdf::PDFInteger>{ 0, 1 }));

    // Orientation of the paper follows the page
    QVERIFY(rectangles[0].height() > rectangles[0].width());
    QVERIFY(rectangles[1].width() > rectangles[1].height());
    QVERIFY(QFileInfo(fileName).size() > 0);
}

QTEST_MAIN(SimpleLayoutTest)

#include "tst_simplelayouttest.moc"
