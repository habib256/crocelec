#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Construit les paquets Linux (.deb, .tar.gz, .AppImage) dans dist/.
#   packaging/linux/construire.sh              PC x86_64, OpenGL
#   packaging/linux/construire.sh raspberry    Raspberry Pi 64 bits, OpenGL ES 2
# À lancer sur une Debian ou une Ubuntu de l'architecture visée, après
# dependances.sh. Un programme réclame au moins la glibc de la machine qui l'a
# construit : les paquets publiés passent par conteneur.sh, qui en fixe une ancienne.
set -euo pipefail
cd "$(dirname "$0")/../.."

plateforme="${1:-linux}"
arch=$(uname -m)
version=$(packaging/version.sh)
options=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCROCELEC_GLFW_EMBARQUE=ON
         "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc")
attendues='libc\.so|libm\.so|ld-linux'
case "$plateforme" in
    linux)
        # libGL.so.1 plutôt que libOpenGL.so.0, qui manque à bien des postes.
        options+=(-DOpenGL_GL_PREFERENCE=LEGACY)
        attendues+='|libGL\.so' ;;
    raspberry)
        # Les Pi 0 à 3 n'ont que l'OpenGL 2.1 et l'OpenGL ES 2, les Pi 4 et 5
        # davantage : OpenGL ES 2 convient à tous.
        [[ "$arch" == aarch64 ]] || { echo "Raspberry : à construire sur un système arm64 (ici $arch)" >&2; exit 1; }
        options+=(-DCROCELEC_GLES=ON)
        attendues+='|libGLESv2\.so|libEGL\.so' ;;
    *) echo "Usage : $0 [linux | raspberry]" >&2; exit 2 ;;
esac

# Partie exécutable des AppImage. Statique : la libfuse2, absente des systèmes
# récents, n'est pas nécessaire.
RUNTIME_VERSION=20251108
case "$arch" in
    x86_64)  runtime_sha256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d ;;
    aarch64) runtime_sha256=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 ;;
    *) echo "Architecture non prévue : $arch" >&2; exit 1 ;;
esac

build="build-$plateforme"
paquet="crocelec-$version-$plateforme-$arch"

[[ -f imgui/imgui.cpp ]] || ./setup_imgui.sh --sources-seules
cmake -S . -B "$build" "${options[@]}"
cmake --build "$build" --parallel "$(nproc)"
"$build/crocelec_tests"

# Toute autre bibliothèque manquerait un jour sur le poste d'un élève.
entetes=$(objdump -p "$build/crocelec")
inattendues=$(awk '/NEEDED/ {print $2}' <<<"$entetes" | grep -vE "^($attendues)" || true)
[[ -z "$inattendues" ]] || { echo "Dépendances inattendues : $inattendues" >&2; exit 1; }
echo "glibc minimale : $(grep -oE 'GLIBC_[0-9.]+' <<<"$entetes" | sort -V | tail -1)"

mkdir -p dist
rm -f "dist/$paquet".*

# ─── .deb et .tar.gz ──────────────────────────────────────────────────────
for format in DEB TGZ; do
    (cd "$build" && cpack -G "$format" -D CPACK_PACKAGE_FILE_NAME="$paquet" -B "$PWD/../dist")
done
rm -rf dist/_CPack_Packages

# ─── AppImage : le runtime, suivi du dossier compressé ────────────────────
appdir="$PWD/$build/AppDir"
rm -rf "$appdir"
DESTDIR="$appdir" cmake --install "$build" --strip >/dev/null
ln -s usr/bin/crocelec "$appdir/AppRun"
ln -s usr/share/applications/crocelec.desktop "$appdir/crocelec.desktop"
ln -s usr/share/icons/hicolor/scalable/apps/crocelec.svg "$appdir/crocelec.svg"
ln -s usr/share/icons/hicolor/256x256/apps/crocelec.png "$appdir/.DirIcon"

runtime="$build/runtime-$RUNTIME_VERSION-$arch"
if ! echo "$runtime_sha256  $runtime" | sha256sum --check --status 2>/dev/null; then
    curl -fsSL --retry 3 -o "$runtime" \
        "https://github.com/AppImage/type2-runtime/releases/download/$RUNTIME_VERSION/runtime-$arch"
    echo "$runtime_sha256  $runtime" | sha256sum --check
fi
mksquashfs "$appdir" "$build/AppDir.squashfs" -root-owned -noappend -no-progress -quiet
cat "$runtime" "$build/AppDir.squashfs" > "dist/$paquet.AppImage"
chmod +x "dist/$paquet.AppImage"

ls -l "dist/$paquet".*
