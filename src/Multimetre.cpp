// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Multimetre.cpp — le multimètre tel qu'il est sur la paillasse : boîtier,
// afficheur à cristaux liquides, sélecteur rotatif et trois bornes.
//
// C'est le chapitre 4e ch.7 à lui tout seul : bornes, calibres, affichage « 1. »
// de dépassement, et les erreurs de branchement qui font fondre le fusible. On
// ne simplifie rien — c'est précisément ce que l'élève doit apprendre à manœuvrer.
//
// Le schéma garde les symboles normalisés : le boîtier s'ouvre dans une fenêtre
// quand on clique sur un voltmètre, un ampèremètre ou un multimètre.
#include "App.h"
#include "Format.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace croc {
namespace {

constexpr float kPi = 3.14159265f;

const ImU32 kEtui    = IM_COL32(245, 190, 30, 255);
const ImU32 kBoitier = IM_COL32(52, 56, 64, 255);
const ImU32 kLcd     = IM_COL32(190, 205, 178, 255);
const ImU32 kSegment = IM_COL32(20, 28, 22, 255);
const ImU32 kBlanc   = IM_COL32(245, 245, 245, 255);
const ImU32 kCordonRouge = IM_COL32(215, 40, 35, 255);
const ImU32 kCordonNoir  = IM_COL32(12, 12, 14, 255);

struct Position {
    ModeMultimetre mode;
    double calibre;              // pleine échelle, en unités SI
    const char* etiquette;       // comme sur l'appareil : « 20m » pour 20 mA
};

// Les douze crans, dans le sens des aiguilles d'une montre. Les tensions
// sont en haut, les intensités à droite, les résistances à gauche.
const Position kPositions[] = {
    {ModeMultimetre::Tension, 1000, "1000"},     {ModeMultimetre::Tension, 200, "200"},
    {ModeMultimetre::Tension, 20, "20"},         {ModeMultimetre::Tension, 2, "2"},
    {ModeMultimetre::Intensite, 0.002, "2m"},    {ModeMultimetre::Intensite, 0.02, "20m"},
    {ModeMultimetre::Intensite, 0.2, "200m"},    {ModeMultimetre::Intensite, 10, "10"},
    {ModeMultimetre::Resistance, 200, "200"},    {ModeMultimetre::Resistance, 2000, "2k"},
    {ModeMultimetre::Resistance, 20000, "20k"},  {ModeMultimetre::Resistance, 2000000, "2M"},
};
constexpr int kNbPositions = (int)(sizeof kPositions / sizeof kPositions[0]);

float anglePosition(int k) { return (-135.0f + 30.0f * (float)k) * kPi / 180.0f; }

ImU32 couleurMode(ModeMultimetre m)
{
    return m == ModeMultimetre::Tension     ? IM_COL32(255, 205, 60, 255)
           : m == ModeMultimetre::Intensite ? IM_COL32(255, 125, 105, 255)
                                            : IM_COL32(120, 215, 135, 255);
}

// Cran où se trouve le sélecteur ; le plus proche si le fichier en demandait un autre.
int positionDe(const Elem& e)
{
    int meilleure = 0;
    double ecart = 1e9;
    for (int k = 0; k < kNbPositions; ++k) {
        if (kPositions[k].mode != e.mode) continue;
        const double d = std::fabs(std::log10(std::max(1e-9, e.calibre) / kPositions[k].calibre));
        if (d < ecart) { ecart = d; meilleure = k; }
    }
    return meilleure;
}

// Un afficheur 3½ digits montre 1999 points : la résolution vaut donc le
// calibre divisé par 2000, et c'est elle qui fixe le nombre de décimales.
int decimalesPourCalibre(double calibre)
{
    if (calibre <= 0) return 2;
    return std::clamp((int)std::floor(std::log10(2000.0 / calibre)), 0, 3);
}

const char* uniteAffichee(const Elem& e)
{
    switch (e.mode) {
    case ModeMultimetre::Tension:   return "V";
    case ModeMultimetre::Intensite: return e.calibre < 1.0 ? "mA" : "A";
    default:                        return e.calibre >= 1e6 ? "MΩ" : e.calibre >= 1000 ? "kΩ" : "Ω";
    }
}

// Ce que montre l'écran : la valeur ramenée à l'unité du calibre, ou « 1. »
// quand elle déborde — exactement l'indication du TP.
std::string afficheur(const Elem& e)
{
    if (e.grillee) return "---";
    if (e.depassement) return "1.";
    double facteur = 1.0;
    if (e.mode == ModeMultimetre::Intensite && e.calibre < 1.0) facteur = 1e3;
    if (e.mode == ModeMultimetre::Resistance && e.calibre >= 1000) facteur = e.calibre >= 1e6 ? 1e-6 : 1e-3;
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimalesPourCalibre(e.calibre * facteur), e.lecture * facteur);
    std::string s(buf);
    for (char& c : s) if (c == '.') c = ',';
    return s;
}

