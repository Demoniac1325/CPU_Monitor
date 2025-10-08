#include "ChartViewEx.h"
#include <QWheelEvent>

ChartViewEx::ChartViewEx(QChart *chart, QWidget *parent)
    : QChartView(chart, parent)
{
    setRubberBand(QChartView::RectangleRubberBand);
    setMouseTracking(true);
}

void ChartViewEx::wheelEvent(QWheelEvent *event) {
    if (event->angleDelta().y() > 0) chart()->zoom(zoomFactor);
    else chart()->zoom(1.0/zoomFactor);
    emit wheelZoomed();
    event->accept();
}
