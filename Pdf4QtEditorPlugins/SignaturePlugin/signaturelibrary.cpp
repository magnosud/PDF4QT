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

#include "signaturelibrary.h"

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTabWidget>
#include <QVBoxLayout>

namespace pdfplugin
{

QString SignatureLibrary::getDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/signatures");
}

std::vector<SignatureLibrary::Signature> SignatureLibrary::load()
{
    std::vector<Signature> result;
    const QDir directory(getDirectory());
    for (const QString& name : directory.entryList({ "*.svg", "*.png" }, QDir::Files, QDir::Name))
    {
        QFile file(directory.absoluteFilePath(name));
        if (file.open(QFile::ReadOnly))
        {
            Signature signature{ file.fileName(), file.readAll() };
            if (!toPicture(signature.content, QSize(16, 16)).isNull())
            {
                result.push_back(std::move(signature));
            }
        }
    }
    return result;
}

bool SignatureLibrary::add(const QByteArray& content)
{
    const QString suffix = content.startsWith("<svg") ? QStringLiteral("svg") : QStringLiteral("png");
    if (content.isEmpty() || !QDir().mkpath(getDirectory()))
    {
        return false;
    }

    // Names of the files are sorted by the time, in which the signatures were created
    const QString name = QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz");
    QSaveFile file(QString("%1/%2.%3").arg(getDirectory(), name, suffix));
    return file.open(QFile::WriteOnly) && file.write(content) == content.size() && file.commit();
}

bool SignatureLibrary::remove(const QString& fileName)
{
    return QFile::remove(fileName);
}

QByteArray SignatureLibrary::createImageFromPath(const QPainterPath& path, bool isStroke)
{
    if (path.isEmpty())
    {
        return QByteArray();
    }

    QString data;
    auto addPoint = [&data](const char* command, const QPainterPath::Element& element)
    {
        data += QString("%1%2 %3 ").arg(QLatin1String(command), QString::number(element.x, 'f', 2), QString::number(element.y, 'f', 2));
    };
    for (int i = 0; i < path.elementCount(); ++i)
    {
        const QPainterPath::Element element = path.elementAt(i);
        switch (element.type)
        {
            case QPainterPath::MoveToElement:
                addPoint("M", element);
                break;
            case QPainterPath::LineToElement:
                addPoint("L", element);
                break;
            case QPainterPath::CurveToElement:
                addPoint("C", element);
                break;
            case QPainterPath::CurveToDataElement:
                addPoint("", element);
                break;
        }
    }

    constexpr qreal penWidth = 3.0;
    const QRectF box = path.boundingRect().adjusted(-penWidth, -penWidth, penWidth, penWidth);
    const QString style = isStroke ? QString("fill=\"none\" stroke=\"#000000\" stroke-width=\"%1\" stroke-linecap=\"round\" stroke-linejoin=\"round\"").arg(penWidth)
                                   : QString("fill=\"#000000\" stroke=\"none\"");
    return QString("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%3\" height=\"%4\" viewBox=\"%1 %2 %3 %4\"><path %5 d=\"%6\"/></svg>")
            .arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height()).arg(style, data.trimmed()).toLatin1();
}

QByteArray SignatureLibrary::createImageFromStrokes(const std::vector<QPolygonF>& strokes)
{
    QPainterPath path;
    for (const QPolygonF& stroke : strokes)
    {
        if (stroke.isEmpty())
        {
            continue;
        }

        path.moveTo(stroke.front());
        if (stroke.size() == 1)
        {
            // Dot
            path.lineTo(stroke.front() + QPointF(0.1, 0.1));
            continue;
        }

        // Points are joined by smooth curves
        for (qsizetype i = 1; i + 1 < stroke.size(); ++i)
        {
            path.quadTo(stroke[i], (stroke[i] + stroke[i + 1]) * 0.5);
        }
        path.lineTo(stroke.back());
    }
    return createImageFromPath(path, true);
}

QByteArray SignatureLibrary::createImageFromText(const QString& text, const QFont& font)
{
    if (text.trimmed().isEmpty())
    {
        return QByteArray();
    }

    QFont largeFont = font;
    largeFont.setPixelSize(72);
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    path.addText(QPointF(0, 0), largeFont, text.trimmed());
    return createImageFromPath(path, false);
}

