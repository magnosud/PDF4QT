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

#include "pdfsimplelayout.h"
#include "pdfprogramcontroller.h"
#include "pdfrecentfilemanager.h"
#include "pdfpagecontenteditorwidget.h"
#include "pdfpagecontentelements.h"
#include "pdfutils.h"

#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QDir>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QLibrary>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include "pdfdbgheap.h"

#include <cmath>

namespace pdfviewer
{

class PDFSimpleLayoutHelper
{
public:
    PDFSimpleLayoutHelper() = delete;

    static std::unique_ptr<QSettings> createSettings()
    {
        return std::make_unique<QSettings>(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    }

    static double getLuminance(const QColor& color)
    {
        auto linearize = [](double value) { return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
        return 0.2126 * linearize(color.redF()) + 0.7152 * linearize(color.greenF()) + 0.0722 * linearize(color.blueF());
    }

    /// Colors of the title bar of the window (Windows 11), other systems ignore it
    static void setTitleBarColor(QWidget* window, QColor background, QColor text)
    {
#ifdef Q_OS_WIN
        using Function = long(__stdcall*)(void*, unsigned long, const void*, unsigned long);
        static const Function function = reinterpret_cast<Function>(QLibrary::resolve("dwmapi", "DwmSetWindowAttribute"));
        if (function && QGuiApplication::platformName() == "windows")
        {
            auto toColorRef = [](const QColor& color) { return static_cast<unsigned long>(color.red() | (color.green() << 8) | (color.blue() << 16)); };
            const unsigned long backgroundRef = toColorRef(background);
            const unsigned long textRef = toColorRef(text);
            void* handle = reinterpret_cast<void*>(window->winId());
            function(handle, 35, &backgroundRef, sizeof(backgroundRef)); // DWMWA_CAPTION_COLOR
            function(handle, 36, &textRef, sizeof(textRef)); // DWMWA_TEXT_COLOR
        }
#else
        Q_UNUSED(window);
        Q_UNUSED(background);
        Q_UNUSED(text);
#endif
    }

    /// Shapes of the icons, drawn by a line in the box 24 x 24
    static QByteArray getIconShape(const QString& name)
    {
        static const std::map<QString, QByteArray> shapes = {
            { "open", "<path d='M3 7h6l2 2h10v10H3z'/>" },
            { "save", "<path d='M4 4h13l3 3v13H4z M8 4v5h8V4 M8 20v-6h8v6'/>" },
            { "print", "<path d='M7 9V3h10v6 M7 17H4V9h16v8h-3 M7 14h10v7H7z'/>" },
            { "undo", "<path d='M9 7L4 12l5 5 M4 12h11a5 5 0 0 1 0 8'/>" },
            { "redo", "<path d='M15 7l5 5-5 5 M20 12H9a5 5 0 0 0 0 8'/>" },
            { "search", "<circle cx='11' cy='11' r='6'/><path d='M16 16l5 5'/>" },
            { "minus", "<path d='M6 12h12'/>" },
            { "plus", "<path d='M12 6v12 M6 12h12'/>" },
            { "close", "<path d='M7 7l10 10 M17 7L7 17'/>" },
            { "color", "<path d='M12 3c4 5 6 8 6 11a6 6 0 0 1-12 0c0-3 2-6 6-11z'/>" },
            { "read", "<path d='M12 6c-2-2-5-2-9-2v14c4 0 7 0 9 2 2-2 5-2 9-2V4c-4 0-7 0-9 2z M12 6v14'/>" },
            { "edit", "<path d='M4 7V5h10v2 M9 5v14 M6 19h6 M18 9v11 M16 9h4 M16 20h4'/>" },
            { "sign", "<path d='M3 20h18 M4 16c3-9 8-13 8-8s-5 8-2 7 4-5 5-3 1 3 5 1'/>" },
            { "comment", "<path d='M4 5h16v11H11l-5 4v-4H4z'/>" },
            { "pages", "<path d='M8 3h11v14H8z M5 7v14h11'/>" },
            { "protect", "<path d='M6 11h12v9H6z M8.5 11V8a3.5 3.5 0 0 1 7 0v3'/>" },
            { "advanced", "<path d='M5 12h0.5 M11.75 12h0.5 M18.5 12h0.5' stroke-width='3'/>" },
            { "sidepanel", "<path d='M3 5h18v14H3z M9 5v14'/>" },
            { "merge", "<path d='M4 4h7v9H4z M13 11h7v9h-7z M15 5h4v4'/>" },
            { "scan", "<path d='M4 8V4h4 M16 4h4v4 M20 16v4h-4 M8 20H4v-4 M4 12h16'/>" },
            { "text", "<path d='M5 7V5h14v2 M12 5v14 M9 19h6'/>" },
            { "check", "<path d='M4 13l5 5L20 6' stroke-width='2.6'/>" },
            { "x", "<path d='M6 6l12 12 M18 6L6 18' stroke-width='2.6'/>" },
            { "date", "<path d='M4 6h16v14H4z M4 10h16 M8 3v5 M16 3v5'/>" },
            { "line", "<path d='M4 18L20 6'/>" },
            { "rectangle", "<path d='M4 6h16v12H4z'/>" },
            { "ellipse", "<ellipse cx='12' cy='12' rx='9' ry='6.5'/>" },
            { "image", "<path d='M4 5h16v14H4z M4 16l5-5 4 4 2-2 5 4'/><circle cx='15.5' cy='9' r='1.5'/>" },
            { "draw", "<path d='M4 20l1-5L16 4l4 4L9 19z M13.5 6.5l4 4'/>" },
            { "highlight", "<path d='M8 13l7-9 5 4-7 9z M8 13l-2 4 3 2 4-2 M4 21h8'/>" },
            { "underline", "<path d='M7 4v8a5 5 0 0 0 10 0V4 M5 20h14'/>" },
            { "strikeout", "<path d='M17 7c0-2-2-3-5-3s-5 1-5 4 3 3.5 5 4 5 1.5 5 4-2 4-5 4-5-1-5-3 M4 12h16'/>" },
            { "numbers", "<path d='M6 3h12v18H6z M10 17h4 M9 7h6 M9 10h6'/>" },
            { "pagesize", "<path d='M5 3h9l5 5v13H5z M14 3v5h5'/>" },
            { "straighten", "<path d='M7 4l12 3-3 14-12-3z'/>" },
            { "certificate", "<circle cx='12' cy='9' r='5'/><path d='M9 13.5V21l3-2 3 2v-7.5'/>" },
            { "clean", "<path d='M5 7h14 M10 4h4 M7 7l1 13h8l1-13 M10.5 11v5 M13.5 11v5'/>" },
            { "redact", "<path d='M4 6h16 M4 18h10'/><path d='M4 12h16' stroke-width='4'/>" }
        };

        auto it = shapes.find(name);
        Q_ASSERT(it != shapes.cend());
        return it != shapes.cend() ? it->second : QByteArray();
    }

    static QPixmap createIconPixmap(const QString& name, const QColor& color, int size)
    {
        const QByteArray svg = QByteArray("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><g fill='none' stroke='") + color.name().toLatin1() +
                               "' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'>" + getIconShape(name) + "</g></svg>";
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QSvgRenderer renderer(svg);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        return pixmap;
    }

    static void clearLayout(QLayout* layout)
    {
        while (QLayoutItem* item = layout->takeAt(0))
        {
            if (QWidget* widget = item->widget())
            {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }
    }

    /// Text of an action without the mnemonic and dots
    static QString getPlainText(const QAction* action)
    {
        QString text = action->text();
        text.remove(QChar('&'));
        text.remove(QStringLiteral("..."));
        return text.trimmed();
    }
};

PDFSimpleLayoutTheme::PDFSimpleLayoutTheme(QColor accentColor, QColor windowColor, QColor baseColor, QColor textColor) :
    accent(accentColor),
    window(windowColor),
    surface(baseColor),
    text(getReadableColor(textColor, baseColor))
{
    accentText = getTextColorOn(accent);
    accentTint = blend(accent, surface, 0.16);
    accentReadable = getReadableColor(accent, accentTint);
    header = blend(accent, Qt::black, 0.55);
    headerText = getTextColorOn(header);
    border = blend(text, surface, 0.18);
    mutedText = getReadableColor(blend(text, surface, 0.65), window);
}

double PDFSimpleLayoutTheme::getContrastRatio(const QColor& first, const QColor& second)
{
    const double firstLuminance = PDFSimpleLayoutHelper::getLuminance(first);
    const double secondLuminance = PDFSimpleLayoutHelper::getLuminance(second);
    return (qMax(firstLuminance, secondLuminance) + 0.05) / (qMin(firstLuminance, secondLuminance) + 0.05);
}

QColor PDFSimpleLayoutTheme::blend(const QColor& color, const QColor& background, double ratio)
{
    auto mix = [ratio](int first, int second) { return qBound(0, qRound(first * ratio + second * (1.0 - ratio)), 255); };
    return QColor(mix(color.red(), background.red()), mix(color.green(), background.green()), mix(color.blue(), background.blue()));
}

QColor PDFSimpleLayoutTheme::getTextColorOn(const QColor& background)
{
    return getContrastRatio(Qt::white, background) >= getContrastRatio(Qt::black, background) ? QColor(Qt::white) : QColor(Qt::black);
}

QColor PDFSimpleLayoutTheme::getReadableColor(QColor color, const QColor& background)
{
    const QColor target = getTextColorOn(background);
    for (int i = 0; i < 20 && getContrastRatio(color, background) < 4.5; ++i)
    {
        color = blend(target, color, 0.15);
    }
    return getContrastRatio(color, background) >= 4.5 ? color : target;
}

QString PDFSimpleLayoutTheme::getStyleSheet() const
{
    QString styleSheet = QStringLiteral(
        "QWidget#simpleSpacer { background: transparent; }"
        "QToolBar#simpleHeader { background: @header; border: none; spacing: 2px; padding: 4px 8px 0px 8px; }"
        "QToolBar#simpleHeader QToolButton { color: @headerText; background: transparent; border: none; padding: 7px 14px; border-top-left-radius: 7px; border-top-right-radius: 7px; }"
        "QToolBar#simpleHeader QToolButton:hover { background: @accent; color: @accentText; }"
        "QToolBar#simpleHeader QToolButton:checked { background: @surface; color: @text; }"
        "QToolBar#simpleCommandBar { background: @surface; border: none; border-bottom: 1px solid @border; spacing: 4px; padding: 7px 10px; }"
        "QToolBar#simpleCommandBar QLabel { color: @mutedText; background: transparent; }"
        "QToolBar#simpleCommandBar QToolButton { color: @text; background: transparent; border: none; border-radius: 7px; padding: 7px 10px; }"
        "QToolBar#simpleCommandBar QToolButton:hover { background: @accentTint; }"
        "QToolBar#simpleCommandBar QToolButton:disabled { color: @mutedText; }"
        "QToolBar#simpleCommandBar QToolButton#simplePrimary { background: @accent; color: @accentText; font-weight: 600; padding: 7px 16px; }"
        "QToolBar#simpleCommandBar QToolButton#simplePrimary:disabled { background: @border; color: @mutedText; }"
        "QToolBar#simpleJobBar { background: @surface; border: none; border-right: 1px solid @border; spacing: 4px; padding: 8px 6px; }"
        "QToolBar#simpleJobBar QToolButton { color: @text; background: transparent; border: none; border-radius: 8px; padding: 8px 4px; min-width: 84px; }"
        "QToolBar#simpleJobBar QToolButton:hover { background: @accentTint; }"
        "QToolBar#simpleJobBar QToolButton:checked { background: @accentTint; color: @accentReadable; font-weight: 600; }"
        "QToolBar#simpleJobBar QToolButton:disabled { color: @mutedText; }"
        "QWidget#simpleHomeContent { background: @window; }"
        "QScrollArea#simpleHome QLabel { color: @text; background: transparent; }"
        "QScrollArea#simpleHome QLabel#simpleMuted { color: @mutedText; }"
        "QScrollArea#simpleHome QLabel#simpleTitle { font-size: 26px; font-weight: 600; }"
        "QScrollArea#simpleHome QLabel#simpleSubtitle { font-size: 18px; font-weight: 600; }"
        "QToolButton#simpleCard { background: @surface; color: @text; border: 1px solid @border; border-radius: 10px; padding: 14px; font-size: 14px; text-align: left; }"
        "QToolButton#simpleCard:hover { background: @accentTint; border-color: @accent; }"
        "QPushButton#simpleRecent { background: @surface; color: @text; border: none; border-bottom: 1px solid @border; padding: 12px 14px; text-align: left; }"
        "QPushButton#simpleRecent:hover { background: @accentTint; }"
        "QToolButton#simplePrimaryHome { background: @accent; color: @accentText; border: none; border-radius: 7px; padding: 9px 16px; font-weight: 600; }"
        "QLabel#simpleDockTitle { background: @surface; color: @text; font-size: 18px; font-weight: 600; padding: 14px 12px 8px 14px; }"
        "QWidget#simplePanel, QWidget#dockWidgetContents, QWidget#scrollAreaWidgetContents { background: @surface; }"
        "QLabel#simplePanelText { color: @mutedText; background: transparent; }"
        "QToolButton#simpleTile { background: @surface; color: @text; border: 1px solid @border; border-radius: 8px; padding: 8px 2px; }"
        "QToolButton#simpleTile:hover { background: @accentTint; border-color: @accent; }"
        "QToolButton#simpleTile:checked { background: @accentTint; border: 2px solid @accent; color: @accentReadable; font-weight: 600; }"
        "QToolButton#simpleTile:disabled { color: @mutedText; }");

    // Longer names are replaced at first, because some names are prefixes of the others
    const std::vector<std::pair<QString, QColor>> colors = {
        { "@accentReadable", accentReadable }, { "@accentText", accentText }, { "@accentTint", accentTint }, { "@accent", accent },
        { "@headerText", headerText }, { "@header", header }, { "@mutedText", mutedText }, { "@surface", surface },
        { "@window", window }, { "@border", border }, { "@text", text }
    };
    for (const auto& [name, color] : colors)
    {
        styleSheet.replace(name, color.name());
    }
    return styleSheet;
}

PDFSimpleLayout::PDFSimpleLayout(Widgets widgets, PDFProgramController* controller, PDFActionManager* actionManager, QObject* parent) :
    QObject(parent),
    m_widgets(widgets),
    m_controller(controller),
    m_actionManager(actionManager),
    m_accentColor(getStoredAccentColor())
{
    QMainWindow* mainWindow = m_widgets.mainWindow;

    // Shortcuts of the actions do not work, when the actions are only in a hidden menu
    for (QAction* action : m_actionManager->getActions())
    {
        if (action)
        {
            mainWindow->addAction(action);
        }
    }

    for (QToolBar* toolBar : mainWindow->findChildren<QToolBar*>(Qt::FindDirectChildrenOnly))
    {
        toolBar->hide();
    }
    mainWindow->menuBar()->hide();
    mainWindow->setContextMenuPolicy(Qt::NoContextMenu);

    // Changes made on the page are a part of the document for the user, they are saved
    // together with the document and the user is not asked about it
    m_controller->setWriteUnwrittenChangesSilently(true);

    createHeader();
    createCommandBar();
    createJobBar();
    createHomePage();
    createToolPanel();

    for (Mode mode : { Edit, FillSign })
    {
        if (QAction* action = getActivateAction(mode))
        {
            connect(action, &QAction::toggled, this, &PDFSimpleLayout::onJobActionToggled);
        }
    }

    for (PDFActionManager::Action type : { PDFActionManager::Save, PDFActionManager::SaveAs, PDFActionManager::Print })
    {
        if (QAction* action = m_actionManager->getAction(type))
        {
            // It is connected after the program controller, so the document is already saved
            connect(action, &QAction::triggered, this, &PDFSimpleLayout::onSaved);
        }
    }

    connect(mainWindow, &QWidget::windowTitleChanged, this, &PDFSimpleLayout::updateHeader);

    showHome();
    updateTheme();
    updateCommands();
}

bool PDFSimpleLayout::isEnabled()
{
    return PDFSimpleLayoutHelper::createSettings()->value("SimpleLayout/enabled", true).toBool();
}

void PDFSimpleLayout::setEnabled(bool enabled)
{
    PDFSimpleLayoutHelper::createSettings()->setValue("SimpleLayout/enabled", enabled);
}

QColor PDFSimpleLayout::getStoredAccentColor()
{
    const QColor color = QColor::fromString(PDFSimpleLayoutHelper::createSettings()->value("SimpleLayout/accentColor").toString());
    return color.isValid() ? color : PDFSimpleLayoutTheme::getDefaultAccentColor();
}

bool PDFSimpleLayout::isSidePanelRequested()
{
    return PDFSimpleLayoutHelper::createSettings()->value("SimpleLayout/sidePanel", false).toBool();
}

void PDFSimpleLayout::setAccentColor(QColor color)
{
    if (!color.isValid())
    {
        return;
    }

    color = color.toRgb();
    color.setAlpha(255);
    if (color == m_accentColor)
    {
        return;
    }

    m_accentColor = color;
    PDFSimpleLayoutHelper::createSettings()->setValue("SimpleLayout/accentColor", color.name());
    updateTheme();
}

QIcon PDFSimpleLayout::createIcon(const QString& name, const QColor& color, const QColor& checkedColor)
{
    QIcon icon;
    for (int size : { 24, 48, 72 })
    {
        icon.addPixmap(PDFSimpleLayoutHelper::createIconPixmap(name, color, size), QIcon::Normal, QIcon::Off);
        icon.addPixmap(PDFSimpleLayoutHelper::createIconPixmap(name, checkedColor, size), QIcon::Normal, QIcon::On);
    }
    return icon;
}

QToolButton* PDFSimpleLayout::createButton(QWidget* parent, const QString& name, const QString& icon, const QString& text)
{
    QToolButton* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setText(text);
    button->setAccessibleName(text);
    button->setToolButtonStyle(icon.isEmpty() ? Qt::ToolButtonTextOnly : Qt::ToolButtonTextBesideIcon);
    button->setIconSize(QSize(22, 22));
    if (!icon.isEmpty())
    {
        m_iconButtons.emplace_back(button, icon);
    }
    return button;
}

void PDFSimpleLayout::setDockTitle(QDockWidget* dockWidget, const QString& title)
{
    dockWidget->setWindowTitle(title);
    dockWidget->setFeatures(QDockWidget::NoDockWidgetFeatures);

    QLabel* label = qobject_cast<QLabel*>(dockWidget->titleBarWidget());
    if (!label)
    {
        label = new QLabel(dockWidget);
        label->setObjectName("simpleDockTitle");
        dockWidget->setTitleBarWidget(label);
    }
    label->setText(title);
}

void PDFSimpleLayout::createHeader()
{
    m_header = new QToolBar(tr("Documents"), m_widgets.mainWindow);
    m_header->setObjectName("simpleHeader");
    m_header->setMovable(false);

    m_homeButton = createButton(m_header, "simpleHomeTab", QString(), tr("Home"));
    m_homeButton->setCheckable(true);
    connect(m_homeButton, &QToolButton::clicked, this, &PDFSimpleLayout::showHome);
    m_header->addWidget(m_homeButton);

    m_documentButton = createButton(m_header, "simpleDocumentTab", QString(), QString());
    m_documentButton->setCheckable(true);
    connect(m_documentButton, &QToolButton::clicked, this, &PDFSimpleLayout::showDocument);
    m_header->addWidget(m_documentButton);

    m_closeButton = createButton(m_header, "simpleCloseTab", "close", tr("Close document"));
    m_closeButton->setToolTip(tr("Close document"));
    m_closeButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_closeButton->setIconSize(QSize(16, 16));
    connect(m_closeButton, &QToolButton::clicked, m_actionManager->getAction(PDFActionManager::Close), &QAction::trigger);
    m_header->addWidget(m_closeButton);

    QWidget* spacer = new QWidget(m_header);
    spacer->setObjectName("simpleSpacer");
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_header->addWidget(spacer);

    m_colorButton = createButton(m_header, "simpleColor", "color", tr("Color"));
    m_colorButton->setToolTip(tr("Choose the color of the application"));
    connect(m_colorButton, &QToolButton::clicked, this, &PDFSimpleLayout::showColorMenu);
    m_header->addWidget(m_colorButton);

    m_widgets.mainWindow->addToolBar(Qt::TopToolBarArea, m_header);
}

void PDFSimpleLayout::createCommandBar()
{
    QMainWindow* mainWindow = m_widgets.mainWindow;
    mainWindow->addToolBarBreak(Qt::TopToolBarArea);

    m_commandBar = new QToolBar(tr("Commands"), mainWindow);
    m_commandBar->setObjectName("simpleCommandBar");
    m_commandBar->setMovable(false);

    auto addCommand = [this](PDFActionManager::Action type, const QString& name, const QString& icon, const QString& text, bool isIconOnly)
    {
        QToolButton* button = createButton(m_commandBar, name, icon, text);
        QAction* action = m_actionManager->getAction(type);
        button->setToolTip(pdf::PDFPageContentEditorWidget::getToolTipForAction(action));
        if (isIconOnly)
        {
            button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        }
        button->setEnabled(action->isEnabled());
        connect(button, &QToolButton::clicked, action, &QAction::trigger);
        connect(action, &QAction::changed, button, [button, action]() { button->setEnabled(action->isEnabled()); });
        m_commandBar->addWidget(button);
    };

    auto addExistingWidget = [this](QWidget* widget)
    {
        // Widget was hidden together with the toolbar of the classic layout, so its action is hidden too
        m_commandBar->addWidget(widget)->setVisible(true);
        widget->show();
    };

    addCommand(PDFActionManager::Open, "simpleOpen", "open", tr("Open"), false);
    addCommand(PDFActionManager::Save, "simplePrimary", "save", tr("Save"), false);
    addCommand(PDFActionManager::SaveAs, "simpleSaveAs", QString(), tr("Save as"), false);
    addCommand(PDFActionManager::Print, "simplePrint", "print", tr("Print"), false);
    m_commandBar->addSeparator();

    // Undo depends on the current job - content of the page being edited has its own history
    m_undoButton = createButton(m_commandBar, "simpleUndo", "undo", tr("Undo"));
    m_undoButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_undoButton->setToolTip(tr("Undo"));
    connect(m_undoButton, &QToolButton::clicked, this, &PDFSimpleLayout::onUndo);
    m_commandBar->addWidget(m_undoButton);

    m_redoButton = createButton(m_commandBar, "simpleRedo", "redo", tr("Redo"));
    m_redoButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_redoButton->setToolTip(tr("Redo"));
    connect(m_redoButton, &QToolButton::clicked, this, [this]()
    {
        QAction* action = m_mode == Edit ? findAction("editortool_redoAction") : nullptr;
        (action ? action : m_actionManager->getAction(PDFActionManager::Redo))->trigger();
    });
    m_commandBar->addWidget(m_redoButton);
    m_commandBar->addSeparator();

    addCommand(PDFActionManager::ZoomOut, "simpleZoomOut", "minus", tr("Zoom out"), true);
    addExistingWidget(m_widgets.pageZoomSpinBox);
    addCommand(PDFActionManager::ZoomIn, "simpleZoomIn", "plus", tr("Zoom in"), true);
    addCommand(PDFActionManager::FitWidth, "simpleFitWidth", QString(), tr("Fit width"), false);
    m_commandBar->addSeparator();
    m_commandBar->addWidget(new QLabel(tr("Page "), m_commandBar));
    addExistingWidget(m_widgets.pageNumberSpinBox);
    addExistingWidget(m_widgets.pageNumberLabel);

    QWidget* spacer = new QWidget(m_commandBar);
    spacer->setObjectName("simpleSpacer");
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_commandBar->addWidget(spacer);

    if (QAction* action = findAction("actionSidebar"))
    {
        QToolButton* button = createButton(m_commandBar, "simpleSidePanel", "sidepanel", tr("Side panel"));
        button->setToolTip(tr("Thumbnails, outline, bookmarks and notes"));
        button->setEnabled(false);
        connect(button, &QToolButton::clicked, this, [action]()
        {
            action->trigger();
            PDFSimpleLayoutHelper::createSettings()->setValue("SimpleLayout/sidePanel", action->isChecked());
        });
        m_commandBar->addWidget(button);
        m_sidePanelButton = button;
    }
    addCommand(PDFActionManager::Find, "simpleFind", "search", tr("Find"), false);

    mainWindow->addToolBar(Qt::TopToolBarArea, m_commandBar);


    for (QAction* action : { findAction("editortool_undoAction"), findAction("editortool_redoAction"),
                             m_actionManager->getAction(PDFActionManager::Undo), m_actionManager->getAction(PDFActionManager::Redo) })
    {
        if (action)
        {
            connect(action, &QAction::changed, this, &PDFSimpleLayout::updateCommands);
        }
    }
}

QString PDFSimpleLayout::getModeName(Mode mode)
{
    switch (mode)
    {
        case Read:
            return tr("Read");
        case Edit:
            return tr("Edit");
        case FillSign:
            return tr("Fill & Sign");
        case Comment:
            return tr("Comment");
        case Pages:
            return tr("Pages");
        case Protect:
            return tr("Protect");
        default:
            Q_ASSERT(false);
            return QString();
    }
}

QString PDFSimpleLayout::getModeIcon(Mode mode)
{
    switch (mode)
    {
        case Edit:
            return "edit";
        case FillSign:
            return "sign";
        case Comment:
            return "comment";
        case Pages:
            return "pages";
        case Protect:
            return "protect";
        default:
            return "read";
    }
}

void PDFSimpleLayout::createJobBar()
{
    m_jobBar = new QToolBar(tr("Jobs"), m_widgets.mainWindow);
    m_jobBar->setObjectName("simpleJobBar");
    m_jobBar->setMovable(false);
    m_jobBar->setOrientation(Qt::Vertical);

    for (int i = 0; i < LastMode; ++i)
    {
        const Mode mode = static_cast<Mode>(i);
        // Ampersand is a mnemonic in the text of a button
        QToolButton* button = createButton(m_jobBar, QString("simpleJob%1").arg(i), getModeIcon(mode), getModeName(mode).replace("&", "&&"));
        button->setAccessibleName(getModeName(mode));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize(QSize(26, 26));
        button->setCheckable(true);
        connect(button, &QToolButton::clicked, this, [this, mode]()
        {
            if (m_hasDocument)
            {
                showDocument();
            }
            setMode(mode);
        });
        m_jobBar->addWidget(button);
        m_jobButtons[mode] = button;
    }

    m_advancedButton = createButton(m_jobBar, "simpleAdvanced", "advanced", tr("Advanced"));
    m_advancedButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_advancedButton->setIconSize(QSize(26, 26));
    m_advancedButton->setToolTip(tr("All menus of the application"));
    connect(m_advancedButton, &QToolButton::clicked, this, &PDFSimpleLayout::showAdvancedMenu);
    m_jobBar->addWidget(m_advancedButton);

    m_widgets.mainWindow->addToolBar(Qt::LeftToolBarArea, m_jobBar);
}

void PDFSimpleLayout::createHomePage()
{
    QScrollArea* scrollArea = new QScrollArea(m_widgets.centralStack);
    scrollArea->setObjectName("simpleHome");
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidgetResizable(true);
    m_homePage = scrollArea;

    QWidget* content = new QWidget(scrollArea);
    content->setObjectName("simpleHomeContent");
    QHBoxLayout* centerLayout = new QHBoxLayout(content);
    QWidget* column = new QWidget(content);
    column->setMaximumWidth(1080);
    centerLayout->addStretch(1);
    centerLayout->addWidget(column, 20);
    centerLayout->addStretch(1);

    QVBoxLayout* layout = new QVBoxLayout(column);
    layout->setContentsMargins(16, 30, 16, 24);
    layout->setSpacing(16);

    QHBoxLayout* brandLayout = new QHBoxLayout();
    brandLayout->setSpacing(12);
    QLabel* logo = new QLabel(column);
    logo->setPixmap(QApplication::windowIcon().pixmap(QSize(48, 48), m_widgets.mainWindow->devicePixelRatioF()));
    brandLayout->addWidget(logo);
    QVBoxLayout* brandTextLayout = new QVBoxLayout();
    brandTextLayout->setSpacing(0);
    QLabel* brandName = new QLabel(QApplication::applicationDisplayName(), column);
    brandName->setObjectName("simpleSubtitle");
    brandTextLayout->addWidget(brandName);
    QLabel* brandDescription = new QLabel(tr("Viewer and Editor"), column);
    brandDescription->setObjectName("simpleMuted");
    brandTextLayout->addWidget(brandDescription);
    brandLayout->addLayout(brandTextLayout);
    brandLayout->addStretch(1);
    layout->addLayout(brandLayout);
    layout->addSpacing(6);

    QLabel* title = new QLabel(tr("What do you want to do?"), column);
    title->setObjectName("simpleTitle");
    layout->addWidget(title);

    struct Card
    {
        QString icon;
        QString text;
        QString description;
        std::function<void()> function;
    };

    auto openMode = [this](Mode mode) -> std::function<void()>
    {
        return [this, mode]() { runWithDocument([this, mode]() { showDocument(); setMode(mode); }); };
    };
    const std::vector<Card> cards = {
        { "edit", tr("Edit text"), tr("Fix a typo, change a number"), openMode(Edit) },
        { "sign", getModeName(FillSign), tr("Text, checks and your signature"), openMode(FillSign) },
        { "merge", tr("Combine files"), tr("Join several PDFs into one"), [this]() { launchPageOrganizer(false); } },
        { "pages", tr("Organize pages"), tr("Reorder, rotate, delete, split"), [this]() { runWithDocument([this]() { launchPageOrganizer(true); }); } },
        { "scan", tr("Read a scan"), tr("Turn scanned pages into text"), [this]() { runWithDocument([this]() { showDocument(); m_actionManager->getAction(PDFActionManager::RecognizeText)->trigger(); }); } },
        { "protect", tr("Protect"), tr("Add or remove a password"), openMode(Protect) }
    };

    QGridLayout* cardLayout = new QGridLayout();
    cardLayout->setSpacing(14);
    for (size_t i = 0; i < cards.size(); ++i)
    {
        const Card& card = cards[i];
        QToolButton* button = createButton(column, "simpleCard", card.icon, QString("%1\n%2").arg(QString(card.text).replace("&", "&&"), card.description));
        button->setAccessibleName(card.text);
        button->setIconSize(QSize(34, 34));
        button->setMinimumHeight(84);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(button, &QToolButton::clicked, this, card.function);
        cardLayout->addWidget(button, int(i) / 3, int(i) % 3);
        cardLayout->setColumnStretch(int(i) % 3, 1);
    }
    layout->addLayout(cardLayout);
    layout->addSpacing(14);

    QHBoxLayout* recentHeader = new QHBoxLayout();
    QLabel* recentTitle = new QLabel(tr("Recent files"), column);
    recentTitle->setObjectName("simpleSubtitle");
    recentHeader->addWidget(recentTitle);
    recentHeader->addStretch(1);
    QToolButton* openButton = createButton(column, "simplePrimaryHome", "open", tr("Open a PDF"));
    connect(openButton, &QToolButton::clicked, m_actionManager->getAction(PDFActionManager::Open), &QAction::trigger);
    recentHeader->addWidget(openButton);
    layout->addLayout(recentHeader);

    m_recentFilesLayout = new QVBoxLayout();
    m_recentFilesLayout->setSpacing(0);
    layout->addLayout(m_recentFilesLayout);
    layout->addStretch(1);

    scrollArea->setWidget(content);
    m_widgets.centralStack->addWidget(scrollArea);
}

void PDFSimpleLayout::updateRecentFiles()
{
    PDFSimpleLayoutHelper::clearLayout(m_recentFilesLayout);
    QWidget* column = m_recentFilesLayout->parentWidget();

    const QStringList recentFiles = m_controller->getRecentFileManager()->getRecentFiles();
    for (const QString& fileName : recentFiles)
    {
        const QFileInfo fileInfo(fileName);
        QPushButton* button = new QPushButton(column);
        button->setObjectName("simpleRecent");
        button->setAutoDefault(false);
        button->setText(QString("%1     %2").arg(fileInfo.fileName(), QDir::toNativeSeparators(fileInfo.absolutePath())).replace("&", "&&"));
        button->setToolTip(QDir::toNativeSeparators(fileName));
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        connect(button, &QPushButton::clicked, this, [this, fileName]() { openRecentFile(fileName); });
        m_recentFilesLayout->addWidget(button);
    }

    if (recentFiles.isEmpty())
    {
        QLabel* label = new QLabel(tr("Files you open will be listed here."), column);
        label->setObjectName("simpleMuted");
        m_recentFilesLayout->addWidget(label);
    }
}

void PDFSimpleLayout::createToolPanel()
{
    m_toolPanel = new QDockWidget(m_widgets.mainWindow);
    m_toolPanel->setObjectName("simpleToolPanel");
    m_widgets.mainWindow->addDockWidget(Qt::RightDockWidgetArea, m_toolPanel);
    m_toolPanel->hide();
}

void PDFSimpleLayout::updateToolPanel()
{
    struct Tool
    {
        QAction* action = nullptr;
        QString text;
        std::function<void()> function;
        QString icon;
    };

    std::vector<Tool> tools;
    QString description;
    auto addTool = [&tools](QAction* action, const QString& text, const QString& icon)
    {
        if (action)
        {
            tools.push_back({ action, text, nullptr, icon });
        }
    };
    auto getAction = [this](PDFActionManager::Action type) { return m_actionManager->getAction(type); };

    switch (m_mode)
    {
        case Comment:
            description = tr("Choose a tool, then click or drag on the page.");
            addTool(getAction(PDFActionManager::CreateStickyNoteComment), tr("Note"), "comment");
            addTool(getAction(PDFActionManager::CreateTextHighlight), tr("Highlight"), "highlight");
            addTool(getAction(PDFActionManager::CreateTextUnderline), tr("Underline"), "underline");
            addTool(getAction(PDFActionManager::CreateTextStrikeout), tr("Strike out"), "strikeout");
            addTool(getAction(PDFActionManager::CreateInlineText), tr("Text"), "text");
            addTool(getAction(PDFActionManager::CreateFreehandCurve), tr("Draw"), "draw");
            addTool(getAction(PDFActionManager::CreateStraightLine), tr("Line"), "line");
            addTool(getAction(PDFActionManager::CreateRectangle), tr("Rectangle"), "rectangle");
            addTool(getAction(PDFActionManager::CreateEllipse), tr("Ellipse"), "ellipse");
            break;

        case Pages:
            description = tr("Organize opens the pages of this file in a separate window, where you can move, rotate, delete and join them.");
            tools.push_back({ nullptr, tr("Organize"), [this]() { launchPageOrganizer(true); }, "pages" });
            tools.push_back({ nullptr, tr("Combine"), [this]() { launchPageOrganizer(false); }, "merge" });
            addTool(getAction(PDFActionManager::InsertPageNumbers), tr("Numbers"), "numbers");
            addTool(getAction(PDFActionManager::PageGeometry), tr("Page size"), "pagesize");
            addTool(getAction(PDFActionManager::PrepareScannedPages), tr("Fix scans"), "straighten");
            addTool(getAction(PDFActionManager::RecognizeText), tr("Read scan"), "scan");
            break;

        case Protect:
            description = tr("A password and permissions take effect after the document is saved.");
            addTool(getAction(PDFActionManager::Encryption), tr("Password"), "protect");
            addTool(findAction("signaturetool_signDigitallyAction"), tr("Certificate"), "certificate");
            addTool(getAction(PDFActionManager::Sanitize), tr("Clean up"), "clean");
            addTool(findAction("redactplugin_RedactRectangle"), tr("Mark area"), "rectangle");
            addTool(findAction("redactplugin_RedactText"), tr("Mark text"), "text");
            addTool(findAction("redactplugin_CreateRedactedDocument"), tr("Redact"), "redact");
            break;

        default:
            break;
    }

    if (tools.empty() || !m_hasDocument || isHomeVisible())
    {
        m_toolPanel->hide();
        return;
    }

    QWidget* panel = new QWidget(m_toolPanel);
    panel->setObjectName("simplePanel");
    panel->setAttribute(Qt::WA_StyledBackground);
    panel->setMinimumWidth(290);
    QVBoxLayout* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 4, 12, 12);
    layout->setSpacing(12);

    QLabel* label = new QLabel(description, panel);
    label->setObjectName("simplePanelText");
    label->setWordWrap(true);
    layout->addWidget(label);

    QGridLayout* grid = new QGridLayout();
    grid->setSpacing(8);
    for (size_t i = 0; i < tools.size(); ++i)
    {
        const Tool& tool = tools[i];
        QToolButton* button = createButton(panel, "simpleTile", tool.icon, tool.text);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize(QSize(26, 26));
        button->setMinimumHeight(72);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        if (QAction* action = tool.action)
        {
            button->setToolTip(PDFSimpleLayoutHelper::getPlainText(action));
            button->setCheckable(action->isCheckable());
            button->setChecked(action->isChecked());
            button->setEnabled(action->isEnabled());
            connect(button, &QToolButton::clicked, action, &QAction::trigger);
            connect(action, &QAction::changed, button, [button, action]()
            {
                button->setChecked(action->isChecked());
                button->setEnabled(action->isEnabled());
            });
        }
        else
        {
            connect(button, &QToolButton::clicked, this, tool.function);
        }
        grid->addWidget(button, int(i) / 3, int(i) % 3);
    }
    for (int column = 0; column < 3; ++column)
    {
        grid->setColumnStretch(column, 1);
    }
    layout->addLayout(grid);
    layout->addStretch(1);

    if (QWidget* oldPanel = m_toolPanel->widget())
    {
        oldPanel->deleteLater();
    }
    m_toolPanel->setWidget(panel);
    setDockTitle(m_toolPanel, getModeName(m_mode));
    m_toolPanel->show();
    updateTheme();
}

void PDFSimpleLayout::updateTheme()
{
    QPalette palette = QApplication::palette();
    if (palette.color(QPalette::Highlight) != m_accentColor || palette.color(QPalette::Accent) != m_accentColor)
    {
        palette.setColor(QPalette::Accent, m_accentColor);
        palette.setColor(QPalette::Highlight, m_accentColor);
        palette.setColor(QPalette::HighlightedText, PDFSimpleLayoutTheme::getTextColorOn(m_accentColor));
        QApplication::setPalette(palette);
    }

    const PDFSimpleLayoutTheme theme(m_accentColor, palette.color(QPalette::Window), palette.color(QPalette::Base), palette.color(QPalette::Text));
    const QString styleSheet = theme.getStyleSheet();

    QList<QWidget*> widgets = { m_header, m_commandBar, m_jobBar, m_homePage, m_toolPanel };
    for (pdf::PDFPageContentEditorWidget* toolbox : m_widgets.mainWindow->findChildren<pdf::PDFPageContentEditorWidget*>())
    {
        widgets.push_back(toolbox);
    }
    for (QWidget* widget : widgets)
    {
        if (widget->styleSheet() != styleSheet)
        {
            widget->setStyleSheet(styleSheet);
        }
    }

    std::erase_if(m_iconButtons, [](const auto& item) { return item.first.isNull(); });
    for (const auto& [button, icon] : m_iconButtons)
    {
        QColor color = theme.text;
        if (button->parentWidget() == m_header)
        {
            color = theme.headerText;
        }
        else if (button->objectName().startsWith("simplePrimary"))
        {
            color = theme.accentText;
        }
        else if (button->objectName() == "simpleCard")
        {
            color = PDFSimpleLayoutTheme::getReadableColor(theme.accent, theme.surface);
        }
        button->setIcon(createIcon(icon, color, theme.accentReadable));
    }

    // Tools of the plugins define, which icon should be used in the simple layout
    for (pdf::PDFPageContentEditorWidget* toolbox : m_widgets.mainWindow->findChildren<pdf::PDFPageContentEditorWidget*>())
    {
        for (QToolButton* button : toolbox->findChildren<QToolButton*>())
        {
            const QString icon = button->property("simpleIcon").toString();
            if (!icon.isEmpty())
            {
                button->setIcon(createIcon(icon, theme.text, theme.accentReadable));
            }
        }
    }

    PDFSimpleLayoutHelper::setTitleBarColor(m_widgets.mainWindow, theme.header, theme.headerText);
}

void PDFSimpleLayout::updateHeader()
{
    QString fileName = QFileInfo(m_controller->getOriginalFileName()).fileName();
    if (fileName.isEmpty())
    {
        fileName = tr("Document");
    }
    if (m_widgets.mainWindow->windowTitle().contains(QChar('*')))
    {
        fileName += QChar('*');
    }

    const bool isHome = isHomeVisible();
    m_documentButton->setText(m_documentButton->fontMetrics().elidedText(fileName, Qt::ElideMiddle, 320).replace("&", "&&"));
    m_documentButton->setToolTip(QDir::toNativeSeparators(m_controller->getOriginalFileName()));
    for (QAction* action : m_header->actions())
    {
        QWidget* widget = m_header->widgetForAction(action);
        if (widget == m_documentButton || widget == m_closeButton)
        {
            action->setVisible(m_hasDocument);
        }
    }
    m_homeButton->setChecked(isHome);
    m_documentButton->setChecked(!isHome);

    for (const auto& [mode, button] : m_jobButtons)
    {
        button->setEnabled(m_hasDocument);
        button->setChecked(m_hasDocument && !isHome && mode == m_mode);
    }
}

void PDFSimpleLayout::updateCommands()
{
    bool canUndo = m_actionManager->getAction(PDFActionManager::Undo)->isEnabled();
    bool canRedo = m_actionManager->getAction(PDFActionManager::Redo)->isEnabled();

    if (m_mode == Edit)
    {
        QAction* undoAction = findAction("editortool_undoAction");
        QAction* redoAction = findAction("editortool_redoAction");
        canUndo = undoAction && undoAction->isEnabled();
        canRedo = redoAction && redoAction->isEnabled();
    }
    else if (m_mode == FillSign)
    {
        // The last placed element can be removed
        canUndo = true;
    }

    if (m_sidePanelButton)
    {
        m_sidePanelButton->setEnabled(m_hasDocument);
    }
    m_undoButton->setEnabled(m_hasDocument && canUndo);
    m_redoButton->setEnabled(m_hasDocument && canRedo);
}

void PDFSimpleLayout::onUndo()
{
    if (m_mode == Edit)
    {
        if (QAction* action = findAction("editortool_undoAction"))
        {
            action->trigger();
        }
        return;
    }

    if (m_mode == FillSign)
    {
        // Elements, which are not written into the document yet, are removed at first
        for (pdf::PDFPageContentEditorWidget* toolbox : m_widgets.mainWindow->findChildren<pdf::PDFPageContentEditorWidget*>())
        {
            pdf::PDFPageContentScene* scene = toolbox->scene();
            if (scene && scene->isActive() && !scene->isEmpty())
            {
                scene->removeElementsById({ *scene->getElementIds().rbegin() });
                return;
            }
        }
    }

    m_actionManager->getAction(PDFActionManager::Undo)->trigger();
}

QAction* PDFSimpleLayout::findAction(const QString& name) const
{
    for (QAction* action : m_actionManager->getActions())
    {
        if (action && action->objectName() == name)
        {
            return action;
        }
    }
    return nullptr;
}

QAction* PDFSimpleLayout::getActivateAction(Mode mode) const
{
    switch (mode)
    {
        case Edit:
            return findAction("editortool_activateAction");
        case FillSign:
            return findAction("signaturetool_activateAction");
        default:
            return nullptr;
    }
}

bool PDFSimpleLayout::setMode(Mode mode)
{
    if (!m_hasDocument)
    {
        updateHeader();
        return false;
    }

    QAction* newAction = getActivateAction(mode);
    if (mode == m_mode && (!newAction || newAction->isChecked()))
    {
        updateHeader();
        updateToolPanel();
        return true;
    }

    pdf::PDFTemporaryValueChange guard(&m_isSwitchingMode, true);

    if (!m_controller->writeUnwrittenChanges())
    {
        updateHeader();
        return false;
    }

    for (Mode otherMode : { Edit, FillSign })
    {
        QAction* action = getActivateAction(otherMode);
        if (action && otherMode != mode && action->isChecked())
        {
            action->trigger();
        }
    }

    bool isSwitched = mode == Read || mode > FillSign;
    if (newAction)
    {
        if (!newAction->isChecked())
        {
            newAction->trigger();
        }
        isSwitched = newAction->isChecked();
    }
    m_mode = isSwitched ? mode : Read;

    for (pdf::PDFPageContentEditorWidget* toolbox : m_widgets.mainWindow->findChildren<pdf::PDFPageContentEditorWidget*>())
    {
        toolbox->setSimplified(true);
        setDockTitle(toolbox, getModeName(m_mode));
    }

    updateToolPanel();
    updateTheme();
    updateHeader();
    updateCommands();

    QString message;
    if (m_mode == Edit)
    {
        message = tr("Double click a text to change it. Click an item to move or delete it.");
    }
    else if (m_mode == FillSign)
    {
        message = tr("Choose a tool, then click on the page. Drag an item to move it.");
    }
    m_controller->showStatusBarMessage(message);
    return isSwitched;
}

void PDFSimpleLayout::onJobActionToggled()
{
    if (m_isSwitchingMode)
    {
        return;
    }

    // The job has been started or finished elsewhere (shortcut, new version of the document)
    QTimer::singleShot(0, this, [this]()
    {
        if (m_isSwitchingMode || !m_hasDocument)
        {
            return;
        }

        for (Mode mode : { Edit, FillSign })
        {
            QAction* action = getActivateAction(mode);
            if (action && action->isChecked())
            {
                if (m_mode != mode)
                {
                    setMode(mode);
                }
                return;
            }
        }

        if (getActivateAction(m_mode))
        {
            setMode(Read);
        }
    });
}

void PDFSimpleLayout::onSaved()
{
    // Writing of the changes finishes the editing of the page, the user continues in the same job
    if (m_hasDocument && !isHomeVisible() && getActivateAction(m_mode))
    {
        setMode(m_mode);
    }
    updateHeader();
}

void PDFSimpleLayout::onDocumentChanged(const pdf::PDFModifiedDocument& document)
{
    const bool hadDocument = m_hasDocument;
    m_hasDocument = document.getDocument() != nullptr;

    if (!m_hasDocument)
    {
        m_mode = Read;
        showHome();
    }
    else if (!hadDocument || (document.hasReset() && !document.hasPreserveUndoRedo()))
    {
        m_mode = Read;
        showDocument();

        if (m_pendingFunction)
        {
            // The document must be set to all components at first
            QTimer::singleShot(0, this, std::exchange(m_pendingFunction, nullptr));
        }
    }

    updateHeader();
    updateCommands();
}

bool PDFSimpleLayout::isHomeVisible() const
{
    return m_widgets.centralStack->currentWidget() == m_homePage;
}

void PDFSimpleLayout::showHome()
{
    updateRecentFiles();
    if (m_hasDocument)
    {
        // Tools of the job are not displayed on the home page
        setMode(Read);
    }
    m_widgets.centralStack->setCurrentWidget(m_homePage);
    updateToolPanel();
    updateHeader();
}

void PDFSimpleLayout::showDocument()
{
    m_widgets.centralStack->setCurrentIndex(0);
    updateToolPanel();
    updateHeader();
}

void PDFSimpleLayout::runWithDocument(std::function<void()> function)
{
    if (m_hasDocument)
    {
        function();
        return;
    }

    m_pendingFunction = std::move(function);
    m_actionManager->getAction(PDFActionManager::Open)->trigger();
    if (!m_controller->isDocumentBeingOpened())
    {
        // User cancelled the selection of the file
        m_pendingFunction = nullptr;
    }
}

void PDFSimpleLayout::openRecentFile(const QString& fileName)
{
    m_pendingFunction = nullptr;
    if (!QFileInfo::exists(fileName))
    {
        QMessageBox::information(m_widgets.mainWindow, tr("Open a PDF"), tr("The file '%1' does not exist anymore.").arg(QDir::toNativeSeparators(fileName)));
        return;
    }

    if (m_controller->askForSaveDocumentBeforeClose())
    {
        m_controller->openDocument(fileName);
    }
}

void PDFSimpleLayout::launchPageOrganizer(bool useCurrentDocument)
{
    QStringList arguments;
    if (useCurrentDocument && m_hasDocument)
    {
        // The organizer reads the file, so the file must contain the changes
        if (!m_controller->askForSaveDocumentBeforeClose())
        {
            return;
        }
        onSaved();
        arguments << m_controller->getOriginalFileName();
    }

    QString program = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("Pdf4QtPageMaster");
#ifdef Q_OS_WIN
    program += ".exe";
#endif
    if (!QProcess::startDetached(program, arguments))
    {
        QMessageBox::critical(m_widgets.mainWindow, tr("Error"), tr("The page organizer cannot be started."));
    }
}

void PDFSimpleLayout::showColorMenu()
{
    QMenu* menu = new QMenu(m_widgets.mainWindow);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    const std::vector<std::pair<QString, QColor>> colors = {
        { tr("Teal"), PDFSimpleLayoutTheme::getDefaultAccentColor() }, { tr("Blue"), QColor(29, 95, 191) }, { tr("Purple"), QColor(112, 64, 176) },
        { tr("Pink"), QColor(194, 48, 120) }, { tr("Red"), QColor(190, 45, 45) }, { tr("Orange"), QColor(214, 106, 18) },
        { tr("Green"), QColor(46, 125, 60) }, { tr("Graphite"), QColor(74, 85, 96) }
    };
    for (const auto& [name, color] : colors)
    {
        QPixmap pixmap(32, 32);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(3, 3, 26, 26);
        painter.end();

        QAction* action = menu->addAction(QIcon(pixmap), color == m_accentColor ? tr("%1 (current)").arg(name) : name);
        connect(action, &QAction::triggered, this, [this, accentColor = color]() { setAccentColor(accentColor); });
    }

    menu->addSeparator();
    connect(menu->addAction(tr("Choose another color...")), &QAction::triggered, this, [this]()
    {
        QColorDialog* dialog = new QColorDialog(m_accentColor, m_widgets.mainWindow);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("Choose your color"));

        // The application is recolored immediately, so the user sees the result
        connect(dialog, &QColorDialog::currentColorChanged, this, &PDFSimpleLayout::setAccentColor);
        connect(dialog, &QColorDialog::rejected, this, [this, originalColor = m_accentColor]() { setAccentColor(originalColor); });
        dialog->open();
    });

    menu->popup(m_colorButton->mapToGlobal(QPoint(0, m_colorButton->height())));
}

void PDFSimpleLayout::showAdvancedMenu()
{
    QMenu* menu = new QMenu(m_widgets.mainWindow);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (QAction* action : m_widgets.mainWindow->menuBar()->actions())
    {
        menu->addAction(action);
    }
    menu->addSeparator();
    connect(menu->addAction(tr("Use classic layout")), &QAction::triggered, this, [this]()
    {
        setEnabled(false);
        QMessageBox::information(m_widgets.mainWindow, tr("Classic layout"), tr("The classic layout will be used after the application is restarted. You can return to the simple layout in the View menu."));
    });
    menu->popup(m_advancedButton->mapToGlobal(QPoint(m_advancedButton->width(), 0)));
}

}   // namespace pdfviewer
