// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// FaceOscillo.cpp — la face avant de l'oscilloscope de paillasse, dans sa fenêtre.
//
// Écran à gauche, puis de gauche à droite : réglages du spot, voies verticales, base de
// temps, déclenchement. Tout se manœuvre comme sur l'appareil : on tourne un bouton en
// tirant autour de son axe (ou à la molette), on bascule un commutateur en cliquant sur
// la position voulue, et on pose une sonde en cliquant sur une prise.
#include "App.h"
#include "Format.h"
#include "Oscillo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace croc {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kLargeur = 1000, kHauteur = 446, kCoupe = 424;       // la face, dans ses propres unités
constexpr float kDepart = 135, kCourse = 270;          // un bouton va de 7 h 30 à 16 h 30

const ImU32 kFace = IM_COL32(205, 199, 184, 255), kFaceOmbre = IM_COL32(150, 145, 132, 255), kTexte = IM_COL32(42, 42, 46, 255);
const ImU32 kBleu = IM_COL32(40, 84, 140, 255), kVert = IM_COL32(28, 104, 66, 255), kOrange = IM_COL32(176, 78, 20, 255);
const ImU32 kBouton = IM_COL32(118, 110, 94, 255), kBoutonClair = IM_COL32(214, 207, 190, 255), kNoir = IM_COL32(28, 28, 31, 255), kCurseur = IM_COL32(250, 247, 238, 255);
const ImU32 kCordon[2] = {IM_COL32(198, 62, 35, 255), IM_COL32(20, 110, 200, 255)};

std::string volts(double v) { return v < 0.999 ? fmtCourt(v * 1e3, 0) + " mV" : fmtCourt(v, 0) + " V"; }
std::string secondes(double t)
{
    return t < 0.999e-3 ? fmtCourt(t * 1e6, 0) + " µs" : t < 0.999 ? fmtCourt(t * 1e3, 0) + " ms" : fmtCourt(t, 0) + " s";
}

// Dessine et manœuvre, dans les unités de la face.
struct Face {
    ImDrawList* dl;
    ImVec2 o;
    float  u;                                          // pixels par unité
    std::string* aide;

    ImVec2 P(float x, float y) const { return ImVec2(o.x + x * u, o.y + y * u); }
    ImVec2 autour(float x, float y, float r, float degres) const
    {
        const float a = degres * kPi / 180;
        return P(x + r * std::cos(a), y + r * std::sin(a));
    }
    void texte(float x, float y, const char* s, ImU32 col = kTexte, float taille = 8.2f) const
    {
        const float h = taille * u;
        const ImVec2 t = ImGui::GetFont()->CalcTextSizeA(h, 1e9f, 0, s);
        dl->AddText(ImGui::GetFont(), h, ImVec2(P(x, y).x - t.x * 0.5f, P(x, y).y - t.y * 0.5f), col, s);
    }
    void cadre(float x1, float y1, float x2, float y2, ImU32 col) const { dl->AddRect(P(x1, y1), P(x2, y2), col, 4 * u, 0, std::max(1.0f, 1.1f * u)); }

