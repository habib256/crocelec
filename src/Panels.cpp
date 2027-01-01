// Panels.cpp — Propriétés, Mesures, Lois, Journal, Bibliothèque.
//
// Le panneau Lois est le cœur pédagogique : il ne se contente pas d'afficher
// des nombres, il énonce la loi du programme et montre qu'elle est vérifiée
// sur le montage de l'élève (§ 6.5 du cahier des charges).
#include "App.h"
#include "Couleurs.h"
#include "Format.h"

#ifdef __EMSCRIPTEN__
#include "Web.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

namespace croc {
namespace {

const ImVec4 kVert  = ImVec4(0.09f, 0.45f, 0.32f, 1.0f);
const ImVec4 kRouge = ImVec4(0.72f, 0.19f, 0.12f, 1.0f);
const ImVec4 kGris  = ImVec4(0.45f, 0.48f, 0.52f, 1.0f);

bool proche(double a, double b, double tolerance)
{
    const double echelle = std::max({std::fabs(a), std::fabs(b), 1e-9});
    return std::fabs(a - b) <= tolerance * echelle;
}

// Les énoncés du panneau Lois sont des phrases entières : sans repli, la
// moitié disparaît dès que le panneau est un peu étroit.
void verdict(bool ok, const char* texteOk, const char* texteNon)
{
    ImGui::PushStyleColor(ImGuiCol_Text, ok ? kVert : kRouge);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(ok ? texteOk : texteNon);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// Ligne d'information qui se replie plutôt que de se faire couper.
void ligne(const char* format, ...) IM_FMTARGS(1);
void ligne(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextV(format, args);
    ImGui::PopTextWrapPos();
    va_end(args);
}

// Curseur et réglage à glisser, écrits avec une virgule. ImGui ne connaît que
// le point : on lui donne le texte déjà fait, et on arrondit nous-mêmes.
bool arrondir(double& valeur, float v, int dec)
{
    const double pas = std::pow(10.0, dec);
    valeur = std::round(v * pas) / pas;
    return true;
}

// Au doigt, un curseur ne permet pas de tomber juste : ce bouton ouvre le
// clavier de la tablette. Rien de plus à la souris, où Ctrl+clic suffit.
bool saisirAuDoigt(const char* nom, double& valeur, float mini, float maxi, int dec)
{
#ifdef __EMSCRIPTEN__
    if (!web::tactile()) return false;
    ImGui::SameLine();
    ImGui::PushID(nom);
    const bool clic = ImGui::SmallButton("123");
    ImGui::PopID();
    if (clic) web::demander(nom, std::string(nom) + " :", fmtCourt(valeur, dec), true);
    std::string texte;
    double lu = 0;
    if (!web::reponse(nom, texte) || !lireNombre(texte, lu)) return false;
    return arrondir(valeur, std::clamp((float)lu, mini, maxi), dec);
#else
    return false;
#endif
}

bool curseur(const char* nom, double& valeur, float mini, float maxi, int dec, const char* unite, bool log = false)
{
    float v = (float)valeur;
    const std::string texte = fmtCourt(valeur, dec) + " " + unite;
    const bool glisse = ImGui::SliderFloat(nom, &v, mini, maxi, texte.c_str(), log ? ImGuiSliderFlags_Logarithmic : 0) &&
                        arrondir(valeur, v, dec);
    return saisirAuDoigt(nom, valeur, mini, maxi, dec) || glisse;
}

bool glisseur(const char* nom, double& valeur, float mini, float maxi, int dec, const char* unite)
{
    float v = (float)valeur;
    const std::string texte = fmtCourt(valeur, dec) + " " + unite;
    const bool glisse = ImGui::DragFloat(nom, &v, 1.0f, mini, maxi, texte.c_str(), ImGuiSliderFlags_AlwaysClamp) &&
                        arrondir(valeur, v, dec);
    return saisirAuDoigt(nom, valeur, mini, maxi, dec) || glisse;
}

// ── Code couleurs (4e ch.9) ──────────────────────────────────────────────

ImU32 teinte(int chiffre)
{
    const unsigned t = teinteCouleur(chiffre);
    return IM_COL32(t >> 16 & 255, t >> 8 & 255, t & 255, 255);
}

// La résistance telle qu'on la tient en main. Un anneau se change en le
// cliquant ; le dernier (précision) est donné. Rend vrai si la valeur a changé.
bool codeCouleurs(double& ohms)
{
    Anneaux a = anneauxDe(ohms);
    const int nb = a.nb + 2;                       // chiffres, multiplicateur, précision
    const int precision = a.nb == 2 ? -1 : 1;      // or : 5 %, marron : 1 %
    const float em = ImGui::GetFontSize(), h = em * 2.4f, l = em * 14.0f;
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c1(o.x + em * 1.5f, o.y), c2(o.x + l - em * 1.5f, o.y + h);
    dl->AddLine(ImVec2(o.x, o.y + h * 0.5f), ImVec2(o.x + l, o.y + h * 0.5f), IM_COL32(140, 142, 148, 255), em * 0.16f);
    dl->AddRectFilled(c1, c2, IM_COL32(232, 214, 176, 255), em * 0.5f);
    dl->AddRect(c1, c2, IM_COL32(150, 130, 90, 255), em * 0.5f);

    bool change = false;
    for (int k = 0; k < nb; ++k) {
        const bool dernier = k == nb - 1;
        const int couleur = dernier ? precision : k < a.nb ? a.chiffre[k] : a.multiplicateur;
        const float x = dernier ? c2.x - em * 1.7f : c1.x + em * (0.7f + 1.75f * k);
        const ImVec2 p(x, o.y), q(x + em * 0.9f, o.y + h);
        ImGui::PushID(k);
        ImGui::SetCursorScreenPos(ImVec2(x - em * 0.4f, o.y));
        const bool clic = ImGui::InvisibleButton("anneau", ImVec2(em * 1.7f, h));      // plus large que l'anneau : au doigt
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", nomCouleur(couleur));
        dl->AddRectFilled(p, q, teinte(couleur));
        dl->AddRect(p, q, ImGui::IsItemHovered() && !dernier ? IM_COL32(20, 110, 200, 255) : IM_COL32(110, 95, 65, 255), 0, 0,
                    ImGui::IsItemHovered() && !dernier ? 3.0f : 1.0f);
        if (clic && !dernier) ImGui::OpenPopup("couleur");
        if (ImGui::BeginPopup("couleur")) {
            // Le premier chiffre n'est jamais 0 ; le multiplicateur s'arrête à 10 Mohm.
            const int debut = k == 0 ? 1 : k < a.nb ? 0 : -2, fin = k < a.nb ? 9 : 6;
            for (int v = debut; v <= fin; ++v) {
                ImGui::PushID(v);
                const ImVec2 s = ImGui::GetCursorScreenPos();
                const std::string nom = std::string("       ") + nomCouleur(v) + "  (" +
                                        (k < a.nb ? std::to_string(v) : "x " + fmtCourt(std::pow(10.0, v), 2)) + ")";
                if (ImGui::Selectable(nom.c_str(), v == couleur)) {
                    (k < a.nb ? a.chiffre[k] : a.multiplicateur) = v;
                    ohms = valeurDe(a);
                    change = true;
                }
                ImDrawList* pl = ImGui::GetWindowDrawList();
                pl->AddRectFilled(s, ImVec2(s.x + em * 1.4f, s.y + em), teinte(v));
                pl->AddRect(s, ImVec2(s.x + em * 1.4f, s.y + em), IM_COL32(110, 95, 65, 255));
                ImGui::PopID();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(l, h));

    std::string noms;
    for (int k = 0; k < a.nb; ++k) noms += std::string(nomCouleur(a.chiffre[k])) + ", ";
    noms += std::string(nomCouleur(a.multiplicateur)) + ", " + nomCouleur(precision);
    ligne("%s : %s à %s près", noms.c_str(), fmtResistance(valeurDe(a)).c_str(), a.nb == 2 ? "5 %" : "1 %");
    if (!a.exact) ImGui::TextDisabled("C'est la valeur la plus proche qui a un code.");
    return change;
}

} // namespace

// ── Propriétés ───────────────────────────────────────────────────────────

// Réglages du dipôle choisi : dans le panneau Propriétés, et dans la fenêtre
// qui s'ouvre quand on clique une valeur du schéma.
void contenuProprietes(App& app)
{
    if (app.selection < 0 || app.selection >= (int)app.circuit.elems.size()) {
        ImGui::TextDisabled("Aucun dipôle sélectionné.");
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Clique sur un dipôle du schéma pour régler sa valeur.");
        ImGui::PopTextWrapPos();
        return;
    }

    // Tout un glissement de curseur ne compte que pour une annulation.
    static bool dejaMemorise = false;
    const Circuit avant = app.circuit;

    Elem& e = app.circuit.elems[app.selection];
    if (e.kind == Kind::Boitier) ImGui::TextUnformatted(estDecor(e) && e.modele == Modele::Inerte ? e.nom.c_str() : nomModele(e.modele));
    else ImGui::Text("%s  —  %s", e.nom.c_str(), nomComposant(e.kind, variante(e)));
    if (!estAppareil(e.kind)) {      // sa face avant prend toute la place
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", aideComposant(e.kind, variante(e)));
        ImGui::PopTextWrapPos();
    }
    ImGui::Separator();

    bool change = false;
    switch (e.kind) {
    case Kind::Pile: {
        if (curseur("Tension", e.valeur, app.reglages.lycee ? -15.0f : 0.0f, 24.0f, 2, "V")) change = true;
        ImGui::TextDisabled("Piles usuelles :");
        static const std::vector<double> college = {1.5, 4.5, 6.0, 9.0, 12.0}, lycee = {0.0, 4.5, 6.0, 10.0, 12.0};
        for (double u : app.reglages.lycee ? lycee : college) {
            ImGui::SameLine();
            if (ImGui::SmallButton((fmtCourt(u, 1) + " V").c_str())) { e.valeur = u; change = true; }
        }
        if (curseur("Résistance interne", e.valeur2, 0.0f, 5.0f, 2, kOhm)) change = true;
        ImGui::TextDisabled("0 = pile idéale : les valeurs collent au calcul du cours.");
        break;
    }
    case Kind::Resistance: {
        const bool grandes = app.reglages.lycee || e.valeur > 100000.0;     // circuit RC : des mégohms
        if (grandes ? curseur("Résistance", e.valeur, 1.0f, 1e7f, 1, kOhm, true)
                    : glisseur("Résistance", e.valeur, 0.1f, 100000.0f, 1, kOhm)) change = true;
        static const std::vector<double> college = {10, 33, 82, 100, 270, 350, 1000};
        static const std::vector<double> lycee = {100, 1000, 10000, 100000, 1e6, 2e6, 5e6};
        for (double r : grandes ? lycee : college) {
            if (r != (grandes ? lycee : college)[0]) ImGui::SameLine(0.0f, 4.0f);
            const std::string lib = r >= 1e6 ? fmtCourt(r / 1e6, 1) + " M" : r >= 1e4 ? fmtCourt(r / 1e3, 1) + " k" : fmtCourt(r, 1);
            if (ImGui::SmallButton(lib.c_str())) { e.valeur = r; change = true; }
        }
        ImGui::Spacing();
        ImGui::TextDisabled("Code couleurs : clique un anneau pour le changer.");
        if (codeCouleurs(e.valeur)) change = true;
        break;
    }
    case Kind::Moteur: {
        if (glisseur("Résistance", e.valeur, 0.5f, 10000.0f, 1, kOhm)) change = true;
        const bool pourSecteur = moteurSecteur(e);
        if (ImGui::RadioButton("À courant continu (pile)", !pourSecteur)) { e.valeur2 = 0.0; change = pourSecteur || change; }
        if (ImGui::RadioButton("Pour le secteur (ventilateur)", pourSecteur)) { e.valeur2 = 1.0; change = !pourSecteur || change; }
        const bool secteur = surSecteur(app.circuit)[&e - app.circuit.elems.data()];
        const double vitesse = vitesseMoteur(e, secteur);
        if (vitesse != 0.0) {
            ligne(vitesse > 0 ? "Il tourne dans le sens des aiguilles d'une montre."
                              : "Il tourne dans le sens inverse des aiguilles d'une montre.");
            if (!secteur) ImGui::TextDisabled("Inverse le sens du courant : il tournera dans l'autre sens.");
        } else if (moteurInadapte(e, secteur)) {
            ligne(secteur ? "Il vibre sans tourner : le courant alternatif change de sens sans arrêt."
                          : "Il ne tourne pas : il lui faut le courant alternatif du secteur.");
        } else if (std::fabs(e.i) > 1e-5) {
            ligne("Tension trop faible : il ne démarre pas.");
        }
        break;
    }
    case Kind::Lampe: {
        // Échelle logarithmique : de la lampe de poche (6 V) à l'ampoule
        // de la maison (230 V / 60 W) sur le même curseur.
        if (curseur("Tension nominale", e.valeur, 1.0f, 230.0f, 1, "V", true)) change = true;
        if (curseur("Puissance nominale", e.valeur2, 0.05f, 100.0f, 2, "W", true)) change = true;
        ImGui::TextDisabled("Résistance nominale : %s", fmtResistance(e.valeur * e.valeur / std::max(1e-6, e.valeur2)).c_str());
        if (const double eclat = eclatLampe(e); eclat > 0.0) {
            if (eclat < 0.9)       ligne("Sous-tension : elle brille faiblement.");
            else if (eclat <= 1.1) ImGui::TextColored(kVert, "Tension adaptée : elle brille normalement.");
            else                   ImGui::TextColored(kRouge, "Surtension : elle brille trop, elle risque de griller.");
        }
        if (e.grillee) {
            ImGui::TextColored(kRouge, "Lampe grillée.");
            ImGui::SameLine();
            if (ImGui::SmallButton("Remplacer")) { e.grillee = false; change = true; }
        }
        break;
    }
    case Kind::Diode:
    case Kind::Del: {
        double milli = e.valeur2 * 1000.0;
        const bool led = e.kind == Kind::Del;
        if (curseur("Tension de seuil", e.valeur, led ? 1.5f : 0.2f, led ? 3.5f : 1.0f, 2, "V")) change = true;
        if (app.reglages.lycee && curseur("Température", e.calibre, 1.0f, 100.0f, 0, "°C")) change = true;
        if (!led) {
            if (e.grillee && ImGui::SmallButton("Remplacer la diode")) { e.grillee = false; change = true; }
            break;
        }
        if (curseur("Intensité maximale", milli, 5.0f, 100.0f, 0, "mA")) { e.valeur2 = milli / 1000.0; change = true; }
        if (e.grillee) {
            ImGui::TextColored(kRouge, "DEL grillée : il lui faut une résistance de protection.");
            if (ImGui::SmallButton("Remplacer")) { e.grillee = false; change = true; }
        }
        break;
    }
    case Kind::Prise: {
        ImGui::TextColored(kRouge, "230 V : danger de mort. Simulation seulement.");
        ImGui::Text("Tension : %s", fmtTension(e.valeur).c_str());
        ImGui::SameLine();
        // 220 V : la valeur des anciens énoncés (ventilateur du 3e ch.6).
        if (ImGui::SmallButton("230 V")) { e.valeur = 230.0; change = true; }
        ImGui::SameLine();
        if (ImGui::SmallButton("220 V")) { e.valeur = 220.0; change = true; }
        ImGui::Text("Disjoncteur : %s", fmtIntensite(e.valeur2).c_str());
        const double calibres[] = {2, 10, 16, 20, 32};
        for (double a : calibres) {
            ImGui::SameLine(0.0f, 4.0f);
            char lib[16];
            std::snprintf(lib, sizeof lib, "%g A", a);
            if (ImGui::SmallButton(lib)) { e.valeur2 = a; change = true; }
        }
        if (e.grillee) {
            ImGui::TextColored(kRouge, "Disjoncteur déclenché : plus rien n'est alimenté.");
            if (ImGui::SmallButton("Réarmer le disjoncteur")) { e.grillee = false; change = true; }
            ImGui::TextDisabled("Supprime d'abord la cause (court-circuit, appareil de trop).");
        }
        break;
    }
    case Kind::Fusible: {
        if (curseur("Intensité maximale", e.valeur, 0.05f, 20.0f, 2, "A", true)) change = true;
        const double usuels[] = {0.1, 0.5, 1, 5, 10};
        for (double a : usuels) {
            ImGui::SameLine(0.0f, 4.0f);
            if (ImGui::SmallButton(fmtIntensite(a).c_str())) { e.valeur = a; change = true; }
        }
        if (e.grillee) {
            ImGui::TextColored(kRouge, "Fusible fondu : le circuit est ouvert.");
            if (ImGui::SmallButton("Remplacer le fusible")) { e.grillee = false; change = true; }
        }
        break;
    }
    case Kind::Materiau: {
        int index = (int)e.valeur;
        for (int k = 0; k < nbMateriaux(); ++k) {
            if (k) ImGui::SameLine();
            if (ImGui::RadioButton(nomMateriau(k), &index, k)) { e.valeur = k; change = true; }
        }
        // Le verdict n'est affiché qu'une fois le circuit alimenté : c'est
        // la lampe (ou l'ampèremètre) qui doit répondre, pas le logiciel.
        if (app.diag.boucleFermee || std::fabs(e.u) > 1e-3) {
            if (estConducteur(index))
                ImGui::TextColored(kVert, "Matériau %s : le courant passe, c'est un conducteur électrique.", nomMateriau(index));
            else
                ImGui::TextColored(kRouge, "Matériau %s : le courant ne passe pas, c'est un isolant électrique.", nomMateriau(index));
        } else {
            ImGui::TextDisabled("Place-le dans un circuit alimenté pour le tester.");
        }
        break;
    }
    case Kind::Interrupteur: {
        int sorte = variante(e);
        for (int k = 0; k < 3; ++k)
            if (ImGui::RadioButton(nomComposant(e.kind, k), &sorte, k)) {
                e.valeur2 = k;
                e.ferme = (k == 2);
                change = true;
            }
        if (estPoussoir(e)) break;
        if (ImGui::Checkbox("Fermé", &e.ferme)) change = true;
        ImGui::TextDisabled(e.ferme ? "Circuit fermé : le courant peut circuler."
                                    : "Circuit ouvert : aucun courant ne circule.");
        break;
    }
    case Kind::Condensateur: {
        double micro = e.valeur * 1e6;
        bool neuf = curseur("Capacité", micro, 0.1f, 10000.0f, 1, "µF", true);
        const double usuelles[] = {1, 4, 10, 100, 1000};
        for (double c : usuelles) {
            if (c != usuelles[0]) ImGui::SameLine(0.0f, 4.0f);
            if (ImGui::SmallButton(fmtCourt(c, 0).c_str())) { micro = c; neuf = true; }
        }
        if (neuf) {
            // Changer de capacité, c'est changer de composant : le nouveau est vide.
            e.valeur = micro / 1e6;
            e.uC = 0;
            app.effacerCourbe();
            change = true;
        }
        if (ImGui::Button("Décharger")) { e.uC = 0; app.recalculer(); }
        break;
    }
    case Kind::Bobine: {
        double milli = e.valeur * 1000.0;
        if (curseur("Inductance", milli, 1.0f, 10000.0f, 1, "mH", true)) { e.valeur = milli / 1000.0; change = true; }
        if (curseur("Résistance", e.valeur2, 0.0f, 100.0f, 1, kOhm)) change = true;
        ImGui::TextDisabled("Une bobine réelle a toujours une petite résistance.");
        break;
    }
    case Kind::Gbf: {
        int forme = formeGbf(e);
        const char* formes[] = {"sinus", "carré", "triangle"};
        for (int k = 1; k <= 3; ++k) {
            if (k > 1) ImGui::SameLine();
            if (ImGui::RadioButton(formes[k - 1], &forme, k)) { e.calibre = k; change = true; }
        }
        if (app.reglages.lycee) { ImGui::SameLine(); if (ImGui::RadioButton("voix", &forme, 4)) { e.calibre = 4; change = true; } }
        if (curseur("Amplitude", e.valeur, 0.0f, 20.0f, 1, "V")) change = true;
        if (curseur("Fréquence", e.valeur2, 0.1f, 10000.0f, 1, "Hz", true)) change = true;
        ImGui::TextDisabled("U et I affichés sont ceux de l'instant.");
        break;
    }
    case Kind::Potentiometre: {
        double pourcent = e.valeur2 * 100.0;
        if (curseur("Curseur", pourcent, 0.0f, 100.0f, 1, "%%")) { e.valeur2 = pourcent / 100.0; change = true; }
        if (curseur("Résistance totale", e.valeur, 10.0f, 1e6f, 0, kOhm, true)) change = true;
        break;
    }
    case Kind::Thermistance:
        if (curseur("Température", e.valeur2, -20.0f, 120.0f, 0, "°C")) change = true;
        if (curseur("Résistance à 25 °C", e.valeur, 100.0f, 1e5f, 0, kOhm, true)) change = true;
        break;
    case Kind::Photoresistance:
        if (curseur("Éclairement", e.valeur2, 0.0f, 100.0f, 0, "%%")) change = true;
        if (ImGui::SmallButton("Obscurité")) { e.valeur2 = 0; change = true; }
        ImGui::SameLine();
        if (ImGui::SmallButton("Pleine lumière")) { e.valeur2 = 100; change = true; }
        if (curseur("Résistance éclairée", e.valeur, 50.0f, 1e4f, 0, kOhm, true)) change = true;
        break;
    case Kind::Buzzer:
        if (curseur("Résistance", e.valeur, 50.0f, 5000.0f, 0, kOhm, true)) change = true;
        ImGui::TextDisabled(e.allume ? "Il sonne." : "Il ne sonne pas : il lui faut au moins 2 V.");
        break;
    case Kind::Boitier: {
        switch (e.modele) {
        case Modele::Source: if (curseur("Tension", e.valeur, std::min(-15.0f, (float)e.valeur), std::max(24.0f, (float)e.valeur), 2, "V")) change = true; break;
        case Modele::Horloge:
            if (curseur("Niveau haut", e.valeur, 1.0f, 15.0f, 1, "V")) change = true;
            if (curseur("Fréquence", e.valeur2, 0.1f, 1000.0f, 1, "Hz", true)) change = true;
            break;
        case Modele::Relais:
            if (curseur("Résistance de la bobine", e.valeur, 10.0f, 1000.0f, 0, kOhm, true)) change = true;
            if (curseur("Tension de collage", e.valeur2, 1.0f, 24.0f, 1, "V")) change = true;
            ImGui::TextDisabled(e.etat ? "Il est collé." : "Il est au repos.");
            break;
        case Modele::Force:          if (curseur("Force", e.valeur, 0.001f, 10.0f, 3, "N", true)) change = true; break;
        case Modele::Masse:          if (curseur("Masse", e.valeur, 0.01f, 10.0f, 2, "kg", true)) change = true; break;
        case Modele::Poulie:         if (curseur("Masse suspendue", e.valeur, 0.001f, 1.0f, 3, "kg", true)) change = true; break;
        case Modele::Ressort:        if (curseur("Raideur", e.valeur, 0.1f, 1000.0f, 1, "N/m", true)) change = true; break;
        case Modele::Volant:         if (curseur("Inertie", e.valeur, 1e-7f, 0.1f, 7, "kg.m²", true)) change = true; break;
        case Modele::MoteurVitesse:  if (curseur("Vitesse", e.valeur, 1.0f, 3000.0f, 0, "tr/min", true)) change = true; break;
        case Modele::Chariots:
            if (curseur("Masse de gauche", e.valeur, 0.1f, 10.0f, 1, "kg", true)) change = true;
            if (curseur("Masse de droite", e.valeur2, 0.1f, 10.0f, 1, "kg", true)) change = true;
            if (ImGui::RadioButton("Choc élastique : ils rebondissent", &e.etat, 0)) change = true;
            if (ImGui::RadioButton("Choc mou : ils repartent ensemble", &e.etat, 1)) change = true;
            if (ImGui::RadioButton("Ressort entre les deux", &e.etat, 2)) change = true;
            break;
        case Modele::Engrenages: case Modele::Chaine:
            for (double* dents : {&e.valeur, &e.valeur2}) {
                int n = (int)*dents;
                ImGui::PushID(dents);
                ImGui::TextUnformatted(dents == &e.valeur ? "Roue de gauche" : "Roue de droite");
                for (int choix : {8, 16, 24, 40}) {
                    if (choix != 8) ImGui::SameLine();
                    if (ImGui::RadioButton(std::to_string(choix).c_str(), &n, choix)) { *dents = choix; change = true; }
                }
                ImGui::PopID();
            }
            ImGui::TextDisabled("Nombres de dents. Rapport des vitesses : %s", fmtCourt(e.valeur / e.valeur2, 2).c_str());
            break;
        case Modele::Transformateur: if (curseur("Rapport", e.valeur, 0.01f, 100.0f, 2, ": 1", true)) change = true; break;
        case Modele::HautParleur:    if (curseur("Résistance", e.valeur, 1.0f, 1000.0f, 0, kOhm, true)) change = true; break;
        case Modele::Reseau:         if (curseur("Résistance", e.valeur, 10.0f, 1e5f, 0, kOhm, true)) change = true; break;
        case Modele::Inverseur: case Modele::InverseurDouble: case Modele::InterrupteurDouble:
            if (ImGui::Button("Basculer")) { basculer(app.circuit, app.selection); change = true; }
            break;
        default: break;
        }
        break;
    }
    case Kind::Transistor:
        {
            int pnp = variante(e);
            if (ImGui::RadioButton("NPN", &pnp, 0)) { e.valeur2 = 0; change = true; }
            ImGui::SameLine();
            if (ImGui::RadioButton("PNP", &pnp, 1)) { e.valeur2 = 1; change = true; }
        }
        if (curseur("Gain", e.valeur, 10.0f, 500.0f, 0, "", true)) change = true;
        ImGui::BulletText("IB = %s", fmtIntensite(e.ic).c_str());
        ImGui::BulletText("IC = %s", fmtIntensite(e.i).c_str());
        ImGui::TextDisabled(e.grillee ? "Grillé." : e.etat == 0 ? "Bloqué : aucun courant ne passe."
                                                 : e.etat == 1 ? "Régime linéaire : IC = gain x IB."
                                                               : "Saturé : IC ne dépend plus de IB.");
        if (e.grillee && ImGui::SmallButton("Remplacer")) { e.grillee = false; change = true; }
        break;
    case Kind::Aop: {
        if (curseur("Saturation haute", e.valeur, 1.0f, 18.0f, 1, "V")) change = true;
        if (curseur("Saturation basse", e.valeur2, -18.0f, 0.0f, 1, "V")) change = true;
        if (ImGui::SmallButton("-15 V / +15 V")) { e.valeur = 15; e.valeur2 = -15; change = true; }
        ImGui::SameLine();
        if (ImGui::SmallButton("0 / 5 V")) { e.valeur = 5; e.valeur2 = 0; change = true; }
        ImGui::TextDisabled(e.etat == 0 ? "Régime linéaire : les deux entrées sont au même potentiel."
                                        : "Régime saturé : la sortie est bloquée à son maximum ou à son minimum.");
        break;
    }
    case Kind::Porte: {
        int f = variante(e);
        for (int k = 0; k < nbPortes(); ++k) {
            if (k && k != 3) ImGui::SameLine();
            if (ImGui::RadioButton(nomPorte(k), &f, k)) { e.valeur = k; change = true; }
        }
        break;
    }
    case Kind::Inverseur: {
        bool couple = e.valeur > 0.5;
        if (ImGui::Button("Basculer")) { basculer(app.circuit, app.selection); change = true; }
        if (ImGui::Checkbox("Couplé avec les autres inverseurs couplés", &couple)) { e.valeur = couple ? 1 : 0; change = true; }
        break;
    }
    case Kind::EntreeLogique:
        if (ImGui::Checkbox("Niveau 1", &e.ferme)) change = true;
        if (curseur("Tension du niveau 1", e.valeur, 1.0f, 15.0f, 1, "V")) change = true;
        break;
    case Kind::Voltmetre:
    case Kind::Amperemetre:
    case Kind::Multimetre:
        if (reglerMultimetre(e)) change = true;
        break;
    default:
        ImGui::TextDisabled("Ce dipôle n'a pas de réglage.");
        break;
    }

    // Un appareil de mesure a son propre écran : c'est à l'élève de l'y lire.
    if (!estAppareil(e.kind) && !estElectronique(e.kind)) {
        ImGui::Separator();
        ImGui::Text("Mesures");
        ImGui::BulletText("U = %s", fmtTension(std::fabs(e.u)).c_str());
        ImGui::BulletText("I = %s", fmtIntensite(std::fabs(e.i)).c_str());
        if (e.kind == Kind::Condensateur) ImGui::BulletText("q = C x U = %s", fmtCharge(std::fabs(e.valeur * e.uC)).c_str());
        if (!estGenerateur(e.kind) && e.rEff > 0 && e.rEff < 1e6)
            ImGui::BulletText("R = %s", fmtResistance(e.rEff).c_str());
        ImGui::BulletText("P = %s", fmtPuissance(std::fabs(e.p)).c_str());
    }

    ImGui::Separator();
    // Au doigt, ni touche R ni clic droit : les deux gestes ont leur bouton.
    if (ImGui::Button("Tourner")) {
        app.tournerSelection();
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button(estElectronique(e.kind) ? "Supprimer" : "Supprimer ce dipôle")) {
        app.supprimerSelection();
        return;
    }

    if (change) {
        if (!dejaMemorise) app.memoriser(avant);
        dejaMemorise = true;
        app.recalculer();
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) dejaMemorise = false;
}

void panneauProprietes(App& app)
{
    ImGui::Begin("Propriétés");
    contenuProprietes(app);
    ImGui::End();
}

// ── Mesures ──────────────────────────────────────────────────────────────

void panneauMesures(App& app)
{
    ImGui::Begin("Mesures");

    if (app.diag.courtCircuit)
        ImGui::TextColored(kRouge, "Court-circuit ! Le générateur débite un courant énorme.");
    else if (!app.diag.boucleFermee && std::any_of(app.circuit.elems.begin(), app.circuit.elems.end(), [](const Elem& e) {
                 return e.kind == Kind::Condensateur && std::fabs(e.uC) > 0.01; }))
        ImGui::TextColored(kGris, "Presque aucun courant : le condensateur garde sa charge.");
    else if (!app.diag.boucleFermee)
        ImGui::TextColored(kGris, "Aucun courant : la boucle n'est pas fermée.");
    else
        ImGui::TextColored(kVert, "Le courant circule.");

    ImGui::Separator();

    const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY;
    if (ImGui::BeginTable("mesures", 5, flags)) {
        ImGui::TableSetupColumn("Dipôle");
        ImGui::TableSetupColumn("U");
        ImGui::TableSetupColumn("I");
        ImGui::TableSetupColumn("R");
        ImGui::TableSetupColumn("P");
        ImGui::TableHeadersRow();

        for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
            const Elem& e = app.circuit.elems[k];
            if (e.kind == Kind::Fil || e.kind == Kind::Masse || estDecor(e)) continue;
            if (estMecanique(e) && e.modele != Modele::MoteurCC) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const bool selectionne = (k == app.selection);
            if (ImGui::Selectable((e.nom + " (" + nomComposant(e.kind, variante(e)) + ")").c_str(), selectionne,
                                  ImGuiSelectableFlags_SpanAllColumns))
                app.selection = k;
            // Portes, AOP, entrées, points : ce qui compte est un potentiel.
            const int nd = nbBornes(e.kind) == 1 ? e.na : e.kind == Kind::Non ? e.nb
                         : (e.kind == Kind::Aop || e.kind == Kind::Porte || e.kind == Kind::Potentiometre) ? e.nc : -1;
            if (nd >= 0) {
                ImGui::TableNextColumn();
                ImGui::Text("V = %s", fmtTension(nd < (int)app.circuit.net.potentiel.size() ? app.circuit.net.potentiel[nd] : 0.0).c_str());
                for (int vide = 0; vide < 3; ++vide) { ImGui::TableNextColumn(); ImGui::TextDisabled("—"); }
                continue;
            }
            const bool signe = app.reglages.lycee && estAppareil(e.kind);      // comme sur le schéma
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtTension(signe ? e.u : std::fabs(e.u)).c_str());
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtIntensite(signe ? e.i : std::fabs(e.i)).c_str());
            ImGui::TableNextColumn();
            if (estGenerateur(e.kind)) ImGui::TextDisabled("—");
            else if (e.rEff > 0 && e.rEff < 1e6) ImGui::TextUnformatted(fmtResistance(e.rEff).c_str());
            else ImGui::TextDisabled("—");
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtPuissance(std::fabs(e.p)).c_str());
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

// ── Lois ─────────────────────────────────────────────────────────────────

void panneauLois(App& app)
{
    ImGui::Begin("Lois");

    Circuit& c = app.circuit;
    if (c.elems.empty()) {
        ImGui::TextDisabled("Construis un circuit : les lois du programme s'y vérifieront toutes seules.");
        ImGui::End();
        return;
    }

    if (app.diag.courtCircuit) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRouge);
        ligne("Court-circuit : le courant évite les récepteurs. Corrige-le pour retrouver les lois du circuit.");
        ImGui::PopStyleColor();
        ImGui::End();
        return;
    }
    const bool elec = electronique(c);
    if (app.diag.instable) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRouge);
        ligne("Ce montage n'a pas d'état stable : une sortie revient sur sa propre entrée et la contredit.");
        ImGui::PopStyleColor();
    }
    if (elec) {
        ImGui::TextColored(kVert, "Montage électronique");
        ligne("On y raisonne en potentiels, comptés depuis la masse. Passe la souris sur un fil pour lire le sien.");
        for (const Elem& e : c.elems) {
            const std::string nom = e.nom + " (" + nomComposant(e.kind, variante(e)) + ")";
            if (e.kind == Kind::Transistor)
                ligne("%s : IB = %s, IC = %s, %s", nom.c_str(), fmtIntensite(e.ic).c_str(), fmtIntensite(e.i).c_str(),
                      e.etat == 0 ? "bloqué" : e.etat == 1 ? "régime linéaire, IC = gain x IB" : "saturé");
            if (e.kind == Kind::Aop)
                ligne("%s : %s", nom.c_str(), e.etat == 0 ? "régime linéaire, ses deux entrées sont au même potentiel" : "régime saturé");
        }
    } else if (c.net.nbCircuits == 0)
        ligne("Aucun circuit fermé pour l'instant : relie les composants en boucle.");

    // Circuit par circuit : deux montages posés côte à côte n'ont aucune
    // raison d'avoir la même intensité.
    const std::vector<std::vector<int>> groupes = c.groupesParalleles();
    for (int n = 0; n < (elec ? 0 : c.net.nbCircuits); ++n) {
        std::vector<int> noeuds;
        std::string noms;
        double imin = 1e30, imax = 0, uGen = 0, uRecepteurs = 0;
        bool aGenerateur = false;
        for (const Elem& e : c.elems) {
            if (e.circuit != n) continue;
            for (int nd : {e.na, e.nb}) {
                int branches = 0;
                for (const Elem& x : c.elems)
                    if (x.circuit == n) branches += (x.na == nd) + (x.nb == nd);
                if (branches >= 3 && std::find(noeuds.begin(), noeuds.end(), nd) == noeuds.end()) noeuds.push_back(nd);
            }
            imin = std::min(imin, std::fabs(e.i));
            imax = std::max(imax, std::fabs(e.i));
            if (estGenerateur(e.kind)) {
                // Une pile montée à l'envers reçoit de l'énergie : sa tension
                // se retranche au lieu de s'ajouter.
                uGen += (e.p <= 0) ? std::fabs(e.u) : -std::fabs(e.u);
                aGenerateur = true;
            } else if (estRecepteur(e.kind)) {
                uRecepteurs += std::fabs(e.u);
            } else if (e.kind == Kind::Condensateur || e.kind == Kind::Bobine) {
                uRecepteurs += (e.p >= 0) ? std::fabs(e.u) : -std::fabs(e.u);    // négatif quand il se décharge
            }
            if (estGenerateur(e.kind) || estRecepteur(e.kind) || estDynamique(e.kind)) noms += (noms.empty() ? "" : ", ") + e.nom;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, kVert);
        if (c.net.nbCircuits > 1)
            ligne("Circuit %d %s (%s)", n + 1, noeuds.empty() ? "en série" : "avec dérivation", noms.c_str());
        else
            ligne("%s", noeuds.empty() ? "Circuit en série" : "Circuit avec dérivation");
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, kGris);
        if (noeuds.empty()) ligne("Une seule boucle : le courant n'a qu'un seul chemin.");
        else                ligne("%d nœuds : le courant se divise.", (int)noeuds.size());
        ImGui::PopStyleColor();
        ImGui::Separator();
        const bool courant = imax > 1e-6;

        if (noeuds.empty() && courant) {
            ImGui::Text("Unicité de l'intensité");
            ImGui::Indent();
            ligne("I = %s en tout point de la boucle", fmtIntensite(imax).c_str());
            verdict(proche(imin, imax, 1e-3), "L'intensité est bien la même partout.",
                    "Les intensités diffèrent : vérifie le montage.");
            ImGui::Unindent();
            ImGui::Spacing();

            if (aGenerateur) {
                ImGui::Text("Additivité des tensions");
                ImGui::Indent();
                ligne("U générateur = %s", fmtTension(uGen).c_str());
                ligne("somme des U des récepteurs = %s", fmtTension(uRecepteurs).c_str());
                verdict(proche(uGen, uRecepteurs, 2e-2) || std::fabs(uGen - uRecepteurs) < 1e-3,
                        "La tension du générateur se partage entre les récepteurs.",
                        "Écart : il reste de la tension ailleurs (appareil de mesure).");
                ImGui::Unindent();
                ImGui::Spacing();
            }
        }

        if (!noeuds.empty() && courant) {
            ImGui::Text("Loi des nœuds");
            ImGui::Indent();
            for (int m = 0; m < (int)noeuds.size() && m < 6; ++m) {
                double entrants = 0, sortants = 0;
                for (const Elem& e : c.elems) {
                    if (e.kind == Kind::Fil || e.na == e.nb) continue;
                    if (e.na == noeuds[m])      (e.i > 0 ? sortants : entrants) += std::fabs(e.i);
                    else if (e.nb == noeuds[m]) (e.i > 0 ? entrants : sortants) += std::fabs(e.i);
                }
                if (entrants < 1e-9 && sortants < 1e-9) continue;
                ligne("Nœud %d : entrants %s = sortants %s", m + 1,
                      fmtIntensite(entrants).c_str(), fmtIntensite(sortants).c_str());
                verdict(proche(entrants, sortants, 5e-2), "Le courant se conserve au nœud.", "Déséquilibre au nœud.");
            }
            ImGui::Unindent();
            ImGui::Spacing();

            bool titreU = false;
            for (const std::vector<int>& g : groupes) {
                if (c.elems[g[0]].circuit != n) continue;
                if (!titreU) { ImGui::Text("Unicité de la tension en dérivation"); ImGui::Indent(); titreU = true; }
                double umin = 1e30, umax = -1e30;
                std::string liste;
                for (int k : g) {
                    const double v = std::fabs(c.elems[k].u);
                    umin = std::min(umin, v);
                    umax = std::max(umax, v);
                    liste += (liste.empty() ? "" : ", ") + c.elems[k].nom;
                }
                ligne("%s : U = %s", liste.c_str(), fmtTension(umax).c_str());
                verdict(proche(umin, umax, 1e-2), "Même tension sur chaque branche.", "Les tensions diffèrent.");
            }
            if (titreU) { ImGui::Unindent(); ImGui::Spacing(); }
        }
    }

    // ── Loi d'Ohm sur les conducteurs ohmiques ───────────────────────────
    bool titre = false;
    for (const Elem& e : c.elems) {
        if (e.kind != Kind::Resistance || std::fabs(e.i) < 1e-9) continue;
        if (!titre) { ImGui::Spacing(); ImGui::Text("Loi d'Ohm"); ImGui::Indent(); titre = true; }
        ligne("%s : U = R x I = %s x %s = %s", e.nom.c_str(),
              fmtResistance(e.valeur).c_str(), fmtIntensite(std::fabs(e.i)).c_str(),
              fmtTension(std::fabs(e.u)).c_str());
    }
    if (titre) ImGui::Unindent();

    // ── Puissance électrique (3e ch.7) ───────────────────────────────────
    if (app.diag.boucleFermee && !elec) {
        double pRecue = 0;
        int nb = 0;
        ImGui::Spacing();
        ImGui::Text("Puissance : P = U x I");
        ImGui::Indent();
        for (const Elem& e : c.elems) {
            if (e.kind != Kind::Lampe && e.kind != Kind::Resistance && e.kind != Kind::Moteur &&
                e.kind != Kind::Del && e.kind != Kind::Materiau && e.kind != Kind::Condensateur && e.kind != Kind::Bobine)
                continue;
            if (std::fabs(e.p) < 1e-6) continue;
            pRecue += e.p;                  // négative si un condensateur ou une bobine rend son énergie
            if (nb++ < 8)
                ligne("%s : %s x %s = %s", e.nom.c_str(), fmtTension(std::fabs(e.u)).c_str(),
                      fmtIntensite(std::fabs(e.i)).c_str(), fmtPuissance(std::fabs(e.p)).c_str());
        }
        const double pFournie = puissanceFournie(c);
        if (nb > 0 && pFournie > 1e-6) {
            ligne("Puissance fournie par le générateur : %s", fmtPuissance(pFournie).c_str());
            verdict(proche(pFournie, pRecue, 2e-2),
                    "Elle est égale à la somme des puissances reçues par les récepteurs.",
                    "Une partie de la puissance part ailleurs (appareil de mesure, résistance interne).");
        }
        ImGui::Unindent();
    }

    ImGui::End();
}