// Chiffres à sept segments, comme sur l'écran d'un vrai appareil. Rend la
// largeur occupée ; ne dessine rien si `dl` est nul.
float septSegments(ImDrawList* dl, ImVec2 p, float h, const std::string& texte)
{
    // Bits : a (haut), b, c (droite), d (bas), e, f (gauche), g (milieu).
    static const int chiffres[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const float l = h * 0.52f, ep = std::max(1.0f, h * 0.12f), jeu = ep * 0.35f;
    float x = 0.0f;
    for (char c : texte) {
        if (c == ',' || c == '.') {
            if (dl) dl->AddCircleFilled(ImVec2(p.x + x - h * 0.05f, p.y + h), ep * 0.95f, kSegment, 8);
            x += h * 0.16f;
            continue;
        }
        const int bits = (c >= '0' && c <= '9') ? chiffres[c - '0'] : 0x40;
        if (dl) {
            const float g = p.x + x, d = g + l, m = p.y + h * 0.5f, b = p.y + h;
            const ImVec2 segments[7][2] = {
                {{g + jeu, p.y}, {d - jeu, p.y}}, {{d, p.y + jeu}, {d, m - jeu}}, {{d, m + jeu}, {d, b - jeu}},
                {{g + jeu, b}, {d - jeu, b}},     {{g, m + jeu}, {g, b - jeu}},   {{g, p.y + jeu}, {g, m - jeu}},
                {{g + jeu, m}, {d - jeu, m}}};
            for (int k = 0; k < 7; ++k)
                if (bits & (1 << k)) dl->AddLine(segments[k][0], segments[k][1], kSegment, ep);
        }
        x += l + h * 0.26f;
    }
    return x - h * 0.26f;
}

void texteCentre(ImDrawList* dl, ImVec2 c, float taille, ImU32 col, const char* texte)
{
    const ImVec2 t = ImGui::GetFont()->CalcTextSizeA(taille, 1e9f, 0.0f, texte);
    dl->AddText(ImGui::GetFont(), taille, ImVec2(c.x - t.x * 0.5f, c.y - t.y * 0.5f), col, texte);
}

// Repères du dessin, pour une largeur l : le sélecteur et les trois bornes.
ImVec2 centreSelecteur(ImVec2 o, float l) { return ImVec2(o.x + l * 0.5f, o.y + l * 0.80f); }
ImVec2 borneDixA(ImVec2 o, float l)       { return ImVec2(o.x + l * 0.20f, o.y + l * 1.32f); }
ImVec2 borneCom(ImVec2 o, float l)        { return ImVec2(o.x + l * 0.50f, o.y + l * 1.32f); }
ImVec2 borneVOhm(ImVec2 o, float l)       { return ImVec2(o.x + l * 0.80f, o.y + l * 1.32f); }

} // namespace