    bool zone(const char* id, float x, float y, float dx, float dy) const
    {
        ImGui::SetCursorScreenPos(P(x - dx, y - dy));
        return ImGui::InvisibleButton(id, ImVec2(2 * dx * u, 2 * dy * u));
    }
    void expliquer(const std::string& s) const
    {
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && !ImGui::IsItemActive()) return;
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        *aide = s;
    }
    void dessineBouton(float x, float y, float r, float degres, ImU32 col = kBouton) const
    {
        dl->AddCircleFilled(P(x + 1.5f, y + 2), r * u, IM_COL32(0, 0, 0, 60), 40);
        dl->AddCircleFilled(P(x, y), r * u, col, 40);
        for (int k = 0; k < 24; ++k) dl->AddLine(autour(x, y, r * 0.86f, k * 15 + degres), autour(x, y, r, k * 15 + degres), IM_COL32(60, 55, 45, 120), 0.8f * u);
        dl->AddCircleFilled(P(x, y), r * 0.74f * u, IM_COL32(170, 163, 147, 255), 32);
        dl->AddCircle(P(x, y), r * u, IM_COL32(50, 46, 38, 200), 40, 0.8f * u);
        dl->AddLine(autour(x, y, r * 0.25f, degres), autour(x, y, r * 0.95f, degres), kNoir, std::max(1.2f, 1.7f * u));
    }

    // Rotation demandée depuis l'image d'avant, en degrés : glisser autour de l'axe, molette,
    // ou simple clic (à droite de l'axe : un cran de plus ; à gauche : un de moins).
    float rotation(float x, float y, float cran) const
    {
        static ImGuiID tenu = 0;
        static float total = 0;
        static ImVec2 depart;
        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 c = P(x, y);
        float d = 0;
        if (ImGui::IsItemHovered() && io.MouseWheel != 0) d += io.MouseWheel > 0 ? cran : -cran;
        if (ImGui::IsItemActivated()) { tenu = ImGui::GetItemID(); total = 0; depart = io.MousePos; }
        if (ImGui::IsItemActive() && tenu == ImGui::GetItemID()) {
            const ImVec2 a(io.MousePos.x - io.MouseDelta.x - c.x, io.MousePos.y - io.MouseDelta.y - c.y), b(io.MousePos.x - c.x, io.MousePos.y - c.y);
            const float mini = 5 * u;
            total += std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y);
            if (total > 3 && a.x * a.x + a.y * a.y > mini * mini && b.x * b.x + b.y * b.y > mini * mini)
                d += std::atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y) * 180 / kPi;
        }
        if (ImGui::IsItemDeactivated() && total <= 3) d += depart.x >= c.x ? cran : -cran;
        return d;
    }

    // Bouton continu. Double-clic : retour à `repos`.
    void potentiometre(const char* id, float x, float y, float r, double& v, double mini, double maxi, double repos, const std::string& quoi) const
    {
        zone(id, x, y, r + 7, r + 5);
        const float d = rotation(x, y, 6);
        if (d != 0) v = std::clamp(v + d / kCourse * (maxi - mini), mini, maxi);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) v = repos;
        expliquer(quoi);
        for (int k = 0; k <= 10; ++k) {
            const float a = kDepart + kCourse * k / 10;
            dl->AddLine(autour(x, y, r + 1.5f, a), autour(x, y, r + 3.5f, a), kTexte, 0.7f * u);
        }
        dessineBouton(x, y, r, kDepart + kCourse * (float)((v - mini) / (maxi - mini)));
    }

    // Poussoir ; rend vrai quand on le presse.
    bool poussoir(const char* id, float x, float y, bool enfonce, const std::string& quoi, ImU32 col = kBoutonClair) const
    {
        const bool clic = zone(id, x, y, 10, 9);
        expliquer(quoi);
        const bool bas = enfonce || ImGui::IsItemActive();
        dl->AddRectFilled(P(x - 7.5f, y - 6.5f), P(x + 7.5f, y + 6.5f), IM_COL32(70, 66, 56, 255), 1.5f * u);
        const float e = bas ? 1.8f : 0;
        dl->AddRectFilled(P(x - 6.5f + e, y - 5.5f + e), P(x + 6.5f - e * 0.3f, y + 5.5f - e * 0.3f), bas ? IM_COL32(150, 142, 122, 255) : col, 1.2f * u);
        return clic;
    }

    // Commutateur à glissière : clic sur une position, ou molette.
    bool glissiere(const char* id, float x, float y, float pas, int n, int& v, bool vertical, const std::string& quoi) const
    {
        const float demi = 0.5f * pas * n, l = 7;
        zone(id, x, y, vertical ? l + 2 : demi, vertical ? demi : l + 2);
        expliquer(quoi);
        const int avant = v;
        const ImVec2 s = ImGui::GetIO().MousePos;
        if (ImGui::IsItemActive()) v = std::clamp((int)std::floor(((vertical ? s.y - P(x, y).y : s.x - P(x, y).x) / u + demi) / pas), 0, n - 1);
        if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0) v = std::clamp(v + (ImGui::GetIO().MouseWheel > 0) * 2 - 1, 0, n - 1);
        const float q = (v - 0.5f * (n - 1)) * pas;
        if (vertical) {
            dl->AddRectFilled(P(x - 4, y - demi + 1), P(x + 4, y + demi - 1), kNoir, 1.5f * u);
            dl->AddRectFilled(P(x - 7, y + q - 4.5f), P(x + 7, y + q + 4.5f), kCurseur, 1.2f * u);
            dl->AddRect(P(x - 7, y + q - 4.5f), P(x + 7, y + q + 4.5f), kNoir, 1.2f * u, 0, 0.8f * u);
            dl->AddLine(P(x - 5, y + q), P(x + 5, y + q), kTexte, 0.8f * u);
        } else {
            dl->AddRectFilled(P(x - demi + 1, y - 4), P(x + demi - 1, y + 4), kNoir, 1.5f * u);
            dl->AddRectFilled(P(x + q - 4.5f, y - 7), P(x + q + 4.5f, y + 7), kCurseur, 1.2f * u);
            dl->AddRect(P(x + q - 4.5f, y - 7), P(x + q + 4.5f, y + 7), kNoir, 1.2f * u, 0, 0.8f * u);
            dl->AddLine(P(x + q, y - 5), P(x + q, y + 5), kTexte, 0.8f * u);
        }
        return v != avant;
    }
    void voyant(float x, float y, bool allume) const
    {
        if (allume) dl->AddCircleFilled(P(x, y), 6 * u, IM_COL32(90, 255, 120, 90), 20);
        dl->AddCircleFilled(P(x, y), 2.8f * u, allume ? IM_COL32(120, 255, 140, 255) : IM_COL32(60, 84, 62, 255), 16);
    }
    void prise(float x, float y, ImU32 cordon) const
    {
        dl->AddCircleFilled(P(x, y), 16 * u, IM_COL32(176, 176, 180, 255), 36);
        dl->AddCircle(P(x, y), 16 * u, IM_COL32(80, 80, 84, 255), 36, u);
        dl->AddCircleFilled(P(x, y), 10 * u, IM_COL32(18, 18, 20, 255), 30);
        if (!cordon) { dl->AddCircleFilled(P(x, y), 2.5f * u, IM_COL32(210, 190, 120, 255), 14); return; }
        dl->PushClipRect(P(0, 0), P(kLargeur, kHauteur), true);
        dl->AddBezierCubic(P(x, y), P(x, y + 30), P(x - 8, y + 50), P(x - 8, y + 90), cordon, 7 * u, 24);
        dl->PopClipRect();
        dl->AddCircleFilled(P(x, y), 12 * u, IM_COL32(50, 50, 54, 255), 32);
        dl->AddCircle(P(x, y), 12 * u, cordon, 32, 1.6f * u);
    }
};

// Sélecteur gradué. Les crans vont de `a0`, tous les `da` degrés ; un clic sur une graduation s'y rend.
int rangVise(ImVec2 s, ImVec2 c, float a0, float da, int n)
{
    float a = std::atan2(s.y - c.y, s.x - c.x) * 180 / kPi - a0;
    while (a < -da * 0.5f) a += 360;
    while (a >= 360 - da * 0.5f) a -= 360;
    const int k = (int)std::lround(a / da);
    return k < n ? k : a - (n - 1) * da < 360 - a ? n - 1 : 0;
}

void choixSonde(App& app, const char* id, std::string& source, bool* sonde10, bool calibration)
{
    if (!ImGui::BeginPopup(id)) return;
    ImGui::TextDisabled("Où poser la sonde ?");
    if (ImGui::Selectable("Nulle part", source.empty())) source.clear();
    if (calibration && ImGui::Selectable("Sortie CAL de l'appareil (1 kHz, 0,5 V)", source == kSondeCalibration)) source = kSondeCalibration;
    ImGui::Separator();
    int n = 0;
    for (const Elem& e : app.circuit.elems) {
        if (!mesurable(e)) continue;
        ++n;
        if (ImGui::Selectable(e.nom.c_str(), e.nom == source)) source = e.nom;
    }
    if (!n) ImGui::TextDisabled("Le montage est vide.");
    if (sonde10) {
        ImGui::Separator();
        ImGui::Checkbox("Sonde ×10 (divise la tension par 10)", sonde10);
    }
    ImGui::EndPopup();
}

// ── Écran ────────────────────────────────────────────────────────────────

