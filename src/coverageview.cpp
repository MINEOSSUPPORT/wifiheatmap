#include "coverageview.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>
#include <cmath>

CoverageView::CoverageView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    setAntialiasing(true);
}

void CoverageView::setHeatmapPoints(const QVariantList &v) {
    m_heatmapPoints = v;
    emit heatmapPointsChanged();
    update();
}
void CoverageView::setAccessPoints(const QVariantList &v) {
    m_accessPoints = v;
    emit accessPointsChanged();
    update();
}
void CoverageView::setSamples(const QVariantList &v) {
    m_samples = v;
    emit samplesChanged();
    update();
}
void CoverageView::setCurrentFloor(int v) {
    if (m_currentFloor == v) return;
    m_currentFloor = v;
    emit currentFloorChanged();
    update();
}
void CoverageView::setFloorCount(int v) {
    m_floorCount = qMax(1, v);
    emit floorCountChanged();
    update();
}
void CoverageView::setBuildingWidth(double v) {
    m_buildingWidth = qMax(1.0, v);
    emit buildingWidthChanged();
    update();
}
void CoverageView::setBuildingDepth(double v) {
    m_buildingDepth = qMax(1.0, v);
    emit buildingDepthChanged();
    update();
}
void CoverageView::setFloorHeight(double v) {
    m_floorHeight = qMax(0.5, v);
    emit floorHeightChanged();
    update();
}
void CoverageView::setRoofHeight(double v) {
    m_roofHeight = qMax(0.5, v);
    emit roofHeightChanged();
    update();
}
void CoverageView::setYaw(double v) {
    m_yaw = v;
    emit yawChanged();
    update();
}
void CoverageView::setPitch(double v) {
    m_pitch = qBound(8.0, v, 75.0);
    emit pitchChanged();
    update();
}
void CoverageView::setZoom(double v) {
    m_zoom = qBound(0.5, v, 3.0);
    emit zoomChanged();
    update();
}
void CoverageView::setAccent(const QColor &v) { m_accent = v; emit accentChanged(); update(); }
void CoverageView::setBackground(const QColor &v) { m_background = v; emit backgroundChanged(); update(); }
void CoverageView::setPanelColor(const QColor &v) { m_panelColor = v; emit panelColorChanged(); update(); }
void CoverageView::setWallColor(const QColor &v) { m_wallColor = v; emit wallColorChanged(); update(); }
void CoverageView::setTextColor(const QColor &v) { m_textColor = v; emit textColorChanged(); update(); }

QPointF CoverageView::project(const Point3 &p) const {
    // Rotate around Z (vertical in world coords: x,y ground; z up).
    const double a = m_yaw * M_PI / 180.0;
    const double rx = (p.x - m_buildingWidth / 2.0) * std::cos(a) - (p.y - m_buildingDepth / 2.0) * std::sin(a);
    const double ry = (p.x - m_buildingWidth / 2.0) * std::sin(a) + (p.y - m_buildingDepth / 2.0) * std::cos(a);
    const double b = m_pitch * M_PI / 180.0;
    const double screenX = rx;
    const double screenY = -p.z * std::cos(b) + ry * std::sin(b);
    const double span = std::max(m_buildingWidth, m_buildingDepth) * 1.5 + m_floorCount * m_floorHeight;
    const double scale = std::min(width(), height()) / span * m_zoom;
    return QPointF(width() / 2.0 + screenX * scale,
                   height() * 0.56 - screenY * scale);
}

double CoverageView::depth(const Point3 &p) const {
    const double a = m_yaw * M_PI / 180.0;
    return (p.x - m_buildingWidth / 2.0) * std::sin(a) + (p.y - m_buildingDepth / 2.0) * std::cos(a);
}

static QPolygonF quad(const QPointF &a, const QPointF &b, const QPointF &c, const QPointF &d) {
    QPolygonF poly;
    poly << a << b << c << d;
    return poly;
}

