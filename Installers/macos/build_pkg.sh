#!/bin/bash
# Lovebox Audio - macOS installer (.pkg). Run on a Mac (GitHub Actions macos runner).
# Usage: build_pkg.sh <PluginId> "<DisplayName>" "<Product>" <Version> <ArtefactsReleaseDir> <OutDir>
set -euo pipefail
ID="$1"; NAME="$2"; PRODUCT="$3"; VERSION="$4"; ART="$5"; OUT="$6"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
ROOT="$WORK/root"
IDENT="com.loveboxaudio.$(echo "$ID" | tr 'A-Z' 'a-z')"

mkdir -p "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components" "$ROOT/Applications" "$OUT"
cp -R "$ART/VST3/$PRODUCT.vst3"        "$ROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/AU/$PRODUCT.component"     "$ROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/Standalone/$PRODUCT.app"   "$ROOT/Applications/"

# ad-hoc signature (Apple Silicon refuses to load completely unsigned code)
for b in "$ROOT/Library/Audio/Plug-Ins/VST3/$PRODUCT.vst3" \
         "$ROOT/Library/Audio/Plug-Ins/Components/$PRODUCT.component" \
         "$ROOT/Applications/$PRODUCT.app"; do
  codesign --force --deep -s - "$b"
done

# do not let Installer relocate the bundles to an old copy somewhere else
pkgbuild --analyze --root "$ROOT" "$WORK/components.plist" >/dev/null
N=$(plutil -p "$WORK/components.plist" | grep -c BundleIsRelocatable || true)
for ((i=0; i<N; i++)); do
  /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/components.plist"
done

pkgbuild --root "$ROOT" --component-plist "$WORK/components.plist" \
         --identifier "$IDENT" --version "$VERSION" --install-location / \
         "$WORK/component.pkg"

mkdir -p "$WORK/resources"
sed "s/@NAME@/$NAME/g" "$HERE/welcome.html"    > "$WORK/resources/welcome.html"
sed -e "s/@NAME@/$NAME/g" -e "s/@PRODUCT@/$PRODUCT/g" "$HERE/conclusion.html" > "$WORK/resources/conclusion.html"
sed -e "s/@NAME@/$NAME/g" -e "s/@IDENT@/$IDENT/g" -e "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"

productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
             --package-path "$WORK" "$OUT/Install $NAME.pkg"
echo "Built: $OUT/Install $NAME.pkg"
