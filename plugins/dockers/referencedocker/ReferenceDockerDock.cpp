#include "ReferenceDockerDock.h"
#include "KisDocument.h"
#include "KisViewManager.h"
#include "KoIcon.h"
#include "kis_action.h"
#include "kis_action_manager.h"
#include "kis_canvas_resource_provider.h"
#include <KisAngleSelector.h>
#include <kis_canvas2.h>
#include <qgraphicsitem.h>

// TODO: Give a way to rotate reference image via mouse only
// TODO: Implement pinning the docker
// TODO: Allow flipping reference image
ReferenceDockerDock::ReferenceDockerDock()
    : QDockWidget(i18n("Reference Docker"))
    , m_ui(new Ui_WdgReferenceDocker())
{
    QWidget *mainWidget = new QWidget(this);
    m_ui->setupUi(mainWidget);

    mainWidget->setContentsMargins(0,10,0,10);

    m_ui->btnNext->setIcon(koIcon("arrow-right"));
    m_ui->btnNext->setToolTip(i18nc("Show next reference image", "Next reference image"));
    connect(m_ui->btnNext, &QToolButton::clicked, this, [this](){ changeCurrentImage(m_index+1); });

    m_ui->btnPrev->setIcon(koIcon("arrow-left"));
    m_ui->btnPrev->setToolTip(i18nc("Show previous reference image", "Previous reference image"));
    connect(m_ui->btnPrev, &QToolButton::clicked, this, [this](){ changeCurrentImage(m_index-1); });

    m_ui->btnReset->setIcon(koIcon("zoom-fit"));
    m_ui->btnReset->setToolTip(i18nc("Reset zoom and rotation of this reference image view", "Reset view"));
    connect(m_ui->btnReset, &QToolButton::clicked, m_ui->referenceView, &ReferenceViewWidget::resetView);

    m_ui->btnSample->setIcon(koIcon("krita_tool_color_sampler"));
    m_ui->btnSample->setToolTip(i18nc("Toggle color sampling from reference image", "Toggle color sampling"));
    m_ui->btnSample->setCheckable(true);
    connect(m_ui->btnSample, &QToolButton::toggled, m_ui->referenceView, &ReferenceViewWidget::setColorSampleMode);

    m_ui->btnHide->setIcon(KisIconUtils::loadIcon("visible"));
    m_ui->btnHide->setToolTip(i18nc("Toggle zoom and rotation controls", "Toggle controls"));
    m_ui->btnHide->setCheckable(true);
    connect(m_ui->btnHide, &QToolButton::toggled, this, &ReferenceDockerDock::toggleControl);

    m_ui->btnFlipHorizontal->setIcon(KisIconUtils::loadIcon("mirror-view"));
    m_ui->btnFlipHorizontal->setToolTip(i18nc("Flip reference view horizontally", "Mirror view"));
    connect(m_ui->btnFlipHorizontal, &QToolButton::clicked, m_ui->referenceView, &ReferenceViewWidget::flipHorizontal);

    m_ui->sliderZoom->setMinimum(m_ui->referenceView->MIN_SCALE * 100);
    m_ui->sliderZoom->setMaximum(m_ui->referenceView->MAX_SCALE * 100);
    m_ui->sliderZoom->setSingleStep(20);
    connect(m_ui->sliderZoom, &QSlider::valueChanged, this, &ReferenceDockerDock::slotZoomSliderChanged);

    connect(m_ui->referenceView, &ReferenceViewWidget::scaleChanged, this, &ReferenceDockerDock::slotViewScaleChanged);
    connect(m_ui->referenceView, &ReferenceViewWidget::colorSampled, this, &ReferenceDockerDock::slotColorSampled);

    KisAngleSelector *angleSelector = new KisAngleSelector(this);
    angleSelector->setFlipOptionsMode(KisAngleSelector::FlipOptionsMode_NoFlipOptions);
    m_ui->zoomContainerLayout->insertWidget(0, angleSelector);
    connect(angleSelector, &KisAngleSelector::angleChanged, m_ui->referenceView, &ReferenceViewWidget::setAngle);
    connect(m_ui->referenceView, &ReferenceViewWidget::angleChanged, angleSelector, &KisAngleSelector::setAngle);

    setWidget(mainWidget);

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

void ReferenceDockerDock::setViewManager(KisViewManager* vm) {
    if (!vm) return;

    m_vm = vm;

    KisAction *toggleAction = m_vm->actionManager()->createAction("reference_docker_toggle");

    connect(toggleAction, &QAction::toggled, this, &ReferenceDockerDock::setVisible);
    // Use isVisible to avoid toggling when dock is tabbed away
    connect(this, &ReferenceDockerDock::visibilityChanged, toggleAction, [this, toggleAction](){
        const QSignalBlocker blocker(toggleAction);
        toggleAction->setChecked(this->isVisible());
    });

    connect(vm, &KisViewManager::viewChanged, this, &ReferenceDockerDock::slotViewChanged);
}

void ReferenceDockerDock::slotViewChanged() {
    if (!m_vm) return;

    KisDocument *document = m_vm->document();

    if (document && document != m_document) {
        if (m_document) m_document->disconnect(this);
        m_document = document;

        // We only keep one index so should reset it when view change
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

void ReferenceDockerDock::toggleControl(bool hide) {
    if (hide) {
        m_ui->btnHide->setIcon(KisIconUtils::loadIcon("novisible"));
        m_ui->zoomContainer->hide();
    }
    else {
        m_ui->btnHide->setIcon(KisIconUtils::loadIcon("visible"));
        m_ui->zoomContainer->show();
    }
}
