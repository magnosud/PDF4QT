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

#ifndef SIGNATURELIBRARY_H
#define SIGNATURELIBRARY_H

#include <QDialog>
#include <QPainterPath>

#include <vector>

class QLabel;
class QLineEdit;
class QTabWidget;
class QPushButton;
class QFontComboBox;
class QListWidget;

namespace pdfplugin
{

/// Signatures of the user stored in this computer. A signature is an image (vector
/// or raster), each of them is stored in its own file in the data directory of the
/// application. Signatures are never sent anywhere.
class SignatureLibrary
{
public:
    SignatureLibrary() = delete;

    struct Signature
    {
        QString fileName;
        QByteArray content;
    };

    static QString getDirectory();

    /// Returns stored signatures, the oldest one is the first
    static std::vector<Signature> load();

    /// Stores new signature
    /// \returns False, if signature can't be stored
    static bool add(const QByteArray& content);

    static bool remove(const QString& fileName);

    /// Creates vector image from the strokes drawn by a pen
    static QByteArray createImageFromStrokes(const std::vector<QPolygonF>& strokes);

    /// Creates vector image from a text
    static QByteArray createImageFromText(const QString& text, const QFont& font);

    /// Creates raster image, in which the background of the paper is transparent,
    /// so a photo or a scan of a signature doesn't cover the text of the page.
    static QByteArray createImageFromPicture(QImage picture);

    /// Draws the signature as a picture
    static QImage toPicture(const QByteArray& content, QSize maximumSize);

    /// Returns size of the signature on the page (in points)
    static QSizeF getPageSize(const QByteArray& content);

private:
    static QByteArray createImageFromPath(const QPainterPath& path, bool isStroke);
};

/// Area, where the user draws the signature by mouse or by pen
class SignatureDrawWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SignatureDrawWidget(QWidget* parent);

    void clear();
    const std::vector<QPolygonF>& getStrokes() const { return m_strokes; }

signals:
    void strokesChanged();

protected:
    virtual void paintEvent(QPaintEvent* event) override;
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;

private:
    std::vector<QPolygonF> m_strokes;
    bool m_isDrawing = false;
};

/// Creates new signature - drawn, typed or loaded from a picture
class AddSignatureDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AddSignatureDialog(QWidget* parent);

    const QByteArray& getContent() const { return m_content; }

private:
    void updateContent();
    void choosePicture();

    QTabWidget* m_tabWidget = nullptr;
    SignatureDrawWidget* m_drawWidget = nullptr;
    QLineEdit* m_textEdit = nullptr;
    QListWidget* m_fontList = nullptr;
    QLabel* m_pictureLabel = nullptr;
    QPushButton* m_addButton = nullptr;
    QByteArray m_pictureContent;
    QByteArray m_content;
};

}   // namespace pdfplugin

#endif // SIGNATURELIBRARY_H
