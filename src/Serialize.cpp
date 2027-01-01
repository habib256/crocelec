// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Serialize.h"

#include "Circuit.h"
#include "Ckt.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace croc {
namespace {

// Le nom du dipôle est écrit en dernier et peut contenir des espaces ; tout le
// reste est numérique, ce qui rend le format lisible d'un coup d'œil :
//
//   dipole 3 10 0 10 3 6 0.6 1 0 L1
//          ^  ^-- a --^ ^- b -^ ^ valeurs ^ ^état^ nom
//          type
//
// Un boîtier a une ligne de plus : son modèle, les deux coins de son dessin, puis
// ses bornes. Dans un nom, « \\n » est un passage à la ligne.
const char* kEntete = "crocelec 2";

std::string surUneLigne(const std::string& s)
{
    std::string r;
    for (char c : s) { if (c == '\n') r += "\\n"; else if (c == '\\') r += "\\\\"; else r += c; }
    if (!r.empty() && r[0] == ' ') r.insert(0, "\\");        // sinon l'espace de tête serait sauté à la relecture
    return r;
}

std::string surPlusieurs(const std::string& s)
{
    std::string r;
    for (std::size_t k = 0; k < s.size(); ++k) {
        if (s[k] == '\\' && k + 1 < s.size()) r += s[++k] == 'n' ? '\n' : s[k];
        else r += s[k];
    }
    return r;
}

// L'écriture la plus courte qui se relit à l'identique : « 0.6 » reste 0.6,
// et 1234567.8 n'est pas arrondi.
std::string exact(double v)
{
    char b[40];
    for (int chiffres = 6; chiffres <= 17; ++chiffres) {
        std::snprintf(b, sizeof b, "%.*g", chiffres, v);
        if (std::strtod(b, nullptr) == v) break;
    }
    return b;
}

} // namespace

std::string versTexte(const Circuit& c)
{
    std::ostringstream f;
    f << kEntete << "\n";
    f << "# montage CrocElec — " << c.elems.size() << " dipôle(s)\n";
    if (c.finesse != 1) f << "grille " << c.finesse << '\n';
    for (const Elem& e : c.elems) {
        f << "dipole " << (int)e.kind << ' '
          << e.a.x << ' ' << e.a.y << ' ' << e.b.x << ' ' << e.b.y << ' '
          << exact(e.valeur) << ' ' << exact(e.valeur2) << ' '
          << (fermeAuRepos(e) ? 1 : 0) << ' ' << (e.grillee ? 1 : 0) << ' '
          << (int)e.mode << ' ' << (int)e.borne << ' ' << exact(e.calibre) << ' '
          << (e.nom.empty() ? "-" : surUneLigne(e.nom)) << '\n';
        if (e.kind != Kind::Boitier) continue;
        f << "boitier " << (int)e.modele << ' ' << e.coin1.x << ' ' << e.coin1.y << ' ' << e.coin2.x << ' ' << e.coin2.y << ' ' << e.pattes.size();
        for (Pt p : e.pattes) f << ' ' << p.x << ' ' << p.y;
        f << '\n';
        if (estMecanique(e)) f << "meca " << exact(e.x) << ' ' << exact(e.v) << ' ' << exact(e.x2) << ' ' << exact(e.v2) << ' ' << e.etat << '\n';
    }
    return f.str();
}

bool enregistrer(const Circuit& c, const std::string& chemin, std::string& erreur)
{
    std::ofstream f(chemin, std::ios::binary);   // pas de CRLF sous Windows : le même fichier partout
    if (!f) { erreur = "impossible d'écrire " + chemin; return false; }
    f << versTexte(c);
    f.flush();
    if (!f) { erreur = "écriture interrompue"; return false; }
    return true;
}

bool ouvrir(Circuit& c, const std::string& chemin, std::string& erreur)
{
    std::string note;
    return ouvrir(c, chemin, erreur, note);
}

bool depuisOctets(Circuit& c, const std::string& octets, std::string& erreur, std::string& note)
{
    note.clear();
    if (!estCkt(octets)) return depuisTexte(c, octets, erreur);
    RapportCkt r;
    if (!depuisCkt(c, octets, r, erreur)) return false;
    for (const std::string& s : r.nonSimules) note += (note.empty() ? "" : ", ") + s;
    if (!note.empty()) note = "Dessiné, mais non simulé par CrocElec : " + note + ".";
    return true;
}

