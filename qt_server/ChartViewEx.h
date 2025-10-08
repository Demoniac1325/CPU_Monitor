#pragma once
#include <QtCharts/QChartView>
QT_CHARTS_USE_NAMESPACE

class ChartViewEx : public QChartView {
    Q_OBJECT
public:
    explicit ChartViewEx(QChart *chart, QWidget *parent=nullptr);
    double zoomFactor = 1.15; // wheel step factor
signals:
    void wheelZoomed();
protected:
    void wheelEvent(QWheelEvent *event) override;
};
