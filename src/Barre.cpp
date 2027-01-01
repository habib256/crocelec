// Barre.cpp — barre d'icônes, barre d'état et crocodile.
//
// L'écran reprend l'organisation de Crocodile Clips 3 : une rangée d'icônes par
// famille ; cliquer une famille déroule ses composants en dessous ; on glisse
// une icône sur le plan de travail pour poser le composant. Toutes les icônes
// sont tracées par le code, aucune image du logiciel d'origine n'est reprise.
#include "App.h"
#include "Toile.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace croc {
namespace {

const ImU32 kBeige  = IM_COL32(236, 233, 216, 255);
const ImU32 kClair  = IM_COL32(255, 255, 255, 255);
const ImU32 kSombre = IM_COL32(128, 125, 112, 255);
const ImU32 kEncre  = IM_COL32(20, 20, 20, 255);

struct Entree {
    Kind kind;
    int  niveau;      // 6 = 6e … 3 = 3e, 2 = lycée : première classe où le composant sert
    int  variante = 0;
};

struct Famille {
    const char* nom;
    bool vertical;    // orientation de l'icône de la famille
    std::vector<Entree> entrees;
};

// Mêmes familles que l'original. Semi-conducteurs et portes logiques, hors du
// programme du collège, n'apparaissent qu'en mode Lycée.
const std::vector<Famille>& familles()
{
    static const std::vector<Famille> f = {
        {"Alimentations",                true,  {{Kind::Pile, 6}, {Kind::Prise, 3}, {Kind::Gbf, 2}, {Kind::Boitier, 2, (int)Modele::Source}, {Kind::Masse, 2}}},
        {"Interrupteurs",                false, {{Kind::Interrupteur, 6}, {Kind::Interrupteur, 6, 1}, {Kind::Interrupteur, 6, 2}, {Kind::Inverseur, 2},
                                                 {Kind::Boitier, 2, (int)Modele::InterrupteurDouble}, {Kind::Boitier, 2, (int)Modele::InverseurDouble}}},
        {"Composants d'entrée",          false, {{Kind::Fusible, 6}, {Kind::Materiau, 6}, {Kind::Photoresistance, 2}, {Kind::Thermistance, 2}}},
        {"Composants passifs",           true,  {{Kind::Resistance, 4}, {Kind::Potentiometre, 2}, {Kind::Condensateur, 2}, {Kind::Bobine, 2},
                                                 {Kind::Boitier, 2, (int)Modele::Transformateur}, {Kind::Boitier, 2, (int)Modele::Reseau}}},
        {"Sorties électromagnétiques",   true,  {{Kind::Moteur, 5}, {Kind::Moteur, 3, 1}, {Kind::Buzzer, 2},
                                                 {Kind::Boitier, 2, (int)Modele::HautParleur}, {Kind::Boitier, 2, (int)Modele::Relais}}},
        {"Sorties lumineuses",           true,  {{Kind::Lampe, 6}, {Kind::Del, 5}, {Kind::Boitier, 2, (int)Modele::Afficheur}}},
        {"Semi-conducteurs",             true,  {{Kind::Transistor, 2}, {Kind::Transistor, 2, 1}, {Kind::Diode, 2}, {Kind::Boitier, 2, (int)Modele::Thyristor}, {Kind::Aop, 2}}},
        {"Portes logiques",              false, {{Kind::Porte, 2, 0}, {Kind::Porte, 2, 1}, {Kind::Porte, 2, 2}, {Kind::Porte, 2, 3},
                                                 {Kind::Porte, 2, 4}, {Kind::Boitier, 2, (int)Modele::NonEt3}, {Kind::Non, 2}, {Kind::EntreeLogique, 2}, {Kind::SortieLogique, 2}}},
        {"Bascules et compteurs",        false, {{Kind::Boitier, 2, (int)Modele::BasculeJK}, {Kind::Boitier, 2, (int)Modele::BasculeD}, {Kind::Boitier, 2, (int)Modele::BasculeRS}, {Kind::Boitier, 2, (int)Modele::Horloge},
                                                 {Kind::Boitier, 2, (int)Modele::Compteur10}, {Kind::Boitier, 2, (int)Modele::Compteur16}, {Kind::Boitier, 2, (int)Modele::Decade}}},
        {"Circuits intégrés",            false, {{Kind::Boitier, 2, (int)Modele::Ne555}, {Kind::Boitier, 2, (int)Modele::Decodeur}, {Kind::Boitier, 2, (int)Modele::Decodeur7}}},
        {"Mécanique",                    false, {{Kind::Boitier, 2, (int)Modele::Force}, {Kind::Boitier, 2, (int)Modele::Masse}, {Kind::Boitier, 2, (int)Modele::Ressort}, {Kind::Boitier, 2, (int)Modele::Chariots},
                                                 {Kind::Boitier, 2, (int)Modele::Poulie}, {Kind::Boitier, 2, (int)Modele::MoteurCC}, {Kind::Boitier, 2, (int)Modele::MoteurVitesse}, {Kind::Boitier, 2, (int)Modele::Volant},
                                                 {Kind::Boitier, 2, (int)Modele::Engrenages}, {Kind::Boitier, 2, (int)Modele::Chaine}, {Kind::Boitier, 2, (int)Modele::Cremaillere}, {Kind::Boitier, 2, (int)Modele::Microrupteur}}},
        {"Appareils de mesure",          true,  {{Kind::Voltmetre, 4}, {Kind::Amperemetre, 4}, {Kind::Multimetre, 4}, {Kind::Point, 2}}},
    };
    return f;
}

bool visible(const App& app, const Entree& e)
{
    // En mode simple, voltmètre et ampèremètre suffisent.
    if (app.reglages.modeSimple && !app.reglages.lycee && e.kind == Kind::Multimetre) return false;
    if (e.niveau == 2 && !app.reglages.lycee) return false;
    // Un élève de 4e voit aussi ce qui a servi en 6e et en 5e.
    return app.reglages.niveau == 0 || e.niveau >= app.reglages.niveau;
}

// Bouton en relief, enfoncé quand il est actif.
bool boutonRelief(const char* id, float cote, bool enfonce)
{
    const bool clic = ImGui::InvisibleButton(id, ImVec2(cote, cote));
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, enfonce ? IM_COL32(250, 248, 238, 255) : kBeige);
    const ImU32 hautGauche = enfonce ? kSombre : kClair, basDroite = enfonce ? kClair : kSombre;
    dl->AddRect(a, b, IM_COL32(90, 88, 80, 255));
    dl->AddLine(ImVec2(a.x + 1, a.y + 1), ImVec2(b.x - 2, a.y + 1), hautGauche, 2.0f);
    dl->AddLine(ImVec2(a.x + 1, a.y + 1), ImVec2(a.x + 1, b.y - 2), hautGauche, 2.0f);
    dl->AddLine(ImVec2(a.x + 1, b.y - 2), ImVec2(b.x - 2, b.y - 2), basDroite, 2.0f);
    dl->AddLine(ImVec2(b.x - 2, a.y + 1), ImVec2(b.x - 2, b.y - 2), basDroite, 2.0f);
    return clic;
}

