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

extern "C" EMSCRIPTEN_KEEPALIVE void croc_fichier_recu(const char* nom, const char* contenu)
{
    nomRecu = nom;
    contenuRecu = contenu;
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

EM_JS(char*, js_demander_nom, (const char* propose), {
    return stringToNewUTF8(window.prompt("Nom du fichier :", UTF8ToString(propose)) || "");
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
            var texte = fichier.size > 1048576 ? "" : lecteur.result;
            var n = stringToNewUTF8(fichier.name);
            var c = stringToNewUTF8(texte);
            _croc_fichier_recu(n, c);
            _free(n);
            _free(c);
        };
        lecteur.readAsText(fichier.size > 1048576 ? new Blob([]) : fichier);
    };
    champ.click();
});

namespace croc::web {

void telecharger(const std::string& nom, const std::string& contenu, const char* typeMime)
{
    js_telecharger(nom.c_str(), contenu.c_str(), typeMime);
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

std::string demanderNom(const std::string& propose) { return prendre(js_demander_nom(propose.c_str())); }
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