QByteArray SignatureLibrary::createImageFromPicture(QImage picture)
{
    if (picture.isNull())
    {
        return QByteArray();
    }

    if (picture.width() > 1600 || picture.height() > 1600)
    {
        picture = picture.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const bool hasTransparency = picture.hasAlphaChannel();
    picture = picture.convertToFormat(QImage::Format_ARGB32);

    if (!hasTransparency)
    {
        // Light colors are the paper, dark colors are the ink
        for (int y = 0; y < picture.height(); ++y)
        {
            QRgb* line = reinterpret_cast<QRgb*>(picture.scanLine(y));
            for (int x = 0; x < picture.width(); ++x)
            {
                const int alpha = qBound(0, (215 - qGray(line[x])) * 255 / 80, 255);
                line[x] = qRgba(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), alpha);
            }
        }
    }

    // Crop empty borders
    QRect box;
    for (int y = 0; y < picture.height(); ++y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(picture.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x)
        {
            if (qAlpha(line[x]) > 64)
            {
                box |= QRect(x, y, 1, 1);
            }
        }
    }
    if (box.isEmpty())
    {
        return QByteArray();
    }

    QByteArray result;
    QBuffer buffer(&result);
    buffer.open(QBuffer::WriteOnly);
    picture.copy(box).save(&buffer, "PNG");
    return result;
}

QImage SignatureLibrary::toPicture(const QByteArray& content, QSize maximumSize)
{
    if (content.startsWith("<svg"))
    {
        QSvgRenderer renderer(content);
        if (!renderer.isValid() || renderer.viewBoxF().isEmpty())
        {
            return QImage();
        }

        QImage picture(renderer.viewBoxF().size().scaled(maximumSize, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        renderer.render(&painter);
        return picture;
    }

    const QImage picture = QImage::fromData(content);
    return !picture.isNull() ? picture.scaled(maximumSize, Qt::KeepAspectRatio, Qt::SmoothTransformation) : QImage();
}

QSizeF SignatureLibrary::getPageSize(const QByteArray& content)
{
    const QSizeF size = toPicture(content, QSize(1000, 1000)).size();
    return size.isEmpty() ? QSizeF() : size.scaled(QSizeF(150, 42), Qt::KeepAspectRatio);
}

SignatureDrawWidget::SignatureDrawWidget(QWidget* parent) :
    QWidget(parent)
{
    setMinimumSize(520, 200);
    setCursor(Qt::CrossCursor);
}

void SignatureDrawWidget::clear()
{
    m_strokes.clear();
    update();
    Q_EMIT strokesChanged();
}

void SignatureDrawWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);
    painter.setPen(QPen(QColor(190, 190, 190), 1, Qt::DashLine));
    painter.drawLine(QPointF(30, height() * 0.75), QPointF(width() - 30, height() * 0.75));

    if (m_strokes.empty())
    {
        painter.setPen(QColor(120, 120, 120));
        painter.drawText(rect(), Qt::AlignCenter, tr("Hold the mouse button and sign here"));
        return;
    }

    painter.setPen(QPen(Qt::black, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const QPolygonF& stroke : m_strokes)
    {
        if (stroke.size() == 1)
        {
            painter.drawPoint(stroke.front());
        }
        painter.drawPolyline(stroke);
    }
}

void SignatureDrawWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        m_isDrawing = true;
        m_strokes.emplace_back(QPolygonF({ event->position() }));
        update();
    }
}

void SignatureDrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_isDrawing && QLineF(m_strokes.back().back(), event->position()).length() >= 2.0)
    {
        m_strokes.back().push_back(event->position());
        update();
    }
}

void SignatureDrawWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_isDrawing && event->button() == Qt::LeftButton)
    {
        m_isDrawing = false;
        Q_EMIT strokesChanged();
    }
}