// Une puce en petit : son boîtier, ses pattes et un titre. Les autres, leur symbole réduit.
void iconeBoitier(Modele m)
{
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float demi = (b.x - a.x) * 0.5f - 5.0f;
    Elem e = boitierNeuf(m, 2);
    e.valeur = 0;                     // sans l'écrire
    // Les pièces longues seraient illisibles : une version ramassée, pour l'icône.
    auto ramasser = [&](double calibre, Pt coin1, Pt coin2, std::vector<Pt> pattes, double x) {
        e.calibre = calibre;
        e.coin1 = coin1;
        e.coin2 = coin2;
        e.pattes = std::move(pattes);
        e.x = x;
        if (m == Modele::Chariots) e.x2 = butees(e).second;
    };
    if (m == Modele::Masse)       ramasser(2.2, {1, -4}, {13, 4}, {{0, 0}, {7, 0}}, 0.002);
    if (m == Modele::Ressort)     ramasser(3.4, {1, -3}, {9, 3}, {{0, 0}}, -0.010);
    if (m == Modele::Chariots)    ramasser(3.0, {0, -4}, {14, 4}, {{0, 0}}, 0.002);
    if (m == Modele::Poulie)      ramasser(1.5, {1, -1}, {7, 11}, {{0, 0}}, 0.006);
    if (m == Modele::MoteurCC)    ramasser(1.0, {-4, 2}, {4, 10}, {{0, 0}, {0, 6}, {2, 1}}, 0);
    if (m == Modele::Cremaillere) ramasser(1.4, {0, -9}, {14, 2}, {{0, 0}, {7, 0}, {2, 1}, {5, -5}}, 0);
    const char* titre = m == Modele::Ne555 ? "555" : m == Modele::Compteur10 ? "0-9" : m == Modele::Compteur16 ? "0-15" : m == Modele::Decade ? "1/10" :
                        m == Modele::Decodeur ? "DEC" : m == Modele::Decodeur7 ? "7 seg" : m == Modele::BasculeD ? "D" : m == Modele::BasculeJK ? "JK" :
                        m == Modele::BasculeRS ? "RS" : m == Modele::NonEt3 ? "&3" : m == Modele::Source ? "+V" : nullptr;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(ImVec2(a.x + 2, a.y + 2), ImVec2(b.x - 2, b.y - 2), true);
    if (titre) {
        const float h = demi * 0.72f, l = demi * 0.72f;
        if (m == Modele::Source) {
            dl->AddLine(ImVec2(c.x, c.y + demi * 0.3f), ImVec2(c.x, c.y + demi), kEncre, 1.6f);
            dl->AddCircleFilled(ImVec2(c.x, c.y + demi * 0.3f), demi * 0.18f, IM_COL32(40, 232, 72, 255), 14);
            dl->AddCircle(ImVec2(c.x, c.y + demi * 0.3f), demi * 0.18f, kEncre, 14, 1.4f);
        } else {
            for (float y : {-0.45f, 0.0f, 0.45f}) dl->AddLine(ImVec2(c.x - demi, c.y + y * demi), ImVec2(c.x + demi, c.y + y * demi), kEncre, 1.4f);
            dl->AddRectFilled(ImVec2(c.x - l, c.y - h), ImVec2(c.x + l, c.y + h), IM_COL32(40, 232, 72, 255));
            dl->AddRect(ImVec2(c.x - l, c.y - h), ImVec2(c.x + l, c.y + h), kEncre, 0.0f, 0, 1.4f);
        }
        ImGui::PushFont(nullptr, std::round(demi * 0.72f));
        ImVec2 t = ImGui::CalcTextSize(titre);
        if (t.x > 1.9f * l) {
            ImGui::PopFont();
            ImGui::PushFont(nullptr, std::floor(demi * 0.72f * 1.9f * l / t.x));
            t = ImGui::CalcTextSize(titre);
        }
        dl->AddText(ImVec2(c.x - t.x * 0.5f, (m == Modele::Source ? c.y - demi * 0.45f : c.y) - t.y * 0.5f), kEncre, titre);
        ImGui::PopFont();
    } else {
        // Le symbole entier, ramené à la taille du bouton.
        float x1 = e.coin1.x * 0.5f, y1 = e.coin1.y * 0.5f, x2 = e.coin2.x * 0.5f, y2 = e.coin2.y * 0.5f;
        for (Pt p : e.pattes) { x1 = std::min(x1, (float)p.x); y1 = std::min(y1, (float)p.y); x2 = std::max(x2, (float)p.x); y2 = std::max(y2, (float)p.y); }
        const float pas = 2.0f * demi / std::max(x2 - x1, y2 - y1);
        const ImVec2 A(c.x - (x1 + x2) * 0.5f * pas, c.y - (y1 + y2) * 0.5f * pas);
        Toile toile(dl);
        dessineSymbole(&toile, e, A, ImVec2(A.x + pas, A.y), pas / 14.0f, kEncre);
    }
    dl->PopClipRect();
}

