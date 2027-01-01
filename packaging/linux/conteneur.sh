#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Construit puis essaie les paquets dans un conteneur Docker, comme la CI.
#   packaging/linux/conteneur.sh construire [linux | raspberry]
#   packaging/linux/conteneur.sh verifier   [linux | raspberry]
# L'image fixe la glibc minimale des paquets, donc les systèmes acceptés.
set -euo pipefail
cd "$(dirname "$0")/../.."

action="${1:-}"
plateforme="${2:-linux}"
case "$plateforme" in
    # glibc 2.35 : Ubuntu 22.04, Debian 12 et plus récents.
    linux)     systeme=linux/amd64
               image=ubuntu:jammy-20261214.1@sha256:f8094bc50f643efc04935a4bc01e4050c7e117cfaefc6653c8215aa876f7762f ;;
    # glibc 2.36 : Raspberry Pi OS 12 (bookworm) et plus récents.
    raspberry) systeme=linux/arm64
               image=debian:bookworm-20261218@sha256:b67460dbc208490b4a9bc304fbf64bdbba683ac535343686e2fe5639eeffd9e6 ;;
    *) action= ;;
esac
case "$action" in
    construire) commande="packaging/linux/dependances.sh $plateforme && packaging/linux/construire.sh $plateforme" ;;
    verifier)   commande="packaging/linux/verifier.sh $plateforme" ;;
    *) echo "Usage : $0 construire|verifier [linux | raspberry]" >&2; exit 2 ;;
esac

# Les fichiers produits reviennent à l'utilisateur et non à root, même en cas d'échec.
docker run --rm --platform "$systeme" -v "$PWD:/crocelec" -w /crocelec "$image" bash -c "
    trap 'chown -R $(id -u):$(id -g) dist build-$plateforme imgui 2>/dev/null || true' EXIT
    $commande"