AddSignatureDialog::AddSignatureDialog(QWidget* parent) :
    QDialog(parent)
{
    setWindowTitle(tr("Add signature"));

    m_tabWidget = new QTabWidget(this);

    // Draw
    QWidget* drawPage = new QWidget(m_tabWidget);
    QVBoxLayout* drawLayout = new QVBoxLayout(drawPage);
    m_drawWidget = new SignatureDrawWidget(drawPage);
    drawLayout->addWidget(m_drawWidget, 1);
    QPushButton* clearButton = new QPushButton(tr("Clear"), drawPage);
    clearButton->setAutoDefault(false);
    drawLayout->addWidget(clearButton, 0, Qt::AlignLeft);
    m_tabWidget->addTab(drawPage, tr("Draw"));

    // Type
    QWidget* textPage = new QWidget(m_tabWidget);
    QVBoxLayout* textLayout = new QVBoxLayout(textPage);
    m_textEdit = new QLineEdit(textPage);
    m_textEdit->setPlaceholderText(tr("Type your name"));
    textLayout->addWidget(m_textEdit);
    m_fontList = new QListWidget(textPage);
    const QStringList families = QFontDatabase::families();
    for (const QString& family : { QString("Segoe Script"), QString("Ink Free"), QString("Lucida Handwriting"), QString("Brush Script MT"), QString("Freestyle Script"), QString("Monotype Corsiva"), QString("Segoe Print") })
    {
        if (families.contains(family))
        {
            m_fontList->addItem(family);
        }
    }
    if (m_fontList->count() == 0)
    {
        QFont italicFont = font();
        m_fontList->addItem(italicFont.family());
    }
    for (int i = 0; i < m_fontList->count(); ++i)
    {
        QFont itemFont(m_fontList->item(i)->text());
        itemFont.setPixelSize(30);
        itemFont.setItalic(m_fontList->count() == 1);
        m_fontList->item(i)->setFont(itemFont);
        m_fontList->item(i)->setData(Qt::UserRole, itemFont);
    }
    m_fontList->setCurrentRow(0);
    textLayout->addWidget(m_fontList, 1);
    m_tabWidget->addTab(textPage, tr("Type"));

    // Picture
    QWidget* picturePage = new QWidget(m_tabWidget);
    QVBoxLayout* pictureLayout = new QVBoxLayout(picturePage);
    QPushButton* chooseButton = new QPushButton(tr("Choose a picture..."), picturePage);
    chooseButton->setAutoDefault(false);
    pictureLayout->addWidget(chooseButton, 0, Qt::AlignLeft);
    m_pictureLabel = new QLabel(tr("Use a photo or a scan of your signature on white paper. The paper becomes transparent."), picturePage);
    m_pictureLabel->setWordWrap(true);
    m_pictureLabel->setAlignment(Qt::AlignCenter);
    pictureLayout->addWidget(m_pictureLabel, 1);
    m_tabWidget->addTab(picturePage, tr("Picture"));

    QLabel* infoLabel = new QLabel(tr("The signature is stored only in this computer."), this);
    QPushButton* cancelButton = new QPushButton(tr("Cancel"), this);
    cancelButton->setAutoDefault(false);
    m_addButton = new QPushButton(tr("Add signature"), this);
    m_addButton->setDefault(true);

    QHBoxLayout* buttonsLayout = new QHBoxLayout();
    buttonsLayout->addWidget(infoLabel, 1);
    buttonsLayout->addWidget(cancelButton);
    buttonsLayout->addWidget(m_addButton);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addWidget(m_tabWidget, 1);
    layout->addLayout(buttonsLayout);

    connect(clearButton, &QPushButton::clicked, m_drawWidget, &SignatureDrawWidget::clear);
    connect(m_drawWidget, &SignatureDrawWidget::strokesChanged, this, &AddSignatureDialog::updateContent);
    connect(m_textEdit, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        for (int i = 0; i < m_fontList->count(); ++i)
        {
            QListWidgetItem* item = m_fontList->item(i);
            item->setText(!text.isEmpty() ? text : item->data(Qt::UserRole).value<QFont>().family());
        }
        updateContent();
    });
    connect(m_fontList, &QListWidget::currentRowChanged, this, &AddSignatureDialog::updateContent);
    connect(m_tabWidget, &QTabWidget::currentChanged, this, &AddSignatureDialog::updateContent);
    connect(chooseButton, &QPushButton::clicked, this, &AddSignatureDialog::choosePicture);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_addButton, &QPushButton::clicked, this, &QDialog::accept);
    updateContent();
}

void AddSignatureDialog::updateContent()
{
    switch (m_tabWidget->currentIndex())
    {
        case 0:
            m_content = SignatureLibrary::createImageFromStrokes(m_drawWidget->getStrokes());
            break;

        case 1:
            m_content = m_fontList->currentItem() ? SignatureLibrary::createImageFromText(m_textEdit->text(), m_fontList->currentItem()->data(Qt::UserRole).value<QFont>()) : QByteArray();
            break;

        default:
            m_content = m_pictureContent;
            break;
    }
    m_addButton->setEnabled(!m_content.isEmpty());
}

void AddSignatureDialog::choosePicture()
{
    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats())
    {
        patterns << QString("*.%1").arg(QString::fromLatin1(format));
    }

    const QString fileName = QFileDialog::getOpenFileName(this, tr("Choose a picture of your signature"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation), tr("Pictures (%1)").arg(patterns.join(' ')));
    if (fileName.isEmpty())
    {
        return;
    }

    QImageReader reader(fileName);
    reader.setAutoTransform(true);
    m_pictureContent = SignatureLibrary::createImageFromPicture(reader.read());
    if (m_pictureContent.isEmpty())
    {
        QMessageBox::information(this, tr("Add signature"), tr("No signature was found in the picture."));
    }
    else
    {
        // Signature is dark, so it is displayed on white paper also in the dark theme
        const QImage picture = SignatureLibrary::toPicture(m_pictureContent, QSize(480, 180));
        QPixmap pixmap(picture.size());
        pixmap.fill(Qt::white);
        QPainter painter(&pixmap);
        painter.drawImage(0, 0, picture);
        painter.end();
        m_pictureLabel->setPixmap(pixmap);
    }
    updateContent();
}

}   // namespace pdfplugin