void icone(Kind kind, bool vertical, int variante = 0)
{
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float demi = (b.x - a.x) * 0.5f - 5.0f;
    if (kind == Kind::Boitier) { iconeBoitier((Modele)variante); return; }
    Elem e;
    e.kind = kind;
    e.valeur2 = variante;
    if (kind == Kind::Porte) e.valeur = variante;
    if (kind == Kind::Potentiometre) e.valeur2 = 0.5;
    e.calibre = 1;                     // GBF : un sinus
    e.ferme = false;
    e.ferme = fermeAuRepos(e);
    if (kind == Kind::Lampe) { e.allume = true; e.u = e.valeur = 1.0; }   // éclat normal
    ImVec2 A(c.x - demi, c.y), B(c.x + demi, c.y);
    if (vertical) {
        A = ImVec2(c.x, c.y - demi);
        B = ImVec2(c.x, c.y + demi);
        if (kind == Kind::Pile) std::swap(A, B);     // borne + en haut
    }
    float zoom = demi / 19.0f;
    if (kind == Kind::Aop || kind == Kind::Porte) {       // entrées à gauche, sortie à droite
        A = vertical ? ImVec2(c.x + demi * 0.5f, c.y - demi) : ImVec2(c.x - demi, c.y - demi * 0.5f);
        B = vertical ? ImVec2(c.x - demi * 0.5f, c.y - demi) : ImVec2(c.x - demi, c.y + demi * 0.5f);
        zoom *= 0.6f;
    } else if (kind == Kind::EntreeLogique) {
        A = ImVec2(c.x + demi, c.y);
        B = ImVec2(c.x - demi * 0.3f, c.y);
        zoom *= 0.7f;
    } else if (kind == Kind::Masse || kind == Kind::Point) {
        A = ImVec2(c.x, kind == Kind::Masse ? c.y - demi * 0.5f : c.y);
        B = ImVec2(c.x, c.y + demi);
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(ImVec2(a.x + 3, a.y + 3), ImVec2(b.x - 3, b.y - 3), true);
    if (kind == Kind::Multimetre) {        // le boîtier : son symbole serait celui du voltmètre
        const float l = demi * 1.2f;
        dl->AddLine(A, B, kEncre, 1.6f);
        dessineMultimetre(dl, e, ImVec2(c.x - l * 0.5f, c.y - l * 0.5f * kHauteurMultimetre), l, kEncre);
    } else {
        Toile toile(dl);
        dessineSymbole(&toile, e, A, B, zoom, kEncre);
    }
    dl->PopClipRect();
}

// Ce que dit la barre d'état tant que le pointeur est sur l'icône.
void aide(App& app, const std::string& titre, const char* texte)
{
    if (!ImGui::IsItemHovered()) return;
    app.aideBarre = titre + " : " + texte;
    ImGui::SetTooltip("%s", titre.c_str());
}

// Flèche courbe d'Annuler ; en miroir pour Refaire. Grisée s'il n'y a rien.
void flecheCourbe(float cote, bool miroir, bool disponible)
{
    const ImVec2 a = ImGui::GetItemRectMin();
    const float m = miroir ? -1.0f : 1.0f, r = cote * 0.20f;
    const ImVec2 c(a.x + cote * (0.5f + 0.02f * m), a.y + cote * 0.56f);
    const ImU32 col = disponible ? kEncre : IM_COL32(170, 167, 155, 255);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int k = 0; k <= 20; ++k) {
        const float t = -2.5f + 4.4f * k / 20.0f;
        dl->PathLineTo(ImVec2(c.x + m * r * std::cos(t), c.y + r * std::sin(t)));
    }
    dl->PathStroke(col, 0, 2.5f);
    const float px = r * std::cos(-2.5f), py = r * std::sin(-2.5f);
    auto pt = [&](float x, float y) { return ImVec2(c.x + m * (px + x * r), c.y + py + y * r); };
    dl->AddTriangleFilled(pt(-0.55f, -0.55f), pt(0.65f, 0.10f), pt(-0.35f, 0.75f), col);
}

