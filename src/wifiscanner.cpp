#include "wifiscanner.h"

#include <QRegularExpression>

WifiScanner::WifiScanner(QObject *parent) : QObject(parent) {
    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &WifiScanner::scanNow);
}

WifiScanner::~WifiScanner() {
    // Do not call waitForFinished here: it re-enters the event loop and can
    // emit finished() into already-destroyed owners.
    if (m_scanProc) {
        m_scanProc->disconnect(this);
        m_scanProc->kill();
        QProcess *p = m_scanProc;
        m_scanProc = nullptr;
        p->deleteLater();
    }
    if (m_curProc) {
        m_curProc->disconnect(this);
        m_curProc->kill();
        QProcess *p = m_curProc;
        m_curProc = nullptr;
        p->deleteLater();
    }
}

void WifiScanner::start(int intervalMs) {
    m_timer.setInterval(intervalMs);
    scanNow();
    m_timer.start();
}

void WifiScanner::stop() { m_timer.stop(); }

void WifiScanner::scanNow() {
    if (m_scanning) return;
    m_scanning = true;
    emit scanningChanged();
    runCurrent();
    runScan();
}

int WifiScanner::percentToDbm(int percent) {
    // Rough conversion: 100% ~ -30 dBm, 0% ~ -90 dBm
    percent = qBound(0, percent, 100);
    return (percent / 2) - 100;
}

QString WifiScanner::bandForFreq(int mhz) {
    if (mhz >= 2400 && mhz < 2500) return QStringLiteral("2.4 GHz");
    if (mhz >= 5000 && mhz < 5900) return QStringLiteral("5 GHz");
    if (mhz >= 5925) return QStringLiteral("6 GHz");
    return QString();
}

void WifiScanner::runScan() {
    if (m_scanProc) {
        m_scanProc->kill();
        m_scanProc->deleteLater();
    }
    m_scanProc = new QProcess(this);
    connect(m_scanProc, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(m_scanProc->readAllStandardOutput());
        parseScanOutput(out);
        m_scanProc->deleteLater();
        m_scanProc = nullptr;
        m_scanning = false;
        emit scanningChanged();
    });
    // -t terse, -f fields. Use : as separator (default). IN-USE is * or empty.
    m_scanProc->start(QStringLiteral("nmcli"),
                      {QStringLiteral("-t"),
                       QStringLiteral("-f"),
                       QStringLiteral("IN-USE,SSID,BSSID,SIGNAL,CHAN,FREQ,SECURITY,DEVICE"),
                       QStringLiteral("dev"), QStringLiteral("wifi"), QStringLiteral("list"),
                       QStringLiteral("--rescan"), QStringLiteral("auto")});
}

static QStringList splitTerseLine(const QString &line) {
    // nmcli -t escapes ':' as '\:' and '\' as '\\'
    QStringList fields;
    QString cur;
    bool esc = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (esc) { cur += c; esc = false; continue; }
        if (c == QLatin1Char('\\')) { esc = true; continue; }
        if (c == QLatin1Char(':')) { fields << cur; cur.clear(); continue; }
        cur += c;
    }
    fields << cur;
    return fields;
}

void WifiScanner::parseScanOutput(const QString &out) {
    QVariantList nets;
    const QStringList lines = out.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;
        const QStringList f = splitTerseLine(line);
        if (f.size() < 8) continue;
        ScanResult r;
        r.inUse = (f[0].trimmed() == QStringLiteral("*"));
        r.ssid = f[1];
        r.bssid = f[2];
        r.signalPercent = f[3].toInt();
        r.signal = percentToDbm(r.signalPercent);
        r.channel = f[4].toInt();
        r.freqMhz = QString(f[5]).remove(QStringLiteral(" MHz")).toInt();
        r.security = f[6];
        r.device = f[7];
        r.band = bandForFreq(r.freqMhz);

        QVariantMap m;
        m[QStringLiteral("inUse")] = r.inUse;
        m[QStringLiteral("ssid")] = r.ssid.isEmpty() ? QStringLiteral("(hidden)") : r.ssid;
        m[QStringLiteral("bssid")] = r.bssid;
        m[QStringLiteral("signal")] = r.signal;
        m[QStringLiteral("signalPercent")] = r.signalPercent;
        m[QStringLiteral("channel")] = r.channel;
        m[QStringLiteral("freqMhz")] = r.freqMhz;
        m[QStringLiteral("band")] = r.band;
        m[QStringLiteral("security")] = r.security;
        m[QStringLiteral("device")] = r.device;
        nets.push_back(m);

        if (r.inUse) {
            m_interface = r.device;
        }
    }
    // sort by signal desc
    std::sort(nets.begin(), nets.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("signal")).toInt() > b.toMap().value(QStringLiteral("signal")).toInt();
    });
    m_networks = nets;
    emit networksChanged();

    if (nets.isEmpty()) {
        m_status = QStringLiteral("No Wi-Fi networks found. Check that Wi-Fi is enabled.");
        emit statusChanged();
    } else {
        m_status = QString();
        emit statusChanged();
    }
}

void WifiScanner::runCurrent() {
    if (m_curProc) {
        m_curProc->kill();
        m_curProc->deleteLater();
    }
    m_curProc = new QProcess(this);
    connect(m_curProc, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(m_curProc->readAllStandardOutput());
        parseCurrentOutput(out);
        m_curProc->deleteLater();
        m_curProc = nullptr;
    });
    // Use `nmcli -t -f ... dev wifi list` filtered inUse is easiest; but also get active connection.
    m_curProc->start(QStringLiteral("nmcli"),
                     {QStringLiteral("-t"), QStringLiteral("-f"),
                      QStringLiteral("ACTIVE,SSID,BSSID,SIGNAL,CHAN,FREQ,SECURITY,DEVICE,RATE"),
                      QStringLiteral("dev"), QStringLiteral("wifi"), QStringLiteral("list")});
}

void WifiScanner::parseCurrentOutput(const QString &out) {
    const QStringList lines = out.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;
        const QStringList f = splitTerseLine(line);
        if (f.size() < 8) continue;
        if (f[0].trimmed() != QStringLiteral("yes")) continue;
        QVariantMap m;
        m[QStringLiteral("ssid")] = f[1].isEmpty() ? QStringLiteral("(hidden)") : f[1];
        m[QStringLiteral("bssid")] = f[2];
        const int pct = f[3].toInt();
        m[QStringLiteral("signalPercent")] = pct;
        m[QStringLiteral("signal")] = percentToDbm(pct);
        m[QStringLiteral("channel")] = f[4].toInt();
        const int freq = QString(f[5]).remove(QStringLiteral(" MHz")).toInt();
        m[QStringLiteral("freqMhz")] = freq;
        m[QStringLiteral("band")] = bandForFreq(freq);
        m[QStringLiteral("security")] = f[6];
        m[QStringLiteral("device")] = f[7];
        m[QStringLiteral("rate")] = f.size() > 8 ? f[8] : QString();
        m[QStringLiteral("connected")] = true;
        m_current = m;
        emit currentChanged();
        return;
    }
    // no active wifi
    if (!m_current.isEmpty()) {
        m_current.clear();
        m_current[QStringLiteral("connected")] = false;
        emit currentChanged();
    }
}