Elem vueMultimetre(const Elem& e)
{
    Elem v = e;
    if (e.kind != Kind::Voltmetre && e.kind != Kind::Amperemetre) return v;
    const bool volts = e.kind == Kind::Voltmetre;
    v.kind = Kind::Multimetre;
    v.mode = volts ? ModeMultimetre::Tension : ModeMultimetre::Intensite;
    v.lecture = e.grillee ? 0.0 : std::fabs(volts ? e.u : e.i);
    if (!calibreChoisi(e)) {
        // Le plus petit calibre qui convient, celui que le cours demande.
        v.calibre = volts ? 1000 : 10;
        for (const Position& p : kPositions)
            if (p.mode == v.mode && p.calibre >= v.lecture && p.calibre < v.calibre) v.calibre = p.calibre;
        if (v.lecture < 1e-6) v.calibre = volts ? 20 : 10;      // rien à mesurer : position de repos
    }
    v.depassement = v.lecture > v.calibre;
    // Le cordon rouge est déjà dans la bonne borne : ici, seul le calibre se règle.
    v.borne = (!volts && v.calibre >= 1.0) ? BorneMultimetre::DixAmperes : BorneMultimetre::VOhm;
    return v;
}

void dessineMultimetre(ImDrawList* dl, const Elem& e, ImVec2 o, float l, ImU32 contour, int cran)
{
    const float h = l * kHauteurMultimetre;
    const bool detail = l >= 170.0f;          // en petit, les inscriptions seraient illisibles
    if (cran < 0) cran = positionDe(e);

    // ── Boîtier ──────────────────────────────────────────────────────────
    dl->AddRectFilled(o, ImVec2(o.x + l, o.y + h), kEtui, l * 0.10f);
    dl->AddRectFilled(ImVec2(o.x + l * 0.05f, o.y + l * 0.05f), ImVec2(o.x + l * 0.95f, o.y + h - l * 0.05f), kBoitier, l * 0.07f);
    dl->AddRect(o, ImVec2(o.x + l, o.y + h), contour, l * 0.10f, ImDrawFlags_None, std::max(1.0f, l * 0.008f));

    // ── Écran ────────────────────────────────────────────────────────────
    const ImVec2 e1(o.x + l * 0.11f, o.y + l * 0.10f), e2(o.x + l * 0.89f, o.y + l * 0.35f);
    dl->AddRectFilled(e1, e2, kLcd, l * 0.02f);
    dl->AddRect(e1, e2, IM_COL32(20, 22, 26, 255), l * 0.02f, ImDrawFlags_None, std::max(1.0f, l * 0.008f));
    if (l >= 24.0f) {                          // rien à lire sur l'icône de la barre
        const std::string lecture = afficheur(e);
        const float hc = l * 0.15f, y = e1.y + l * 0.05f;
        const float droite = e2.x - l * 0.17f;
        // Le « 1. » de dépassement s'allume tout à gauche de l'écran.
        const float x = e.depassement ? e1.x + l * 0.05f : droite - septSegments(nullptr, e1, hc, lecture);
        septSegments(dl, ImVec2(x, y), hc, lecture);
        texteCentre(dl, ImVec2(e2.x - l * 0.08f, y + hc * 0.72f), l * 0.085f, kSegment, uniteAffichee(e));
    }

    // ── Sélecteur rotatif ────────────────────────────────────────────────
    const ImVec2 c = centreSelecteur(o, l);
    auto autour = [&](float angle, float r) { return ImVec2(c.x + std::cos(angle) * r * l, c.y + std::sin(angle) * r * l); };
    for (int k = 0; k < kNbPositions; ++k) {
        const float a = anglePosition(k);
        const ImU32 col = couleurMode(kPositions[k].mode);
        if (!detail) {
            dl->AddCircleFilled(autour(a, 0.29f), std::max(0.8f, l * 0.022f), col, 8);
            continue;
        }
        dl->AddLine(autour(a, 0.195f), autour(a, 0.215f), col, l * 0.010f);
        const ImVec2 p = autour(a, 0.285f);
        if (k == cran) {
            const float demi = std::max(l * 0.062f, ImGui::GetFont()->CalcTextSizeA(l * 0.062f, 1e9f, 0.0f, kPositions[k].etiquette).x * 0.5f + l * 0.018f);
            dl->AddRectFilled(ImVec2(p.x - demi, p.y - l * 0.062f), ImVec2(p.x + demi, p.y + l * 0.062f), col, l * 0.062f);
        }
        texteCentre(dl, p, l * 0.062f, k == cran ? kCordonNoir : col, kPositions[k].etiquette);
    }
    if (detail) {
        texteCentre(dl, autour(-kPi / 2, 0.385f), l * 0.085f, couleurMode(ModeMultimetre::Tension), "V");
        texteCentre(dl, autour(kPi / 6, 0.400f), l * 0.085f, couleurMode(ModeMultimetre::Intensite), "A");
        texteCentre(dl, autour(kPi * 5 / 6, 0.400f), l * 0.085f, couleurMode(ModeMultimetre::Resistance), "Ω");
    }
    const float a = anglePosition(cran), rb = detail ? 0.17f : 0.22f;
    dl->AddCircleFilled(c, l * rb, IM_COL32(24, 26, 31, 255), 40);
    dl->AddCircle(c, l * rb, IM_COL32(110, 116, 126, 255), 40, std::max(1.0f, l * 0.008f));
    // La barrette qu'on tourne, et son index blanc du côté du calibre choisi.
    dl->AddLine(autour(a + kPi, rb * 0.85f), autour(a, rb * 0.85f), IM_COL32(82, 88, 98, 255), l * 0.085f);
    dl->AddLine(autour(a, rb * 0.25f), autour(a, rb * 0.92f), kBlanc, std::max(1.2f, l * 0.022f));

    // ── Bornes et cordons ────────────────────────────────────────────────
    const ImVec2 bornes[] = {borneDixA(o, l), borneCom(o, l), borneVOhm(o, l)};
    const ImVec2 rouge = e.borne == BorneMultimetre::DixAmperes ? bornes[0] : bornes[2];
    for (const ImVec2& b : bornes) {
        dl->AddCircleFilled(b, l * 0.055f, IM_COL32(150, 152, 158, 255), 24);
        dl->AddCircleFilled(b, l * 0.035f, IM_COL32(8, 8, 10, 255), 20);
    }
    if (detail) {
        const float y = o.y + l * 1.215f;
        texteCentre(dl, ImVec2(bornes[0].x, y), l * 0.062f, kBlanc, "10 A");
        texteCentre(dl, ImVec2(bornes[1].x, y), l * 0.062f, kBlanc, "COM");
        texteCentre(dl, ImVec2(bornes[2].x, y), l * 0.062f, kBlanc, "V Ω mA");
    }
    for (int k = 0; k < 2; ++k) {
        const ImVec2 b = k ? rouge : bornes[1];
        const ImU32 col = k ? kCordonRouge : kCordonNoir;
        dl->AddLine(b, ImVec2(b.x, o.y + h), col, l * 0.050f);
        dl->AddCircleFilled(b, l * 0.050f, col, 20);
        dl->AddCircle(b, l * 0.050f, IM_COL32(200, 200, 205, 160), 20, std::max(1.0f, l * 0.006f));
    }
}

