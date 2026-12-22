#!/usr/bin/env bash
# Build a portable x86_64 AppImage from the CMake install tree.
# Needs: appimagetool (or APPIMAGETOOL env var), squashfs-tools, ldd, cp.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/dist"
APPDIR="$OUT/WiFiHeatmap.AppDir"
APPIMAGETOOL="${APPIMAGETOOL:-/tmp/opencode/squashfs-root/AppRun}"

rm -rf "$APPDIR" "$OUT/wifiheatmap-x86_64.AppImage"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" "$APPDIR/usr/lib/qt6/plugins" "$APPDIR/usr/lib/qml"

# 1. Install binary/desktop/icon into the AppDir
cmake --install "$ROOT/build" --prefix "$APPDIR/usr" >/dev/null
cp "$APPDIR/usr/share/applications/wifiheatmap.desktop" "$APPDIR/wifiheatmap.desktop"
cp "$APPDIR/usr/share/icons/hicolor/scalable/apps/wifiheatmap.svg" "$APPDIR/wifiheatmap.svg"
cp "$APPDIR/wifiheatmap.svg" "$APPDIR/.DirIcon"

# 2. Bundle shared libraries needed by the app (excluding host-provided glibc/GL stack)
EXCLUDE='^(libc\.so|libm\.so|libpthread\.so|libdl\.so|librt\.so|libresolv\.so|libnsl\.so|ld-linux|linux-vdso|libGL\.so|libGLX\.so|libGLdispatch\.so|libOpenGL\.so|libEGL\.so|libgbm\.so|libdrm\.so|libX11\.so|libxcb\.so|libwayland|libgssapi|libkrb5|libsystemd\.so|libdbus-1\.so|libglib-2\.0\.so|libfontconfig\.so|libfreetype\.so|libharfbuzz\.so|libxkbcommon\.so|libpng16\.so|libz\.so|libbrotli|libproxy\.so)'
collect() {
    local target="$1"
    local line lib path
    while read -r line; do
        if [[ "$line" =~ =\>[[:space:]]+(/[^[:space:]]+) ]]; then
            path="${BASH_REMATCH[1]}"
        elif [[ "$line" =~ ^[[:space:]]+(/[^[:space:]]+) ]]; then
            continue
        else
            continue
        fi
        lib="$(basename "$path")"
        [[ "$lib" =~ $EXCLUDE ]] && continue
        [[ -e "$APPDIR/usr/lib/$lib" ]] && continue
        cp -L "$path" "$APPDIR/usr/lib/$lib"
    done < <(ldd "$target" 2>/dev/null)
}
collect "$APPDIR/usr/bin/wifiheatmap"
for lib in "$APPDIR"/usr/lib/*.so*; do
    [[ -f "$lib" ]] && collect "$lib"
done

# 3. Bundle Qt plugins (platforms, styles, iconengine, imageformats, wayland helpers)
for p in platforms styles imageformats iconengines platformthemes xcbglintegrations \
         wayland-shell-integration wayland-graphics-integration-client; do
    if [[ -d "/usr/lib/qt6/plugins/$p" ]]; then
        mkdir -p "$APPDIR/usr/lib/qt6/plugins/$p"
        cp -a "/usr/lib/qt6/plugins/$p/." "$APPDIR/usr/lib/qt6/plugins/$p/"
    fi
done
for plug in "$APPDIR"/usr/lib/qt6/plugins/*/*.so; do
    collect "$plug"
done

# 4. Bundle QML imports used by Main.qml
for mod in builtins.qmltypes jsroot.qmltypes QtCore QtQml QtQuick; do
    cp -a "/usr/lib/qt6/qml/$mod" "$APPDIR/usr/lib/qml/"
done

# 5. AppRun launcher
cat > "$APPDIR/AppRun" <<'SH'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "$0")")"
export APPDIR="$HERE"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/usr/lib/qt6/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$HERE/usr/lib/qt6/plugins/platforms"
export QML2_IMPORT_PATH="$HERE/usr/lib/qml"
export QML_IMPORT_PATH="$HERE/usr/lib/qml"
export QT_QUICK_CONTROLS_STYLE=Material
exec "$HERE/usr/bin/wifiheatmap" "$@"
SH
chmod +x "$APPDIR/AppRun"

# 6. Build AppImage
ARCH=x86_64 "$APPIMAGETOOL" "$APPDIR" "$OUT/wifiheatmap-x86_64.AppImage"
echo "Built: $OUT/wifiheatmap-x86_64.AppImage"
