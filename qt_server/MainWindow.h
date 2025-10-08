#pragma once
#include <QMainWindow>
#include <QUdpSocket>
#include <QTimer>
#include <QtCharts/QChartView>
#include "ChartViewEx.h"
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QToolBar>
#include <QAction>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QListWidget>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QShortcut>
#include <QLineEdit>
#include <QPalette>


QT_CHARTS_USE_NAMESPACE

struct Sample {
    qint64 ts; // epoch seconds
    double total;
    QVector<double> perCore;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(quint16 port, int windowSeconds, bool totalOnly, QWidget *parent = nullptr);
    QChart* chartPtr() const { return chart; }
    QLineSeries* totalSeriesPtr() const { return totalSeries; }
    const QVector<QLineSeries*>& coreSeriesList() const { return coreSeries; }
    QValueAxis* axisXPtr() const { return axisX; }
    QValueAxis* axisYPtr() const { return axisY; }
    QToolBar* toolbar() const { return tb; }
    QAction* actDarkPtr() const { return actDark; }
    QAction* actResetZoomPtr() const { return actResetZoom; }
    QSpinBox* spWindowPtr() const { return spWindow; }
    QSpinBox* spAlertPctPtr() const { return spAlertPct; }
    QSpinBox* spAlertSecsPtr() const { return spAlertSecs; }
    QCheckBox* chkTotalPtr() const { return chkTotal; }
    QListWidget* coreListPtr() const { return coreList; }
    QComboBox* cbSmoothingPtr() const { return cbSmoothing; }
    ChartViewEx* chartViewPtr() const { return chartView; }
private slots:
    void onReadyRead();
    void onTogglePause();
    void onExportPng();
    void onExportCsv();
    void onWindowChanged(int secs);
    void onSmoothingChanged(int idx);
    void onTotalVisibilityChanged(int state);
    void onCoreCheckChanged(QListWidgetItem* item);

private:
    // IO
    QUdpSocket *sock;
    quint16 port;

    // Chart
    QChart *chart;
    ChartViewEx *chartView;
    QValueAxis *axisX;
    QValueAxis *axisY;
    QLineSeries *totalSeries;
    QVector<QLineSeries*> coreSeries;
    int tick = 0;
    int maxPoints;
    bool paused = false;

    // Toolbar / controls
    QToolBar *tb;
    QAction *actPause;
    QAction *actClear;
    QAction *actExportPng;
    QAction *actExportCsv;
    QSpinBox *spWindow;
    QComboBox *cbSmoothing;
    QCheckBox *chkTotal;
    QListWidget *coreList;

    // Data store for CSV
    QVector<Sample> history;
    int historyLimit;

    // Helpers
    void ensureCoreSeriesCount(int n);
    void appendPoint(QLineSeries *series, double y);
    void updateAxes();
    double applySmoothing(int seriesIdx, double value);
    void setCoreListCount(int n);
    double ema(double prev, double cur, double alpha);

    // smoothing state
    double alpha = 0.0; // 0 = off
    QVector<double> emaStateTotal;
    QVector<double> emaStateCores;

    // Dark mode state
    bool darkMode = false;
    QAction *actDark;
    QAction *actResetZoom;
    QLineEdit *edZoom;     // zoom factor display/edit
    QSpinBox *spYMax;      // manual Y max
    QCheckBox *chkAutoY;   // auto-scale Y
    // Alerts
    QSpinBox *spAlertPct;
    QSpinBox *spAlertSecs;
    int overCounter = 0;
    void applyTheme(bool dark);
    void updateYScale(double newPoint);

};
