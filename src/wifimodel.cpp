#include "wifimodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtMath>
#include <cmath>

WifiModel::WifiModel(QObject *parent) : QObject(parent) {
    resetDefaults();
    loadSession();
}

void WifiModel::resetDefaults() {
    // Default APs reflecting the user's setup (generically editable).
    AccessPoint box;
    box.ssid = QStringLiteral("FRITZ!Box 7690");
    box.bssid = QString();
    box.signal = -40;
    box.channel = 0;
    box.freqMhz = 5180;
    box.band = QStringLiteral("5 GHz");
    box.x = 5.0; // middle of 10x10
    box.y = 5.0;
    box.floor = 1; // 1st floor (basement is floor 0)
    box.active = true;

    AccessPoint rep;
    rep.ssid = QStringLiteral("Mesh repeater Garten");
    rep.bssid = QString();
    rep.signal = -55;
    rep.channel = 0;
    rep.freqMhz = 5180;
    rep.band = QStringLiteral("5 GHz");
    rep.x = 8.0;
    rep.y = 8.0;
    rep.floor = 2; // Attic / Dachboden (top level, index 2)
    rep.active = true;

    m_aps = {box, rep};
    m_samples.clear();
    m_currentFloor = 0;
    m_showSimulation = true;
    emit accessPointsChanged();
    emit samplesChanged();
    emit currentFloorChanged();
    emit showSimulationChanged();
    rebuildHeatmap();
}

QVariantList WifiModel::accessPoints() const {
    QVariantList out;
    for (int i = 0; i < m_aps.size(); ++i) {
        const auto &a = m_aps[i];
        QVariantMap m;
        m[QStringLiteral("index")] = i;
        m[QStringLiteral("ssid")] = a.ssid;
        m[QStringLiteral("bssid")] = a.bssid;
        m[QStringLiteral("signal")] = a.signal;
        m[QStringLiteral("channel")] = a.channel;
        m[QStringLiteral("freqMhz")] = a.freqMhz;
        m[QStringLiteral("band")] = a.band;
        m[QStringLiteral("security")] = a.security;
        m[QStringLiteral("x")] = a.x;
        m[QStringLiteral("y")] = a.y;
        m[QStringLiteral("floor")] = a.floor;
        m[QStringLiteral("active")] = a.active;
        out.push_back(m);
    }
    return out;
}

QVariantList WifiModel::samples() const {
    QVariantList out;
    for (const auto &s : m_samples) {
        QVariantMap m;
        m[QStringLiteral("x")] = s.x;
        m[QStringLiteral("y")] = s.y;
        m[QStringLiteral("floor")] = s.floor;
        m[QStringLiteral("signal")] = s.signal;
        m[QStringLiteral("ssid")] = s.ssid;
        m[QStringLiteral("bssid")] = s.bssid;
        out.push_back(m);
    }
    return out;
}

QVariantList WifiModel::heatmapPoints() const { return m_heatmap; }

void WifiModel::setCurrentFloor(int f) {
    if (f < 0) f = 0;
    if (f >= m_building.floors) f = m_building.floors - 1;
    if (m_currentFloor == f) return;
    m_currentFloor = f;
    emit currentFloorChanged();
}

void WifiModel::setShowSimulation(bool v) {
    if (m_showSimulation == v) return;
    m_showSimulation = v;
    emit showSimulationChanged();
    rebuildHeatmap();
}

void WifiModel::setAccessPoints(const QVector<AccessPoint> &aps) {
    m_aps = aps;
    emit accessPointsChanged();
    rebuildHeatmap();
}

void WifiModel::addSample(const SamplePoint &s) {
    m_samples.push_back(s);
    emit samplesChanged();
    rebuildHeatmap();
}

void WifiModel::clearSamples() {
    if (m_samples.isEmpty()) return;
    m_samples.clear();
    emit samplesChanged();
    rebuildHeatmap();
}

void WifiModel::moveAccessPoint(int index, double x, double y, int floor) {
    if (index < 0 || index >= m_aps.size()) return;
    m_aps[index].x = x;
    m_aps[index].y = y;
    m_aps[index].floor = floor;
    emit accessPointsChanged();
    rebuildHeatmap();
}

void WifiModel::addSampleAt(double x, double y, int floor, int signal, const QString &ssid, const QString &bssid) {
    SamplePoint s;
    s.x = x;
    s.y = y;
    s.floor = floor;
    s.signal = signal;
    s.ssid = ssid;
    s.bssid = bssid;
    addSample(s);
}

