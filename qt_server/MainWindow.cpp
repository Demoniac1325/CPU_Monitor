#include "MainWindow.h"
#include <QHBoxLayout>
#include "ChartViewEx.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileDialog>
#include <QScreen>
#include <QLabel>
#include <QApplication>

MainWindow::MainWindow(quint16 port_, int windowSeconds, bool totalOnly, QWidget *parent)
    : QMainWindow(parent),
      sock(new QUdpSocket(this)),
      port(port_),
      chart(new QChart()),
      chartView(new ChartViewEx(chart)),
      axisX(new QValueAxis()),
      axisY(new QValueAxis()),
      totalSeries(new QLineSeries()),
      maxPoints(windowSeconds),
      historyLimit(3600) // keep 1 hour for CSV
{
    setWindowTitle(QString("CPU Usage UDP Monitor PRO (port %1)").arg(port));
    resize(1100, 600);

    QWidget *c = new QWidget(this);
    setCentralWidget(c);
    auto *lay = new QHBoxLayout(c);
    lay->setContentsMargins(8,8,8,8);
    lay->addWidget(chartView, /*stretch*/ 1);

    // Chart
    chart->legend()->setVisible(true);
    totalSeries->setName("Total");
    chart->addSeries(totalSeries);

    axisX->setTitleText("Samples (1 Hz)");
    axisY->setTitleText("CPU, %");
    axisY->setRange(0, 100);
    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);
    totalSeries->attachAxis(axisX);
    totalSeries->attachAxis(axisY);

    // Toolbar
    tb = addToolBar("Controls");
    actPause = tb->addAction("Pause", this, &MainWindow::onTogglePause);
    actClear = tb->addAction("Clear", [this](){
        tick = 0;
        totalSeries->clear();
        for (auto *s: coreSeries) s->clear();
        history.clear();
        emaStateCores.fill(0.0);
        emaStateTotal.clear();
    });
    actExportPng = tb->addAction("Export PNG", this, &MainWindow::onExportPng);
    actExportCsv = tb->addAction("Export CSV", this, &MainWindow::onExportCsv);

    tb->addSeparator();
    tb->addWidget(new QLabel("Window (s): "));
    spWindow = new QSpinBox();
    spWindow->setRange(10, 3600);
    spWindow->setValue(windowSeconds);
    tb->addWidget(spWindow);
    connect(spWindow, qOverload<int>(&QSpinBox::valueChanged), this, &MainWindow::onWindowChanged);

    tb->addSeparator();
    tb->addWidget(new QLabel("Smoothing: "));
    cbSmoothing = new QComboBox();
    cbSmoothing->addItems({"Off", "EMA(α=0.2)", "EMA(α=0.5)"});
    tb->addWidget(cbSmoothing);
    connect(cbSmoothing, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::onSmoothingChanged);

    tb->addSeparator();
    chkTotal = new QCheckBox("Show Total");
    chkTotal->setChecked(!totalOnly);
    connect(chkTotal, &QCheckBox::stateChanged, this, &MainWindow::onTotalVisibilityChanged);
    tb->addWidget(chkTotal);

    tb->addSeparator();
    tb->addWidget(new QLabel("Cores:"));
    coreList = new QListWidget();
    coreList->setMaximumWidth(200);
    coreList->setSelectionMode(QAbstractItemView::NoSelection);
    lay->addWidget(coreList);
    connect(coreList, &QListWidget::itemChanged, this, &MainWindow::onCoreCheckChanged);
    // Zoom factor edit
    tb->addSeparator();
    tb->addWidget(new QLabel("Zoom:"));
    edZoom = new QLineEdit("1.15");
    edZoom->setFixedWidth(60);
    tb->addWidget(edZoom);
    connect(edZoom, &QLineEdit::editingFinished, [this](){
        bool ok=false; double v = edZoom->text().toDouble(&ok);
        if (ok && v>1.01 && v<10.0) chartView->zoomFactor = v;
    });

    // Y scale
    tb->addSeparator();
    chkAutoY = new QCheckBox("Auto Y");
    chkAutoY->setChecked(true);
    tb->addWidget(chkAutoY);
    tb->addWidget(new QLabel("Y max:"));
    spYMax = new QSpinBox();
    spYMax->setRange(10, 400);
    spYMax->setValue(100);
    spYMax->setEnabled(false);
    tb->addWidget(spYMax);
    connect(chkAutoY, &QCheckBox::stateChanged, [this](int st){
        spYMax->setEnabled(st != Qt::Checked);
        if (st==Qt::Checked) axisY->setRange(0,100);
        updateAxes();
    });
    connect(spYMax, qOverload<int>(&QSpinBox::valueChanged), [this](int v){
        axisY->setRange(0, v);
    });

    // Alerts
    tb->addSeparator();
    tb->addWidget(new QLabel("Alert >"));
    spAlertPct = new QSpinBox();
    spAlertPct->setRange(1, 100);
    spAlertPct->setValue(80);
    tb->addWidget(spAlertPct);
    tb->addWidget(new QLabel("% for"));
    spAlertSecs = new QSpinBox();
    spAlertSecs->setRange(1, 600);
    spAlertSecs->setValue(5);
    tb->addWidget(spAlertSecs);
    tb->addWidget(new QLabel("s"));

    // Dark mode toggle
    actDark = tb->addAction("Dark", [this](){
        darkMode = !darkMode;
        applyTheme(darkMode);
        actDark->setText(darkMode ? "Light" : "Dark");
    });

    // Reset zoom
    actResetZoom = tb->addAction("Reset Zoom", [this](){
        chart->zoomReset();
        updateAxes();
    });

    // HOTKEYS
    // HOTKEYS (Qt5-friendly)
{
    auto s = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(s, &QShortcut::activated, this, &MainWindow::onTogglePause);
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_E), this);
    connect(s, &QShortcut::activated, this, &MainWindow::onExportPng);
}
{
    auto s = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_S), this);
    connect(s, &QShortcut::activated, this, &MainWindow::onExportCsv);
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_C), this);
    connect(s, &QShortcut::activated, this, [this](){ actClear->trigger(); });
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_T), this);
    connect(s, &QShortcut::activated, this, [this](){
        chkTotal->setChecked(!chkTotal->isChecked());
    });
}
{
    auto s = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_D), this);
    connect(s, &QShortcut::activated, this, [this](){ actDark->trigger(); });
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_Plus), this);
    connect(s, &QShortcut::activated, this, [this](){
        spWindow->setValue(spWindow->value()+10);
    });
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_Minus), this);
    connect(s, &QShortcut::activated, this, [this](){
        spWindow->setValue(qMax(spWindow->minimum(), spWindow->value()-10));
    });
}
{
    auto s = new QShortcut(QKeySequence(Qt::Key_R), this);
    connect(s, &QShortcut::activated, this, [this](){ actResetZoom->trigger(); });
}


    // Update axes when wheel zoomed
    connect(chartView, &ChartViewEx::wheelZoomed, this, &MainWindow::updateAxes);


    // UDP
    sock->bind(QHostAddress::LocalHost, port, QUdpSocket::ShareAddress);
    connect(sock, &QUdpSocket::readyRead, this, &MainWindow::onReadyRead);

    // Initial UI
    onSmoothingChanged(0);
    if (totalOnly) totalSeries->setVisible(false);
}

