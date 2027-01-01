// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Web.h"

#include <emscripten.h>

#include <cstdlib>

namespace {

bool        recu = false;
std::string nomRecu;
std::string contenuRecu;

bool              pince = false;
croc::web::Pince  geste;

} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void croc_fichier_recu(const char* nom, const char* contenu, int taille)
{
    nomRecu = nom;
    contenuRecu.assign(contenu, taille);
    recu = true;
}

// Appelée par web/page.html ; les gestes se cumulent entre deux images.
extern "C" EMSCRIPTEN_KEEPALIVE void croc_pincement(float facteur, float x, float y, float dx, float dy)
{
    if (!pince) geste = croc::web::Pince{};
    pince = true;
    geste.facteur *= facteur;
    geste.x = x;
    geste.y = y;
    geste.dx += dx;
    geste.dy += dy;
}

EM_JS(void, js_demander, (const char* cle, const char* question, const char* valeur, int nombre), {
    window["crocDemander"](UTF8ToString(cle), UTF8ToString(question), UTF8ToString(valeur), !!nombre);
});

EM_JS(int, js_reponse_prete, (), { return window["crocReponse"] ? 1 : 0; });

// Rend "=réponse" si elle est destinée à cette clé, "" sinon.
EM_JS(char*, js_reponse, (const char* cle), {
    var r = window["crocReponse"];
    if (!r || r["cle"] !== UTF8ToString(cle)) return stringToNewUTF8("");
    window["crocReponse"] = null;
    return stringToNewUTF8("=" + r["valeur"]);
});

EM_JS(int, js_tactile, (), { return window["crocTactile"] ? 1 : 0; });

// Le moteur d'ImGui relit l'état de WebGL avant chaque image pour le remettre
// après. Chaque lecture attend la puce graphique : 64 % du temps de calcul sur
// une Galaxy Tab A. Nous sommes seuls à dessiner et cet état est toujours le
// même au début d'une image : une seule lecture suffit.
EM_JS(void, js_memoriser_etat, (), {
    var gl = GLctx;
    var lire = gl["getParameter"].bind(gl);
    var memoire = {};
    gl["getParameter"] = function(nom) {
        if (!(nom in memoire)) memoire[nom] = lire(nom);
        return memoire[nom];
    };
});

// Le stockage peut être interdit (navigation privée) : on s'en passe alors.
EM_JS(void, js_ecrire_secours, (const char* texte), {
    try {
        var t = UTF8ToString(texte);
        if (t) window["localStorage"].setItem("crocelec-secours", t);
        else window["localStorage"].removeItem("crocelec-secours");
    } catch (e) {}
});

EM_JS(char*, js_lire_secours, (), {
    var t = "";
    try { t = window["localStorage"].getItem("crocelec-secours") || ""; } catch (e) {}
    return stringToNewUTF8(t);
});

EM_JS(void, js_telecharger, (const char* nom, const char* contenu, const char* type), {
    var blob = new Blob([UTF8ToString(contenu)], { type: UTF8ToString(type) });
    var lien = document.createElement('a');
    lien.href = URL.createObjectURL(blob);
    lien.download = UTF8ToString(nom);
    document.body.appendChild(lien);
    lien.click();
    document.body.removeChild(lien);
    setTimeout(function() { URL.revokeObjectURL(lien.href); }, 10000);
});

EM_JS(void, js_telecharger_octets, (const char* nom, const char* octets, int taille, const char* type), {
    var blob = new Blob([HEAPU8.slice(octets, octets + taille)], { type: UTF8ToString(type) });
    var lien = document.createElement('a');
    lien.href = URL.createObjectURL(blob);
    lien.download = UTF8ToString(nom);
    document.body.appendChild(lien);
    lien.click();
    document.body.removeChild(lien);
    setTimeout(function() { URL.revokeObjectURL(lien.href); }, 10000);
});

EM_JS(void, js_demander_fichier, (), {
    var champ = document.createElement('input');
    champ.type = 'file';
    // Pas de filtre « .croc » : Android ne connaît pas cette extension et
    // griserait tous les fichiers.
    champ.onchange = function() {
        var fichier = champ.files[0];
        if (!fichier) return;
        var lecteur = new FileReader();
        lecteur.onload = function() {
            // Un montage pèse quelques kilo-octets. Au-delà de 1 Mo, l'élève
            // s'est trompé de fichier : on transmet du vide, refusé proprement.
            var octets = new Uint8Array(lecteur.result);
            var n = stringToNewUTF8(fichier.name);
            var c = _malloc(octets.length + 1);
            HEAPU8.set(octets, c);
            _croc_fichier_recu(n, c, octets.length);
            _free(n);
            _free(c);
        };
        lecteur.readAsArrayBuffer(fichier.size > 1048576 ? new Blob([]) : fichier);
    };
    champ.click();
});

namespace croc::web {

bool telecharger(const std::string& nom, const std::string& contenu, const char* typeMime)
{
    js_telecharger(nom.c_str(), contenu.c_str(), typeMime);
    return true;
}

void telechargerOctets(const std::string& nom, const std::string& octets, const char* typeMime)
{
    js_telecharger_octets(nom.c_str(), octets.data(), (int)octets.size(), typeMime);
}

void demanderFichier() { js_demander_fichier(); }

bool fichierRecu(std::string& nom, std::string& contenu)
{
    if (!recu) return false;
    recu = false;
    nom.swap(nomRecu);
    contenu.swap(contenuRecu);
    return true;
}

static std::string prendre(char* c)
{
    std::string s(c);
    std::free(c);
    return s;
}

void demander(const std::string& cle, const std::string& question, const std::string& valeur, bool nombre)
{
    js_demander(cle.c_str(), question.c_str(), valeur.c_str(), nombre);
}

bool reponse(const std::string& cle, std::string& valeur)
{
    if (!js_reponse_prete()) return false;
    const std::string r = prendre(js_reponse(cle.c_str()));
    if (r.empty()) return false;
    valeur = r.substr(1);
    return true;
}

bool tactile() { return js_tactile() != 0; }
void preparerAffichage() { js_memoriser_etat(); }
bool gesteEnAttente() { return pince || !nomRecu.empty() || js_reponse_prete(); }

void        ecrireSecours(const std::string& texte) { js_ecrire_secours(texte.c_str()); }
std::string lireSecours() { return prendre(js_lire_secours()); }

bool pincement(Pince& p)
{
    if (!pince) return false;
    pince = false;
    p = geste;
    return true;
}

} // namespace croc::web
