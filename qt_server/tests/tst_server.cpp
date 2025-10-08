#include <QtTest>
#include <QtNetwork>
#include <QtCharts>
#include "../MainWindow.h"
#include "../ChartViewEx.h"

using namespace QtCharts;

static quint16 pickPort() {
    // простая стратегия: попробуем несколько, пока не зайдёт
    for (quint16 p = 24000; p < 26000; ++p) {
        QUdpSocket s;
        if (s.bind(QHostAddress::LocalHost, p, QUdpSocket::ShareAddress)) {
            s.close();
            return p;
        }
    }
    return 1234; // fallback
}

static void sendJson(quint16 port, const QJsonObject& obj) {
    QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    line.append('\n');
    QUdpSocket tx;
    tx.writeDatagram(line, QHostAddress::LocalHost, port);
    tx.flush();
}

class ServerTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
        // чтобы экспорт не вызывал диалоги
        qputenv("CI_SAVE_PNG", QByteArray("/tmp/qt_cpu_graph.png"));
        qputenv("CI_SAVE_CSV", QByteArray("/tmp/qt_cpu_data.csv"));
    }

    void test_receive_total_and_cores() {
        quint16 port = pickPort();
        // окно на 30 точек, показываем total и ядра
        MainWindow w(port, /*windowSeconds*/30, /*totalOnly*/false);
        w.show(); QTest::qWait(50);

        // отправим 3 пакета с total и 4 ядрами
        for (int t=0;t<3;++t) {
            QJsonObject o{
                {"ts", QDateTime::currentSecsSinceEpoch()},
                {"total", 20.0 + t*10.0},
                {"per_core", QJsonArray{10.0+t, 30.0+t, 50.0+t, 70.0+t}}
            };
            sendJson(port, o);
            QTest::qWait(50);
        }
        QTest::qWait(150);

        // проверяем: создались 4 серии ядер, в total есть точки
        QCOMPARE(w.coreSeriesList().size(), 4);
        QVERIFY(w.totalSeriesPtr()->count() >= 3);
        // ось X сдвинута не больше окна
        QVERIFY(w.axisXPtr()->max() - w.axisXPtr()->min() <= 30);
    }

    void test_total_only_visibility() {
        quint16 port = pickPort();
        MainWindow w(port, /*windowSeconds*/20, /*totalOnly*/true);
        w.show(); QTest::qWait(50);

        // при totalOnly=true total серия скрыта
        QVERIFY(!w.totalSeriesPtr()->isVisible());
        // но чекбокс "Show Total" отображает !totalOnly => должен быть false
        QCOMPARE(w.chkTotalPtr()->isChecked(), false);

        // включим total через чекбокс и отправим точку
        w.chkTotalPtr()->setChecked(true);
        QJsonObject o{{"ts", QDateTime::currentSecsSinceEpoch()},
                      {"total", 55.0}};
        sendJson(port, o);
        QTest::qWait(100);
        QVERIFY(w.totalSeriesPtr()->isVisible());
        QVERIFY(w.totalSeriesPtr()->count() >= 1);
    }

    void test_auto_y_scale_and_alert() {
        quint16 port = pickPort();
        MainWindow w(port, /*windowSeconds*/10, false);
        w.show(); QTest::qWait(50);

        // авто-Y включён по умолчанию, порог алерта — сделаем низким
        w.spAlertPctPtr()->setValue(10);
        w.spAlertSecsPtr()->setValue(2);

        // отправим два подряд значения 95% => алерт и Y-увеличение
        for (int i=0;i<2;++i) {
            QJsonObject o{{"ts", QDateTime::currentSecsSinceEpoch()},
                          {"total", 95.0}};
            sendJson(port, o);
            QTest::qWait(120);
        }

        // ось Y должна быть >= 100 (по коду до 400, min(400, newPoint*1.1))
        QVERIFY(w.axisYPtr()->max() >= 100.0);
        // фон plotArea включён
        QVERIFY(w.chartPtr()->isPlotAreaBackgroundVisible());
    }

    void test_smoothing_and_window_change() {
        quint16 port = pickPort();
        MainWindow w(port, /*windowSeconds*/15, false);
        w.show(); QTest::qWait(50);

        // включим EMA(0.5)
        w.cbSmoothingPtr()->setCurrentIndex(2);

        // резкий скачок: 0 -> 100, EMA должен сгладить (последняя точка < 100)
        sendJson(port, QJsonObject{{"ts", QDateTime::currentSecsSinceEpoch()}, {"total", 0.0}});
        QTest::qWait(50);
        sendJson(port, QJsonObject{{"ts", QDateTime::currentSecsSinceEpoch()}, {"total", 100.0}});
        QTest::qWait(150);

        auto *series = w.totalSeriesPtr();
        QVERIFY(series->count() >= 2);
        const auto &pts = series->pointsVector();
        QVERIFY(pts.last().y() < 100.0);

        // увеличим окно до 30 — ось X должна растянуться
        double oldSpan = w.axisXPtr()->max() - w.axisXPtr()->min();
        w.spWindowPtr()->setValue(30);
        QTest::qWait(50);
        double newSpan = w.axisXPtr()->max() - w.axisXPtr()->min();
        QVERIFY(newSpan >= oldSpan);
    }

    void test_dark_mode_toggle_and_export() {
        quint16 port = pickPort();
        MainWindow w(port, 10, false);
        w.show(); QTest::qWait(50);

        // Dark -> Light
        QAction *actDark = w.actDarkPtr();
        QString before = actDark->text();
        actDark->trigger(); // вкл тёмную
        QTest::qWait(20);
        actDark->trigger(); // выкл
        QTest::qWait(20);
        QVERIFY(actDark->text() == before);

        // Экспорты (путь берётся из env CI_SAVE_PNG/CSV)
        // Набросаем немного данных
        sendJson(port, QJsonObject{{"ts", QDateTime::currentSecsSinceEpoch()}, {"total", 33.0}});
        QTest::qWait(80);

        // PNG
        QMetaObject::invokeMethod(&w, "onExportPng", Qt::DirectConnection);
        QVERIFY(QFile::exists(QString::fromLatin1(qgetenv("CI_SAVE_PNG"))));

        // CSV
        QMetaObject::invokeMethod(&w, "onExportCsv", Qt::DirectConnection);
        QString csv = QString::fromLatin1(qgetenv("CI_SAVE_CSV"));
        QVERIFY(QFile::exists(csv));

        // быстрая sanity-проверка CSV: есть заголовок
        QFile f(csv); QVERIFY(f.open(QIODevice::ReadOnly|QIODevice::Text));
        QByteArray head = f.readLine();
        QVERIFY(head.startsWith("timestamp,total"));
    }
};

QTEST_MAIN(ServerTest)
#include "tst_server.moc"
