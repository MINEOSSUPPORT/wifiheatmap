#pragma once

#include "wifimodel.h"
#include "wifiscanner.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList networks READ networks NOTIFY networksChanged)
    Q_PROPERTY(QVariantMap currentNetwork READ currentNetwork NOTIFY currentNetworkChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)

    Q_PROPERTY(QVariantList accessPoints READ accessPoints NOTIFY accessPointsChanged)
    Q_PROPERTY(QVariantList samples READ samples NOTIFY samplesChanged)
    Q_PROPERTY(QVariantList heatmapPoints READ heatmapPoints NOTIFY heatmapChanged)

    Q_PROPERTY(int currentFloor READ currentFloor WRITE setCurrentFloor NOTIFY currentFloorChanged)
    Q_PROPERTY(bool showSimulation READ showSimulation WRITE setShowSimulation NOTIFY showSimulationChanged)
    Q_PROPERTY(int floorCount READ floorCount CONSTANT)
    Q_PROPERTY(double buildingWidth READ buildingWidth CONSTANT)
    Q_PROPERTY(double buildingDepth READ buildingDepth CONSTANT)
    Q_PROPERTY(double floorHeight READ floorHeight CONSTANT)
    Q_PROPERTY(double roofHeight READ roofHeight CONSTANT)

    Q_PROPERTY(int selectedSampleSignal READ selectedSampleSignal NOTIFY selectedSampleChanged)
    Q_PROPERTY(QString selectedSampleLabel READ selectedSampleLabel NOTIFY selectedSampleChanged)

public:
    explicit Backend(bool autoScan = true, QObject *parent = nullptr);
    ~Backend() override;

    void setSessionPath(const QString &path) { m_model.setSessionPath(path); }
    QString sessionPath() const { return m_model.sessionPath(); }

    QVariantList networks() const;
    QVariantMap currentNetwork() const;
    QString status() const;
    bool scanning() const;

    QVariantList accessPoints() const;
    QVariantList samples() const;
    QVariantList heatmapPoints() const;

    int currentFloor() const;
    void setCurrentFloor(int f);
    bool showSimulation() const;
    void setShowSimulation(bool v);

    int floorCount() const { return m_model.building().floors; }
    double buildingWidth() const { return m_model.building().width; }
    double buildingDepth() const { return m_model.building().depth; }
    double floorHeight() const { return m_model.building().floorHeight; }
    double roofHeight() const { return m_model.building().roofHeight; }

    int selectedSampleSignal() const { return m_selectedSampleSignal; }
    QString selectedSampleLabel() const { return m_selectedSampleLabel; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void addSampleAt(double x, double y, int floor);
    Q_INVOKABLE void clearSamples();
    Q_INVOKABLE void setApPosition(int index, double x, double y, int floor);
    Q_INVOKABLE void selectSample(double x, double y, int floor);
    Q_INVOKABLE bool saveSession() const { return m_model.saveSession(); }
    Q_INVOKABLE bool loadSession() { return m_model.loadSession(); }
    Q_INVOKABLE bool resetSession();
    Q_INVOKABLE QString floorName(int floor) const;
    Q_INVOKABLE QString signalQuality(int dbm) const;
    Q_INVOKABLE QColor signalColor(int dbm) const;

signals:
    void networksChanged();
    void currentNetworkChanged();
    void statusChanged();
    void scanningChanged();
    void accessPointsChanged();
    void samplesChanged();
    void heatmapChanged();
    void currentFloorChanged();
    void showSimulationChanged();
    void selectedSampleChanged();

private:
    WifiScanner m_scanner;
    WifiModel m_model;
    int m_selectedSampleSignal = 0;
    QString m_selectedSampleLabel;
};
