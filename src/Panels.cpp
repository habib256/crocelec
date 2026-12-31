// Panels.cpp — Propriétés, Mesures, Lois, Journal, Bibliothèque.
//
// Le panneau Lois est le cœur pédagogique : il ne se contente pas d'afficher
// des nombres, il énonce la loi du programme et montre qu'elle est vérifiée
// sur le montage de l'élève (§ 6.5 du cahier des charges).
#include "App.h"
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
    ImGui::Text("%s  —  %s", e.nom.c_str(), nomComposant(e.kind, variante(e)));
    if (!estAppareil(e.kind)) {      // sa face avant prend toute la place
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", aideComposant(e.kind, variante(e)));
        ImGui::PopTextWrapPos();
    }
    ImGui::Separator();

    bool change = false;
    switch (e.kind) {
    case Kind::Pile: {
        if (curseur("Tension", e.valeur, 0.0f, 24.0f, 2, "V")) change = true;
        ImGui::TextDisabled("Piles usuelles :");
        const double usuelles[] = {1.5, 4.5, 6.0, 9.0, 12.0};
        for (double u : usuelles) {
            ImGui::SameLine();
            if (ImGui::SmallButton((fmtCourt(u, 1) + " V").c_str())) { e.valeur = u; change = true; }
        }
        if (curseur("Résistance interne", e.valeur2, 0.0f, 5.0f, 2, kOhm)) change = true;
        ImGui::TextDisabled("0 = pile idéale : les valeurs collent au calcul du cours.");
        break;
    }
    case Kind::Resistance: {
        if (glisseur("Résistance", e.valeur, 0.1f, 100000.0f, 1, kOhm)) change = true;
        const double usuelles[] = {10, 33, 82, 100, 270, 350, 1000};
        for (double r : usuelles) {
            ImGui::SameLine(0.0f, 4.0f);
            char lib[24];
            std::snprintf(lib, sizeof lib, "%g", r);
            if (ImGui::SmallButton(lib)) { e.valeur = r; change = true; }
        }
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
    case Kind::Del: {
        double milli = e.valeur2 * 1000.0;
        if (curseur("Tension de seuil", e.valeur, 1.5f, 3.5f, 2, "V")) change = true;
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
    if (!estAppareil(e.kind)) {
        ImGui::Separator();
        ImGui::Text("Mesures");
        ImGui::BulletText("U = %s", fmtTension(std::fabs(e.u)).c_str());
        ImGui::BulletText("I = %s", fmtIntensite(std::fabs(e.i)).c_str());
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
    if (ImGui::Button("Supprimer ce dipôle")) {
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
            if (e.kind == Kind::Fil) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const bool selectionne = (k == app.selection);
            if (ImGui::Selectable((e.nom + " (" + nomComposant(e.kind, variante(e)) + ")").c_str(), selectionne,
                                  ImGuiSelectableFlags_SpanAllColumns))
                app.selection = k;
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtTension(std::fabs(e.u)).c_str());
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtIntensite(std::fabs(e.i)).c_str());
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
    if (c.net.nbCircuits == 0)
        ligne("Aucun circuit fermé pour l'instant : relie les composants en boucle.");

    // Circuit par circuit : deux montages posés côte à côte n'ont aucune
    // raison d'avoir la même intensité.
    const std::vector<std::vector<int>> groupes = c.groupesParalleles();
    for (int n = 0; n < c.net.nbCircuits; ++n) {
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
            }
            if (estGenerateur(e.kind) || estRecepteur(e.kind)) noms += (noms.empty() ? "" : ", ") + e.nom;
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
                verdict(proche(uGen, uRecepteurs, 2e-2),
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
    if (app.diag.boucleFermee) {
        double pRecue = 0;
        int nb = 0;
        ImGui::Spacing();
        ImGui::Text("Puissance : P = U x I");
        ImGui::Indent();
        for (const Elem& e : c.elems) {
            if (e.kind != Kind::Lampe && e.kind != Kind::Resistance && e.kind != Kind::Moteur &&
                e.kind != Kind::Del && e.kind != Kind::Materiau)
                continue;
            if (std::fabs(e.p) < 1e-6) continue;
            pRecue += std::fabs(e.p);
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
        {"6e", 6}, {"5e", 5}, {"4e", 4}, {"3e", 3}, {"Toutes", 0}};
    for (const auto& n : niveaux) {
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
        const std::string classe = std::to_string(app.reglages.niveau) + "e";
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
            if (ex.panneau && app.reglages.modeSimple)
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
            ImGui::PopTextWrapPos();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::End();
}

} // namespace croc
