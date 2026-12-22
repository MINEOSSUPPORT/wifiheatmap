#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QVariantList>

// Isometric 3D projection of the building, RF heatmap, access points and
// measured samples. Painted directly on a QQuickPaintedItem so it works on
// Wayland, X11 and purely software-rendered offscreen setups alike.
class CoverageView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList heatmapPoints READ heatmapPoints WRITE setHeatmapPoints NOTIFY heatmapPointsChanged)
    Q_PROPERTY(QVariantList accessPoints READ accessPoints WRITE setAccessPoints NOTIFY accessPointsChanged)
    Q_PROPERTY(QVariantList samples READ samples WRITE setSamples NOTIFY samplesChanged)
    Q_PROPERTY(int currentFloor READ currentFloor WRITE setCurrentFloor NOTIFY currentFloorChanged)
    Q_PROPERTY(int floorCount READ floorCount WRITE setFloorCount NOTIFY floorCountChanged)
    Q_PROPERTY(double buildingWidth READ buildingWidth WRITE setBuildingWidth NOTIFY buildingWidthChanged)
    Q_PROPERTY(double buildingDepth READ buildingDepth WRITE setBuildingDepth NOTIFY buildingDepthChanged)
    Q_PROPERTY(double floorHeight READ floorHeight WRITE setFloorHeight NOTIFY floorHeightChanged)
    Q_PROPERTY(double roofHeight READ roofHeight WRITE setRoofHeight NOTIFY roofHeightChanged)
    Q_PROPERTY(double yaw READ yaw WRITE setYaw NOTIFY yawChanged)
    Q_PROPERTY(double pitch READ pitch WRITE setPitch NOTIFY pitchChanged)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY accentChanged)
    Q_PROPERTY(QColor background READ background WRITE setBackground NOTIFY backgroundChanged)
    Q_PROPERTY(QColor panelColor READ panelColor WRITE setPanelColor NOTIFY panelColorChanged)
    Q_PROPERTY(QColor wallColor READ wallColor WRITE setWallColor NOTIFY wallColorChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged)

public:
    explicit CoverageView(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QVariantList heatmapPoints() const { return m_heatmapPoints; }
    void setHeatmapPoints(const QVariantList &v);
    QVariantList accessPoints() const { return m_accessPoints; }
    void setAccessPoints(const QVariantList &v);
    QVariantList samples() const { return m_samples; }
    void setSamples(const QVariantList &v);
    int currentFloor() const { return m_currentFloor; }
    void setCurrentFloor(int v);
    int floorCount() const { return m_floorCount; }
    void setFloorCount(int v);
    double buildingWidth() const { return m_buildingWidth; }
    void setBuildingWidth(double v);
    double buildingDepth() const { return m_buildingDepth; }
    void setBuildingDepth(double v);
    double floorHeight() const { return m_floorHeight; }
    void setFloorHeight(double v);
    double roofHeight() const { return m_roofHeight; }
    void setRoofHeight(double v);
    double yaw() const { return m_yaw; }
    void setYaw(double v);
    double pitch() const { return m_pitch; }
    void setPitch(double v);
    double zoom() const { return m_zoom; }
    void setZoom(double v);
    QColor accent() const { return m_accent; }
    void setAccent(const QColor &v);
    QColor background() const { return m_background; }
    void setBackground(const QColor &v);
    QColor panelColor() const { return m_panelColor; }
    void setPanelColor(const QColor &v);
    QColor wallColor() const { return m_wallColor; }
    void setWallColor(const QColor &v);
    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &v);

signals:
    void heatmapPointsChanged();
    void accessPointsChanged();
    void samplesChanged();
    void currentFloorChanged();
    void floorCountChanged();
    void buildingWidthChanged();
    void buildingDepthChanged();
    void floorHeightChanged();
    void roofHeightChanged();
    void yawChanged();
    void pitchChanged();
    void zoomChanged();
    void accentChanged();
    void backgroundChanged();
    void panelColorChanged();
    void wallColorChanged();
    void textColorChanged();

private:
    struct Point3 { double x, y, z; };
    QPointF project(const Point3 &p) const;
    double depth(const Point3 &p) const;

    QVariantList m_heatmapPoints, m_accessPoints, m_samples;
    int m_currentFloor = 0;
    int m_floorCount = 3;
    double m_buildingWidth = 10.0, m_buildingDepth = 10.0;
    double m_floorHeight = 2.5, m_roofHeight = 2.5;
    double m_yaw = 40.0, m_pitch = 28.0, m_zoom = 1.0;
    QColor m_accent = QColor(QStringLiteral("#4aa3ff"));
    QColor m_background = QColor(QStringLiteral("#1a1a1a"));
    QColor m_panelColor = QColor(QStringLiteral("#303030"));
    QColor m_wallColor = QColor(QStringLiteral("#8899aa"));
    QColor m_textColor = QColor(QStringLiteral("#dddddd"));
};