void CoverageView::paint(QPainter *p) {
    p->fillRect(0, 0, width(), height(), m_background);
    p->setRenderHint(QPainter::Antialiasing, true);

    const double W = m_buildingWidth;
    const double D = m_buildingDepth;
    const double H = m_floorHeight;
    const int floors = m_floorCount;

    auto pt = [this](double x, double y, double z) { return project({x, y, z}); };

    // Base shadow/ground plate
    QPolygonF ground = quad(pt(-0.6, -0.6, -0.1), pt(W + 0.6, -0.6, -0.1),
                            pt(W + 0.6, D + 0.6, -0.1), pt(-0.6, D + 0.6, -0.1));
    QColor groundFill = m_panelColor;
    groundFill.setAlpha(120);
    p->setPen(QPen(m_wallColor, 1.0));
    p->setBrush(groundFill);
    p->drawPolygon(ground);

    // Sort floor slabs back-to-front by their center depth
    struct Slab { int floor; double d; };
    QVector<Slab> slabs;
    for (int f = 0; f < floors; ++f) slabs.push_back({f, depth({W / 2, D / 2, f * H})});
    std::sort(slabs.begin(), slabs.end(), [](const Slab &a, const Slab &b) { return a.d < b.d; });

    for (const auto &s : slabs) {
        const int f = s.floor;
        const double z = f * H;
        const bool selected = (f == m_currentFloor);
        QPolygonF slab = quad(pt(0, 0, z), pt(W, 0, z), pt(W, D, z), pt(0, D, z));
        QColor fill = selected ? m_panelColor.lighter(130) : m_panelColor;
        fill.setAlpha(selected ? 220 : 90);
        p->setBrush(fill);
        p->setPen(QPen(selected ? m_accent : m_wallColor, selected ? 2.0 : 1.0));
        p->drawPolygon(slab);

        // Vertical walls (translucent)
        QColor wall = m_wallColor;
        wall.setAlpha(selected ? 55 : 30);
        p->setBrush(wall);
        p->setPen(QPen(m_wallColor, 0.8));
        p->drawPolygon(quad(pt(0, 0, z), pt(W, 0, z), pt(W, 0, z + H), pt(0, 0, z + H)));
        p->drawPolygon(quad(pt(0, D, z), pt(W, D, z), pt(W, D, z + H), pt(0, D, z + H)));
        p->drawPolygon(quad(pt(0, 0, z), pt(0, D, z), pt(0, D, z + H), pt(0, 0, z + H)));
        p->drawPolygon(quad(pt(W, 0, z), pt(W, D, z), pt(W, D, z + H), pt(W, 0, z + H)));

        // Floor label near front-left corner
        const QPointF lbl = pt(-0.9, -0.4, z + 0.2);
        p->setPen(selected ? m_accent : m_textColor);
        QFont fnt = p->font();
        fnt.setPixelSize(selected ? 13 : 11);
        fnt.setBold(selected);
        p->setFont(fnt);
        p->drawText(QRectF(lbl.x() - 45, lbl.y() - 10, 90, 20), Qt::AlignCenter, QString::number(f + 1));
    }

    // Saddle roof above top floor: two sloped planes along X ridge at y = D/2
    const double baseZ = floors * H;
    const double peakZ = baseZ + m_roofHeight;
    QColor roof = m_accent;
    roof.setAlpha(70);
    p->setBrush(roof);
    p->setPen(QPen(m_accent, 1.4));
    p->drawPolygon(quad(pt(0, 0, baseZ), pt(W, 0, baseZ), pt(W, D / 2, peakZ), pt(0, D / 2, peakZ)));
    QColor roof2 = m_accent.darker(130);
    roof2.setAlpha(70);
    p->setBrush(roof2);
    p->drawPolygon(quad(pt(0, D, baseZ), pt(W, D, baseZ), pt(W, D / 2, peakZ), pt(0, D / 2, peakZ)));
    // Gable triangles
    p->setBrush(QColor(roof));
    p->drawPolygon(QPolygonF({pt(0, 0, baseZ), pt(0, D / 2, peakZ), pt(0, D, baseZ)}));
    p->drawPolygon(QPolygonF({pt(W, 0, baseZ), pt(W, D / 2, peakZ), pt(W, D, baseZ)}));

    // Heatmap tiles for current floor, sorted back-to-front
    struct Tile { double d; QPolygonF poly; QColor color; };
    QVector<Tile> tiles;
    for (const auto &v : m_heatmapPoints) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("floor")).toInt() != m_currentFloor) continue;
        const double x = m.value(QStringLiteral("x")).toDouble();
        const double y = m.value(QStringLiteral("y")).toDouble();
        const double z = m_currentFloor * H + 0.03;
        const double step = 1.0;
        Tile t;
        t.d = depth({x + step / 2, y + step / 2, z});
        t.poly = quad(pt(x, y, z), pt(x + step, y, z), pt(x + step, y + step, z), pt(x, y + step, z));
        QColor c = QColor::fromRgbF(m.value(QStringLiteral("r")).toDouble(),
                                    m.value(QStringLiteral("g")).toDouble(),
                                    m.value(QStringLiteral("b")).toDouble());
        c.setAlphaF(0.78);
        t.color = c;
        tiles.push_back(t);
    }
    std::sort(tiles.begin(), tiles.end(), [](const Tile &a, const Tile &b) { return a.d < b.d; });
    for (const auto &t : tiles) {
        p->setPen(Qt::NoPen);
        p->setBrush(t.color);
        p->drawPolygon(t.poly);
    }

    // Measurement samples on current floor
    for (const auto &v : m_samples) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("floor")).toInt() != m_currentFloor) continue;
        const QPointF c = pt(m.value(QStringLiteral("x")).toDouble(),
                             m.value(QStringLiteral("y")).toDouble(),
                             m_currentFloor * H + 0.25);
        p->setPen(QPen(QColor(QStringLiteral("#222222")), 1.2));
        p->setBrush(QColor(QStringLiteral("#ffffff")));
        p->drawEllipse(c, 4.0, 4.0);
    }

    // Access points (all floors, with vertical drop line to floor slab)
    QFont fnt = p->font();
    fnt.setPixelSize(11);
    fnt.setBold(true);
    p->setFont(fnt);
    for (int i = 0; i < m_accessPoints.size(); ++i) {
        const QVariantMap m = m_accessPoints[i].toMap();
        const double x = m.value(QStringLiteral("x")).toDouble();
        const double y = m.value(QStringLiteral("y")).toDouble();
        const int f = m.value(QStringLiteral("floor")).toInt();
        const double z = f * H;
        const QPointF base = pt(x, y, z);
        const QPointF top = pt(x, y, z + 1.2);
        QColor col = (i == 0) ? m_accent : QColor(QStringLiteral("#b388ff"));
        p->setPen(QPen(col, 1.5, Qt::DashLine));
        p->drawLine(base, top);
        p->setPen(QPen(QColor(QStringLiteral("#ffffff")), 1.5));
        p->setBrush(col);
        p->drawEllipse(top, 7.0, 7.0);
        const QString label = m.value(QStringLiteral("ssid")).toString();
        const QFontMetrics fm(fnt);
        const QRectF tr(0, 0, fm.horizontalAdvance(label) + 14, 20);
        p->setPen(m_textColor);
        p->drawText(QRectF(top.x() + 10, top.y() - 10, tr.width(), tr.height()), Qt::AlignLeft | Qt::AlignVCenter, label);
    }
}
