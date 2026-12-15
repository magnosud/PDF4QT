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

#include "signatureplugin.h"
#include "pdfdrawwidget.h"
#include "pdfutils.h"
#include "pdfpagecontenteditorwidget.h"
#include "pdfpagecontenteditorstylesettings.h"
#include "pdfdocumentbuilder.h"
#include "pdfcertificatemanagerdialog.h"
#include "signdialog.h"
#include "signaturelibrary.h"
#include "pdfdocumentsigner.h"

#include <QBuffer>
#include <QAction>
#include <QApplication>
#include <QToolButton>
#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QVBoxLayout>

namespace pdfplugin
{

SignaturePlugin::SignaturePlugin() :
    pdf::PDFPlugin(nullptr),
    m_actions({ }),
    m_tools({ }),
    m_editorWidget(nullptr),
    m_scene(nullptr),
    m_sceneSelectionChangeEnabled(true)
{

}

void SignaturePlugin::setWidget(pdf::PDFWidget* widget)
{
    Q_ASSERT(!m_widget);

    BaseClass::setWidget(widget);

    QAction* activateAction = new QAction(QIcon(":/pdfplugins/signatureplugin/activate.svg"), tr("&Activate signature creator"), this);
    QAction* createTextAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-text.svg"), tr("Create &Text Label"), this);
    QAction* createFreehandCurveAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-freehand-curve.svg"), tr("Create &Freehand Curve"), this);
    QAction* createAcceptMarkAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-yes-mark.svg"), tr("Create &Accept Mark"), this);
    QAction* createRejectMarkAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-no-mark.svg"), tr("Create Reject &Mark"), this);
    QAction* createRectangleAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-rectangle.svg"), tr("Create &Rectangle"), this);
    QAction* createRoundedRectangleAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-rounded-rectangle.svg"), tr("Create R&ounded Rectangle"), this);
    QAction* createHorizontalLineAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-horizontal-line.svg"), tr("Create &Horizontal Line"), this);
    QAction* createVerticalLineAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-vertical-line.svg"), tr("Create &Vertical Line"), this);
    QAction* createLineAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-line.svg"), tr("Create &Line"), this);
    QAction* createDotAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-dot.svg"), tr("Create &Dot"), this);
    QAction* createSvgImageAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-svg-image.svg"), tr("Create SVG &Image"), this);
    QAction* createDateAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-text.svg"), tr("Create Today's &Date"), this);
    QAction* createStoredSignatureAction = new QAction(QIcon(":/pdfplugins/signatureplugin/create-freehand-curve.svg"), tr("Place My &Signature"), this);
    QAction* clearAction = new QAction(QIcon(":/pdfplugins/signatureplugin/clear.svg"), tr("Clear All &Graphics"), this);
    QAction* signElectronicallyAction = new QAction(QIcon(":/pdfplugins/signatureplugin/sign-electronically.svg"), tr("Sign &Electronically"), this);
    QAction* signDigitallyAction = new QAction(QIcon(":/pdfplugins/signatureplugin/sign-digitally.svg"), tr("Sign Digitally &With Certificate"), this);
    QAction* certificatesAction = new QAction(QIcon(":/pdfplugins/signatureplugin/certificates.svg"), tr("Certificates &Manager"), this);

    activateAction->setObjectName("signaturetool_activateAction");
    createTextAction->setObjectName("signaturetool_createTextAction");
    createFreehandCurveAction->setObjectName("signaturetool_createFreehandCurveAction");
    createAcceptMarkAction->setObjectName("signaturetool_createAcceptMarkAction");
    createRejectMarkAction->setObjectName("signaturetool_createRejectMarkAction");
    createRectangleAction->setObjectName("signaturetool_createRectangleAction");
    createRoundedRectangleAction->setObjectName("signaturetool_createRoundedRectangleAction");
    createHorizontalLineAction->setObjectName("signaturetool_createHorizontalLineAction");
    createVerticalLineAction->setObjectName("signaturetool_createVerticalLineAction");
    createLineAction->setObjectName("signaturetool_createLineAction");
    createDotAction->setObjectName("signaturetool_createDotAction");
    createSvgImageAction->setObjectName("signaturetool_createSvgImageAction");
    createDateAction->setObjectName("signaturetool_createDateAction");
    createStoredSignatureAction->setObjectName("signaturetool_createStoredSignatureAction");
    clearAction->setObjectName("signaturetool_clearAction");
    signElectronicallyAction->setObjectName("signaturetool_signElectronicallyAction");
    signDigitallyAction->setObjectName("signaturetool_signDigitallyAction");
    certificatesAction->setObjectName("signaturetool_certificatesAction");

    activateAction->setCheckable(true);
    createTextAction->setCheckable(true);
    createFreehandCurveAction->setCheckable(true);
    createAcceptMarkAction->setCheckable(true);
    createRejectMarkAction->setCheckable(true);
    createRectangleAction->setCheckable(true);
    createRoundedRectangleAction->setCheckable(true);
    createHorizontalLineAction->setCheckable(true);
    createVerticalLineAction->setCheckable(true);
    createLineAction->setCheckable(true);
    createDotAction->setCheckable(true);
    createSvgImageAction->setCheckable(true);
    createDateAction->setCheckable(true);
    createStoredSignatureAction->setCheckable(true);

    m_actions[Activate] = activateAction;
    m_actions[Text] = createTextAction;
    m_actions[FreehandCurve] = createFreehandCurveAction;
    m_actions[AcceptMark] = createAcceptMarkAction;
    m_actions[RejectMark] = createRejectMarkAction;
    m_actions[Rectangle] = createRectangleAction;
    m_actions[RoundedRectangle] = createRoundedRectangleAction;
    m_actions[HorizontalLine] = createHorizontalLineAction;
    m_actions[VerticalLine] = createVerticalLineAction;
    m_actions[Line] = createLineAction;
    m_actions[Dot] = createDotAction;
    m_actions[SvgImage] = createSvgImageAction;
    m_actions[Date] = createDateAction;
    m_actions[StoredSignature] = createStoredSignatureAction;
    m_actions[Clear] = clearAction;
    m_actions[SignElectronically] = signElectronicallyAction;
    m_actions[SignDigitally] = signDigitallyAction;
    m_actions[Certificates] = certificatesAction;

    QFile acceptMarkFile(":/pdfplugins/signatureplugin/accept-mark.svg");
    QByteArray acceptMarkContent;
    if (acceptMarkFile.open(QFile::ReadOnly))
    {
        acceptMarkContent = acceptMarkFile.readAll();
        acceptMarkFile.close();
    }

    QFile rejectMarkFile(":/pdfplugins/signatureplugin/reject-mark.svg");
    QByteArray rejectMarkContent;
    if (rejectMarkFile.open(QFile::ReadOnly))
    {
        rejectMarkContent = rejectMarkFile.readAll();
        rejectMarkFile.close();
    }

    m_tools[TextTool] = new pdf::PDFCreatePCElementTextTool(widget->getDrawWidgetProxy(), &m_scene, createTextAction, this);
    m_tools[FreehandCurveTool] = new pdf::PDFCreatePCElementFreehandCurveTool(widget->getDrawWidgetProxy(), &m_scene, createFreehandCurveAction, this);
    m_tools[AcceptMarkTool] = new pdf::PDFCreatePCElementImageTool(widget->getDrawWidgetProxy(), &m_scene, createAcceptMarkAction, acceptMarkContent, false, this);
    m_tools[RejectMarkTool] = new pdf::PDFCreatePCElementImageTool(widget->getDrawWidgetProxy(), &m_scene, createRejectMarkAction, rejectMarkContent, false, this);
    m_tools[RectangleTool] = new pdf::PDFCreatePCElementRectangleTool(widget->getDrawWidgetProxy(), &m_scene, createRectangleAction, false, this);
    m_tools[RoundedRectangleTool] = new pdf::PDFCreatePCElementRectangleTool(widget->getDrawWidgetProxy(), &m_scene, createRoundedRectangleAction, true, this);
    m_tools[HorizontalLineTool] = new pdf::PDFCreatePCElementLineTool(widget->getDrawWidgetProxy(), &m_scene, createHorizontalLineAction, true, false, this);
    m_tools[VerticalLineTool] = new pdf::PDFCreatePCElementLineTool(widget->getDrawWidgetProxy(), &m_scene, createVerticalLineAction, false, true, this);
    m_tools[LineTool] = new pdf::PDFCreatePCElementLineTool(widget->getDrawWidgetProxy(), &m_scene, createLineAction, false, false, this);
    m_tools[DotTool] = new pdf::PDFCreatePCElementDotTool(widget->getDrawWidgetProxy(), &m_scene, createDotAction, this);
    m_tools[ImageTool] = new pdf::PDFCreatePCElementImageTool(widget->getDrawWidgetProxy(), &m_scene, createSvgImageAction, QByteArray(), true, this);

    pdf::PDFCreatePCElementTextTool* dateTool = new pdf::PDFCreatePCElementTextTool(widget->getDrawWidgetProxy(), &m_scene, createDateAction, this);
    dateTool->setTextProvider([]()
    {
        // Year of a date in a form has usually four digits
        QString format = QLocale().dateFormat(QLocale::ShortFormat);
        if (!format.contains("yyyy"))
        {
            format.replace("yy", "yyyy");
        }
        return QLocale().toString(QDate::currentDate(), format);
    });
    m_tools[DateTool] = dateTool;
    m_tools[StoredSignatureTool] = new pdf::PDFCreatePCElementImageTool(widget->getDrawWidgetProxy(), &m_scene, createStoredSignatureAction, QByteArray(), false, this);

    pdf::PDFCreatePCElementTool::setupQuickFillTools(qobject_cast<pdf::PDFCreatePCElementTool*>(m_tools[TextTool]), getMarkTools(), m_markSize);
    pdf::PDFCreatePCElementTool::setupQuickFillTools(dateTool, { }, m_markSize);

    pdf::PDFToolManager* toolManager = widget->getToolManager();
    for (pdf::PDFWidgetTool* tool : m_tools)
    {
        toolManager->addTool(tool);
        connect(tool, &pdf::PDFWidgetTool::toolActivityChanged, this, &SignaturePlugin::onToolActivityChanged);
    }

    m_widget->addInputInterface(&m_scene);
    m_widget->getDrawWidgetProxy()->registerDrawInterface(&m_scene);
    m_scene.setWidget(m_widget);
    connect(&m_scene, &pdf::PDFPageContentScene::sceneChanged, this, &SignaturePlugin::onSceneChanged);
    connect(&m_scene, &pdf::PDFPageContentScene::selectionChanged, this, &SignaturePlugin::onSceneSelectionChanged);
    connect(&m_scene, &pdf::PDFPageContentScene::editElementRequest, this, &SignaturePlugin::onSceneEditElement);
    connect(clearAction, &QAction::triggered, &m_scene, &pdf::PDFPageContentScene::clear);
    connect(activateAction, &QAction::triggered, this, &SignaturePlugin::setActive);
    connect(signElectronicallyAction, &QAction::triggered, this, &SignaturePlugin::onSignElectronically);
    connect(signDigitallyAction, &QAction::triggered, this, &SignaturePlugin::onSignDigitally);
    connect(certificatesAction, &QAction::triggered, this, &SignaturePlugin::onOpenCertificatesManager);
    connect(m_widget, &pdf::PDFWidget::sceneActivityChanged, this, &SignaturePlugin::onSceneActivityChanged);

    updateActions();
}

void SignaturePlugin::setDocument(const pdf::PDFModifiedDocument& document)
{
    BaseClass::setDocument(document);

    if (document.hasReset())
    {
        setActive(false);
        updateActions();
    }
}

std::vector<QAction*> SignaturePlugin::getActions() const
{
    std::vector<QAction*> result;

    result.push_back(m_actions[Activate]);
    result.push_back(m_actions[SignElectronically]);
    result.push_back(m_actions[SignDigitally]);
    result.push_back(m_actions[Certificates]);

    return result;
}

QString SignaturePlugin::getPluginMenuName() const
{
    return tr("Si&gnature");
}

bool SignaturePlugin::hasUnwrittenChanges() const
{
    const pdf::PDFCreatePCElementTextTool* textTool = qobject_cast<const pdf::PDFCreatePCElementTextTool*>(m_tools[TextTool]);
    return m_scene.isActive() && (!m_scene.isEmpty() || (textTool && textTool->hasUnfinishedText()));
}

bool SignaturePlugin::writeUnwrittenChanges()
{
    if (pdf::PDFCreatePCElementTextTool* textTool = qobject_cast<pdf::PDFCreatePCElementTextTool*>(m_tools[TextTool]))
    {
        textTool->commitUnfinishedText();
    }

    return writeSceneToDocument();
}

void SignaturePlugin::onSceneChanged(bool graphicsOnly)
{
    if (!graphicsOnly)
    {
        updateActions();
    }

    if (m_editorWidget)
    {
        m_editorWidget->updateItemsInListWidget();
    }

    updateGraphics();
}

void SignaturePlugin::onSceneSelectionChanged()
{
    if (m_editorWidget && m_sceneSelectionChangeEnabled)
    {
        m_editorWidget->setSelection(m_scene.getSelectedElementIds());
    }
}

void SignaturePlugin::onWidgetSelectionChanged()
{
    Q_ASSERT(m_editorWidget);

    pdf::PDFTemporaryValueChange guard(&m_sceneSelectionChangeEnabled, false);
    m_scene.setSelectedElementIds(m_editorWidget->getSelection());
}

pdf::PDFWidgetTool* SignaturePlugin::getActiveTool()
{
    for (pdf::PDFWidgetTool* currentTool : m_tools)
    {
        if (currentTool->isActive())
        {
            return currentTool;
        }
    }

    return nullptr;
}

void SignaturePlugin::onToolActivityChanged()
{
    if (m_editorWidget)
    {
        pdf::PDFWidgetTool* activeTool = getActiveTool();

        const pdf::PDFPageContentElement* element = nullptr;
        pdf::PDFCreatePCElementTool* tool = qobject_cast<pdf::PDFCreatePCElementTool*>(activeTool);
        if (tool)
        {
            element = tool->getElement();
        }

        m_editorWidget->loadStyleFromElement(element);
    }
}

void SignaturePlugin::onSceneEditElement(const std::set<pdf::PDFInteger>& elements)
{
    if (elements.empty())
    {
        return;
    }

    pdf::PDFPageContentElement* element = nullptr;
    for (pdf::PDFInteger id : elements)
    {
        element = m_scene.getElementById(id);
        if (element)
        {
            break;
        }
    }

    if (!element)
    {
        return;
    }

    if (pdf::PDFPageContentEditorStyleSettings::showEditElementStyleDialog(m_dataExchangeInterface->getMainWindow(), element))
    {
        updateGraphics();
    }
}

void SignaturePlugin::onSignElectronically()
{
    Q_ASSERT(m_document);
    Q_ASSERT(!m_scene.isEmpty());

    if (QMessageBox::question(m_dataExchangeInterface->getMainWindow(), tr("Confirm Signature"), tr("Document will be signed electronically. Do you want to continue?"), QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes)
    {
        writeSceneToDocument();
    }
}

bool SignaturePlugin::writeSceneToDocument()
{
    pdf::PDFColorConvertor convertor;
    pdf::PDFDocumentModifier modifier(m_document);

    std::set<pdf::PDFInteger> pageIndices = m_scene.getPageIndices();
    for (pdf::PDFInteger pageIndex : pageIndices)
    {
        const pdf::PDFPage* page = m_document->getCatalog()->getPage(pageIndex);
        pdf::PDFPageContentStreamBuilder pageContentStreamBuilder(modifier.getBuilder(),
                                                                  pdf::PDFContentStreamBuilder::CoordinateSystem::PDF,
                                                                  pdf::PDFPageContentStreamBuilder::Mode::PlaceAfter);
        QPainter* painter = pageContentStreamBuilder.begin(page->getPageReference());
        if (!painter)
        {
            return false;
        }

        QList<pdf::PDFRenderError> errors;
        pdf::PDFTextLayoutGetter nullGetter(nullptr, pageIndex);
        m_scene.drawElements(painter, pageIndex, nullGetter, QTransform(), nullptr, convertor, errors);
        pageContentStreamBuilder.end(painter);
        modifier.markPageContentsChanged();
    }
    m_scene.clear();

    if (modifier.finalize())
    {
        Q_EMIT m_widget->getToolManager()->documentModified(pdf::PDFModifiedDocument(modifier.getDocument(), nullptr, modifier.getFlags()));
    }

    return true;
}

QWidget* SignaturePlugin::createSignaturesWidget()
{
    QWidget* widget = new QWidget(m_editorWidget);
    m_signaturesLayout = new QVBoxLayout(widget);
    m_signaturesLayout->setContentsMargins(0, 6, 0, 0);
    updateSignatures();
    return widget;
}

void SignaturePlugin::updateSignatures()
{
    if (!m_editorWidget || !m_signaturesLayout)
    {
        return;
    }

    QWidget* parent = m_signaturesLayout->parentWidget();
    while (QLayoutItem* item = m_signaturesLayout->takeAt(0))
    {
        if (QWidget* widget = item->widget())
        {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    QLabel* label = new QLabel(tr("My signatures"), parent);
    m_signaturesLayout->addWidget(label);

    for (const SignatureLibrary::Signature& signature : SignatureLibrary::load())
    {
        QWidget* row = new QWidget(parent);
        QHBoxLayout* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);

        // Signatures are dark, so they are displayed on white paper also in the dark theme
        const QImage picture = SignatureLibrary::toPicture(signature.content, QSize(400, 80));
        QPixmap pixmap(picture.size() + QSize(16, 8));
        pixmap.fill(Qt::white);
        QPainter painter(&pixmap);
        painter.drawImage(8, 4, picture);
        painter.end();

        QToolButton* placeButton = new QToolButton(row);
        placeButton->setObjectName("simpleTile");
        placeButton->setIcon(QIcon(pixmap));
        placeButton->setIconSize(QSize(200, 44));
        placeButton->setToolTip(tr("Click, then click on the page, where you want to sign"));
        placeButton->setAccessibleName(tr("Place signature"));
        placeButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(placeButton, &QToolButton::clicked, this, [this, content = signature.content]() { placeSignature(content); });
        rowLayout->addWidget(placeButton, 1);

        QToolButton* removeButton = new QToolButton(row);
        removeButton->setText(QString(QChar(0x00D7)));
        removeButton->setToolTip(tr("Remove this signature from the list"));
        removeButton->setAccessibleName(tr("Remove signature"));
        connect(removeButton, &QToolButton::clicked, this, [this, fileName = signature.fileName]()
        {
            if (QMessageBox::question(m_dataExchangeInterface->getMainWindow(), tr("My signatures"), tr("Do you want to remove this signature from the list? Signed documents are not changed."), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
            {
                SignatureLibrary::remove(fileName);
                updateSignatures();
            }
        });
        rowLayout->addWidget(removeButton);
        m_signaturesLayout->addWidget(row);
    }

    QToolButton* addButton = new QToolButton(parent);
    addButton->setObjectName("simpleTile");
    addButton->setText(tr("+ Add signature"));
    addButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(addButton, &QToolButton::clicked, this, &SignaturePlugin::addSignature);
    m_signaturesLayout->addWidget(addButton);
}

void SignaturePlugin::addSignature()
{
    AddSignatureDialog* dialog = new AddSignatureDialog(m_dataExchangeInterface->getMainWindow());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog]()
    {
        const QByteArray content = dialog->getContent();
        if (!SignatureLibrary::add(content))
        {
            QMessageBox::critical(m_dataExchangeInterface->getMainWindow(), tr("Error"), tr("The signature cannot be stored."));
            return;
        }

        updateSignatures();
        placeSignature(content);
    });
    dialog->open();
}

void SignaturePlugin::placeSignature(const QByteArray& content)
{
    if (!m_scene.isActive())
    {
        return;
    }

    pdf::PDFCreatePCElementImageTool* tool = qobject_cast<pdf::PDFCreatePCElementImageTool*>(m_tools[StoredSignatureTool]);
    tool->setContent(content);
    tool->setClickPlacement(pdf::PDFCreatePCElementTool::ClickPlacement::Center, SignatureLibrary::getPageSize(content));
    m_widget->getToolManager()->setActiveTool(tool);
}

void SignaturePlugin::onSignDigitally()
{
    // Jakub Melka: do we have certificates? If not,
    // open certificate dialog, so the user can create
    // a new one. A document timestamp is signed by the timestamp authority
    // and not by the user, so we continue even when no certificate exists -
    // the dialog reports the missing certificate for the other signature types.
    if (pdf::PDFCertificateManager::getCertificates(pdf::PDFCertificateUsageFilter::DigitalSignature).empty())
    {
        onOpenCertificatesManager();
    }

    SignDialog dialog(m_dataExchangeInterface->getMainWindow(), m_scene.isEmpty());
    if (dialog.exec() == SignDialog::Accepted)
    {
        const SignDialog::SignatureType signatureType = dialog.getSignatureType();

        // A document timestamp only attests, that the document existed at the time
        // of the timestamp - it has no signer and no visible appearance.
        const bool isDocumentTimestamp = signatureType == SignDialog::TimestampOnly;

        bool visibleSignature = !isDocumentTimestamp && dialog.getSignMethod() == SignDialog::SignDigitally;
        const std::set<pdf::PDFInteger> pageIndices = m_scene.getPageIndices();
        if (visibleSignature && pageIndices.empty())
        {
            if (QMessageBox::warning(m_widget, tr("Confirm Signature"),
                                    tr("No signature graphics were created, the signature will have no visible appearance. Continue?"),
                                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            {
                return;
            }
            visibleSignature = false;
        }
        else if (visibleSignature && pageIndices.size() > 1)
        {
            if (QMessageBox::warning(m_widget, tr("Confirm Signature"),
                                    tr("Signature graphics span multiple pages. Only the first page containing graphics will be used. Continue?"),
                                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            {
                return;
            }
        }

        const pdf::PDFCatalog* catalog = m_document->getCatalog();
        if (catalog->getPageCount() == 0)
        {
            QMessageBox::critical(m_widget, tr("Error"), tr("The document has no page for a signature widget."));
            return;
        }

        const pdf::PDFCertificateEntry* certificate = dialog.getCertificate();
        Q_ASSERT(certificate || isDocumentTimestamp);

        const QString signatureNamePrefix = isDocumentTimestamp ? QString("pdf4qt_timestamp_") : QString("pdf4qt_signature_");
        const QString signatureName = signatureNamePrefix + QString::number(QDateTime::currentMSecsSinceEpoch());
        const QString reasonText = isDocumentTimestamp ? QString() : dialog.getReasonText();
        const QString contactInfoText = isDocumentTimestamp ? QString() : dialog.getContactInfoText();

        pdf::PDFDocumentSigner::Parameters parameters;
        parameters.document = m_document;
        parameters.progress = m_widget->getDrawWidgetProxy()->getProgress();

        if (isDocumentTimestamp)
        {
            parameters.subfilter = "ETSI.RFC3161";
            parameters.signatureDictionaryType = "DocTimeStamp";
        }

        // The signed document is written as an incremental update of the file
        // the document was loaded from, so the signatures already present in it
        // stay valid.
        QFile originalFile(m_dataExchangeInterface->getOriginalFileName());
        if (originalFile.open(QFile::ReadOnly))
        {
            parameters.originalDocumentData = originalFile.readAll();
            originalFile.close();
        }

        pdf::PDFSignatureFactory::TimestampSettings timestampSettings;
        timestampSettings.url = dialog.getTimestampUrl();

        // Jakub Melka: the failures of the timestamping are described in detail,
        // because most of them are caused by the timestamp authority and not by
        // the signing itself.
        QString timestampErrorMessage;

        switch (signatureType)
        {
            case SignDialog::SignatureOnly:
                parameters.signFunction = [certificate, &dialog](const QByteArray& dataToBeSigned, QByteArray& signature)
                {
                    return pdf::PDFSignatureFactory::sign(*certificate, dialog.getPassword(), dataToBeSigned, signature);
                };
                break;

            case SignDialog::SignatureWithTimestamp:
                parameters.signFunction = [certificate, &dialog, timestampSettings, &timestampErrorMessage](const QByteArray& dataToBeSigned, QByteArray& signature)
                {
                    return pdf::PDFSignatureFactory::signWithTimestamp(*certificate, dialog.getPassword(), dataToBeSigned, timestampSettings, signature, timestampErrorMessage);
                };
                break;

            case SignDialog::TimestampOnly:
                parameters.signFunction = [timestampSettings, &timestampErrorMessage](const QByteArray& dataToBeSigned, QByteArray& signature)
                {
                    return pdf::PDFSignatureFactory::createTimestampToken(dataToBeSigned, timestampSettings, signature, timestampErrorMessage);
                };
                break;

            default:
                Q_ASSERT(false);
                return;
        }

        // Jakub Melka: the signature field is created by the signer, because the
        // document must be built again, when the space reserved for the signature
        // turns out to be too small.
        parameters.createSignatureFieldFunction = [&](pdf::PDFDocumentBuilder& builder, pdf::PDFObjectReference signatureDictionary)
        {
            pdf::PDFObjectReference signatureField;

            if (!visibleSignature)
            {
                signatureField = builder.createSignatureField(signatureName, signatureDictionary, catalog->getPage(0)->getPageReference());
            }
            else
            {
                const pdf::PDFInteger pageIndex = *pageIndices.begin();
                const pdf::PDFPage* page = catalog->getPage(pageIndex);
                pdf::PDFColorConvertor convertor;

                pdf::PDFContentStreamBuilder contentBuilder(page->getMediaBox().size(), pdf::PDFContentStreamBuilder::CoordinateSystem::PDF);
                QPainter* painter = contentBuilder.begin();
                // Scene elements use unrotated PDF coordinates, including the MediaBox origin.
                // QPdfWriter's temporary page starts at zero; keep the Form BBox in that space.
                const QPointF mediaOrigin = page->getMediaBox().topLeft();
                painter->translate(-mediaOrigin);
                QList<pdf::PDFRenderError> errors;
                pdf::PDFTextLayoutGetter nullGetter(nullptr, pageIndex);
                m_scene.drawElements(painter, pageIndex, nullGetter, QTransform(), nullptr, convertor, errors);
                pdf::PDFContentStreamBuilder::ContentStream contentStream = contentBuilder.end(painter);

                QRectF boundingRect = m_scene.getBoundingBox(pageIndex, true);
                std::vector<pdf::PDFObject> copiedObjects = builder.copyFrom({ contentStream.resources, contentStream.contents }, contentStream.document.getStorage(), true);
                Q_ASSERT(copiedObjects.size() == 2);

                pdf::PDFObjectReference resourcesReference = copiedObjects[0].getReference();
                pdf::PDFObjectReference formReference = copiedObjects[1].getReference();

                // Create form object
                pdf::PDFObjectFactory formFactory;

                formFactory.beginDictionary();

                formFactory.beginDictionaryItem("Type");
                formFactory << pdf::WrapName("XObject");
                formFactory.endDictionaryItem();

                formFactory.beginDictionaryItem("Subtype");
                formFactory << pdf::WrapName("Form");
                formFactory.endDictionaryItem();

                formFactory.beginDictionaryItem("BBox");
                formFactory << boundingRect.translated(-mediaOrigin);
                formFactory.endDictionaryItem();

                formFactory.beginDictionaryItem("Resources");
                formFactory << resourcesReference;
                formFactory.endDictionaryItem();

                formFactory.endDictionary();

                builder.mergeTo(formReference, formFactory.takeObject());

                signatureField = builder.createSignatureField(signatureName, signatureDictionary, page->getPageReference(), formReference, boundingRect);
            }

            if (!reasonText.isEmpty())
            {
                builder.setSignatureReason(signatureDictionary, reasonText);
            }

            if (!contactInfoText.isEmpty())
            {
                builder.setSignatureContactInfo(signatureDictionary, contactInfoText);
            }

            return signatureField;
        };

        // Creating the timestamp needs the timestamp authority to be contacted over
        // the network, so the signing can take a while.
        QByteArray signedDocument;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const pdf::PDFDocumentSigner::Result signingResult = pdf::PDFDocumentSigner::sign(parameters, signedDocument);
        QApplication::restoreOverrideCursor();

        if (signingResult != pdf::PDFDocumentSigner::Result::OK)
        {
            const QString errorMessage = !timestampErrorMessage.isEmpty() ? timestampErrorMessage
                                                                         : pdf::PDFDocumentSigner::getResultMessage(signingResult);
            QMessageBox::critical(m_widget, tr("Error"), errorMessage);
            return;
        }

        QString fileName = QFileDialog::getSaveFileName(m_dataExchangeInterface->getMainWindow(), tr("Save Signed Document"), getSignedFileName(), tr("Portable Document (*.pdf);;All files (*.*)"));
        if (!fileName.isEmpty())
        {
            QFile signedFile(fileName);
            if (signedFile.open(QFile::WriteOnly | QFile::Truncate))
            {
                signedFile.write(signedDocument);
                signedFile.close();
            }
            else
            {
                QMessageBox::critical(m_widget, tr("Error"), tr("Failed to save the signed document."));
            }
        }
    }
}

QString SignaturePlugin::getSignedFileName() const
{
    QFileInfo fileInfo(m_dataExchangeInterface->getOriginalFileName());

    return fileInfo.path() + "/" + fileInfo.baseName() + "_SIGNED.pdf";
}

void SignaturePlugin::onOpenCertificatesManager()
{
    pdf::PDFCertificateManagerDialog dialog(m_dataExchangeInterface->getMainWindow());
    dialog.exec();
}

void SignaturePlugin::onSceneActivityChanged()
{
    updateActions();
}

void SignaturePlugin::onPenChanged(const QPen& pen)
{
    if (pdf::PDFCreatePCElementTool* activeTool = qobject_cast<pdf::PDFCreatePCElementTool*>(getActiveTool()))
    {
        activeTool->setPen(pen);
    }
}

void SignaturePlugin::onBrushChanged(const QBrush& brush)
{
    if (pdf::PDFCreatePCElementTool* activeTool = qobject_cast<pdf::PDFCreatePCElementTool*>(getActiveTool()))
    {
        activeTool->setBrush(brush);
    }
}

std::vector<pdf::PDFCreatePCElementTool*> SignaturePlugin::getMarkTools() const
{
    std::vector<pdf::PDFCreatePCElementTool*> markTools;
    for (pdf::PDFWidgetTool* tool : { m_tools[AcceptMarkTool], m_tools[RejectMarkTool] })
    {
        if (pdf::PDFCreatePCElementTool* markTool = qobject_cast<pdf::PDFCreatePCElementTool*>(tool))
        {
            markTools.push_back(markTool);
        }
    }
    return markTools;
}

void SignaturePlugin::onMarkSizeChanged(pdf::PDFReal size)
{
    m_markSize = size;
    pdf::PDFCreatePCElementTool::setMarkSize(&m_scene, getMarkTools(), m_markSize);
}

void SignaturePlugin::onFontChanged(const QFont& font)
{
    if (pdf::PDFCreatePCElementTool* activeTool = qobject_cast<pdf::PDFCreatePCElementTool*>(getActiveTool()))
    {
        activeTool->setFont(font);
    }
}

void SignaturePlugin::onAlignmentChanged(Qt::Alignment alignment)
{
    if (pdf::PDFCreatePCElementTool* activeTool = qobject_cast<pdf::PDFCreatePCElementTool*>(getActiveTool()))
    {
        activeTool->setAlignment(alignment);
    }
}

void SignaturePlugin::onTextAngleChanged(pdf::PDFReal angle)
{
    if (pdf::PDFCreatePCElementTool* activeTool = qobject_cast<pdf::PDFCreatePCElementTool*>(getActiveTool()))
    {
        activeTool->setTextAngle(angle);
    }
}

void SignaturePlugin::setActive(bool active)
{
    if (m_scene.isActive() != active)
    {
        // Abort active tool, if we are deactivating the plugin
        if (!active)
        {
            if (pdf::PDFWidgetTool* tool = m_widget->getToolManager()->getActiveTool())
            {
                auto it = std::find(m_tools.cbegin(), m_tools.cend(), tool);
                if (it != m_tools.cend())
                {
                    m_widget->getToolManager()->setActiveTool(nullptr);
                }
            }
        }

        m_scene.setActive(active);
        if (!active)
        {
            m_scene.clear();
        }
        else
        {
            updateDockWidget();
        }

        m_actions[Activate]->setChecked(active);
        updateActions();

        // If editor is not active, remove the widget
        if (m_editorWidget && !active)
        {
            delete m_editorWidget;
            m_editorWidget = nullptr;
            m_signaturesLayout = nullptr;
        }
    }
}

void SignaturePlugin::updateActions()
{
    m_actions[Activate]->setEnabled(m_document);

    if (!m_scene.isActive() || !m_document)
    {
        // Inactive scene - disable all except activate action and certificates
        for (QAction* action : m_actions)
        {
            if (action == m_actions[Activate])
            {
                action->setEnabled(m_widget && !m_widget->isAnySceneActive(&m_scene));
            }

            if (action == m_actions[Activate] ||
                action == m_actions[Certificates])
            {
                continue;
            }

            action->setEnabled(false);
        }

        m_actions[SignDigitally]->setEnabled(m_document && m_widget && !m_widget->isAnySceneActive(&m_scene));
        return;
    }

    const bool isSceneNonempty = !m_scene.isEmpty();

    // Tool actions
    for (auto actionId : { Text, FreehandCurve, AcceptMark, RejectMark,
                           Rectangle, RoundedRectangle, HorizontalLine,
                           VerticalLine, Line, Dot, SvgImage, Date })
    {
        m_actions[actionId]->setEnabled(true);
    }

    // Signature is placed by a click on its picture in the toolbox
    m_actions[StoredSignature]->setEnabled(m_tools[StoredSignatureTool]->isActive());

    // Clear action
    QAction* clearAction = m_actions[Clear];
    clearAction->setEnabled(isSceneNonempty);

    // Sign actions
    QAction* signElectronicallyAction = m_actions[SignElectronically];
    signElectronicallyAction->setEnabled(isSceneNonempty);
    QAction* signDigitallyAction = m_actions[SignDigitally];
    signDigitallyAction->setEnabled(m_document);
}

void SignaturePlugin::updateGraphics()
{
    if (m_widget)
    {
        m_widget->getDrawWidget()->getWidget()->update();
    }
}

void SignaturePlugin::updateDockWidget()
{
    if (m_editorWidget)
    {
        return;
    }

    m_editorWidget = new pdf::PDFPageContentEditorWidget(m_dataExchangeInterface->getMainWindow());
    m_editorWidget->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_dataExchangeInterface->getMainWindow()->addDockWidget(Qt::RightDockWidgetArea, m_editorWidget, Qt::Vertical);
    m_editorWidget->setFloating(false);
    m_editorWidget->setWindowTitle(tr("Signature Toolbox"));
    m_editorWidget->setScene(&m_scene);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::operationTriggered, &m_scene, &pdf::PDFPageContentScene::performOperation);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::itemSelectionChangedByUser, this, &SignaturePlugin::onWidgetSelectionChanged);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::editElementRequest, this, &SignaturePlugin::onSceneEditSingleElement);

    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignTop))->setIcon(QIcon(":/resources/pce-align-top.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignCenterVertically))->setIcon(QIcon(":/resources/pce-align-v-center.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignBottom))->setIcon(QIcon(":/resources/pce-align-bottom.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignLeft))->setIcon(QIcon(":/resources/pce-align-left.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignCenterHorizontally))->setIcon(QIcon(":/resources/pce-align-h-center.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::AlignRight))->setIcon(QIcon(":/resources/pce-align-right.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::SetSameHeight))->setIcon(QIcon(":/resources/pce-same-height.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::SetSameWidth))->setIcon(QIcon(":/resources/pce-same-width.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::SetSameSize))->setIcon(QIcon(":/resources/pce-same-size.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::CenterHorizontally))->setIcon(QIcon(":/resources/pce-center-h.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::CenterVertically))->setIcon(QIcon(":/resources/pce-center-v.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::CenterHorAndVert))->setIcon(QIcon(":/resources/pce-center-vh.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::LayoutVertically))->setIcon(QIcon(":/resources/pce-layout-v.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::LayoutHorizontally))->setIcon(QIcon(":/resources/pce-layout-h.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::LayoutForm))->setIcon(QIcon(":/resources/pce-layout-form.svg"));
    m_editorWidget->getToolButtonForOperation(static_cast<int>(pdf::PDFPageContentElementManipulator::Operation::LayoutGrid))->setIcon(QIcon(":/resources/pce-layout-grid.svg"));

    for (QAction* action : m_actions)
    {
        if (action != m_actions[StoredSignature])
        {
            m_editorWidget->addAction(action);
        }
    }

    // The most used tools for filling of forms are always at the top of the toolbox
    m_editorWidget->addQuickAction(m_actions[Text], tr("Text"), "text");
    m_editorWidget->addQuickAction(m_actions[AcceptMark], tr("Check"), "check");
    m_editorWidget->addQuickAction(m_actions[RejectMark], tr("X"), "x");
    m_editorWidget->addQuickAction(m_actions[Date], tr("Date"), "date");
    m_editorWidget->addQuickAction(m_actions[Line], tr("Line"), "line");
    m_editorWidget->addQuickAction(m_actions[SvgImage], tr("Image"), "image");
    m_editorWidget->setMarkSize(m_markSize);
    m_editorWidget->addQuickWidget(createSignaturesWidget());
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::markSizeChanged, this, &SignaturePlugin::onMarkSizeChanged);

    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::penChanged, this, &SignaturePlugin::onPenChanged);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::brushChanged, this, &SignaturePlugin::onBrushChanged);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::fontChanged, this, &SignaturePlugin::onFontChanged);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::alignmentChanged, this, &SignaturePlugin::onAlignmentChanged);
    connect(m_editorWidget, &pdf::PDFPageContentEditorWidget::textAngleChanged, this, &SignaturePlugin::onTextAngleChanged);
}

void SignaturePlugin::onSceneEditSingleElement(pdf::PDFInteger elementId)
{
    onSceneEditElement({ elementId });
}

}