void separateur(float cote)
{
    ImGui::SameLine();
    ImGui::Dummy(ImVec2(8, cote));
    ImGui::SameLine();
}

const ImGuiWindowFlags kFlagsBarre = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;

} // namespace

void dessineCrocodile(ImDrawList* dl, ImVec2 c, float r, bool mord)
{
    const ImU32 peau = mord ? IM_COL32(225, 45, 35, 255) : IM_COL32(20, 205, 60, 255);
    const float angle = mord ? 0.42f : 0.24f;
    const ImVec2 pivot(-0.45f, 0.10f);
    // Coordonnées dans un carré −1…1, tournées autour de l'articulation.
    auto pt = [&](float x, float y, float a) {
        const float dx = x - pivot.x, dy = y - pivot.y;
        const float px = pivot.x + dx * std::cos(a) - dy * std::sin(a);
        const float py = pivot.y + dx * std::sin(a) + dy * std::cos(a);
        return ImVec2(c.x + px * r, c.y + py * r);
    };
    auto plaque = [&](ImVec2 p1, ImVec2 p2, ImVec2 p3, ImVec2 p4) {
        dl->AddQuadFilled(p1, p2, p3, p4, peau);
        dl->AddQuad(p1, p2, p3, p4, kEncre, 1.2f);
    };
    auto dent = [&](float x, float y, float h, float a) {
        dl->AddTriangleFilled(pt(x, y, a), pt(x + 0.16f, y, a), pt(x + 0.08f, y + h, a), kClair);
        dl->AddTriangle(pt(x, y, a), pt(x + 0.16f, y, a), pt(x + 0.08f, y + h, a), kEncre, 1.0f);
    };
    plaque(pt(-1.0f, -0.25f, 0), pt(-0.35f, -0.38f, 0), pt(-0.35f, 0.50f, 0), pt(-1.0f, 0.38f, 0));
    for (int k = 0; k < 4; ++k) dent(0.0f + 0.24f * k, 0.12f, -0.17f, angle);
    plaque(pt(-0.45f, 0.10f, angle), pt(0.95f, 0.10f, angle), pt(0.88f, 0.30f, angle), pt(-0.45f, 0.46f, angle));
    for (int k = 0; k < 4; ++k) dent(-0.10f + 0.26f * k, 0.03f, 0.17f, -angle);
    plaque(pt(-0.45f, -0.36f, -angle), pt(0.95f, -0.20f, -angle), pt(1.0f, 0.04f, -angle), pt(-0.45f, 0.08f, -angle));
    const ImVec2 oeil = pt(-0.45f, -0.42f, 0);
    dl->AddCircleFilled(oeil, 0.22f * r, peau, 14);
    dl->AddCircle(oeil, 0.22f * r, kEncre, 14, 1.2f);
    dl->AddCircleFilled(oeil, 0.12f * r, kClair, 12);
    dl->AddCircleFilled(oeil, 0.06f * r, kEncre, 8);
}

