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

#ifndef PDFSIMPLELAYOUT_H
#define PDFSIMPLELAYOUT_H

#include "pdfdocument.h"
#include "pdf4qtlibgui_export.h"

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QPointer>

#include <functional>
#include <map>
#include <vector>

class QLabel;
class QAction;
class QSpinBox;
class QToolBar;
class QDockWidget;
class QMainWindow;
class QToolButton;
class QVBoxLayout;
class QDoubleSpinBox;
class QStackedWidget;

namespace pdfviewer
{
class PDFActionManager;
class PDFProgramController;

/// Colors of the simple layout. All colors are derived from a single accent color
/// chosen by the user and from the palette (light or dark) of the application, so
/// texts are readable for each accent color.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFSimpleLayoutTheme
{
public:
    explicit PDFSimpleLayoutTheme(QColor accentColor, QColor windowColor, QColor baseColor, QColor textColor);

    /// Contrast ratio of two colors defined by WCAG, in the range from 1 to 21
    static double getContrastRatio(const QColor& first, const QColor& second);

    /// Blends the color with the background
    /// \param color Color
    /// \param background Background
    /// \param ratio Ratio of the color (0 - background only, 1 - color only)
    static QColor blend(const QColor& color, const QColor& background, double ratio);

    /// Returns black or white, whichever is better readable on the background
    static QColor getTextColorOn(const QColor& background);

    /// Makes the color darker or lighter until it is readable on the background
    static QColor getReadableColor(QColor color, const QColor& background);

    static QColor getDefaultAccentColor() { return QColor(15, 107, 112); }

    QString getStyleSheet() const;

    QColor accent;          ///< Filled buttons
    QColor accentText;      ///< Text on the accent color
    QColor accentReadable;  ///< Accent color used as a text color
    QColor accentTint;      ///< Background of the current job
    QColor header;
    QColor headerText;
    QColor window;
    QColor surface;
    QColor text;
    QColor mutedText;
    QColor border;
};

/// Simple layout of the main window: jobs (edit, fill and sign, ...) are on the left side,
/// tools of the current job are on the right side and a home page is displayed, when no
/// document is opened. The menus of the application are available under the Advanced button.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFSimpleLayout : public QObject
{
    Q_OBJECT

public:
    enum Mode
    {
        Read,
        Edit,
        FillSign,
        Comment,
        Pages,
        Protect,
        LastMode
    };

    struct Widgets
    {
        QMainWindow* mainWindow = nullptr;
        QStackedWidget* centralStack = nullptr;
        QSpinBox* pageNumberSpinBox = nullptr;
        QLabel* pageNumberLabel = nullptr;
        QDoubleSpinBox* pageZoomSpinBox = nullptr;
    };

    explicit PDFSimpleLayout(Widgets widgets, PDFProgramController* controller, PDFActionManager* actionManager, QObject* parent);

    /// Returns true, if the simple layout is turned on (it is turned on by default)
    static bool isEnabled();

    /// Turns the simple layout on/off. The change is applied after restart.
    static void setEnabled(bool enabled);

    static QColor getStoredAccentColor();

    /// Returns true, if the user wants to see the side panel (outline, thumbnails, ...)
    static bool isSidePanelRequested();

    Mode getMode() const { return m_mode; }

    /// Switches the job. Changes made by the previous job are written into the document.
    /// \returns False, if the job was not switched
    bool setMode(Mode mode);

    void setAccentColor(QColor color);
    QColor getAccentColor() const { return m_accentColor; }

    void showHome();
    void showDocument();
    bool isHomeVisible() const;

    /// Document has been changed, opened or closed
    void onDocumentChanged(const pdf::PDFModifiedDocument& document);

    /// Creates icon from the set of icons of the simple layout
    static QIcon createIcon(const QString& name, const QColor& color, const QColor& checkedColor);

private:
    void createHeader();
    void createCommandBar();
    void createJobBar();
    void createHomePage();
    void createToolPanel();
    void updateTheme();
    void updateHeader();
    void updateRecentFiles();
    void updateToolPanel();
    void updateCommands();
    void showColorMenu();
    void showAdvancedMenu();

    /// Runs the function over a document. If no document is opened, then the user
    /// selects one at first, and the function is run when the document is opened.
    void runWithDocument(std::function<void()> function);

    void openRecentFile(const QString& fileName);
    void launchPageOrganizer(bool useCurrentDocument);
    void onUndo();
    void onSaved();
    void onJobActionToggled();

    QAction* findAction(const QString& name) const;
    QAction* getActivateAction(Mode mode) const;
    QToolButton* createButton(QWidget* parent, const QString& name, const QString& icon, const QString& text);

    static QString getModeName(Mode mode);
    static QString getModeIcon(Mode mode);
    static void setDockTitle(QDockWidget* dockWidget, const QString& title);

    Widgets m_widgets;
    PDFProgramController* m_controller;
    PDFActionManager* m_actionManager;
    QColor m_accentColor;
    Mode m_mode = Read;
    bool m_isSwitchingMode = false;
    bool m_hasDocument = false;

    QToolBar* m_header = nullptr;
    QToolBar* m_commandBar = nullptr;
    QToolBar* m_jobBar = nullptr;
    QDockWidget* m_toolPanel = nullptr;
    QWidget* m_homePage = nullptr;
    QVBoxLayout* m_recentFilesLayout = nullptr;
    QToolButton* m_homeButton = nullptr;
    QToolButton* m_documentButton = nullptr;
    QToolButton* m_closeButton = nullptr;
    QToolButton* m_undoButton = nullptr;
    QToolButton* m_redoButton = nullptr;
    QToolButton* m_sidePanelButton = nullptr;
    QToolButton* m_colorButton = nullptr;
    QToolButton* m_advancedButton = nullptr;
    std::map<Mode, QToolButton*> m_jobButtons;
    std::vector<std::pair<QPointer<QToolButton>, QString>> m_iconButtons;
    std::function<void()> m_pendingFunction;
};

}   // namespace pdfviewer

#endif // PDFSIMPLELAYOUT_H
