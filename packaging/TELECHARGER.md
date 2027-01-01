| Système | Fichier |
|---|---|
| macOS 10.15 et plus (Intel et Apple) | `macos-universal.dmg` |
| Windows 10 et 11 | `windows-x86_64.zip` ; `windows-aarch64.zip` pour un processeur ARM |
| Linux (Ubuntu 22.04, Debian 12 et plus récents) | `linux-x86_64.deb`, `.AppImage` ou `.tar.gz` |
| Raspberry Pi OS 12 et plus, 64 bits | `raspberry-aarch64.deb`, `.AppImage` ou `.tar.gz` |
| Android 5.0 et plus | `android-universal.apk` |
| Site à héberger soi-même | `web-wasm.zip` |

Sans rien installer : <https://habib256.github.io/crocelec/>

Ces programmes ne sont pas signés auprès d'Apple ni de Microsoft : le système
avertit au premier lancement. Pour macOS et Windows, la marche à suivre est dans le
fichier LISEZ-MOI joint au programme. Sous Linux, rendre l'AppImage exécutable, ou
installer le `.deb` par `sudo apt install ./<fichier>.deb`.
`SHA256SUMS.txt` permet de vérifier un téléchargement.
