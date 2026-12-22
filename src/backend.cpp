#include "backend.h"

#include <QColor>
#include <QFile>

Backend::Backend(bool autoScan, QObject *parent) : QObject(parent) {
    connect(&m_scanner, &WifiScanner::networksChanged, this, &Backend::networksChanged);
    connect(&m_scanner, &WifiScanner::currentChanged, this, &Backend::currentNetworkChanged);
    connect(&m_scanner, &WifiScanner::statusChanged, this, &Backend::statusChanged);
    connect(&m_scanner, &WifiScanner::scanningChanged, this, &Backend::scanningChanged);

    connect(&m_model, &WifiModel::accessPointsChanged, this, &Backend::accessPointsChanged);
    connect(&m_model, &WifiModel::samplesChanged, this, &Backend::samplesChanged);
    connect(&m_model, &WifiModel::heatmapChanged, this, &Backend::heatmapChanged);
    connect(&m_model, &WifiModel::currentFloorChanged, this, &Backend::currentFloorChanged);
    connect(&m_model, &WifiModel::showSimulationChanged, this, &Backend::showSimulationChanged);

    // Seed AP band/channel from scan when we see our default names (generic best-effort).
    connect(&m_scanner, &WifiScanner::networksChanged, this, [this]() {
        const auto nets = m_scanner.networks();
        auto aps = m_model.aps();
        bool changed = false;
        for (auto &ap : aps) {
            for (const auto &v : nets) {
                const auto n = v.toMap();
                const QString ssid = n.value(QStringLiteral("ssid")).toString();
                const QString bssid = n.value(QStringLiteral("bssid")).toString();
                if ((!ap.bssid.isEmpty() && ap.bssid == bssid) || (ap.bssid.isEmpty() && !ap.ssid.isEmpty() && ssid == ap.ssid)) {
                    const int sig = n.value(QStringLiteral("signal")).toInt();
                    const int freq = n.value(QStringLiteral("freqMhz")).toInt();
                    if (ap.signal != sig || ap.freqMhz != (freq > 0 ? freq : ap.freqMhz)) {
                        ap.signal = sig;
                        if (freq > 0) ap.freqMhz = freq;
                        ap.channel = n.value(QStringLiteral("channel")).toInt();
                        ap.band = n.value(QStringLiteral("band")).toString();
                        ap.bssid = bssid;
                        changed = true;
                    }
                }
            }
        }
        if (changed) m_model.setAccessPoints(aps);
    });

    if (autoScan) m_scanner.start(8000);
}

Backend::~Backend() {
    // Stop the scanner and sever its connections before member destruction:
    // QProcess::waitForFinished can emit finished() synchronously.
    m_scanner.stop();
    disconnect(&m_scanner, nullptr, this, nullptr);
}

QVariantList Backend::networks() const { return m_scanner.networks(); }
QVariantMap Backend::currentNetwork() const { return m_scanner.current(); }
QString Backend::status() const { return m_scanner.status(); }
bool Backend::scanning() const { return m_scanner.scanning(); }

QVariantList Backend::accessPoints() const { return m_model.accessPoints(); }
QVariantList Backend::samples() const { return m_model.samples(); }
QVariantList Backend::heatmapPoints() const { return m_model.heatmapPoints(); }

int Backend::currentFloor() const { return m_model.currentFloor(); }
void Backend::setCurrentFloor(int f) { m_model.setCurrentFloor(f); }

bool Backend::showSimulation() const { return m_model.showSimulation(); }
void Backend::setShowSimulation(bool v) { m_model.setShowSimulation(v); }

void Backend::refresh() { m_scanner.scanNow(); }

void Backend::addSampleAt(double x, double y, int floor) {
    const auto cur = m_scanner.current();
    int signal = -100;
    QString ssid;
    QString bssid;
    if (cur.value(QStringLiteral("connected")).toBool()) {
        signal = cur.value(QStringLiteral("signal")).toInt();
        ssid = cur.value(QStringLiteral("ssid")).toString();
        bssid = cur.value(QStringLiteral("bssid")).toString();
    } else {
        // fallback: strongest network
        const auto nets = m_scanner.networks();
        if (!nets.isEmpty()) {
            const auto n = nets.first().toMap();
            signal = n.value(QStringLiteral("signal")).toInt();
            ssid = n.value(QStringLiteral("ssid")).toString();
            bssid = n.value(QStringLiteral("bssid")).toString();
        }
    }
    m_model.addSampleAt(x, y, floor, signal, ssid, bssid);
    m_model.saveSession();
    m_selectedSampleSignal = signal;
    m_selectedSampleLabel = QStringLiteral("%1 (%2 dBm)").arg(ssid.isEmpty() ? tr("Sample") : ssid).arg(signal);
    emit selectedSampleChanged();
}

void Backend::clearSamples() {
    m_model.clearAllSamples();
    m_model.saveSession();
    m_selectedSampleSignal = 0;
    m_selectedSampleLabel.clear();
    emit selectedSampleChanged();
}

void Backend::setApPosition(int index, double x, double y, int floor) {
    m_model.setApPosition(index, x, y, floor);
    m_model.saveSession();
}

bool Backend::resetSession() {
    QFile::remove(m_model.sessionPath());
    m_model.resetDefaults();
    m_selectedSampleSignal = 0;
    m_selectedSampleLabel.clear();
    emit selectedSampleChanged();
    return true;
}

void Backend::selectSample(double x, double y, int floor) {
    // find nearest sample on floor
    double bestD = 1e9;
    int bestSig = 0;
    QString bestLabel;
    for (const auto &v : m_model.samples()) {
        const auto m = v.toMap();
        if (m.value(QStringLiteral("floor")).toInt() != floor) continue;
        const double dx = m.value(QStringLiteral("x")).toDouble() - x;
        const double dy = m.value(QStringLiteral("y")).toDouble() - y;
        const double d = dx * dx + dy * dy;
        if (d < bestD) {
            bestD = d;
            bestSig = m.value(QStringLiteral("signal")).toInt();
            bestLabel = QStringLiteral("%1 (%2 dBm)").arg(m.value(QStringLiteral("ssid")).toString()).arg(bestSig);
        }
    }
    if (bestD < 4.0) {
        m_selectedSampleSignal = bestSig;
        m_selectedSampleLabel = bestLabel;
        emit selectedSampleChanged();
    }
}

QString Backend::floorName(int floor) const {
    switch (floor) {
    case 0: return tr("Ground floor");
    case 1: return tr("1st floor");
    case 2: return tr("Attic");
    default: return tr("Floor %1").arg(floor);
    }
}

QString Backend::signalQuality(int dbm) const {
    if (dbm >= -50) return tr("Excellent");
    if (dbm >= -60) return tr("Good");
    if (dbm >= -70) return tr("Fair");
    if (dbm >= -80) return tr("Weak");
    return tr("Poor");
}

QColor Backend::signalColor(int dbm) const { return WifiModel::signalColor(dbm); }
