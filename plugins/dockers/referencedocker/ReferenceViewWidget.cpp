#include "ReferenceViewWidget.h"

#include <QGraphicsItem>
#include <qevent.h>

#include <libs/widgetutils/kis_cursor.h>

ReferenceViewWidget::ReferenceViewWidget(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene())
{
    this->setScene(m_scene.data());
    this->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    this->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    this->setRenderHint(QPainter::RenderHint::SmoothPixmapTransform, true);

    grabGesture(Qt::GestureType::PinchGesture);
}

void ReferenceViewWidget::setReferenceImage(KisReferenceImage *image) {
    if (!image) return;

    m_image = image;
    m_scene->clear();

    QPixmap pixmap = QPixmap::fromImage(image->getImage());
    m_item = m_scene->addPixmap(pixmap);
    m_item->setFlag(QGraphicsItem::ItemIsMovable, true);
    m_item->setCursor(KisCursor::openHandCursor());

    resetView();
}

void ReferenceViewWidget::resetView() {
    if (m_item) {
        m_item->setPos(0, 0);
        setAngle(0);

        this->fitInView(m_item, Qt::KeepAspectRatio);

        this->centerOn(m_item);

        Q_EMIT scaleChanged(getScale());
    }
}

void ReferenceViewWidget::clearView() {
    m_scene->clear();
    m_item = nullptr;
    m_image = nullptr;
}

qreal ReferenceViewWidget::getScale() const {
    return this->transform().m11();
}

qreal ReferenceViewWidget::getAngle() const {
    return m_currentAngle;
}

void ReferenceViewWidget::setScale(qreal value) {
    if (value < MIN_SCALE || value > MAX_SCALE) return;

    qreal delta = value / getScale();

    this->scale(delta, delta);

    Q_EMIT scaleChanged(value);
}

void ReferenceViewWidget::setAngle(qreal angle) {
    qreal delta = angle - m_currentAngle;

    this->rotate(delta);

    m_currentAngle = angle;
    Q_EMIT angleChanged(angle);
}

void ReferenceViewWidget::setColorSampleMode(bool value) {
    m_sampleMode = value;
    if (!m_item) return;

    if (value) m_item->setCursor(KisCursor::samplerCursor());
    else m_item->setCursor(KisCursor::openHandCursor());
}

bool ReferenceViewWidget::event(QEvent *event) {
    if (event->type() == QEvent::Gesture) {
        gestureEvent(static_cast<QGestureEvent*>(event));
        return true;
    }
    else return QGraphicsView::event(event);
}

void ReferenceViewWidget::gestureEvent(QGestureEvent *event) {
    if (QGesture *pinch = event->gesture(Qt::GestureType::PinchGesture)) {
        QPinchGesture *pinchGesture = static_cast<QPinchGesture*>(pinch);

        QPinchGesture::ChangeFlags flags = pinchGesture->changeFlags();

        qreal scaleDiscountFactor = 0.5; // Discount Qt's scale factor to avoid sudden change
        if (flags & QPinchGesture::RotationAngleChanged) {
            qreal angleDelta = pinchGesture->rotationAngle() - pinchGesture->lastRotationAngle();
            dbgUI << "Rotation angle: " << angleDelta;
            if (abs(pinchGesture->rotationAngle()) >= 1)
                setAngle(angleDelta + m_currentAngle);
        }
        if (flags & QPinchGesture::ScaleFactorChanged) {
            qreal scaleFactor = pinchGesture->scaleFactor();
            dbgUI << "Scale factor: " << scaleFactor;
            qreal totalScaleFactor = pinchGesture->totalScaleFactor();
            dbgUI << "Total scale factor since gesture start: " << totalScaleFactor;

            if (getScale() < 1 && scaleFactor < 1) scaleDiscountFactor /= 10;

            if (abs(totalScaleFactor) >= 0.05) // Dampening
                setScale((scaleFactor - 1) * scaleDiscountFactor + getScale());
        }
    }
}

// TODO: Currently ignore wheel resolution, each scroll add/minus 0.1x to scale
void ReferenceViewWidget::wheelEvent(QWheelEvent *event) {
    int direction = event->delta() / (abs(event->delta()));
    qreal targetScale = getScale() + 0.1 * direction;

    setScale(targetScale);

    event->accept();
}

// TODO: Fix color sampling off by some pixels!!!
void ReferenceViewWidget::mousePressEvent(QMouseEvent *event) {
    if (!m_sampleMode || !m_item || !m_image) {
        QGraphicsView::mousePressEvent(event);
        if (m_item) m_item->setCursor(KisCursor::closedHandCursor());
        return;
    }

    QPointF scenePos = this->mapToScene(event->pos());
    QPointF itemPos = m_item->mapFromScene(scenePos);
    QColor color = m_image->getImage().pixel(itemPos.toPoint());

    QSizeF scaledSize = SAMPLER_PREVIEW_SIZE / getScale();

    m_rectItem = m_scene->addRect(QRectF(QPointF(0,0), scaledSize), QPen(Qt::NoPen), QBrush(color));
    m_rectItem->setPos(scenePos - QPointF(m_rectItem->rect().width(), m_rectItem->rect().height()));
}

// Because of setCursor, mouseMoveEvent will fire even when not pressed
// Hence the check for m_rectItem
void ReferenceViewWidget::mouseMoveEvent(QMouseEvent *event) {
    if (!m_sampleMode || !m_item || !m_image || !m_rectItem) {
        QGraphicsView::mouseMoveEvent(event);
        return;
    }

    QPointF scenePos = this->mapToScene(event->pos());
    QPointF itemPos = m_item->mapFromScene(scenePos);
    QColor color = m_image->getImage().pixel(itemPos.toPoint());

    m_rectItem->setPos(scenePos - QPointF(m_rectItem->rect().width(), m_rectItem->rect().height()));
    m_rectItem->setBrush(QBrush(color));
    m_rectItem->update();
}

void ReferenceViewWidget::mouseReleaseEvent(QMouseEvent *event) {
    if (!m_sampleMode || !m_item || !m_image) {
        QGraphicsView::mouseReleaseEvent(event);
        if (m_item) m_item->setCursor(KisCursor::openHandCursor());
        return;
    }

    QPointF scenePos = this->mapToScene(event->pos());
    QPointF itemPos = m_item->mapFromScene(scenePos);
    QColor color = m_image->getImage().pixel(itemPos.toPoint());

    m_scene->removeItem(m_rectItem);
    delete m_rectItem;
    m_rectItem = nullptr;

    Q_EMIT colorSampled(color);
}