void WifiModel::clearAllSamples() { clearSamples(); }

void WifiModel::setApPosition(int index, double x, double y, int floor) { moveAccessPoint(index, x, y, floor); }

double WifiModel::pathLossDb(double distanceMeters, double freqMhz, int floorsBetween) {
    const double d = qMax(1.0, distanceMeters);
    const double f = qMax(2400.0, freqMhz);
    // Log-distance path loss: FSPL at 1m + 10*n*log10(d) + floor penalty
    const double fspl1m = 20.0 * std::log10(d) + 20.0 * std::log10(f) - 27.55; // d in meters, f in MHz
    // Indoor exponent ~3.0 gives realistic attenuation
    const double n = 3.0;
    const double indoor = fspl1m + 10.0 * (n - 2.0) * std::log10(d);
    const double floorPenalty = qMax(0, floorsBetween) * 15.0; // ~15 dB per concrete floor
    return indoor + floorPenalty;
}

double WifiModel::estimateSignal(const AccessPoint &ap, double x, double y, int floor, const Building &b) {
    const double apZ = ap.floor * b.floorHeight + 1.0; // 1m above floor
    const double z = floor * b.floorHeight + 1.0;
    const double dx = x - ap.x;
    const double dy = y - ap.y;
    const double dz = z - apZ;
    const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    const int floorsBetween = qAbs(floor - ap.floor);
    const double tx = 20.0; // dBm assumed AP tx power (typical)
    const double loss = pathLossDb(dist, ap.freqMhz > 0 ? ap.freqMhz : 5180.0, floorsBetween);
    return tx - loss;
}

QColor WifiModel::signalColor(int dbm) {
    // Map -90..-30 dBm to red..green
    const double t = qBound(0.0, (double(dbm) + 90.0) / 60.0, 1.0);
    // red (bad) -> yellow -> green (good)
    if (t < 0.5) {
        const double k = t / 0.5;
        return QColor::fromRgbF(0.9, 0.2 + 0.7 * k, 0.1, 0.85);
    }
    const double k = (t - 0.5) / 0.5;
    return QColor::fromRgbF(0.9 - 0.7 * k, 0.9, 0.1, 0.85);
}

void WifiModel::rebuildHeatmap() {
    m_heatmap.clear();
    const double step = 1.0; // 1m grid
    for (int f = 0; f < m_building.floors; ++f) {
        for (double y = 0.5; y < m_building.depth; y += step) {
            for (double x = 0.5; x < m_building.width; x += step) {
                int best = -120;
                bool has = false;
                if (m_showSimulation) {
                    for (const auto &ap : m_aps) {
                        if (!ap.active) continue;
                        const int s = (int)std::round(estimateSignal(ap, x, y, f, m_building));
                        if (!has || s > best) { best = s; has = true; }
                    }
                }
                // blend in measured samples on this floor (IDW) if present
                double sumW = 0.0;
                double sumV = 0.0;
                int sampleCount = 0;
                for (const auto &sp : m_samples) {
                    if (sp.floor != f) continue;
                    const double dx = x - sp.x;
                    const double dy = y - sp.y;
                    const double d2 = dx * dx + dy * dy;
                    const double w = 1.0 / (d2 + 0.25);
                    sumW += w;
                    sumV += w * sp.signal;
                    sampleCount++;
                }
                if (sampleCount > 0) {
                    const int measured = (int)std::round(sumV / sumW);
                    if (has) best = (int)std::round(best * 0.35 + measured * 0.65);
                    else best = measured;
                    has = true;
                }
                if (!has) continue;
                QVariantMap m;
                m[QStringLiteral("x")] = x;
                m[QStringLiteral("y")] = y;
                m[QStringLiteral("floor")] = f;
                m[QStringLiteral("signal")] = best;
                const QColor c = signalColor(best);
                m[QStringLiteral("color")] = c.name(QColor::HexArgb);
                m[QStringLiteral("r")] = c.redF();
                m[QStringLiteral("g")] = c.greenF();
                m[QStringLiteral("b")] = c.blueF();
                m[QStringLiteral("a")] = 0.78;
                m_heatmap.push_back(m);
            }
        }
    }
    emit heatmapChanged();
}

QString WifiModel::sessionPath() const {
    if (!m_sessionPath.isEmpty()) return m_sessionPath;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return base.isEmpty() ? QStringLiteral("session.json")
                          : QDir(base).filePath(QStringLiteral("wifiheatmap/session.json"));
}