bool ouvrir(Circuit& c, const std::string& chemin, std::string& erreur, std::string& note)
{
    std::ifstream f(chemin, std::ios::binary);
    if (!f) { erreur = "fichier introuvable : " + chemin; return false; }
    std::ostringstream texte;
    texte << f.rdbuf();
    return depuisOctets(c, texte.str(), erreur, note);
}

bool depuisTexte(Circuit& c, const std::string& texte, std::string& erreur)
{
    std::istringstream f(texte);
    std::string entete;
    std::getline(f, entete);
    if (entete.rfind("crocelec", 0) != 0) {
        erreur = "ce fichier n'est pas un montage CrocElec";
        return false;
    }
    // Les fichiers de la version 1 n'ont pas les réglages du multimètre : on
    // les relit sans rien perdre, c'est la compatibilité ascendante promise.
    const int version = (entete.size() > 9) ? std::atoi(entete.c_str() + 9) : 1;

    Circuit lu;
    std::string ligne;
    while (std::getline(f, ligne)) {
        if (ligne.empty() || ligne[0] == '#') continue;
        std::istringstream is(ligne);
        std::string mot;
        is >> mot;
        if (mot == "grille") {
            is >> lu.finesse;
            if (!is || lu.finesse < 1 || lu.finesse > 2) { erreur = "ligne illisible : " + ligne; return false; }
            continue;
        }
        if (mot == "boitier") {
            int modele = 0, n = 0;
            if (lu.elems.empty() || lu.elems.back().kind != Kind::Boitier) { erreur = "ligne illisible : " + ligne; return false; }
            Elem& e = lu.elems.back();
            is >> modele >> e.coin1.x >> e.coin1.y >> e.coin2.x >> e.coin2.y >> n;
            if (!is || modele < 0 || modele >= (int)Modele::COUNT || n < 0 || n > 64) { erreur = "ligne illisible : " + ligne; return false; }
            e.modele = (Modele)modele;
            e.b = Pt{e.a.x + 1, e.a.y};
            e.pattes.assign(n, Pt{});
            for (Pt& p : e.pattes) is >> p.x >> p.y;
            // Une masse ou une roue sans dents ferait diviser par zéro.
            if (estMecanique(e) && (!(e.valeur >= 0) || ((int)e.pattes.size() > 1 && e.modele <= Modele::Volant && !(e.valeur > 0)) || !(e.valeur < 1e9) ||
                                    ((e.modele == Modele::Engrenages || e.modele == Modele::Chaine || e.modele == Modele::Chariots) && !(e.valeur > 1e-6 && e.valeur2 > 1e-6 && e.valeur2 < 1e9))))
                { erreur = "ligne illisible : " + ligne; return false; }
            if (!is || !pattesCorrectes(e)) { erreur = "ligne illisible : " + ligne; return false; }
            continue;
        }
        if (mot == "meca") {
            if (lu.elems.empty() || !estMecanique(lu.elems.back())) { erreur = "ligne illisible : " + ligne; return false; }
            Elem& e = lu.elems.back();
            is >> e.x >> e.v >> e.x2 >> e.v2 >> e.etat;
            if (!is || e.etat < -1 || e.etat > 3) { erreur = "ligne illisible : " + ligne; return false; }
            continue;
        }
        if (mot != "dipole") continue;

        int type = 0, ferme = 1, grillee = 0;
        Elem e;
        is >> type >> e.a.x >> e.a.y >> e.b.x >> e.b.y >> e.valeur >> e.valeur2 >> ferme >> grillee;
        if (!is) { erreur = "ligne illisible : " + ligne; return false; }
        if (type < 0 || type >= (int)Kind::COUNT) { erreur = "dipôle inconnu dans le fichier"; return false; }

        if (version >= 2) {
            int mode = 0, borne = 0;
            double calibre = 20.0;
            is >> mode >> borne >> calibre;
            if (is) {
                if (mode < 0 || mode > 2 || borne < 0 || borne > 1 || !(calibre > 0)) {
                    erreur = "réglage de multimètre invalide : " + ligne;
                    return false;
                }
                e.mode = (ModeMultimetre)mode;
                e.borne = (BorneMultimetre)borne;
                e.calibre = calibre;
            }
        }
        e.kind = (Kind)type;
        e.ferme = (ferme != 0);
        e.ferme = fermeAuRepos(e);       // un poussoir s'ouvre toujours relâché
        e.grillee = (grillee != 0);
        std::getline(is >> std::ws, e.nom);
        if (e.nom == "-") e.nom.clear();
        e.nom = surPlusieurs(e.nom);
        lu.elems.push_back(e);
    }

    lu.construireNetlist();
    c = lu;
    return true;
}

} // namespace croc