// La face avant en grand. Rend vrai si l'élève a changé un réglage.
bool reglerMultimetre(Elem& e)
{
    Elem mm = vueMultimetre(e);
    const bool complet = e.kind == Kind::Multimetre;   // sinon une seule fonction, bornes fixes
    bool change = false;
    const ImGuiViewport* vue = ImGui::GetMainViewport();
    const float dispo = ImGui::GetContentRegionAvail().x;
    const float l = std::max(175.0f, std::min({dispo, 330.0f, vue->WorkSize.y * 0.60f / kHauteurMultimetre}));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (dispo - l) * 0.5f));
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("face", ImVec2(l, l * kHauteurMultimetre));

    // Le sélecteur suit le doigt, mais le calibre n'est changé qu'au lâcher :
    // passer sur les ampères au vol ferait fondre le fusible.
    const ImVec2 s = ImGui::GetIO().MousePos, c = centreSelecteur(o, l);
    const float dx = s.x - c.x, dy = s.y - c.y, d = std::sqrt(dx * dx + dy * dy);
    static bool tourne = false;
    static int  cran = -1;
    if (ImGui::IsItemActivated()) {
        tourne = d < l * 0.37f;
        cran = positionDe(mm);
    }
    if (ImGui::IsItemActive() && tourne && d > l * 0.06f) {
        const int vise = ((int)std::lround((std::atan2(dy, dx) * 180.0f / kPi + 135.0f) / 30.0f) + kNbPositions) % kNbPositions;
        if (complet || kPositions[vise].mode == mm.mode) cran = vise;
    }
    const bool enMain = tourne && (ImGui::IsItemActive() || ImGui::IsItemDeactivated());
    if (ImGui::IsItemDeactivated()) {
        const Position& p = kPositions[std::max(0, cran)];
        if (tourne && (p.mode != mm.mode || p.calibre != mm.calibre)) {
            mm.mode = p.mode;
            mm.calibre = p.calibre;
            e.mode = complet ? p.mode : ModeMultimetre::Intensite;   // calibre choisi
            e.calibre = p.calibre;
            change = true;
        }
        auto touche = [&](ImVec2 b) { return std::fabs(s.x - b.x) < l * 0.13f && std::fabs(s.y - b.y) < l * 0.15f; };
        BorneMultimetre borne = mm.borne;
        if (complet && !tourne && touche(borneDixA(o, l))) borne = BorneMultimetre::DixAmperes;
        if (complet && !tourne && touche(borneVOhm(o, l))) borne = BorneMultimetre::VOhm;
        if (borne != mm.borne) { e.borne = borne; change = true; }
        tourne = false;
    }
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    dessineMultimetre(ImGui::GetWindowDrawList(), mm, o, l, IM_COL32(60, 50, 20, 255), enMain ? cran : -1);

    // ── Un seul message, le plus utile ───────────────────────────────────
    const ImVec4 rouge(0.72f, 0.19f, 0.12f, 1.0f);
    ImGui::PushTextWrapPos(0.0f);
    const bool surDixA = mm.borne == BorneMultimetre::DixAmperes;
    if (mm.grillee) {
        ImGui::TextColored(rouge, "Fusible fondu : vérifie le branchement, puis remplace-le.");
        if (ImGui::Button("Remplacer le fusible")) { e.grillee = false; change = true; }
    } else if (mm.mode != ModeMultimetre::Intensite && surDixA) {
        ImGui::TextColored(rouge, "Remets le cordon rouge sur la borne V Ω mA.");
    } else if (mm.mode == ModeMultimetre::Intensite && mm.calibre >= 1.0 && !surDixA) {
        ImGui::TextColored(rouge, "Le calibre 10 A se mesure avec le cordon rouge sur la borne 10 A.");
    } else if (mm.mode == ModeMultimetre::Intensite && mm.calibre < 1.0 && surDixA) {
        ImGui::TextColored(rouge, "Ce calibre se mesure avec le cordon rouge sur la borne V Ω mA.");
    } else if (mm.depassement) {
        ImGui::TextColored(rouge, "Dépassement : passe au calibre supérieur.");
    } else if (mm.mode == ModeMultimetre::Tension) {
        ImGui::TextDisabled("Voltmètre : se branche en dérivation.");
    } else if (mm.mode == ModeMultimetre::Intensite) {
        ImGui::TextDisabled("Ampèremètre : se branche en série, jamais en dérivation.");
    } else {
        ImGui::TextDisabled("Ohmmètre : se branche hors circuit, sur le composant seul.");
    }
    ImGui::TextDisabled("Tourne le sélecteur, ou touche un calibre.");
    ImGui::PopTextWrapPos();
    return change;
}

std::string lectureMultimetre(const Elem& appareil)
{
    const Elem e = vueMultimetre(appareil);
    if (e.grillee) return "fusible fondu";
    return afficheur(e) + " " + uniteAffichee(e);
}

} // namespace croc
