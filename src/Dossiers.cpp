// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Dossiers.cpp — dossier de réglages et dossier de travail, selon le système.
#include "Dossiers.h"

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace croc {
namespace {

bool dossierChoisi = false;

#if defined(_WIN32)

fs::path dossierConnu(REFKNOWNFOLDERID id)
{
    PWSTR p = nullptr;
    fs::path r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) r = p;
    CoTaskMemFree(p);
    return r;
}
fs::path dossierReglages()
{
    const fs::path r = dossierConnu(FOLDERID_RoamingAppData);
    return r.empty() ? r : r / "CrocElec";
}
fs::path documents() { return dossierConnu(FOLDERID_Documents); }

// À côté du programme, ce n'est pas un choix de l'élève : c'est un double-clic.
// Depuis un ZIP non extrait, Windows effacerait même ce dossier après coup.
bool convient(const fs::path& d)
{
    wchar_t exe[32768];
    const DWORD n = GetModuleFileNameW(nullptr, exe, 32768);
    std::error_code e;
    const bool aCote = n > 0 && n < 32768 && fs::equivalent(d, fs::path(exe).parent_path(), e);
    const fs::path systeme = dossierConnu(FOLDERID_System);
    return !aCote && !(!systeme.empty() && fs::equivalent(d, systeme, e));
}

#else

fs::path personnel()
{
    const char* d = std::getenv("HOME");
    return d ? fs::path(d) : fs::path();
}
fs::path dossierReglages()
{
#if defined(__APPLE__)
    const fs::path d = personnel();
    return d.empty() ? d : d / "Library" / "Application Support" / "CrocElec";
#else
    const char* x = std::getenv("XDG_CONFIG_HOME");
    if (x && x[0] == '/') return fs::path(x) / "crocelec";
    const fs::path d = personnel();
    return d.empty() ? d : d / ".config" / "crocelec";
#endif
}
fs::path documents()
{
    std::error_code e;
    const fs::path d = personnel();
    return fs::is_directory(d / "Documents", e) ? d / "Documents" : d;
}
bool convient(const fs::path& d) { return d != d.root_path() && access(d.c_str(), W_OK) == 0; }

#endif

} // namespace

std::string fichierReglages(const char* nom)
{
    std::error_code e;
    if (fs::exists(nom, e)) return nom;
    const fs::path d = dossierReglages();
    if (d.empty()) return nom;
    fs::create_directories(d, e);
    return fs::is_directory(d, e) ? (d / nom).u8string() : std::string(nom);   // UTF-8 : ce qu'attend ImGui
}

void choisirDossierDeTravail(std::string& fichierDonne)
{
    std::error_code e;
    const fs::path ici = fs::current_path(e);
    if (!e && convient(ici)) return;
    const fs::path la = documents();
    if (la.empty()) return;
    if (!fichierDonne.empty() && !e) {
        const fs::path absolu = fs::absolute(fichierDonne, e);
        try { if (!e) fichierDonne = absolu.string(); }
        catch (const std::exception&) { return; }     // vieux Windows, nom hors de sa page de code
    }
    fs::current_path(la, e);
    dossierChoisi = !e;
}

std::string cheminAffiche(const std::string& chemin)
{
    if (!dossierChoisi) return chemin;
    std::error_code e;
    const fs::path absolu = fs::absolute(chemin, e);
    return e ? chemin : absolu.u8string();
}

} // namespace croc
