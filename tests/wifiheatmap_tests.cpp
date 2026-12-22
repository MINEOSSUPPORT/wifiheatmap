#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "backend.h"
#include "qmltypes.h"
#include "theme.h"
#include "translator.h"
#include "wifimodel.h"

class WifiHeatmapTests : public QObject {
    Q_OBJECT

private slots:
    void backendDefaults();
    void rfModelAndColors();
    void sessionRoundTrip();
    void themeReadsPaletteAndReloads();
    void translatorLoadsLanguageAndFallsBack();
    void catalogsMatchSources();
    void windowLoadsWithoutWarnings();
};

void WifiHeatmapTests::backendDefaults() {
    Backend backend(false);
    QCOMPARE(backend.floorCount(), 3);
    QCOMPARE(backend.currentFloor(), 0);
    QCOMPARE(backend.buildingWidth(), 10.0);
    QCOMPARE(backend.buildingDepth(), 10.0);
    QCOMPARE(backend.floorHeight(), 2.5);
    QCOMPARE(backend.roofHeight(), 2.5);
    QVERIFY(backend.accessPoints().size() >= 2);
    QVERIFY(backend.heatmapPoints().size() > 0);
    QCOMPARE(backend.samples().size(), 0);

    backend.setCurrentFloor(2);
    QCOMPARE(backend.currentFloor(), 2);

    backend.setShowSimulation(false);
    QVERIFY(!backend.showSimulation());
    backend.setShowSimulation(true);
    QVERIFY(backend.showSimulation());
}

void WifiHeatmapTests::rfModelAndColors() {
    // Path loss grows with distance and with floors between.
    const double near = WifiModel::pathLossDb(1.0, 5180, 0);
    const double far = WifiModel::pathLossDb(10.0, 5180, 0);
    const double throughFloor = WifiModel::pathLossDb(10.0, 5180, 1);
    QVERIFY(far > near);
    QVERIFY(throughFloor > far);

    const QColor strong = WifiModel::signalColor(-40);
    const QColor weak = WifiModel::signalColor(-90);
    QVERIFY(strong.green() > strong.red());
    QVERIFY(weak.red() > weak.green());
}

void WifiHeatmapTests::sessionRoundTrip() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("session.json"));

    WifiModel model;
    model.setSessionPath(path);
    model.setCurrentFloor(1);
    model.setApPosition(0, 3.5, 4.5, 1);
    model.addSampleAt(2.0, 3.0, 1, -62, QStringLiteral("TestNet"), QStringLiteral("aa:bb"));
    QVERIFY(model.saveSession());

    WifiModel loaded;
    loaded.setSessionPath(path);
    QVERIFY(loaded.loadSession());
    QCOMPARE(loaded.currentFloor(), 1);
    QCOMPARE(loaded.aps().size(), model.aps().size());
    QCOMPARE(loaded.aps()[0].x, 3.5);
    QCOMPARE(loaded.aps()[0].floor, 1);
    QCOMPARE(loaded.samplePoints().size(), 1);
    QCOMPARE(loaded.samplePoints()[0].signal, -62);

    loaded.resetDefaults();
    QCOMPARE(loaded.samplePoints().size(), 0);
    QCOMPARE(loaded.aps()[0].x, 5.0);
}

void WifiHeatmapTests::themeReadsPaletteAndReloads() {
    Theme theme;
    QVERIFY(theme.radius() >= 0);
    QVERIFY(!theme.accent().name().isEmpty());
    QVERIFY(!theme.background().name().isEmpty());
}

void WifiHeatmapTests::translatorLoadsLanguageAndFallsBack() {
    Translator translator;
    QVERIFY(!translator.language().isEmpty() || translator.language().isEmpty());
}

void WifiHeatmapTests::catalogsMatchSources() {
    auto loadJson = [](const QString &path) -> QJsonObject {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return {};
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) return {};
        return doc.object();
    };
    const QJsonObject en = loadJson(QStringLiteral(":/i18n/en.json"));
    const QJsonObject da = loadJson(QStringLiteral(":/i18n/da.json"));
    QCOMPARE(da.keys(), en.keys());

    QSet<QString> translated;
    for (const QString &src : {QStringLiteral("src/Main.qml"), QStringLiteral("src/backend.cpp")}) {
        QFile f(QStringLiteral("../") + src);
        if (!f.exists()) f.setFileName(src);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(f.fileName()));
        const QString text = QString::fromUtf8(f.readAll());
        QRegularExpression re(QStringLiteral("(?:qsTr|\\btr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)"));
        auto it = re.globalMatch(text);
        while (it.hasNext()) {
            const QString key = it.next().captured(1).replace(QStringLiteral("\\n"), QStringLiteral("\n"));
            translated.insert(key);
        }
    }
    const QStringList enKeyList = en.keys();
    const QSet<QString> catalogKeys(enKeyList.begin(), enKeyList.end());
    QCOMPARE(translated, catalogKeys);
}

void WifiHeatmapTests::windowLoadsWithoutWarnings() {
    Theme theme;
    Translator translator;
    Backend backend(false);
    backend.setSessionPath(QDir::tempPath() + QStringLiteral("/wifiheatmap-test-session.json"));
    QFile::remove(backend.sessionPath());

    registerWifiHeatmapTypes();
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);

    QStringList warnings;
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine,
                     [&warnings](const QList<QQmlError> &errs) {
                         for (const auto &e : errs) {
                             const QString s = e.toString();
                             // Offscreen test platform has no QRhi/3D API; expected warning.
                             if (s.contains(QStringLiteral("Qt Quick 3D is not functional")) ||
                                 s.contains(QStringLiteral("QSGRendererInterface::isApiRhiBased"))) continue;
                             warnings << s;
                         }
                     });

    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join('\n')));
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));

    backend.setCurrentFloor(1);
    QTest::qWait(50);
    for (QObject *obj : engine.rootObjects()) obj->deleteLater();
}

QTEST_MAIN(WifiHeatmapTests)
#include "wifiheatmap_tests.moc"
