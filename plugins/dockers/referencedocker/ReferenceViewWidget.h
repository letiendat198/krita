#ifndef REFERENCEVIEWWIDGET_H
#define REFERENCEVIEWWIDGET_H

#include <KisReferenceImage.h>
#include <QGestureEvent>
#include <QGraphicsView>

class ReferenceViewWidget : public QGraphicsView {
    Q_OBJECT
public:
    ReferenceViewWidget(QWidget *parent);

    void setReferenceImage(KisReferenceImage *image);

    qreal getScale() const;
    qreal getAngle() const;

    void resetView();
    void clearView();

    void setScale(qreal value);
    void setAngle(qreal angle);
    void setColorSampleMode(bool value);
    void flipHorizontal();

    void mouseReleaseEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    bool event(QEvent *event) override;
    void gestureEvent(QGestureEvent *event);

    const qreal MAX_SCALE = 5;
    const qreal MIN_SCALE = 0.01;
Q_SIGNALS:
    void scaleChanged(qreal value);
    void angleChanged(qreal angle);
    void colorSampled(const QColor &color);

private:
    QScopedPointer<QGraphicsScene> m_scene {nullptr};

    QGraphicsItem *m_item = nullptr;
    QGraphicsRectItem *m_rectItem = nullptr;

    bool m_sampleMode = false;
    KisReferenceImage *m_image = nullptr;

    // Store current angle because it's hard to calculate from QTransform matrix
    qreal m_currentAngle = 0;

    const QSizeF SAMPLER_PREVIEW_SIZE = QSizeF(50,50);
};

#endif // REFERENCEVIEWWIDGET_H
