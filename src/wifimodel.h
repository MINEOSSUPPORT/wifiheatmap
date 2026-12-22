#pragma once

#include <QColor>
#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariantList>
#include <QVector>

#include <memory>

struct AccessPoint {
    QString ssid;
    QString bssid;
    int signal = -100;     // dBm
    int channel = 0;
    int freqMhz = 0;
    QString band;
    QString security;
    double x = 5.0;        // meters in building coords
    double y = 5.0;
    int floor = 0;         // 0=EG,1=OG,2=DG
    bool active = true;
};

struct SamplePoint {
    double x = 0;
    double y = 0;
    int floor = 0;
    int signal = -100; // dBm
    QString bssid;
    QString ssid;
};

struct Building {
    double width = 10.0;
    double depth = 10.0;
    double floorHeight = 2.5;
    int floors = 3;
    double roofHeight = 2.5; // saddle roof peak above top floor
};

class WifiModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList accessPoints READ accessPoints NOTIFY accessPointsChanged)
    Q_PROPERTY(QVariantList samples READ samples NOTIFY samplesChanged)
    Q_PROPERTY(QVariantList heatmapPoints READ heatmapPoints NOTIFY heatmapChanged)
    Q_PROPERTY(int currentFloor READ currentFloor WRITE setCurrentFloor NOTIFY currentFloorChanged)
    Q_PROPERTY(bool showSimulation READ showSimulation WRITE setShowSimulation NOTIFY showSimulationChanged)

public:
    explicit WifiModel(QObject *parent = nullptr);

    QVariantList accessPoints() const;
    QVariantList samples() const;
    QVariantList heatmapPoints() const;

    int currentFloor() const { return m_currentFloor; }
    void setCurrentFloor(int f);

    bool showSimulation() const { return m_showSimulation; }
    void setShowSimulation(bool v);

    const Building &building() const { return m_building; }
    const QVector<AccessPoint> &aps() const { return m_aps; }
    const QVector<SamplePoint> &samplePoints() const { return m_samples; }

    void setAccessPoints(const QVector<AccessPoint> &aps);
    void addSample(const SamplePoint &s);
    void clearSamples();
    void moveAccessPoint(int index, double x, double y, int floor);

    Q_INVOKABLE void addSampleAt(double x, double y, int floor, int signal, const QString &ssid, const QString &bssid);
    Q_INVOKABLE void clearAllSamples();
    Q_INVOKABLE void setApPosition(int index, double x, double y, int floor);

    // RF model: estimate signal (dBm) at point from AP
    static double pathLossDb(double distanceMeters, double freqMhz, int floorsBetween);
    static double estimateSignal(const AccessPoint &ap, double x, double y, int floor, const Building &b);
    static QColor signalColor(int dbm);

    void rebuildHeatmap();

    QString sessionPath() const;
    void setSessionPath(const QString &path) { m_sessionPath = path; }
    bool loadSession();
    bool saveSession() const;
    void resetDefaults();

signals:
    void accessPointsChanged();
    void samplesChanged();
    void heatmapChanged();
    void currentFloorChanged();
    void showSimulationChanged();

private:
    Building m_building;
    QVector<AccessPoint> m_aps;
    QVector<SamplePoint> m_samples;
    QVariantList m_heatmap; // list of {x,y,floor,signal,color}
    int m_currentFloor = 0;
    bool m_showSimulation = true;
    QString m_sessionPath;
};