void dessineEcran(const Face& f, const Oscillo& o, float chauffe)
{
    ImDrawList* dl = f.dl;
    const float x0 = 46, y0 = 56, div = 33;
    const ImVec2 v1 = f.P(x0 - 10, y0 - 10), v2 = f.P(x0 + 10 * div + 10, y0 + 8 * div + 10);
    dl->AddRectFilled(f.P(8, 20), f.P(416, 376), IM_COL32(146, 141, 128, 255), 14 * f.u);
    dl->AddRectFilled(f.P(20, 32), f.P(404, 346), IM_COL32(104, 100, 90, 255), 10 * f.u);
    dl->AddRectFilled(f.P(28, 40), f.P(396, 338), IM_COL32(40, 40, 42, 255), 8 * f.u);
    const float l = o.marche ? (float)o.eclairage * chauffe : 0;
    auto mel = [&](int a, int b) { return (int)(a + (b - a) * l); };
    dl->AddRectFilled(v1, v2, IM_COL32(mel(16, 30), mel(42, 138), mel(66, 204), 255), 4 * f.u);

    const ImU32 trame = IM_COL32(mel(44, 8), mel(74, 52), mel(100, 92), 200);
    const float ep = std::max(1.0f, 0.7f * f.u);
    for (int k = 0; k <= 10; ++k) dl->AddLine(f.P(x0 + k * div, y0), f.P(x0 + k * div, y0 + 8 * div), trame, k == 5 ? ep * 1.6f : ep);
    for (int k = 0; k <= 8; ++k) dl->AddLine(f.P(x0, y0 + k * div), f.P(x0 + 10 * div, y0 + k * div), trame, k == 4 ? ep * 1.6f : ep);
    for (int k = 0; k <= 50; ++k) dl->AddLine(f.P(x0 + k * div / 5, y0 + 4 * div - 2.5f), f.P(x0 + k * div / 5, y0 + 4 * div + 2.5f), trame, ep);
    for (int k = 0; k <= 40; ++k) dl->AddLine(f.P(x0 + 5 * div - 2.5f, y0 + k * div / 5), f.P(x0 + 5 * div + 2.5f, y0 + k * div / 5), trame, ep);
    // Repères du temps de montée : 0 %, 10 %, 90 %, 100 %.
    const std::pair<float, const char*> reperes[] = {{1.5f, "100"}, {2.0f, "90"}, {6.0f, "10"}, {6.5f, "0"}};
    for (const auto& [y, s] : reperes) {
        for (int k = 0; k < 50; ++k) dl->AddLine(f.P(x0 + (k + 0.3f) * div / 5, y0 + y * div), f.P(x0 + (k + 0.5f) * div / 5, y0 + y * div), trame, ep);
        f.texte(x0 + 8, y0 + y * div - 4, s, trame, 6);
    }
    if (!o.marche || chauffe <= 0) return;

    // ── Trace : un halo, puis le trait. Elle pâlit là où le spot va vite. ─
    dl->PushClipRect(v1, v2, true);
    const double flou = std::fabs(o.focus - 0.5) * 2;
    const float coeur = f.u * (1.5f + 7 * (float)(flou * flou));
    const double a = o.rotation * kPi / 180, ca = std::cos(a), sa = std::sin(a);
    auto lieu = [&](double x, double y) {
        x -= 5;
        if (o.localiser) { x = 4.4 * std::tanh(x / 6); y = 3.4 * std::tanh(y / 6); }
        x = std::clamp(x, -40.0, 40.0);
        y = std::clamp(y, -40.0, 40.0);
        return f.P(x0 + div * (float)(5 + x * ca - y * sa), y0 + div * (float)(4 - x * sa - y * ca));
    };
    auto peindre = [&](const TraceOscillo& t, int comme) {
        const TraceOscillo* q = &t;
        TraceOscillo copie;
        if (comme != t.voie) { copie = t; copie.voie = comme; q = &copie; }
        const std::size_t n = q->x.size();
        if (!n) return;
        const double lum0 = (q->b ? o.intensiteB : o.intensite) * q->eclat * chauffe * (o.localiser ? 1.3 : 1) / (1 + 1.5 * flou);
        // Partage par découpage : on voit les hachures aux balayages les plus rapides.
        const bool hache = o.partage == Partage::Chop && o.voies == Voies::Deux && q->voie < 2 && !o.xy;
        const double parDiv = q->b ? o.dureeB() : o.dureeA();
        ImVec2 p = lieu(o.abscisse(*q, 0), o.ordonnee(*q, 0));
        auto trait = [&](ImVec2 a, ImVec2 b, double lum) {
            const int alpha = (int)(255 * std::clamp(lum, 0.0, 1.0));
            if (alpha < 3) return;
            dl->AddLine(a, b, IM_COL32(120, 235, 255, alpha / 3), coeur * 3.4f);
            dl->AddLine(a, b, IM_COL32(222, 255, 250, alpha), coeur);
        };
        if (n == 1 || (o.xy && n > 1)) {
            const ImVec2 s = lieu(o.abscisse(*q, n - 1), o.ordonnee(*q, n - 1));
            bool fixe = true;
            for (std::size_t k = 0; k < n && fixe; ++k) fixe = q->v1[k] == q->v1[0] && q->v2[k] == q->v2[0];
            if (fixe || n == 1) dl->AddCircleFilled(s, coeur * 1.8f, IM_COL32(222, 255, 250, (int)(255 * std::clamp(1.6 * lum0, 0.0, 1.0))), 16);
            if (fixe) return;
        }
        for (std::size_t k = 1; k < n; ++k) {
            const ImVec2 s = lieu(o.abscisse(*q, k), o.ordonnee(*q, k));
            const double dx = s.x - p.x, dy = s.y - p.y, d = std::sqrt(dx * dx + dy * dy);
            double lum = 2.2 * lum0;
            if (!o.xy && d > 0) lum *= std::clamp(0.22 + 0.9 * std::fabs(dx) / d, 0.22, 1.0);
            if (q->x[k] >= q->debutB && q->x[k] <= q->finB && q->finB > 0) lum *= 1.9;      // surlignée par B
            else if (q->finB > 0) lum *= 0.75;
            const bool coupe = hache && parDiv <= 1e-5 && (std::fmod(q->x[k] * parDiv / 2e-6, 1.0) < 0.5) == (q->voie == 0);
            if (!coupe) trait(p, s, lum);
            p = s;
        }
        // Balayage lent : le spot lui-même.
        if (!q->b && q->x.back() < 9.99f && !o.xy && o.dureeA() >= 0.05 && q->eclat == 1.0) dl->AddCircleFilled(p, coeur * 1.7f, IM_COL32(235, 255, 252, 255), 14);
    };
    for (const TraceOscillo& t : o.traces) peindre(t, t.voie);
    if (o.voirDeclenchement && !o.traces.empty() && !o.xy) peindre(o.traces.back(), 3);
    dl->PopClipRect();
}

} // namespace