// ── Journal ──────────────────────────────────────────────────────────────

void panneauJournal(App& app)
{
    ImGui::Begin("Journal");
    if (ImGui::SmallButton("Effacer")) app.journal.clear();
    ImGui::SameLine();
    ImGui::TextDisabled("%d dipôles · %d nœuds · système %dx%d · %.2f ms · %d itération(s)",
                        (int)app.circuit.elems.size(), app.circuit.net.nbNoeuds,
                        app.diag.taille, app.diag.taille, app.diag.dureeMs, app.diag.iterations);
    ImGui::Separator();
    ImGui::BeginChild("lignes");
    for (const std::string& m : app.journal) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(m.c_str());
        ImGui::PopTextWrapPos();
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::End();
}

// ── Bibliothèque ─────────────────────────────────────────────────────────

void panneauBibliotheque(App& app)
{
    ImGui::Begin("Bibliothèque");
    // La classe choisie ici est celle du menu Options : elle filtre aussi les
    // composants de la barre.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Classe :");
    const struct { const char* libelle; int niveau; } niveaux[] = {
        {"6e", 6}, {"5e", 5}, {"4e", 4}, {"3e", 3}, {"Lycée", 2}, {"Toutes", 0}};
    for (const auto& n : niveaux) {
        if (n.niveau == 2 && !app.reglages.lycee) continue;      // Options > Mode Lycée
        ImGui::SameLine();
        const bool actif = (app.reglages.niveau == n.niveau);
        if (actif) ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(150, 185, 235, 255));
        if (ImGui::Button(n.libelle)) app.reglages.niveau = n.niveau;
        if (actif) ImGui::PopStyleColor();
    }
    ImGui::Separator();

    static const Exemple* ouvert = nullptr;
    ImGui::BeginChild("montages");
    for (const Exemple& ex : exemples()) {
        const std::string classe = app.reglages.niveau == 2 ? "Lycée" : std::to_string(app.reglages.niveau) + "e";
        if (!app.reglages.lycee && std::string(ex.chapitre).rfind("Lycée", 0) == 0) continue;
        if (app.reglages.niveau != 0 && std::string(ex.chapitre).find(classe) == std::string::npos) continue;
        ImGui::PushID(ex.titre);
        // Toute la ligne ouvre le montage. Ctrl+Z ramène le précédent.
        if (ImGui::Selectable("##ouvrir", ouvert == &ex, 0, ImVec2(0, ImGui::GetTextLineHeight() * 1.3f))) {
            ouvert = &ex;
            app.memoriser();
            app.circuit.vider();
            ex.construire(app.circuit);
            app.circuit.construireNetlist();
            app.selection = -1;
            app.outil = Outil::Selection;
            app.lacher();
            app.fichierCourant.clear();
            app.ajusterVue = true;
            app.note(std::string("Montage ouvert : ") + ex.titre + " (" + ex.chapitre + ").");
            app.dipoleSuivi.clear();
            app.panneauDemande = ex.panneau ? ex.panneau : "";
            app.montageOuvert();
            app.reglerAxes(ex.axes ? ex.axes : "");
            app.vitesseTemps = ex.vitesse;
            if (ex.panneau && app.reglages.modeSimple && std::string(ex.panneau) != "Courbe" && !app.reglages.lycee)
                app.note("Ce montage demande le mode complet : il vient de s'ouvrir. Pour en sortir, Options > Mode simple.");
            if (ex.attendu && ex.attendu[0]) app.note(std::string("Attendu : ") + ex.attendu);
            app.recalculer();
        }
        ImGui::SameLine(6.0f);
        ImGui::TextUnformatted(ex.titre);
        const std::string court = std::string(ex.chapitre).substr(0, std::string(ex.chapitre).find(" —"));
        const float x = ImGui::GetWindowWidth() - ImGui::CalcTextSize(court.c_str()).x - ImGui::GetStyle().ScrollbarSize - 8.0f;
        if (x > ImGui::CalcTextSize(ex.titre).x + 20.0f) {
            ImGui::SameLine(x);
            ImGui::TextDisabled("%s", court.c_str());
        }
        if (ouvert == &ex && ex.attendu && ex.attendu[0]) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", ex.attendu);
            if (ex.consigne) ImGui::TextUnformatted(ex.consigne);
            ImGui::PopTextWrapPos();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::End();
}

} // namespace croc
