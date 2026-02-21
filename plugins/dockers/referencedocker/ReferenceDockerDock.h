#ifndef REFERENCEDOCKERDOCK_H
#define REFERENCEDOCKERDOCK_H

#include <QDockWidget>
#include <QPointer>
#include <ui_WdgReferenceDocker.h>

#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
#include <QEnterEvent>
#endif

#include "KisReferenceImagesLayer.h"
#include "kis_mainwindow_observer.h"

class ReferenceDockerDock : public QDockWidget, public KisMainwindowObserver
{
    Q_OBJECT
public:
    ReferenceDockerDock();
    QString observerName() override { return "ReferenceDockerDock"; }
    void setViewManager(KisViewManager *viewManager) override;
    void setCanvas(KoCanvasBase *canvas) override {}
    void unsetCanvas() override {}

    void toggleControl(bool show);

    void changeCurrentImage(int index);
public Q_SLOTS:
    void slotViewChanged(); // View here refer to Krita's View, not QGraphicsView like everywhere else
    void referenceImageChanged();

    void slotZoomSliderChanged(int value);
    void slotViewScaleChanged(qreal value);
    void slotColorSampled(const QColor &color);
private:
    QPointer<KisViewManager> m_vm;
    QPointer<KisDocument> m_document;
    QScopedPointer<Ui_WdgReferenceDocker> m_ui {nullptr};
    int m_index = -1;
};

#endif // REFERENCEDOCKERDOCK_H
