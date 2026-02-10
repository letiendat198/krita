#include "ReferenceDockerDock.h"
#include "KisDocument.h"
#include "KisViewManager.h"
#include "KoIcon.h"
#include "kis_canvas_resource_provider.h"
#include <KisAngleSelector.h>
#include <kis_canvas2.h>
#include <qgraphicsitem.h>

ReferenceDockerDock::ReferenceDockerDock()
    : QDockWidget(i18n("Reference Docker"))
    , m_ui(new Ui_WdgReferenceDocker())
{
    QWidget *mainWidget = new QWidget(this);
    m_ui->setupUi(mainWidget);

    mainWidget->setContentsMargins(0,10,0,10);

    // Check QtDoc for better syntax
    m_ui->btnNext->setIcon(koIcon("arrow-right"));
    connect(m_ui->btnNext, &QToolButton::clicked, this, [this]() {
        this->changeCurrentImage(m_index+1);
    });

    m_ui->btnPrev->setIcon(koIcon("arrow-left"));
    connect(m_ui->btnPrev, &QToolButton::clicked, this, [this]() {
        this->changeCurrentImage(m_index-1);
    });

    m_ui->btnReset->setIcon(koIcon("zoom-fit"));
    connect(m_ui->btnReset, &QToolButton::clicked, m_ui->referenceView, &ReferenceViewWidget::resetView);

    m_ui->btnSample->setIcon(koIcon("krita_tool_color_sampler"));
    m_ui->btnSample->setCheckable(true);
    connect(m_ui->btnSample, &QToolButton::toggled, m_ui->referenceView, &ReferenceViewWidget::setColorSampleMode);

    // TODO: Consider changing min/max scale based on item size
    m_ui->sliderZoom->setMinimum(m_ui->referenceView->MIN_SCALE * 100);
    m_ui->sliderZoom->setMaximum(m_ui->referenceView->MAX_SCALE * 100);
    m_ui->sliderZoom->setSingleStep(10);
    connect(m_ui->sliderZoom, &QSlider::valueChanged, this, &ReferenceDockerDock::slotZoomSliderChanged);

    connect(m_ui->referenceView, &ReferenceViewWidget::scaleChanged, this, &ReferenceDockerDock::slotViewScaleChanged);
    connect(m_ui->referenceView, &ReferenceViewWidget::colorSampled, this, &ReferenceDockerDock::slotColorSampled);

    KisAngleSelector *angleSelector = new KisAngleSelector(this);
    // angleSelector->setFlipOptionsMode(KisAngleSelector::FlipOptionsMode_NoFlipOptions);
    m_ui->rotateContainerLayout->addWidget(angleSelector, 1);
    connect(angleSelector, &KisAngleSelector::angleChanged, m_ui->referenceView, &ReferenceViewWidget::setAngle);

    setWidget(mainWidget);

    hideControll();
    setEnabled(true);
}

void ReferenceDockerDock::slotZoomSliderChanged(int value) {
    m_ui->lblZoomPercent->setText(QString::number(value) + "%");

    qreal factor = (qreal)value / (qreal)100;
    const QSignalBlocker blocker(m_ui->referenceView);
    m_ui->referenceView->setScale(factor);
}

void ReferenceDockerDock::slotViewScaleChanged(qreal factor) {
    int value = factor * 100;
    m_ui->lblZoomPercent->setText(QString::number(value) + "%");
    m_ui->sliderZoom->setValue(value);
}

void ReferenceDockerDock::slotColorSampled(const QColor &color) {
    if (!m_vm) return;
    KoColor koColor = KoColor();
    koColor.fromQColor(color);
    m_vm->canvasResourceProvider()->setFGColor(koColor);

    // m_ui->btnSample->setChecked(false);
}

void ReferenceDockerDock::referenceImageChanged() {
    if (!m_document) return;
    // dbgUI<<"Reference image changed";
    KisReferenceImagesLayerSP layer = m_document->referenceImagesLayer();

    // Clear if no ref image or ref layer removed
    if (!layer || layer->referenceImages().size() == 0) {
        m_ui->referenceView->clearView();
        m_index = 0;
        return;
    }

    changeCurrentImage(m_index);
}

void ReferenceDockerDock::changeCurrentImage(int index) {
    if (!m_document) return;

    KisReferenceImagesLayerSP layer = m_document->referenceImagesLayer();
    if (layer) {
        int count = layer->referenceImages().size();
        // Should be redundant because ReferenceImageChanged() should be called when count drop to 0
        if (!count) {
            m_ui->referenceView->clearView();
            return;
        }
        // From here, there's at least 1 ref image
        // If index out of bound, clamp to the nearest valid index
        if (index >= count) index = count - 1;
        if (index < 0) index = 0;

        m_ui->referenceView->setReferenceImage(layer->referenceImages().at(index));

        m_index = index;
    }
}

void ReferenceDockerDock::setViewManager(KisViewManager* vm) {
    if (!vm) return;

    if (vm != m_vm) {
        m_vm = vm;
        connect(vm, &KisViewManager::viewChanged, this, &ReferenceDockerDock::slotViewChanged);
    }
}

void ReferenceDockerDock::slotViewChanged() {
    if (!m_vm) return;

    KisDocument *document = m_vm->document();

    if (document && document != m_document) {
        if (m_document) m_document->disconnect(this);
        m_document = document;

        // We only keep one index so should reset it when view change. Stack?
        m_index = 0;

        // Handle adding the first reference or removing the last reference
        // Anything in between don't really matter

        // This signal will fire when add/delete/move ref image
        // But when removing, this signal always fire before ref image list count changed???
        connect(document, &KisDocument::sigReferenceImagesChanged, this, &ReferenceDockerDock::referenceImageChanged);

        // This signal will fire when ref layer get deleted (when ref image is 0)
        // But oddly won't fire when a ref layer is created
        // So I did both
        connect(document, &KisDocument::sigReferenceImagesLayerChanged, this, &ReferenceDockerDock::referenceImageChanged);

        // Force load when view change
        referenceImageChanged();
    }
}

void ReferenceDockerDock::hideControll() {
    m_ui->controlContainer->hide();
    m_ui->zoomContainer->hide();
    m_ui->rotateContainer->hide();
}

void ReferenceDockerDock::showControll() {
    m_ui->controlContainer->show();
    m_ui->zoomContainer->show();
    m_ui->rotateContainer->show();
}

#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
void ReferenceDockerDock::enterEvent(QEnterEvent *event) {
#else
void ReferenceDockerDock::enterEvent(QEvent *event) {
#endif
    showControll();
}

void ReferenceDockerDock::leaveEvent(QEvent *event) {
    hideControll();
}

// TODO: Won't show opacity/saturation change from reference tool option
void ReferenceDockerDock::setCanvas(KoCanvasBase *canvas) {}