void barreOutils(App& app)
{
    app.aideBarre.clear();
    const float cote = std::max(40.0f, ImGui::GetFontSize() * 2.2f);    // ≥ 44 px en mode simple
    const float hauteur = cote + 10.0f;
    ImGuiViewport* vp = ImGui::GetMainViewport();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 5));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(1, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, kBeige);

    // ── Rangée des familles ──────────────────────────────────────────────
    if (ImGui::BeginViewportSideBar("##familles", vp, ImGuiDir_Up, hauteur, kFlagsBarre)) {
        if (boutonRelief("crocodile", cote, app.outil == Outil::Gomme)) {
            app.lacher();
            if (app.selection >= 0) app.mordre(app.selection);
            else app.outil = (app.outil == Outil::Gomme) ? Outil::Selection : Outil::Gomme;
        }
        {
            const ImVec2 a = ImGui::GetItemRectMin();
            dessineCrocodile(ImGui::GetWindowDrawList(), ImVec2(a.x + cote * 0.5f, a.y + cote * 0.53f), cote * 0.40f, false);
        }
        aide(app, "Crocodile", "efface le composant choisi, ou ceux que tu cliques ensuite. Grillé, il est d'abord réparé.");
        separateur(cote);

        for (int k = 0; k < (int)familles().size(); ++k) {
            const Famille& f = familles()[k];
            const auto premier = std::find_if(f.entrees.begin(), f.entrees.end(),
                                              [&](const Entree& e) { return visible(app, e); });
            if (premier == f.entrees.end()) continue;
            if (boutonRelief(f.nom, cote, app.familleOuverte == k)) app.familleOuverte = k;
            icone(premier->kind, f.vertical, premier->variante);
            aide(app, f.nom, "clique pour voir les composants, ou glisse celui-ci sur le plan de travail.");
            // Le glisser commence quand le pointeur quitte le bouton enfoncé.
            if (ImGui::IsItemActive() &&
                !ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax())) {
                app.familleOuverte = k;
                app.prendre(premier->kind, f.vertical, premier->variante);
                ImGui::ClearActiveID();
            }
            ImGui::SameLine();
        }
        separateur(cote);

        if (boutonRelief("annuler", cote, false)) app.annuler();
        flecheCourbe(cote, false, !app.historique.empty());
        aide(app, "Annuler", "revient sur la dernière action (Ctrl+Z).");
        ImGui::SameLine();
        if (boutonRelief("refaire", cote, false)) app.refaire();
        flecheCourbe(cote, true, !app.refaits.empty());
        aide(app, "Refaire", "rétablit ce que tu viens d'annuler (Ctrl+Y).");
        ImGui::SameLine();

        if (boutonRelief("pause", cote, app.pause)) app.pause = !app.pause;
        {
            const ImVec2 a = ImGui::GetItemRectMin();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            for (float x : {0.34f, 0.54f})
                dl->AddRectFilled(ImVec2(a.x + cote * x, a.y + cote * 0.30f),
                                  ImVec2(a.x + cote * (x + 0.12f), a.y + cote * 0.70f), kEncre);
        }
        aide(app, "Pause", "arrête ou relance le temps : mouvement du courant, moteurs, charges.");
    }
    ImGui::End();

    // ── Rangée des composants de la famille ouverte ──────────────────────
    if (ImGui::BeginViewportSideBar("##composants", vp, ImGuiDir_Up, hauteur, kFlagsBarre)) {
        const Famille& f = familles()[app.familleOuverte];
        // Une seule icône suffit à ceux-là : R les tourne.
        auto uneIcone = [](const Entree& e) {
            return nbBornes(e.kind) == 1 || e.kind == Kind::Boitier || e.kind == Kind::Porte || e.kind == Kind::Non || e.kind == Kind::Aop;
        };
        // Trop de composants pour la largeur : les noms rapetissent, puis s'effacent (la
        // barre d'état les donne encore).
        float icones = 12.0f, textes = 1.0f;
        for (const Entree& e : f.entrees)
            if (visible(app, e)) {
                icones += (cote + 1.0f) * (uneIcone(e) ? 1 : 2) + 20.0f;
                textes += ImGui::CalcTextSize(nomComposant(e.kind, e.variante)).x;
            }
        const float echelle = std::min(1.0f, (ImGui::GetWindowWidth() - icones) / textes);
        const bool noms = echelle >= 0.6f;
        for (const Entree& e : f.entrees) {
            if (!visible(app, e)) continue;
            for (bool vertical : {false, true}) {
                if (vertical && uneIcone(e)) continue;
                ImGui::PushID((int)e.kind * 100 + e.variante * 2 + (vertical ? 1 : 0));
                boutonRelief("composant", cote, app.enMain == e.kind && app.enMainVariante == e.variante && app.enMainVertical == vertical);
                // Pris dès l'appui : on peut glisser, ou lâcher puis cliquer
                // sur le plan de travail (plus facile au doigt).
                if (ImGui::IsItemActivated()) {
                    app.prendre(e.kind, vertical, e.variante);
                    ImGui::ClearActiveID();
                }
                icone(e.kind, vertical, e.variante);
                aide(app, nomComposant(e.kind, e.variante), aideComposant(e.kind, e.variante));
                ImGui::PopID();
                ImGui::SameLine();
            }
            if (!noms) { ImGui::SameLine(0.0f, 8.0f); continue; }
            // Le nom à côté du symbole : c'est en le lisant qu'on l'apprend.
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::PushFont(nullptr, std::floor(ImGui::GetStyle().FontSizeBase * echelle));
            ImGui::SetCursorPosY((hauteur - ImGui::GetTextLineHeight()) * 0.5f);
            ImGui::TextUnformatted(nomComposant(e.kind, e.variante));
            ImGui::PopFont();
            ImGui::SameLine(0.0f, echelle < 1.0f ? 12.0f : 18.0f);
            ImGui::SetCursorPosY(5.0f);
        }
        ImGui::Dummy(ImVec2(0, 0));      // ImGui veut un élément après un déplacement du curseur
        ImGui::SameLine();

        // À droite, les actions sur le composant choisi : visibles sans clic
        // droit ni raccourci, et toujours au même endroit.
        if (app.selection >= 0 && app.selection < (int)app.circuit.elems.size()) {
            const Elem& e = app.circuit.elems[app.selection];
            const bool fil = (e.kind == Kind::Fil);
            const std::string titre = fil ? "Fil" : e.nom;
            const float pad = ImGui::GetStyle().FramePadding.x * 2 + 6.0f;
            float l = ImGui::CalcTextSize(titre.c_str()).x + 14.0f + ImGui::CalcTextSize("Effacer").x + pad;
            if (!fil) l += ImGui::CalcTextSize("ReglerTourner").x + 2 * pad;
            const float x = ImGui::GetWindowWidth() - l - 8.0f;
            if (x > ImGui::GetCursorPosX()) {
                const float h = cote * 0.85f;
                ImGui::SetCursorPos(ImVec2(x, (hauteur - ImGui::GetTextLineHeight()) * 0.5f));
                ImGui::TextUnformatted(titre.c_str());
                ImGui::SameLine(0.0f, 14.0f);
                ImGui::SetCursorPosY((hauteur - h) * 0.5f);
                if (!fil) {
                    if (ImGui::Button("Régler", ImVec2(0, h))) app.demanderValeur = true;
                    ImGui::SameLine(0.0f, 6.0f);
                    ImGui::SetCursorPosY((hauteur - h) * 0.5f);
                    if (ImGui::Button("Tourner", ImVec2(0, h))) app.tournerSelection();
                    ImGui::SameLine(0.0f, 6.0f);
                    ImGui::SetCursorPosY((hauteur - h) * 0.5f);
                }
                if (ImGui::Button("Effacer", ImVec2(0, h))) app.supprimerSelection();
            }
        }
    }
    ImGui::End();

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
}

