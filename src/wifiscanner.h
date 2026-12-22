#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

struct ScanResult {
    bool inUse = false;
    QString ssid;
    QString bssid;
    int signal = -100; // dBm (nmcli gives percent; we convert) or percent
    int signalPercent = 0;
    int channel = 0;
    int freqMhz = 0;
    QString security;
    QString device;
    QString band;
};

class WifiScanner : public QObject {
    Q_OBJECT
public:
    explicit WifiScanner(QObject *parent = nullptr);
    ~WifiScanner() override;

    QVariantList networks() const { return m_networks; }
    QVariantMap current() const { return m_current; }
    QString status() const { return m_status; }
    QString interfaceName() const { return m_interface; }
    bool scanning() const { return m_scanning; }

    void start(int intervalMs = 5000);
    void stop();
    void scanNow();

signals:
    void networksChanged();
    void currentChanged();
    void statusChanged();
    void scanningChanged();

private:
    void runScan();
    void parseScanOutput(const QString &out);
    void runCurrent();
    void parseCurrentOutput(const QString &out);
    static int percentToDbm(int percent);
    static QString bandForFreq(int mhz);

    QTimer m_timer;
    QProcess *m_scanProc = nullptr;
    QProcess *m_curProc = nullptr;
    QVariantList m_networks;
    QVariantMap m_current;
    QString m_status;
    QString m_interface;
    bool m_scanning = false;
};