bool WifiModel::loadSession() {
    QFile f(sessionPath());
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const QJsonObject root = doc.object();

    if (root.contains(QStringLiteral("accessPoints")) && root.value(QStringLiteral("accessPoints")).isArray()) {
        QVector<AccessPoint> aps;
        const QJsonArray arr = root.value(QStringLiteral("accessPoints")).toArray();
        for (const auto &v : arr) {
            if (!v.isObject()) continue;
            const QJsonObject o = v.toObject();
            AccessPoint ap;
            ap.ssid = o.value(QStringLiteral("ssid")).toString();
            ap.bssid = o.value(QStringLiteral("bssid")).toString();
            ap.signal = o.value(QStringLiteral("signal")).toInt(-40);
            ap.channel = o.value(QStringLiteral("channel")).toInt();
            ap.freqMhz = o.value(QStringLiteral("freqMhz")).toInt(5180);
            ap.band = o.value(QStringLiteral("band")).toString(QStringLiteral("5 GHz"));
            ap.x = o.value(QStringLiteral("x")).toDouble(5.0);
            ap.y = o.value(QStringLiteral("y")).toDouble(5.0);
            ap.floor = qBound(0, o.value(QStringLiteral("floor")).toInt(), m_building.floors - 1);
            ap.active = o.value(QStringLiteral("active")).toBool(true);
            aps.push_back(ap);
        }
        if (!aps.isEmpty()) {
            m_aps = aps;
            emit accessPointsChanged();
        }
    }

    if (root.contains(QStringLiteral("samples")) && root.value(QStringLiteral("samples")).isArray()) {
        m_samples.clear();
        const QJsonArray arr = root.value(QStringLiteral("samples")).toArray();
        for (const auto &v : arr) {
            if (!v.isObject()) continue;
            const QJsonObject o = v.toObject();
            SamplePoint s;
            s.x = o.value(QStringLiteral("x")).toDouble();
            s.y = o.value(QStringLiteral("y")).toDouble();
            s.floor = qBound(0, o.value(QStringLiteral("floor")).toInt(), m_building.floors - 1);
            s.signal = o.value(QStringLiteral("signal")).toInt(-100);
            s.ssid = o.value(QStringLiteral("ssid")).toString();
            s.bssid = o.value(QStringLiteral("bssid")).toString();
            m_samples.push_back(s);
        }
        emit samplesChanged();
    }

    if (root.contains(QStringLiteral("currentFloor"))) {
        setCurrentFloor(root.value(QStringLiteral("currentFloor")).toInt());
    }
    if (root.contains(QStringLiteral("showSimulation"))) {
        setShowSimulation(root.value(QStringLiteral("showSimulation")).toBool(true));
    } else {
        rebuildHeatmap();
    }
    return true;
}

bool WifiModel::saveSession() const {
    QJsonObject root;
    QJsonArray apArr;
    for (const auto &ap : m_aps) {
        QJsonObject o;
        o[QStringLiteral("ssid")] = ap.ssid;
        o[QStringLiteral("bssid")] = ap.bssid;
        o[QStringLiteral("signal")] = ap.signal;
        o[QStringLiteral("channel")] = ap.channel;
        o[QStringLiteral("freqMhz")] = ap.freqMhz;
        o[QStringLiteral("band")] = ap.band;
        o[QStringLiteral("x")] = ap.x;
        o[QStringLiteral("y")] = ap.y;
        o[QStringLiteral("floor")] = ap.floor;
        o[QStringLiteral("active")] = ap.active;
        apArr.append(o);
    }
    root[QStringLiteral("accessPoints")] = apArr;

    QJsonArray sArr;
    for (const auto &s : m_samples) {
        QJsonObject o;
        o[QStringLiteral("x")] = s.x;
        o[QStringLiteral("y")] = s.y;
        o[QStringLiteral("floor")] = s.floor;
        o[QStringLiteral("signal")] = s.signal;
        o[QStringLiteral("ssid")] = s.ssid;
        o[QStringLiteral("bssid")] = s.bssid;
        sArr.append(o);
    }
    root[QStringLiteral("samples")] = sArr;
    root[QStringLiteral("currentFloor")] = m_currentFloor;
    root[QStringLiteral("showSimulation")] = m_showSimulation;

    const QString path = sessionPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    if (f.write(QJsonDocument(root).toJson(QJsonDocument::Indented)) < 0) return false;
    return f.commit();
}