void MainWindow::ensureCoreSeriesCount(int n) {
    while (coreSeries.size() < n) {
        auto *s = new QLineSeries();
        s->setName(QString("cpu%1").arg(coreSeries.size()));
        chart->addSeries(s);
        s->attachAxis(axisX);
        s->attachAxis(axisY);
        coreSeries.push_back(s);

        // add checkbox item
        auto *item = new QListWidgetItem(QString("cpu%1").arg(coreSeries.size()-1));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        coreList->addItem(item);
    }
    while (coreSeries.size() > n) {
        auto *s = coreSeries.takeLast();
        chart->removeSeries(s);
        delete s;
        delete coreList->takeItem(coreList->count()-1);
    }
    emaStateCores.resize(coreSeries.size());
}

void MainWindow::appendPoint(QLineSeries *series, double y) {
    series->append(tick, y);
    while (series->count() > maxPoints) {
        series->removePoints(0, series->count() - maxPoints);
    }
}

void MainWindow::updateAxes() {
    axisX->setRange(qMax(0, tick - maxPoints), tick);
}

double MainWindow::ema(double prev, double cur, double a) {
    return a * cur + (1.0 - a) * prev;
}

double MainWindow::applySmoothing(int seriesIdx, double value) {
    if (alpha <= 0.0) return value;
    if (seriesIdx == -1) {
        if (emaStateTotal.isEmpty()) emaStateTotal = {value};
        else emaStateTotal[0] = ema(emaStateTotal[0], value, alpha);
        return emaStateTotal[0];
    } else {
        if (seriesIdx >= emaStateCores.size()) emaStateCores.resize(seriesIdx+1);
        emaStateCores[seriesIdx] = ema(emaStateCores[seriesIdx], value, alpha);
        return emaStateCores[seriesIdx];
    }
}