void barreEtat(App& app)
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, kBeige);
    // Écran étroit : deux lignes, réservées d'avance pour que le plan de travail
    // ne bouge pas au gré des messages.
    const bool etroit = ImGui::GetMainViewport()->Size.x < 45.0f * ImGui::GetFontSize();
    if (ImGui::BeginViewportSideBar("##etat", ImGui::GetMainViewport(), ImGuiDir_Down,
                                    ImGui::GetTextLineHeight() * (etroit ? 2.0f : 1.0f) + 9.0f, kFlagsBarre)) {
        const char* f1 = "Pour Aide, appuyer sur F1.";
        // Dans l'ordre : l'aide de l'icône survolée, ce qui vient d'arriver
        // (quelques secondes), puis ce qu'il y a à faire.
        static std::string dernier;
        static double depuis = -100.0;
        const std::string message = app.journal.empty() ? "" : app.journal.back();
        if (message != dernier) { dernier = message; depuis = ImGui::GetTime(); }
        std::string texte = app.aideBarre;
        const bool geste = app.enMain != Kind::COUNT || app.trace;
        const std::string conseil = app.reglages.conseils ? app.conseil() : "";
        if (texte.empty() && !geste && ImGui::GetTime() - depuis < 5.0) texte = message;
        if (texte.empty()) texte = conseil.empty() ? message : conseil;
        ImGui::PushTextWrapPos(etroit ? 0.0f : -1.0f);
        ImGui::TextUnformatted(texte.empty() ? f1 : texte.c_str());
        ImGui::PopTextWrapPos();
        const float x = ImGui::GetWindowWidth() - ImGui::CalcTextSize(f1).x - 12.0f;
        if (!etroit && !texte.empty() && ImGui::GetItemRectSize().x + 30.0f < x) {
            ImGui::SameLine(x);
            ImGui::TextDisabled("%s", f1);
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

} // namespace croc