void fenetreOscilloscope(App& app)
{
    Oscillo& o = app.oscillo;
    static double avant = 0;
    static std::string texteMontage;
    if (!app.oscilloOuvert) { o.aVif = false; o.vivant = false; avant = app.tempsSimule; return; }

    o.brancher(app.circuit);
    static bool premiere = true;
    if (premiere || (o.voie[0].source.empty() && o.voie[1].source.empty() && !app.oscilloLibre)) {
        // Première ouverture : les sondes de l'oscilloscope simple, sinon ce qu'il y a à voir.
        auto existe = [&](const std::string& s) { return std::any_of(app.circuit.elems.begin(), app.circuit.elems.end(), [&](const Elem& e) { return e.nom == s && mesurable(e); }); };
        o.voie[0].source = existe(app.voieA) ? app.voieA : "";
        o.voie[1].source = existe(app.voieB) ? app.voieB : "";
        for (Kind k : {Kind::Gbf, Kind::Voltmetre, Kind::Point, Kind::Pile})
            for (const Elem& e : app.circuit.elems) if (o.voie[0].source.empty() && e.kind == k) o.voie[0].source = e.nom;
        if (o.voie[0].source.empty()) o.voie[0].source = kSondeCalibration;
        o.autoregler(app.circuit);
        app.oscilloLibre = true;
        premiere = false;
    }

    // ── Fenêtre, aux proportions de l'appareil ───────────────────────────
    const ImGuiViewport* vue = ImGui::GetMainViewport();
    const ImGuiStyle& st = ImGui::GetStyle();
    // Écran plus haut que large (tablette debout) : l'écran au-dessus, les commandes dessous, en plus grand.
    const bool debout = vue->Size.y > vue->Size.x;
    const float fl = debout ? kLargeur - kCoupe : kLargeur, fh = debout ? kHauteur + kCoupe - 50 : kHauteur;
    const float bas = ImGui::GetFrameHeightWithSpacing() + 2 * ImGui::GetTextLineHeightWithSpacing();
    const float horsFace = ImGui::GetFrameHeight() + 2 * st.WindowPadding.y + bas;
    const float large = std::min(vue->Size.x * 0.98f, (vue->Size.y * 0.97f - horsFace) * fl / fh);
    const ImVec2 taille(large, std::min((large - 2 * st.WindowPadding.x) * fh / fl + horsFace, vue->Size.y));
    // Tablette qu'on tourne : la fenêtre reprend sa place.
    static bool couchee = false;
    const ImGuiCond quand = couchee == debout ? ImGuiCond_Always : ImGuiCond_Appearing;
    couchee = !debout;
    ImGui::SetNextWindowSize(taille, quand);
    ImGui::SetNextWindowPos(ImVec2(vue->Pos.x + (vue->Size.x - large) * 0.5f, vue->Pos.y + (vue->Size.y - taille.y) * 0.5f), quand);
    ImGui::SetNextWindowSizeConstraints(ImVec2(420, 260), vue->Size);
    // Un doigt qui rate un bouton ne déplace pas l'appareil : il ne se prend que par sa barre de titre.
    static ImRect titre;
    const bool surTitre = titre.Contains(ImGui::GetIO().MousePos);
    const bool visible = ImGui::Begin("Oscilloscope de paillasse", &app.oscilloOuvert,
                                      ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                          ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings | (surTitre ? 0 : ImGuiWindowFlags_NoMove));
    titre = ImGui::GetCurrentWindow()->TitleBarRect();
    std::string aide;
    if (visible) {
        const ImVec2 dispo = ImGui::GetContentRegionAvail();
        const float u = std::max(0.3f, std::min(dispo.x / fl, (dispo.y - bas) / fh));
        ImVec2 coin = ImGui::GetCursorScreenPos();
        const ImVec2 curseur = coin;
        coin.x += std::max(0.0f, (dispo.x - fl * u) * 0.5f);
        const ImVec2 fond(coin.x + fl * u, coin.y + fh * u);
        const Face ecran{ImGui::GetWindowDrawList(), debout ? ImVec2(coin.x + (fl - kCoupe) * 0.5f * u, coin.y) : coin, u, &aide};
        const Face f{ImGui::GetWindowDrawList(), debout ? ImVec2(coin.x - kCoupe * u, fond.y - kHauteur * u) : coin, u, &aide};
        ImDrawList* dl = f.dl;

        static float chauffe = 1;
        chauffe = o.marche ? std::min(1.0f, chauffe + ImGui::GetIO().DeltaTime / 0.8f) : 0;

        // ── Coffret ──────────────────────────────────────────────────────
        dl->AddRectFilled(coin, fond, kFaceOmbre, 12 * u);
        dl->AddRectFilled(ImVec2(coin.x + 3 * u, coin.y + 3 * u), ImVec2(fond.x - 3 * u, fond.y - 4 * u), kFace, 10 * u);
        dessineEcran(ecran, o, chauffe);
        ecran.texte(212, 12, "CrocElec", kBleu, 11);
        if (!debout) {
            dl->AddLine(f.P(kCoupe, 8), f.P(kCoupe, kHauteur - 8), IM_COL32(120, 115, 103, 255), 2 * u);
            f.texte(212, 395, "OSCILLOSCOPE  2 VOIES", kTexte, 10);
            f.texte(212, 411, "deux bases de temps", kTexte, 8);
            for (float x : {18.0f, 406.0f}) { dl->AddCircleFilled(f.P(x, 428), 5 * u, IM_COL32(120, 116, 106, 255), 18); dl->AddLine(f.P(x - 3, 425), f.P(x + 3, 431), kNoir, u); }
        }

        // ── Spot ─────────────────────────────────────────────────────────
        const float xs = 468;
        f.texte(xs, 66, "INTENSITÉ A");
        f.potentiometre("intA", xs, 90, 13, o.intensite, 0, 1, 0.6, "INTENSITÉ A : luminosité de la trace.");
        f.texte(xs, 117, "INTENSITÉ B");
        f.potentiometre("intB", xs, 138, 11, o.intensiteB, 0, 1, 0.7, "INTENSITÉ B : luminosité de la trace de la base de temps B.");
        f.texte(xs, 163, "ROTATION");
        {
            f.zone("rot", xs, 179, 11, 11);
            o.rotation = std::clamp(o.rotation + f.rotation(xs, 179, 6) / 40.0, -5.0, 5.0);
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) o.rotation = 0;
            f.expliquer("ROTATION : vis qui redresse la trace si elle est penchée.");
            dl->AddCircleFilled(f.P(xs, 179), 8 * u, kNoir, 24);
            const float r = (float)o.rotation * 40;
            dl->AddLine(f.autour(xs, 179, 6, r), f.autour(xs, 179, -6, r), IM_COL32(170, 170, 175, 255), 2 * u);
        }
        f.texte(xs, 205, "LOCALISER");
        f.poussoir("loc", xs, 220, false, "LOCALISER : tant qu'on appuie, la trace est ramenée dans l'écran. Utile quand elle est perdue.");
        o.localiser = ImGui::IsItemActive();
        f.texte(xs, 243, "ÉCLAIRAGE");
        f.potentiometre("ecl", xs, 264, 11, o.eclairage, 0, 1, 0.6, "ÉCLAIRAGE : lumière du quadrillage.");
        f.texte(xs, 291, "FOCUS");
        f.potentiometre("foc", xs, 312, 11, o.focus, 0, 1, 0.5, "FOCUS : netteté du spot. Le meilleur réglage est au milieu.");
        f.texte(xs, 346, "MARCHE", kTexte, 8.2f);
        f.voyant(445, 366, o.marche);
        if (f.zone("marche", 476, 366, 16, 12)) { o.marche = !o.marche; if (!o.marche) chauffe = 0; }
        f.expliquer(o.marche ? "Éteindre l'appareil." : "Mettre l'appareil en marche.");
        dl->AddRectFilled(f.P(463, 356), f.P(489, 376), IM_COL32(70, 66, 56, 255), 2 * u);
        dl->AddRectFilled(f.P(o.marche ? 466 : 464, o.marche ? 359 : 357), f.P(487, 374), kNoir, 1.5f * u);
        // Sortie de calibration.
        f.texte(xs, 394, "CAL  0,5 V  1 kHz", kTexte, 7.4f);
        f.zone("cal", xs, 410, 16, 10);
        f.expliquer("CAL : l'appareil fournit ici des créneaux de 0,5 V à 1 kHz. Pour les voir, clique sur la prise d'une voie et choisis « Sortie CAL ».");
        dl->AddCircle(f.P(xs, 409), 5 * u, IM_COL32(130, 130, 136, 255), 20, 2.2f * u);
        dl->AddRectFilled(f.P(xs - 8, 413), f.P(xs + 8, 416), IM_COL32(130, 130, 136, 255));

        // ── Vertical ─────────────────────────────────────────────────────
        f.cadre(510, 48, 762, 428, kBleu);
        dl->AddRectFilled(f.P(600, 42), f.P(672, 54), kFace);
        f.texte(636, 48, "VERTICAL", kBleu, 10);
        const float xv[2] = {556, 716};
        for (int k = 0; k < 2; ++k) {
            ImGui::PushID(k);
            VoieOscillo& v = o.voie[k];
            const std::string nom = "Voie " + std::to_string(k + 1);
            const float x = xv[k];
            f.texte(x, 66, "POSITION");
            f.potentiometre("pos", x, 90, 13, v.position, -5, 5, 0,
                            "POSITION " + nom + " : monte ou descend la trace (" + fmtCourt(v.position, 1) + " div).");

            // VOLTS/DIV et, au centre, le réglage fin.
            const float y = 232, a0 = 105, da = 330.0f / 13;
            f.texte(x, 177, k ? "VOLTS/DIV  2" : "VOLTS/DIV  1", kTexte, 8.6f);
            f.zone("vdiv", x, y, 47, 45);
            static int zoneV = 0;
            static float reste = 0;
            const ImVec2 s = ImGui::GetIO().MousePos, c = f.P(x, y);
            const float d = std::hypot(s.x - c.x, s.y - c.y) / u;
            if (ImGui::IsItemActivated() || (ImGui::IsItemHovered() && !ImGui::IsItemActive())) { zoneV = d < 12 ? 2 : d < 30 ? 1 : 0; if (ImGui::IsItemActivated()) reste = 0; }
            if (zoneV == 0 && ImGui::IsItemActive() && d > 16) v.calibre = rangVise(s, c, a0, da, (int)kVoltsDiv.size());
            if (zoneV == 2) {
                v.fin = std::clamp(v.fin + f.rotation(x, y, 9) / 300 * 0.6, 0.4, 1.0);
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) v.fin = 1;
            } else {
                const float r = f.rotation(x, y, da);
                if (zoneV == 1 || ImGui::GetIO().MouseWheel != 0) reste += r;
                while (reste >= da * 0.6f) { v.calibre = std::min(v.calibre + 1, (int)kVoltsDiv.size() - 1); reste -= da; }
                while (reste <= -da * 0.6f) { v.calibre = std::max(v.calibre - 1, 0); reste += da; }
            }
            f.expliquer(zoneV == 2 ? "CAL " + nom + " : réglage fin de la sensibilité. À fond à droite (CAL), la valeur de VOLTS/DIV est exacte. Double-clic : CAL."
                                   : "VOLTS/DIV " + nom + " : une division verticale vaut " + volts(o.voltsDiv(k)) + (v.fin < 1 ? " (non étalonné)." : "."));
            dl->AddCircleFilled(f.P(x, y), 46 * u, IM_COL32(188, 182, 166, 255), 48);
            for (int i = 0; i < (int)kVoltsDiv.size(); ++i) {
                const float a = a0 + i * da;
                const double valeur = kVoltsDiv[i] * (v.sonde10 ? 10 : 1);
                const float ax = x + 38 * std::cos(a * kPi / 180), ay = y + 38 * std::sin(a * kPi / 180);
                if (i == v.calibre) dl->AddCircleFilled(f.P(ax, ay), 8 * u, IM_COL32(250, 246, 232, 255), 20);
                f.texte(ax, ay, valeur < 0.999 ? fmtCourt(valeur * 1e3, 0).c_str() : fmtCourt(valeur, 0).c_str(), valeur < 0.999 ? kBleu : kTexte, 7.6f);
            }
            f.dessineBouton(x, y, 28, a0 + v.calibre * da);
            f.dessineBouton(x, y, 12, 30 - (float)((1 - v.fin) / 0.6) * 300, IM_COL32(150, 60, 40, 255));
            f.texte(x - 27, y + 51, "mV", kBleu, 7.6f);
            f.texte(x + 27, y + 51, "V", kTexte, 7.6f);
            if (v.fin < 1) f.texte(x, y + 51, "NON CAL", kOrange, 7.6f);

            int g = (int)v.couplage;
            if (f.glissiere("coup", x, 305, 18, 3, g, false, "Entrée " + nom + " — AC : sans la composante continue. GND : entrée à la masse, pour repérer le zéro. DC : le signal tel quel.")) v.couplage = (Couplage)g;
            f.texte(x - 19, 294, "AC"); f.texte(x, 294, "GND"); f.texte(x + 19, 294, "DC");

            const bool branche = !v.source.empty();
            if (f.zone("bnc", x, 356, 20, 20)) ImGui::OpenPopup("sonde");
            f.expliquer("Prise " + nom + (branche ? " : sonde sur " + (v.source == kSondeCalibration ? std::string("la sortie CAL") : v.source) + ". Clique pour la déplacer." + (o.voies != Voies::Deux && (int)(o.voies == Voies::Seconde) != k ? " Pour voir cette voie, bascule VOIES." : "") : " : clique pour poser la sonde sur un composant."));
            f.texte(x, 328, k ? "VOIE 2  ou  Y" : "VOIE 1  ou  X", kTexte, 8.6f);
            f.prise(x, 356, branche ? kCordon[k] : 0);
            if (branche) {
                const std::string s2 = (v.source == kSondeCalibration ? "CAL" : v.source) + (v.sonde10 ? "  ×10" : "");
                f.texte(x + 34, 384, s2.c_str(), kCordon[k], 9.5f);
            }
            choixSonde(app, "sonde", v.source, &v.sonde10, true);
            ImGui::PopID();
        }
        f.texte(636, 66, "SÉPARATION A/B", kOrange);
        f.potentiometre("sep", 636, 90, 13, o.separation, -4, 4, -2, "SÉPARATION A/B : écarte la trace B de la trace A (mode horizontal ALT).");

        f.cadre(518, 114, 754, 160, IM_COL32(40, 84, 140, 130));
        int n = o.voies == Voies::Un ? 0 : o.voies == Voies::Deux ? 1 : 2;
        if (f.glissiere("voies", 556, 144, 18, 3, n, false, "Voies affichées : la 1, les deux, ou la 2.")) o.voies = (Voies)n;
        f.texte(537, 128, "1", kTexte, 8.2f); f.texte(556, 128, "1 et 2", kTexte, 7.6f); f.texte(575, 128, "2", kTexte, 8.2f); f.texte(556, 120, "VOIES", kBleu, 6.6f);
        if (f.poussoir("voir", 616, 144, o.voirDeclenchement, "VOIR DÉCL. : montre aussi le signal qui sert au déclenchement.")) o.voirDeclenchement = !o.voirDeclenchement;
        f.texte(616, 120, "VOIR", kTexte, 6.8f); f.texte(616, 128, "DÉCL.", kTexte, 6.8f);
        if (f.poussoir("filtre", 656, 144, o.filtre, "FILTRE 20 kHz : atténue ce qui va plus vite que 20 kHz sur les deux voies.")) o.filtre = !o.filtre;
        f.texte(656, 120, "FILTRE", kTexte, 6.8f); f.texte(656, 128, "20 kHz", kTexte, 6.8f);
        n = (int)o.partage;
        if (f.glissiere("part", 716, 144, 18, 3, n, false, "Avec les deux voies — ADD : leur somme. ALT : un balayage pour chacune, à tour de rôle. CHOP : les deux pendant le même balayage.")) o.partage = (Partage)n;
        f.texte(696, 128, "ADD", kTexte, 7.6f); f.texte(716, 128, "ALT", kTexte, 7.6f); f.texte(738, 128, "CHOP", kTexte, 7.6f);
        for (int k = 0; k < 2; ++k) {
            ImGui::PushID(k + 10);
            const float y = k ? 236 : 206;
            if (f.poussoir("inv", 636, y, o.voie[k].inverse, "INV voie " + std::to_string(k + 1) + " : retourne la trace. Avec ADD, on obtient une différence.")) o.voie[k].inverse = !o.voie[k].inverse;
            f.texte(636, y - 13, k ? "INV 2" : "INV 1", kTexte, 7.6f);
            ImGui::PopID();
        }
        dl->AddCircleFilled(f.P(636, 356), 7 * u, kNoir, 20);
        dl->AddCircle(f.P(636, 356), 7 * u, IM_COL32(150, 150, 155, 255), 20, 1.6f * u);
        f.texte(636, 372, "MASSE", kTexte, 7);

        // ── Horizontal ───────────────────────────────────────────────────
        f.cadre(768, 48, 884, 428, kBleu);
        dl->AddRectFilled(f.P(784, 42), f.P(868, 54), kFace);
        const float xh = 826;
        f.texte(xh, 48, "HORIZONTAL", kBleu, 10);
        f.texte(xh, 66, "POSITION");
        f.potentiometre("posx", xh, 90, 13, o.positionX, -5, 5, 0, "POSITION horizontale : décale la trace (" + fmtCourt(o.positionX, 1) + " div).");
        n = (int)o.horizontal;
        if (f.glissiere("hor", 812, 144, 18, 3, n, false, "Base de temps — A : normale. ALT : A et, dessous, sa partie surlignée agrandie par B. B : l'agrandissement seul.")) o.horizontal = (Horizontal)n;
        f.texte(793, 128, "A", kTexte, 7.6f); f.texte(812, 128, "ALT", kTexte, 7.6f); f.texte(831, 128, "B", kOrange, 7.6f);
        if (f.poussoir("x10", 865, 144, o.fois10, "×10 : étale dix fois le milieu de l'écran. Chaque division vaut dix fois moins de temps.")) o.fois10 = !o.fois10;
        f.texte(865, 128, "×10", kTexte, 7.6f);
        {
            // Bague extérieure : base A (et X-Y) ; bague intérieure : base B ; centre : réglage fin.
            const float y = 232, a0 = 100, da = 18;
            const int crans = (int)kTempsDiv.size() + 1;
            f.texte(xh, 173, "A et B  TEMPS/DIV", kTexte, 8.6f);
            f.zone("tdiv", xh, y, 56, 50);
            static int zoneT = 0;
            static float reste = 0;
            const ImVec2 s = ImGui::GetIO().MousePos, c = f.P(xh, y);
            const float d = std::hypot(s.x - c.x, s.y - c.y) / u;
            if (ImGui::IsItemActivated() || (ImGui::IsItemHovered() && !ImGui::IsItemActive())) { zoneT = d < 9 ? 3 : d < 20 ? 2 : d < 35 ? 1 : 0; if (ImGui::IsItemActivated()) reste = 0; }
            auto reglerA = [&](int rang) {                 // −1 : X-Y, avant le balayage le plus lent
                o.xy = rang < 0;
                if (rang >= 0) { const int suit = o.tempsB - o.tempsA; o.tempsA = rang; o.tempsB = std::min(rang + std::max(0, suit), (int)kTempsDiv.size() - 1); }
            };
            if (zoneT == 0 && ImGui::IsItemActive() && d > 20) { const int v = rangVise(s, c, a0, da, crans) - 1; if (v != (o.xy ? -1 : o.tempsA)) reglerA(v); }
            if (zoneT == 3) {
                o.finT = std::clamp(o.finT + f.rotation(xh, y, 9) / 300 * 0.6, 0.4, 1.0);
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) o.finT = 1;
            } else {
                const float r = f.rotation(xh, y, da);
                if (zoneT || ImGui::GetIO().MouseWheel != 0) reste += r;
                while (std::fabs(reste) >= da * 0.6f) {
                    const int sens = reste > 0 ? 1 : -1;
                    if (zoneT == 2) o.tempsB = std::clamp(o.tempsB + sens, o.tempsA, (int)kTempsDiv.size() - 1);
                    else reglerA(std::clamp((o.xy ? -1 : o.tempsA) + sens, -1, (int)kTempsDiv.size() - 1));
                    reste -= sens * da;
                }
            }
            const std::string parA = o.xy ? "X-Y : la voie 1 pousse le spot en largeur, la voie 2 en hauteur" : "une division vaut " + secondes(kTempsDiv[o.tempsA] / (o.fois10 ? 10 : 1));
            f.expliquer(zoneT == 3 ? "CAL : réglage fin du balayage. À fond à droite (CAL), la valeur de TEMPS/DIV est exacte. Double-clic : CAL."
                        : zoneT == 2 ? "TEMPS/DIV de la base B (bague intérieure) : " + secondes(kTempsDiv[o.tempsB]) + " par division. Elle sert en mode ALT ou B."
                                     : "TEMPS/DIV de la base A : " + parA + ".");
            dl->AddCircleFilled(f.P(xh, y), 53 * u, IM_COL32(188, 182, 166, 255), 56);
            for (int i = 0; i < crans; ++i) {
                const float a = (a0 + i * da) * kPi / 180, ax = xh + 45 * std::cos(a), ay = y + 45 * std::sin(a);
                const double t = i ? kTempsDiv[i - 1] : 0;
                const bool ici = i == (o.xy ? 0 : o.tempsA + 1);
                if (ici) dl->AddCircleFilled(f.P(ax, ay), 7.6f * u, IM_COL32(250, 246, 232, 255), 20);
                else if (i == o.tempsB + 1 && o.horizontal != Horizontal::A) dl->AddCircle(f.P(ax, ay), 7.6f * u, kOrange, 20, 1.2f * u);
                const std::string e = !i ? "X-Y" : t > 0.099 ? "." + fmtCourt(t * 10, 0) : t > 0.99e-3 ? fmtCourt(t * 1e3, 0) : t > 0.099e-3 ? "." + fmtCourt(t * 1e4, 0) : fmtCourt(t * 1e6, 0);
                f.texte(ax, ay, e.c_str(), !i ? kVert : t > 0.099 ? kTexte : t > 0.099e-3 ? kBleu : kOrange, 7);
            }
            f.dessineBouton(xh, y, 35, a0 + (o.xy ? 0 : o.tempsA + 1) * da);
            f.dessineBouton(xh, y, 20, a0 + (o.tempsB + 1) * da, IM_COL32(186, 120, 70, 255));
            f.dessineBouton(xh, y, 9, 30 - (float)((1 - o.finT) / 0.6) * 300, IM_COL32(150, 60, 40, 255));
            f.texte(xh - 32, y + 58, "s", kTexte, 7.6f); f.texte(xh - 18, y + 58, "ms", kBleu, 7.6f); f.texte(xh - 2, y + 58, "µs", kOrange, 7.6f);
            if (o.finT < 1) f.texte(xh + 30, y + 58, "NON CAL", kOrange, 7.2f);
        }
        f.texte(xh, 322, "RETARD DE LA BASE B", kOrange, 8);
        f.potentiometre("retard", xh, 360, 25, o.retardB, 0, 10, 3, "RETARD B : la base B part " + fmtCourt(o.retardB, 2) + " div après la base A, soit " + fmtDureeCourte(o.retardB * o.dureeA()) + ".");
        f.texte(xh, 400, (fmtCourt(o.retardB, 2) + " div").c_str(), kOrange, 8.6f);

        // ── Déclenchement ────────────────────────────────────────────────
        f.cadre(890, 8, 992, 428, kVert);
        const float xt = 941;
        f.texte(xt, 18, "RETENUE", kVert);
        f.potentiometre("ret", xt, 42, 12, o.retenue, 0, 1, 0, "RETENUE : allonge l'attente entre deux balayages. Sert à fixer un signal dont le motif est compliqué.");
        dl->AddLine(f.P(892, 64), f.P(990, 64), kVert, 1.2f * u);
        f.texte(xt, 73, "DÉCLENCHEMENT B", kVert, 8);
        f.texte(907, 86, "PENTE", kTexte, 7.6f);
        if (f.poussoir("penteB", 907, 100, o.descenteB, o.descenteB ? "PENTE B : descendante." : "PENTE B : montante.")) o.descenteB = !o.descenteB;
        f.texte(926, 100, o.descenteB ? "\\" : "/", kTexte, 12);
        f.texte(962, 86, "NIVEAU", kTexte, 7.6f);
        f.potentiometre("nivB", 962, 104, 11, o.niveauB, -1, 1, 1, o.niveauB > 0.98 ? "NIVEAU B : à fond, la base B part dès la fin du retard." : "NIVEAU B : après le retard, la base B attend que le signal passe par ce niveau.");
        dl->AddRectFilled(f.P(892, 124), f.P(990, 127), kVert);
        f.texte(xt, 136, "DÉCLENCHEMENT A", kVert, 8);
        const char* modes[] = {"UNIQUE", "AUTO", "NORM"};
        const char* dits[] = {"UNIQUE : un seul balayage, au prochain déclenchement ; l'image reste. Appuie à nouveau pour réarmer.",
                              "AUTO : le niveau se règle dans l'étendue du signal. Sans signal, une ligne reste visible.",
                              "NORM : pas de balayage tant que le signal ne franchit pas le niveau. Écran vide sinon."};
        for (int k = 0; k < 3; ++k) {
            const float x = 908 + 33 * k;
            f.texte(x, 149, modes[k], kTexte, 7);
            if (!f.poussoir(modes[k], x, 162, (int)o.mode == k, dits[k])) continue;
            if (k == 0) o.armer();
            else { o.mode = (ModeDecl)k; o.arme = false; }
        }
        f.voyant(908, 180, o.arme); f.texte(908, 190, "ARMÉ", kTexte, 7);
        f.voyant(958, 180, o.declenche && o.marche); f.texte(958, 190, "DÉCLENCHÉ", kTexte, 7);
        f.texte(907, 206, "PENTE", kTexte, 7.6f);
        if (f.poussoir("pente", 907, 221, o.descente, o.descente ? "PENTE : le balayage part quand le signal descend." : "PENTE : le balayage part quand le signal monte.")) o.descente = !o.descente;
        f.texte(926, 221, o.descente ? "\\" : "/", kTexte, 12);
        f.texte(962, 206, "NIVEAU", kTexte, 7.6f);
        {
            std::string q = "NIVEAU : hauteur du signal qui fait partir le balayage";
            if (o.mode != ModeDecl::Auto) q += " (" + fmtCourt(8 * o.niveau, 1) + (o.source == SourceDecl::Externe ? " V)" : " div)");
            f.potentiometre("niv", 962, 227, 14, o.niveau, -1, 1, 0, q + ".");
        }
        dl->AddLine(f.P(892, 250), f.P(990, 250), kVert, 1.2f * u);
        f.texte(910, 259, "SOURCE", kVert, 7.6f);
        f.texte(963, 259, "COUPLAGE", kVert, 7.6f);
        n = (int)o.source;
        if (f.glissiere("src", 900, 308, 16, 5, n, true, "SOURCE du déclenchement — V1, V2 : toujours cette voie. VERT : la voie balayée (en ALT, chacune son tour). EXT : la prise externe. 50 Hz : le secteur.")) o.source = (SourceDecl)n;
        const char* sources[] = {"V1", "VERT", "V2", "EXT", "50 Hz"};
        for (int k = 0; k < 5; ++k) f.texte(922, 276 + 16.0f * k, sources[k], kTexte, 7.4f);
        n = (int)o.couplage;
        if (f.glissiere("cpl", 950, 292, 16, 3, n, true, "COUPLAGE du déclenchement — DC : tel quel. AC : sans la composante continue. REJ HF : ignore les variations très rapides.")) o.couplage = (CouplageDecl)n;
        const char* couplages[] = {"DC", "AC", "REJ HF"};
        for (int k = 0; k < 3; ++k) f.texte(973, 276 + 16.0f * k, couplages[k], kTexte, 7.4f);
        f.texte(xt + 6, 362, "ENTRÉE EXT", kTexte, 8);
        if (f.zone("bncE", xt + 6, 388, 18, 18)) ImGui::OpenPopup("sondeE");
        f.expliquer("Prise EXT" + (o.externe.empty() ? std::string(" : clique pour y amener un signal qui ne servira qu'au déclenchement.") : " : sonde sur " + (o.externe == kSondeCalibration ? std::string("la sortie CAL") : o.externe) + "."));
        f.prise(xt + 6, 388, o.externe.empty() ? 0 : kVert);
        if (!o.externe.empty()) f.texte(xt - 26, 410, o.externe == kSondeCalibration ? "CAL" : o.externe.c_str(), kVert, 9);
        choixSonde(app, "sondeE", o.externe, nullptr, true);

        // ── Sous l'appareil : ce que fait le bouton, et les réglages lus ──
        ImGui::SetCursorScreenPos(ImVec2(curseur.x, fond.y + 4));
        if (ImGui::Button("Réglage automatique")) { o.autoregler(app.circuit); o.marche = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Choisit les sensibilités et le balayage d'après les signaux.\nUn vrai appareil de ce type n'a pas ce bouton.");
        std::string lu;
        for (int k = 0; k < 2; ++k)
            if (o.voies == Voies::Deux || (int)(o.voies == Voies::Seconde) == k)
                lu += (debout ? "V" : "Voie ") + std::to_string(k + 1) + " : " + volts(o.voltsDiv(k)) + "/div" + (o.voie[k].fin < 1 ? " (non cal.)" : "") + "    ";
        lu += o.xy ? "X-Y" : (debout ? "" : "Balayage : ") + secondes(kTempsDiv[o.tempsA] / (o.fois10 ? 10 : 1)) + "/div" + (o.finT < 1 ? " (non cal.)" : "");
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(lu.c_str());
        if (aide.empty()) aide = "Tourne un bouton en tirant autour de son axe, ou à la molette. Clique sur une prise pour poser une sonde.";
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", aide.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::End();

    // Le montage a-t-il été modifié depuis l'image d'avant ? Un interrupteur qu'on ferme
    // doit déclencher tout de suite, avant que le montage n'avance.
    std::string texte = app.signatureMontage();
    const bool touche = texte != texteMontage;
    texteMontage = std::move(texte);
    o.suivre(app.circuit, std::max(0.0, app.tempsSimule - avant), touche, 0.060);
    avant = app.tempsSimule;
}

} // namespace croc