void MainWindow::onReadyRead() {
    while (sock->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(int(sock->pendingDatagramSize()));
        sock->readDatagram(datagram.data(), datagram.size());
        for (const QByteArray &line : datagram.split('\n')) {
            if (line.trimmed().isEmpty()) continue;
            QJsonParseError err{};
            QJsonDocument doc = QJsonDocument::fromJson(line, &err);
            if (err.error != QJsonParseError::NoError || !doc.isObject()) continue;
            if (paused) continue;
            QJsonObject o = doc.object();
            qint64 ts = qRound64(o.value("ts").toDouble());
            double total = o.value("total").toDouble();

            Sample s;
            s.ts = ts;
            s.total = total;

            if (o.contains("per_core") && o.value("per_core").isArray()) {
                QJsonArray arr = o.value("per_core").toArray();
                ensureCoreSeriesCount(arr.size());
                s.perCore.resize(arr.size());
                for (int i=0; i<arr.size(); ++i) s.perCore[i] = arr[i].toDouble();
            }

            // Append points (with smoothing)
            double totalY = applySmoothing(-1, s.total);
            if (chkTotal->isChecked()) appendPoint(totalSeries, totalY);
            updateYScale(totalY);
            if (totalY > spAlertPct->value()) { overCounter++; } else { overCounter = 0; }
            if (overCounter >= spAlertSecs->value()) { chart->setPlotAreaBackgroundVisible(true); chart->setPlotAreaBackgroundBrush(QBrush(QColor(255,80,80,40))); } else { chart->setPlotAreaBackgroundVisible(false); }
            for (int i=0; i<s.perCore.size(); ++i) {
                if (i < coreSeries.size() && coreSeries[i]->isVisible()) {
                    double y = applySmoothing(i, s.perCore[i]);
                    appendPoint(coreSeries[i], y);
                }
            }
            ++tick;
            updateAxes();

            // Store for CSV
            history.push_back(s);
            if (history.size() > historyLimit) history.remove(0, history.size() - historyLimit);
        }
    }
}

void MainWindow::onTogglePause() {
    paused = !paused;
    actPause->setText(paused ? "Resume" : "Pause");
}

void MainWindow::onExportPng() {
    QString fn = qEnvironmentVariable("CI_SAVE_PNG");
    if (fn.isEmpty())
        fn = QFileDialog::getSaveFileName(this, "Save PNG", "cpu_graph.png", "PNG Image (*.png)");
    if (fn.isEmpty()) return;
    QPixmap pm = chartView->grab();
    pm.save(fn, "PNG");
}

void MainWindow::onExportCsv() {
    QString fn = qEnvironmentVariable("CI_SAVE_CSV");
    if (fn.isEmpty())
        fn = QFileDialog::getSaveFileName(this, "Save CSV", "cpu_data.csv", "CSV file (*.csv)");
    if (fn.isEmpty()) return;

    QFile f(fn);
    if (!f.open(QIODevice::WriteOnly|QIODevice::Text)) return;
    QTextStream out(&f);

    // header
    int maxCores = 0;
    for (const auto& s: history) if (s.perCore.size() > maxCores) maxCores = s.perCore.size();
    out << "timestamp,total";
    for (int i=0;i<maxCores;++i) out << ",cpu" << i;
    out << "\n";
    for (const auto& s: history) {
        out << s.ts << "," << s.total;
        for (int i=0;i<maxCores;++i) {
            if (i < s.perCore.size()) out << "," << s.perCore[i];
            else out << ",";
        }
        out << "\n";
    }
}

void MainWindow::onWindowChanged(int secs) {
    maxPoints = secs;
    updateAxes();
}

void MainWindow::onSmoothingChanged(int idx) {
    if (idx == 0) alpha = 0.0;
    else if (idx == 1) alpha = 0.2;
    else alpha = 0.5;
    emaStateTotal.clear();
    emaStateCores.fill(0.0);
}

void MainWindow::onTotalVisibilityChanged(int state) {
    totalSeries->setVisible(state == Qt::Checked);
}

void MainWindow::onCoreCheckChanged(QListWidgetItem* item) {
    int row = coreList->row(item);
    if (row >= 0 && row < coreSeries.size()) {
        coreSeries[row]->setVisible(item->checkState() == Qt::Checked);
    }
}


void MainWindow::applyTheme(bool dark) {
    QPalette pal = QApplication::palette();
    if (dark) {
        pal.setColor(QPalette::Window, QColor(40,40,45));
        pal.setColor(QPalette::Base, QColor(33,33,36));
        pal.setColor(QPalette::Text, Qt::white);
        pal.setColor(QPalette::WindowText, Qt::white);
        QApplication::setPalette(pal);
        chart->setBackgroundBrush(QBrush(QColor(30,30,35)));
        axisX->setLabelsColor(Qt::white);
        axisY->setLabelsColor(Qt::white);
        chart->legend()->setLabelColor(Qt::white);
    } else {
        QApplication::setPalette(QPalette());
        chart->setBackgroundBrush(QBrush(Qt::white));
        axisX->setLabelsColor(Qt::black);
        axisY->setLabelsColor(Qt::black);
        chart->legend()->setLabelColor(Qt::black);
    }
}


void MainWindow::updateYScale(double newPoint) {
    if (!chkAutoY->isChecked()) return;
    // auto scale up but not too jittery
    double ymax = axisY->max();
    if (newPoint > ymax*0.95) {
        axisY->setRange(0, qMin(400.0, newPoint*1.1));
    }
}

