#pragma once

#include <QtQml>
#include "coverageview.h"

inline void registerWifiHeatmapTypes() {
    qmlRegisterType<CoverageView>("WifiHeatmap", 1, 0, "CoverageView");
}
