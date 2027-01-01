// Schematic.cpp — le canevas : quadrillage, symboles normalisés, animation du
// courant et édition du montage.
//
// Tout est dessiné à l'ImDrawList, sans texture : c'est ce qui permet de tenir
// la contrainte WebGL 1 de la Galaxy Tab 4 (§ 8.1). Les symboles suivent le
// tracé du cahier de l'élève — rectangle pour la résistance, cercle barré pour
// la lampe, trait long / trait court pour la pile.
#include "App.h"
#include "Format.h"
#include "Toile.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace croc {
namespace {

constexpr float kGrille = 28.0f;   // pas du quadrillage, en pixels à zoom 1

// Couleurs de Crocodile Clips : plan de travail blanc, traits noirs, corps verts,
// lampe jaune.
// Pensée pour le vidéoprojecteur (§ 7 du cahier des charges).
const ImU32 kColFond      = IM_COL32(255, 255, 255, 255);
const ImU32 kColGrille    = IM_COL32(120, 130, 145, 40);
const ImU32 kColGrille5   = IM_COL32(120, 130, 145, 75);
const ImU32 kColEncre     = IM_COL32(24, 30, 38, 255);
const ImU32 kColCourant   = IM_COL32(198, 62, 35, 255);
const ImU32 kColSelection = IM_COL32(20, 110, 200, 255);
const ImU32 kColNoeud     = IM_COL32(24, 30, 38, 255);
const ImU32 kColLampeOn   = IM_COL32(255, 235, 40, 255);
const ImU32 kColGrillee   = IM_COL32(170, 40, 40, 255);
const ImU32 kColAide      = IM_COL32(20, 110, 200, 160);

ImVec2 operator+(ImVec2 a, ImVec2 b) { return ImVec2(a.x + b.x, a.y + b.y); }
ImVec2 operator-(ImVec2 a, ImVec2 b) { return ImVec2(a.x - b.x, a.y - b.y); }
ImVec2 operator*(ImVec2 a, float k)  { return ImVec2(a.x * k, a.y * k); }

float longueur(ImVec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

ImVec2 normalise(ImVec2 v)
{
    const float l = longueur(v);
    return (l > 1e-6f) ? ImVec2(v.x / l, v.y / l) : ImVec2(1, 0);
}

ImVec2 perpendiculaire(ImVec2 v) { return ImVec2(-v.y, v.x); }

ImVec2 versEcran(const App& app, Pt p)
{
    return ImVec2(app.pan.x + p.x * kGrille * app.zoom,
                  app.pan.y + p.y * kGrille * app.zoom);
}

Pt versGrille(const App& app, ImVec2 s)
{
    const float gx = (s.x - app.pan.x) / (kGrille * app.zoom);
    const float gy = (s.y - app.pan.y) / (kGrille * app.zoom);
    Pt p;
    p.x = (int)std::lround(gx);
    p.y = (int)std::lround(gy);
    return p;
}

float distancePointSegment(ImVec2 p, ImVec2 a, ImVec2 b)
{
    const ImVec2 ab = b - a;
    const float l2 = ab.x * ab.x + ab.y * ab.y;
    if (l2 < 1e-6f) return longueur(p - a);
    float t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / l2;
    t = std::clamp(t, 0.0f, 1.0f);
    return longueur(p - (a + ab * t));
}

// ── Symboles ─────────────────────────────────────────────────────────────

// Vu de loin, le texte rapetisse avec le schéma : à taille fixe, les étiquettes d'un
// grand montage se recouvriraient.
struct PoliceZoom {
    const bool reduite;
    explicit PoliceZoom(float zoom) : reduite(zoom < 0.7f)
    {
        if (reduite) ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * std::max(0.55f, zoom / 0.7f));
    }
    ~PoliceZoom() { if (reduite) ImGui::PopFont(); }
    PoliceZoom(const PoliceZoom&) = delete;
};

void traitEpais(Toile* dl, ImVec2 a, ImVec2 b, ImU32 col, float ep)
{
    dl->AddLine(a, b, col, ep);
}

// Troisième borne à l'écran, déduite des deux autres (voir troisiemeBorne()).
ImVec2 borneC(const Elem& e, ImVec2 A, ImVec2 B)
{
    const ImVec2 d = normalise(B - A);
    const float L = longueur(B - A);
    ImVec2 n(d.y, -d.x);
    if (e.kind == Kind::Transistor) n = n * -1.0f;
    if (e.borne == BorneMultimetre::DixAmperes) n = n * -1.0f;
    if (e.kind == Kind::Inverseur) return B + n * (L * 0.5f);
    return (A + B) * 0.5f + n * (e.kind == Kind::Aop || e.kind == Kind::Porte ? 2.0f * L : 0.5f * L);
}

// Boîte d'un AOP ou d'une porte, entre les entrées A, B et la sortie C.
struct Boite { ImVec2 o, x, y; };        // centre, demi-axe vers la sortie, demi-axe de A vers B
Boite boite(const Elem& e, ImVec2 A, ImVec2 B)
{
    const ImVec2 m = (A + B) * 0.5f, v = borneC(e, A, B) - m;
    return {m + v * 0.48f, v * 0.27f, (B - A) * 0.86f};
}

// Composants à une ou trois bornes, et la porte NON. Le texte des portes est tracé,
// et non écrit, pour suivre le zoom.
bool dessineElectronique(Toile* dl, const Elem& e, ImVec2 A, ImVec2 B, float zoom, ImU32 col)
{
    const ImVec2 d = normalise(B - A), n = perpendiculaire(d), centre = (A + B) * 0.5f;
    const float L = longueur(B - A), ep = std::max(1.4f, 1.6f * zoom);
    const ImVec2 C = nbBornes(e.kind) == 3 ? borneC(e, A, B) : B;
    auto trait = [&](ImVec2 p, ImVec2 q, float k = 1.0f) { traitEpais(dl, p, q, col, ep * k); };
    auto fleche = [&](ImVec2 de, ImVec2 vers, float t) {
        const ImVec2 u = normalise(vers - de), w = perpendiculaire(u);
        trait(de, vers - u * t);
        dl->AddTriangleFilled(vers, vers - u * (1.6f * t) + w * (0.7f * t), vers - u * (1.6f * t) - w * (0.7f * t), col);
    };
    // Un signe dans une case : h = demi-hauteur. Toujours droit, même si la porte est tournée.
    auto signe = [&](const char* s, ImVec2 p, float h) {
        for (; *s; ++s, p.x += h * 1.25f) {
            auto q = [&](float x, float y) { return p + ImVec2(x * h, y * h); };
            switch (*s) {
            case '1': trait(q(-0.25f, -0.6f), q(0.1f, -1)); trait(q(0.1f, -1), q(0.1f, 1)); break;
            case '=': trait(q(-0.5f, -0.3f), q(0.5f, -0.3f)); trait(q(-0.5f, 0.3f), q(0.5f, 0.3f)); break;
            case '>': trait(q(-0.5f, -0.8f), q(0.5f, -0.2f)); trait(q(0.5f, -0.2f), q(-0.5f, 0.4f)); trait(q(-0.5f, 0.9f), q(0.5f, 0.3f)); break;
            case '+': trait(q(0, -0.6f), q(0, 0.6f)); trait(q(-0.6f, 0), q(0.6f, 0)); break;
            case '-': trait(q(-0.6f, 0), q(0.6f, 0)); break;
            case '&': {
                const ImVec2 t[] = {q(0.75f, 1), q(-0.4f, -0.45f), q(-0.35f, -0.85f), q(0, -1), q(0.3f, -0.8f), q(0.25f, -0.4f),
                                    q(-0.55f, 0.25f), q(-0.6f, 0.7f), q(-0.25f, 1), q(0.25f, 0.85f), q(0.7f, 0.15f)};
                dl->AddPolyline(t, 11, col, ImDrawFlags_None, ep);
                break;
            }
            }
        }
    };
    auto cadre = [&](const Boite& b) {
        dl->AddQuadFilled(b.o - b.x - b.y, b.o + b.x - b.y, b.o + b.x + b.y, b.o - b.x + b.y, kColCorps);
        dl->AddQuad(b.o - b.x - b.y, b.o + b.x - b.y, b.o + b.x + b.y, b.o - b.x + b.y, col, ep);
    };
    auto rond = [&](ImVec2 p, float r) {
        dl->AddCircleFilled(p, r, IM_COL32(255, 255, 255, 255), 16);
        dl->AddCircle(p, r, col, 16, ep);
    };

    switch (e.kind) {
    case Kind::Aop:
    case Kind::Porte: {
        const Boite b = boite(e, A, B);
        const ImVec2 v = normalise(C - centre);
        trait(A, A + v * (longueur(b.o - b.x - centre)));
        trait(B, B + v * (longueur(b.o - b.x - centre)));
        trait(b.o + b.x, C);
        cadre(b);
        const float h = L * 0.24f;
        if (e.kind == Kind::Aop) {
            signe("-", b.o - b.x * 0.68f - b.y * 0.58f, h * 0.75f);
            signe("+", b.o - b.x * 0.68f + b.y * 0.58f, h * 0.75f);
            const ImVec2 t = b.o + b.x * 0.3f;          // triangle : il amplifie
            dl->AddTriangle(t + ImVec2(-h, -h) * 0.8f, t + ImVec2(-h, h) * 0.8f, t + ImVec2(h * 0.7f, 0), col, ep);
        } else {
            const int f = variante(e);
            signe(f <= 1 ? "&" : f <= 3 ? ">1" : "=1", b.o - ImVec2(f <= 1 ? 0 : h * 0.6f, 0), h);
            if (f == 1 || f == 3) rond(b.o + b.x + v * (L * 0.1f), L * 0.1f);
        }
        return true;
    }
    case Kind::Non: {
        const float r = std::min(L * 0.25f, 20.0f * zoom);
        trait(A, centre - d * r);
        trait(centre + d * r, B);
        cadre({centre, d * r, n * r});
        signe("1", centre, r * 0.5f);
        rond(centre + d * (r * 1.2f), r * 0.2f);
        return true;
    }
    case Kind::Potentiometre: {
        const float corps = std::min(L * 0.55f, 34.0f * zoom), h = 7.0f * zoom;
        trait(A, centre - d * (corps * 0.5f));
        trait(centre + d * (corps * 0.5f), B);
        cadre({centre, d * (corps * 0.5f), n * h});
        const ImVec2 v = normalise(C - centre);
        fleche(C, centre + v * h, 5.0f * zoom);
        // Repère du curseur sur la piste, côté a pour 1.
        const ImVec2 p = centre + d * (corps * (0.5f - (float)std::clamp(e.valeur2, 0.0, 1.0)));
        trait(p - n * h, p + n * h, 1.6f);
        return true;
    }
    case Kind::Inverseur: {
        const float r = 2.5f * zoom;
        const ImVec2 cote = C - B, g = A + d * (L * 0.28f), p1 = B - d * (L * 0.28f), p2 = p1 + cote;
        trait(A, g);
        trait(p1, B);
        trait(p2, C);
        trait(g, e.ferme ? p1 : p2);
        for (ImVec2 p : {g, p1, p2}) dl->AddCircleFilled(p, r, col, 12);
        return true;
    }
    case Kind::Transistor: {
        const ImVec2 v = normalise(C - centre);          // vers la base
        const ImVec2 bb = centre + v * (L * 0.17f);      // barre de base
        const float h = L * 0.17f;
        const ImU32 c0 = e.grillee ? kColGrillee : col;
        dl->AddCircleFilled(centre + v * (L * 0.05f), L * 0.27f, kColCorps, 24);
        dl->AddCircle(centre + v * (L * 0.05f), L * 0.27f, c0, 24, ep);
        trait(C, bb);
        trait(bb - d * h, bb + d * h, 1.8f);
        trait(A, centre - d * (L * 0.24f));
        trait(centre - d * (L * 0.24f), bb - d * (h * 0.45f));
        trait(centre + d * (L * 0.24f), B);
        fleche(bb + d * (h * 0.45f), centre + d * (L * 0.24f), 4.5f * zoom);      // l'émetteur
        return true;
    }
    case Kind::Masse: {
        const float u = 9.0f * zoom;
        trait(A, A + d * u);
        for (int k = 0; k < 3; ++k) trait(A + d * (u + k * u * 0.45f) - n * (u * (1.0f - 0.33f * k)), A + d * (u + k * u * 0.45f) + n * (u * (1.0f - 0.33f * k)));
        return true;
    }
    case Kind::EntreeLogique: {
        const float r = 13.0f * zoom;
        trait(A, B - d * r);
        cadre({B, d * r, n * r});
        signe(e.ferme ? "1" : "", B, r * 0.55f);
        if (!e.ferme) dl->AddCircle(B, r * 0.45f, col, 16, ep);
        return true;
    }
    case Kind::SortieLogique: {
        const float r = 9.0f * zoom;
        const ImVec2 o = A + d * (L * 0.5f);
        trait(A, o);
        dl->AddCircleFilled(o, r, e.allume ? kColLampeOn : IM_COL32(215, 218, 222, 255), 20);
        dl->AddCircle(o, r, col, 20, ep);
        return true;
    }
    case Kind::Point:
        dl->AddCircleFilled(A, 3.2f * zoom, kColSelection, 12);
        return true;
    default: return false;
    }
}

} // namespace

void dessineSymbole(Toile* dl, const Elem& e, ImVec2 A, ImVec2 B, float zoom, ImU32 col)
{
    if (dessineElectronique(dl, e, A, B, zoom, col)) return;
    const ImVec2 d = normalise(B - A);
    const ImVec2 n = perpendiculaire(d);
    const float  L = longueur(B - A);
    const float  ep = std::max(1.4f, 1.6f * zoom);
    const ImVec2 centre = ImVec2((A.x + B.x) * 0.5f, (A.y + B.y) * 0.5f);

    // Longueur du corps du symbole, bornée pour rester lisible quel que soit
    // l'écartement choisi par l'élève.
    const float corps = std::min(L * 0.55f, 34.0f * zoom);
    const ImVec2 c1 = centre - d * (corps * 0.5f);
    const ImVec2 c2 = centre + d * (corps * 0.5f);

    auto amenees = [&]() {
        traitEpais(dl, A, c1, col, ep);
        traitEpais(dl, c2, B, col, ep);
    };

    switch (e.kind) {
    case Kind::Fil:
        traitEpais(dl, A, B, col, ep);
        break;

    case Kind::Resistance:
    case Kind::Thermistance:
    case Kind::Photoresistance: {
        amenees();
        const float h = 7.0f * zoom;
        ImVec2 p1 = c1 + n * h, p2 = c2 + n * h, p3 = c2 - n * h, p4 = c1 - n * h;
        dl->AddQuadFilled(p1, p2, p3, p4, kColCorps);
        dl->AddQuad(p1, p2, p3, p4, col, ep);
        if (e.kind == Kind::Thermistance) {          // barre oblique : sa valeur dépend de la température
            traitEpais(dl, c1 + n * (h * 1.7f), c2 - n * (h * 1.7f), col, ep);
            traitEpais(dl, c2 - n * (h * 1.7f), c2 - n * (h * 1.7f) + d * (6.0f * zoom), col, ep);
        }
        if (e.kind == Kind::Photoresistance)         // la lumière qui arrive
            for (int k : {-1, 1}) {
                const ImVec2 bout = centre + d * (k * 6.0f * zoom) - n * (h + 2.0f * zoom);
                const ImVec2 u = normalise(n - d * 0.5f), w = perpendiculaire(u);
                traitEpais(dl, bout - u * (11.0f * zoom), bout, col, ep * 0.8f);
                dl->AddTriangleFilled(bout, bout - u * (5.0f * zoom) + w * (2.5f * zoom), bout - u * (5.0f * zoom) - w * (2.5f * zoom), col);
            }
        break;
    }

    case Kind::Buzzer: {
        // Demi-disque ; des ondes quand il sonne.
        amenees();
        const float r = corps * 0.42f;
        ImVec2 p[17];
        for (int k = 0; k <= 16; ++k) {
            const float a = 3.1415927f * k / 16.0f;
            p[k] = centre - d * (r * std::cos(a)) - n * (r * std::sin(a));
        }
        for (int k = 0; k < 16; ++k) dl->AddTriangleFilled(centre, p[k], p[k + 1], e.allume ? kColLampeOn : kColCorps);
        dl->AddPolyline(p, 17, col, ImDrawFlags_None, ep);
        traitEpais(dl, c1, c2, col, ep);
        for (int o = 1; o <= 2 && e.allume; ++o) {
            ImVec2 q[9];
            for (int k = 0; k <= 8; ++k) {
                const float a = 3.1415927f * (0.25f + 0.5f * k / 8.0f);
                q[k] = centre - d * (r * (1.0f + 0.35f * o) * std::cos(a)) - n * (r * (1.0f + 0.35f * o) * std::sin(a));
            }
            dl->AddPolyline(q, 9, kColCourant, ImDrawFlags_None, ep);
        }
        break;
    }

    case Kind::Moteur: {
        amenees();
        const float r = corps * 0.5f;
        dl->AddCircleFilled(centre, r, kColCorps, 24);
        dl->AddCircle(centre, r, col, 24, ep);
        // Le M est tracé, et non écrit, pour tourner avec le rotor.
        const float co = std::cos((float)e.angle), si = std::sin((float)e.angle);
        auto rotor = [&](float x, float y) { return centre + ImVec2(x * co - y * si, x * si + y * co) * r; };
        const ImVec2 m[] = {rotor(-0.34f, 0.22f), rotor(-0.34f, -0.52f), rotor(0.0f, -0.06f),
                            rotor(0.34f, -0.52f), rotor(0.34f, 0.22f)};
        dl->AddPolyline(m, 5, col, ImDrawFlags_None, ep);
        // Symbole normalisé : un trait sous le M (continu), une vague (alternatif).
        ImVec2 dessous[9];
        for (int k = 0; k <= 8; ++k) {
            const float x = (k / 8.0f - 0.5f) * 0.72f;
            dessous[k] = rotor(x, 0.50f - (moteurSecteur(e) ? 0.12f * std::sin(k * 0.7853982f) : 0.0f));
        }
        dl->AddPolyline(dessous, 9, col, ImDrawFlags_None, ep * 0.8f);
        if (e.angle != 0.0)
            for (int k = 0; k < 3; ++k) {
                const float t = k * 2.0943951f + 1.5707963f;
                dl->AddCircleFilled(rotor(0.80f * std::cos(t), 0.80f * std::sin(t)), 0.10f * r, col, 8);
            }
        break;
    }

    case Kind::Voltmetre:
    case Kind::Amperemetre:
    case Kind::Multimetre: {                 // le symbole de la fonction choisie
        amenees();
        const float r = corps * 0.5f;
        dl->AddCircleFilled(centre, r, kColCorps, 24);
        dl->AddCircle(centre, r, col, 24, ep);
        const char* lettre = e.kind == Kind::Voltmetre     ? "V"
                             : e.kind == Kind::Amperemetre ? "A"
                             : e.mode == ModeMultimetre::Tension   ? "V"
                             : e.mode == ModeMultimetre::Intensite ? "A" : kOhm;
        const PoliceZoom police(zoom);
        const ImVec2 ts = ImGui::CalcTextSize(lettre);
        dl->AddText(ImVec2(centre.x - ts.x * 0.5f, centre.y - ts.y * 0.5f), col, lettre);
        if (dl->bornesSignees) {             // un trait à côté de la borne COM : la lecture porte un signe
            const ImVec2 p = centre + d * (r + 6.0f * zoom) + n * (7.0f * zoom);
            traitEpais(dl, p - ImVec2(3.5f * zoom, 0), p + ImVec2(3.5f * zoom, 0), col, ep);
        }
        break;
    }

    case Kind::Lampe: {
        amenees();
        const float r = corps * 0.5f;
        const float eclat = (float)eclatLampe(e);
        if (e.grillee) {
            dl->AddCircleFilled(centre, r, IM_COL32(120, 116, 112, 255), 24);   // ampoule noircie
        } else if (eclat > 0.0f) {
            // Le halo s'étend et l'ampoule passe du blanc au jaune vif, puis
            // reblanchit en surtension, juste avant de griller.
            const float t = std::min(eclat, 1.0f);
            const float exces = std::clamp((eclat - 1.0f) / 0.4f, 0.0f, 1.0f);
            const ImU32 halo = IM_COL32(255, 235, 40, (int)(20 + 75 * t + 45 * exces));
            const float etendue = 0.15f + 0.45f * t + 0.8f * exces;
            for (float k : {1.0f, 0.6f, 0.3f})
                dl->AddCircleFilled(centre, r * (1.0f + etendue * k), halo, 32);
            dl->AddCircleFilled(centre, r, IM_COL32(255, (int)(250 - 15 * t + 15 * exces),
                                                    (int)(235 - 195 * t + 150 * exces), 255), 24);
        } else {
            dl->AddCircleFilled(centre, r, kColFond, 24);
        }
        dl->AddCircle(centre, r, e.grillee ? kColGrillee : col, 24, ep);
        const float k = r * 0.7071f;
        const ImVec2 u = d * k + n * k;
        const ImVec2 v = d * k - n * k;
        dl->AddLine(centre - u, centre + u, e.grillee ? kColGrillee : col, ep);
        dl->AddLine(centre - v, centre + v, e.grillee ? kColGrillee : col, ep);
        break;
    }

    case Kind::Prise: {
        // Générateur alternatif : cercle et sinusoïde, le symbole du cahier.
        amenees();
        const float r = corps * 0.5f;
        const ImU32 c = e.grillee ? kColGrillee : col;
        dl->AddCircleFilled(centre, r, kColCorps, 24);
        dl->AddCircle(centre, r, c, 24, ep);
        ImVec2 sinus[17];
        for (int k = 0; k <= 16; ++k) {
            const float t = k / 16.0f;
            const float x = (t - 0.5f) * r * 1.2f;
            const float y = -std::sin(t * 6.2831853f) * r * 0.32f;
            sinus[k] = centre + d * x + n * y;
        }
        dl->AddPolyline(sinus, 17, c, ImDrawFlags_None, ep * 0.8f);
        break;
    }

    case Kind::Fusible: {
        // Rectangle traversé par le filament ; fondu, le filament est coupé.
        amenees();
        const float h = 5.0f * zoom;
        const ImU32 c = e.grillee ? kColGrillee : col;
        const ImVec2 p1 = c1 + n * h, p2 = c2 + n * h, p3 = c2 - n * h, p4 = c1 - n * h;
        dl->AddQuadFilled(p1, p2, p3, p4, kColFond);
        dl->AddQuad(p1, p2, p3, p4, c, ep);
        if (e.grillee) {
            const float trou = corps * 0.15f;
            traitEpais(dl, c1, centre - d * trou, c, ep);
            traitEpais(dl, centre + d * trou, c2, c, ep);
        } else {
            traitEpais(dl, c1, c2, c, ep);
        }
        break;
    }

    case Kind::Materiau: {
        // L'échantillon tenu entre deux pinces crocodiles.
        amenees();
        static const ImU32 couleurs[] = {
            IM_COL32(184, 115, 51, 255),   // cuivre
            IM_COL32(70, 72, 78, 255),     // graphite
            IM_COL32(120, 175, 225, 255),  // eau salée
            IM_COL32(240, 200, 60, 255),   // plastique
            IM_COL32(150, 105, 60, 255),   // bois sec
            IM_COL32(200, 230, 235, 255),  // verre
        };
        const int index = std::clamp((int)e.valeur, 0, (int)(sizeof couleurs / sizeof couleurs[0]) - 1);
        const float h = 6.0f * zoom;
        const ImVec2 m1 = c1 + d * (4.0f * zoom), m2 = c2 - d * (4.0f * zoom);
        dl->AddQuadFilled(m1 + n * h, m2 + n * h, m2 - n * h, m1 - n * h, couleurs[index]);
        dl->AddQuad(m1 + n * h, m2 + n * h, m2 - n * h, m1 - n * h, col, 1.0f);
        for (ImVec2 bout : {c1, c2}) {       // mâchoires des pinces
            const ImVec2 dedans = (bout.x == c1.x && bout.y == c1.y) ? d : d * -1.0f;
            traitEpais(dl, bout, bout + dedans * (6.0f * zoom) + n * (h + 2.0f * zoom), col, ep);
            traitEpais(dl, bout, bout + dedans * (6.0f * zoom) - n * (h + 2.0f * zoom), col, ep);
        }
        break;
    }

    case Kind::Condensateur: {
        // Deux armatures en regard, de même longueur.
        const float ecart = 4.0f * zoom;
        for (float cote : {-1.0f, 1.0f}) {
            const ImVec2 p = centre + d * (cote * ecart);
            traitEpais(dl, cote < 0 ? A : B, p, col, ep);
            traitEpais(dl, p - n * (11.0f * zoom), p + n * (11.0f * zoom), col, ep * 1.5f);
        }
        break;
    }

    case Kind::Bobine: {
        // Quatre boucles, en demi-cercles.
        amenees();
        const float r = corps / 8.0f;
        ImVec2 spires[41];
        for (int k = 0; k <= 40; ++k) {
            const float a = 3.1415927f * (k % 10) / 10.0f;
            const ImVec2 o = c1 + d * (r * (1.0f + 2.0f * (k / 10)));
            spires[k] = (k == 40) ? c2 : o - d * (r * std::cos(a)) - n * (r * 1.5f * std::sin(a));
        }
        dl->AddPolyline(spires, 41, col, ImDrawFlags_None, ep);
        break;
    }

    case Kind::Gbf: {
        // Cercle et forme du signal ; la borne + (côté b) est marquée.
        amenees();
        const float r = corps * 0.5f;
        dl->AddCircleFilled(centre, r, kColCorps, 24);
        dl->AddCircle(centre, r, col, 24, ep);
        Elem signal = e;
        signal.valeur = signal.valeur2 = 1.0;
        signal.phase = 0.0;
        ImVec2 p[41];
        for (int k = 0; k <= 40; ++k)
            p[k] = centre + ImVec2((k / 40.0f - 0.5f) * r * 1.2f, (float)-femGbf(signal, k / 40.001) * r * 0.36f);
        dl->AddPolyline(p, 41, col, ImDrawFlags_None, ep * 0.8f);
        const ImVec2 plus = centre + d * (r + 5.0f * zoom) + n * (6.0f * zoom);
        const float q = 2.6f * zoom;
        traitEpais(dl, plus - ImVec2(q, 0), plus + ImVec2(q, 0), col, ep * 0.8f);
        traitEpais(dl, plus - ImVec2(0, q), plus + ImVec2(0, q), col, ep * 0.8f);
        break;
    }

    case Kind::Pile: {
        // Trait long = borne + (côté b), trait court = borne − (côté a).
        const float ecart = 4.5f * zoom;
        const ImVec2 court = centre - d * ecart;
        const ImVec2 lng   = centre + d * ecart;
        traitEpais(dl, A, court, col, ep);
        traitEpais(dl, lng, B, col, ep);
        traitEpais(dl, court - n * (6.0f * zoom), court + n * (6.0f * zoom), col, ep * 1.8f);
        traitEpais(dl, lng - n * (11.0f * zoom), lng + n * (11.0f * zoom), col, ep);
        break;
    }

    case Kind::Interrupteur: {
        const float ecart = 9.0f * zoom;
        const ImVec2 g = centre - d * ecart;
        const ImVec2 dr = centre + d * ecart;
        traitEpais(dl, A, g, col, ep);
        traitEpais(dl, dr, B, col, ep);
        dl->AddCircleFilled(g, 2.5f * zoom, col, 12);
        dl->AddCircleFilled(dr, 2.5f * zoom, col, 12);
        if (estPoussoir(e)) {
            // Une barrette portée par une tige, du côté opposé au bouton. À
            // ouverture, elle passe sous les contacts : l'enfoncer les coupe.
            const ImVec2 haut = ((std::fabs(n.y) >= std::fabs(n.x)) ? n.y > 0 : n.x > 0) ? n * -1.0f : n;
            const bool nf = variante(e) == 2;
            const float y = (e.ferme ? (nf ? -2.5f : 2.5f) : (nf ? -8.0f : 8.0f)) * zoom;
            const float tige = (nf ? (e.ferme ? 12.0f : 6.5f) : (e.ferme ? 9.0f : 14.5f)) * zoom;
            const ImVec2 b = centre + haut * y, t = centre + haut * tige;
            traitEpais(dl, b - d * (ecart + 2.5f * zoom), b + d * (ecart + 2.5f * zoom), col, ep);
            traitEpais(dl, b, t, col, ep);
            traitEpais(dl, t - d * (4.5f * zoom), t + d * (4.5f * zoom), col, ep * 1.5f);
        } else if (e.ferme) {
            traitEpais(dl, g, dr, col, ep);
        } else {
            const ImVec2 leve = g + d * (2.0f * ecart * 0.85f) - n * (11.0f * zoom);
            traitEpais(dl, g, leve, col, ep);
        }
        break;
    }

    case Kind::Diode:
    case Kind::Del: {
        amenees();
        const float r = 8.0f * zoom;
        const ImVec2 pointe = c2;
        const ImVec2 base1  = c1 + n * r;
        const ImVec2 base2  = c1 - n * r;
        if (e.allume) dl->AddTriangleFilled(base1, base2, pointe, kColLampeOn);
        else          dl->AddTriangleFilled(base1, base2, pointe, kColCorps);
        dl->AddTriangle(base1, base2, pointe, e.grillee ? kColGrillee : col, ep);
        traitEpais(dl, pointe + n * r, pointe - n * r, e.grillee ? kColGrillee : col, ep);
        // Les deux flèches qui distinguent la DEL de la diode.
        for (int k = 0; k < 2 && e.kind == Kind::Del; ++k) {
            const ImVec2 base = centre + n * (r + 4.0f * zoom) + d * (k * 6.0f * zoom - 3.0f * zoom);
            const ImVec2 bout = base + n * (7.0f * zoom) + d * (4.0f * zoom);
            traitEpais(dl, base, bout, col, ep * 0.8f);
        }
        break;
    }

    default:
        traitEpais(dl, A, B, col, ep);
        break;
    }
}

namespace {

// Pointes de flèche (ou électrons) animées qui matérialisent le courant. La vitesse dépend de I, mais
// elle est bornée : au-delà, l'élève ne voit plus qu'un trait continu.
void dessineCourant(ImDrawList* dl, const App& app, const Elem& e, ImVec2 A, ImVec2 B, bool alternatif)
{
    if (!app.reglages.animerCourant || estElectronique(e.kind)) return;
    // Au lycée, 10 µA suffisent à charger un condensateur : on montre ce courant.
    if (std::fabs(e.i) < (app.reglages.lycee && e.circuit >= 0 ? 1e-7 : 1e-5)) return;
    if (e.kind == Kind::Interrupteur && !e.ferme) return;

    float sens = (e.i > 0) ? 1.0f : -1.0f;
    if (app.reglages.sensElectrons) sens = -sens;

    const float L = longueur(B - A);
    if (L < 4.0f) return;
    const ImVec2 d = normalise(B - A);

    const float vitesse = std::clamp((float)std::fabs(e.i) * 60.0f, 10.0f, 90.0f); // px/s
    const float pas = 26.0f * app.zoom;
    const int   nb  = std::max(1, (int)(L / pas));
    const float phase = std::fmod((float)app.tempsAnim * vitesse, pas);

    // Sur le secteur, le courant est alternatif : les porteurs oscillent sur
    // place au lieu de défiler (ralenti à 1 aller-retour par seconde, le
    // 50 Hz réel serait invisible).
    const float oscillation = 0.4f * pas * std::sin((float)app.tempsAnim * 6.2831853f);

    for (int k = 0; k <= nb; ++k) {
        float t = alternatif ? k * pas + pas * 0.5f + oscillation
                             : k * pas + (sens > 0 ? phase : pas - phase);
        if (t < 0 || t > L) continue;
        // Pas sur le corps du symbole : les flèches y brouilleraient le dessin.
        if (e.kind != Kind::Fil && std::fabs(t - L * 0.5f) < 22.0f * app.zoom) continue;
        const ImVec2 p = A + d * t;
        if (app.reglages.sensElectrons) {
            dl->AddCircleFilled(p, 3.0f * app.zoom, kColSelection, 10);
        } else {
            const float versAvant = alternatif ? (std::cos((float)app.tempsAnim * 6.2831853f) >= 0 ? 1.0f : -1.0f) : sens;
            const ImVec2 av = d * (versAvant * 5.0f * app.zoom);
            const ImVec2 n = perpendiculaire(d) * (3.6f * app.zoom);
            dl->AddTriangleFilled(p + av, p - av + n, p - av - n, kColCourant);
        }
    }
}

// Côté où se place le bouton d'un interrupteur : dessous, ou à droite. Les
// étiquettes vont de l'autre côté.
ImVec2 coteBouton(ImVec2 A, ImVec2 B)
{
    const ImVec2 n = perpendiculaire(normalise(B - A));
    const bool bon = (std::fabs(n.y) >= std::fabs(n.x)) ? n.y > 0 : n.x > 0;
    return bon ? n : n * -1.0f;
}

// Valeur propre au dipôle, celle qu'on clique pour la changer.
std::string valeurNominale(const Elem& e)
{
    switch (e.kind) {
    case Kind::Pile:
    case Kind::Prise:
    case Kind::Lampe:      return fmtTension(e.valeur);
    case Kind::Potentiometre:
    case Kind::Resistance: return fmtResistance(e.valeur);
    case Kind::Thermistance:    return fmtCourt(e.valeur2, 1) + " °C";
    case Kind::Photoresistance: return fmtCourt(e.valeur2, 0) + " %";
    case Kind::Transistor: return "gain " + fmtCourt(e.valeur, 0);
    case Kind::SortieLogique: return e.allume ? "1" : "0";
    case Kind::Fusible:    return fmtIntensite(e.valeur);
    case Kind::Materiau:   return nomMateriau((int)e.valeur);
    case Kind::Condensateur: return fmtCapacite(e.valeur);
    case Kind::Bobine:     return fmtInductance(e.valeur) + (e.valeur2 > 0 ? ", " + fmtResistance(e.valeur2) : "");
    case Kind::Gbf:        return fmtTension(e.valeur) + ", " + fmtFrequence(e.valeur2);
    default:               return "";
    }
}

struct Etiquette {
    std::vector<std::string> lignes;
    ImVec2 pos, taille;
    bool contient(ImVec2 p) const
    {
        return !lignes.empty() && p.x >= pos.x - 4 && p.x <= pos.x + taille.x + 4 &&
               p.y >= pos.y - 2 && p.y <= pos.y + taille.y + 2;
    }
};

Etiquette etiquette(const App& app, const Elem& e)
{
    Etiquette t;
    // Ceux-là se reconnaissent à leur symbole : leur nom surchargerait le schéma.
    if (e.kind == Kind::Fil || e.kind == Kind::Masse || e.kind == Kind::Porte || e.kind == Kind::Non || e.kind == Kind::Aop) return t;

    if (app.reglages.afficherNoms && !e.nom.empty()) t.lignes.push_back(e.nom);
    if (app.masquerMesures && estAppareil(e.kind)) { /* évaluation : à l'élève de trouver */ }
    else switch (e.kind) {
    // Un appareil de mesure affiche toujours ce qu'il lit.
    case Kind::Voltmetre:
        t.lignes.push_back(calibreChoisi(e) ? lectureMultimetre(e) : fmtTension(app.reglages.lycee ? e.u : std::fabs(e.u)));
        break;
    case Kind::Amperemetre: 
        t.lignes.push_back(e.grillee || calibreChoisi(e) ? lectureMultimetre(e) : fmtIntensite(app.reglages.lycee ? e.i : std::fabs(e.i)));
        break;
    case Kind::Multimetre:
        t.lignes.push_back(lectureMultimetre(e));
        break;
    default: {
        const std::string v = e.kind == Kind::SortieLogique && app.masquerMesures ? "" : valeurNominale(e);
        if (!v.empty()) t.lignes.push_back(v);
        if (e.grillee)
            t.lignes.push_back(e.kind == Kind::Prise ? "disjoncteur déclenché" : e.kind == Kind::Fusible ? "fondu" : "grillée");
        else if (app.reglages.afficherValeurs && !app.masquerMesures && !estElectronique(e.kind))
            t.lignes.push_back("U = " + fmtTension(std::fabs(e.u)) + "  I = " + fmtIntensite(std::fabs(e.i)));
        break;
    }
    }
    if (t.lignes.empty()) return t;

    const PoliceZoom police(app.zoom);
    for (const std::string& l : t.lignes) t.taille.x = std::max(t.taille.x, ImGui::CalcTextSize(l.c_str()).x);
    t.taille.y = ImGui::GetTextLineHeight() * (float)t.lignes.size();

    // Dipôle horizontal : étiquette posée au-dessus. Dipôle vertical : à
    // gauche. De l'autre côté si elle y cache moins de composants et de fils ;
    // jamais du côté du bouton d'un interrupteur.
    const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
    const ImVec2 centre = (A + B) * 0.5f;
    const bool vertical = std::fabs(B.y - A.y) > std::fabs(B.x - A.x);
    float ecart = 22.0f * app.zoom + 4.0f;
    auto place = [&](bool autre) {
        if (vertical) return ImVec2(autre ? centre.x + ecart : centre.x - ecart - t.taille.x, centre.y - t.taille.y * 0.5f);
        return ImVec2(centre.x - t.taille.x * 0.5f, autre ? centre.y + ecart : centre.y - ecart - t.taille.y);
    };
    auto caches = [&](ImVec2 pos) {
        int cout = 0;
        const ImRect cadre(pos - ImVec2(4, 2), pos + t.taille + ImVec2(4, 2));
        for (const Elem& x : app.circuit.elems) {
            if (&x == &e) continue;
            const ImVec2 a = versEcran(app, x.a), b = versEcran(app, x.b);
            const float r = (x.kind == Kind::Fil) ? 1.0f : 15.0f * app.zoom;     // rayon des symboles ronds
            if (cadre.Overlaps(ImRect(ImMin(a, b) - ImVec2(r, r), ImMax(a, b) + ImVec2(r, r))))
                cout += (x.kind == Kind::Fil) ? 1 : 10;
        }
        return cout;
    };
    if (nbBornes(e.kind) == 1) {              // juste à côté de sa borne
        t.pos = e.kind == Kind::Point ? ImVec2(A.x + 4, A.y - t.taille.y - 3)
              : vertical              ? ImVec2(centre.x + ecart * 0.8f, B.y - t.taille.y * 0.5f)
              : e.kind == Kind::SortieLogique ? ImVec2(B.x + 2, B.y - t.taille.y * 0.5f)
                                      : ImVec2(B.x - t.taille.x * 0.5f, B.y - 15.0f * app.zoom - t.taille.y - 2);
        return t;
    }
    if (nbBornes(e.kind) == 3) {              // du côté opposé à la troisième borne
        const ImVec2 C = versEcran(app, troisiemeBorne(e));
        t.pos = place(vertical ? C.x < centre.x : C.y < centre.y);
        if (e.kind == Kind::Transistor) t.pos = t.pos + normalise(centre - C) * (8.0f * app.zoom);
        if (e.kind == Kind::Inverseur) {          // au-delà de la troisième borne, côté point commun
            const ImVec2 v = C - B, d = normalise(A - B);
            const ImVec2 m = centre + v + d * (14.0f * app.zoom);
            t.pos = m - t.taille * 0.5f + normalise(v) * (vertical ? t.taille.x * 0.5f - 6.0f * app.zoom : 2.0f);
        }
        return t;
    }
    t.pos = place(false);
    if (e.kind != Kind::Interrupteur) {
        const int cout = caches(t.pos);
        if (cout > 0 && caches(place(true)) < cout) t.pos = place(true);
    }
    return t;
}

void dessineEtiquette(Toile* dl, const Etiquette& t, float zoom, bool survolee)
{
    if (t.lignes.empty()) return;
    const PoliceZoom police(zoom);
    dl->AddRectFilled(ImVec2(t.pos.x - 4, t.pos.y - 2), ImVec2(t.pos.x + t.taille.x + 4, t.pos.y + t.taille.y + 2),
                      survolee ? IM_COL32(215, 232, 252, 255) : IM_COL32(255, 255, 255, 215));
    float y = t.pos.y;
    for (const std::string& l : t.lignes) {
        dl->AddText(ImVec2(t.pos.x + (t.taille.x - ImGui::CalcTextSize(l.c_str()).x) * 0.5f, y), kColEncre, l.c_str());
        y += ImGui::GetTextLineHeight();
    }
}

// Flèche courbe autour du moteur : elle montre son sens de rotation. Du côté
// opposé à l'étiquette, et immobile, pour se lire même en pause.
void dessineSensRotation(Toile* dl, const App& app, const Elem& e, double vitesse)
{
    if (vitesse == 0.0) return;
    const ImU32 couleur = IM_COL32(0, 110, 60, 255);
    const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
    const ImVec2 centre = (A + B) * 0.5f;
    const Etiquette t = etiquette(app, e);
    const bool vertical = std::fabs(B.y - A.y) > std::fabs(B.x - A.x);
    float milieu;                       // direction du milieu de l'arc (0 : droite, π/2 : bas)
    if (vertical) milieu = (!t.lignes.empty() && t.pos.x > centre.x) ? 3.1415927f : 0.0f;
    else          milieu = (!t.lignes.empty() && t.pos.y > centre.y) ? -1.5707963f : 1.5707963f;

    const float sens = vitesse > 0 ? 1.0f : -1.0f;
    const float r = std::min(longueur(B - A) * 0.275f, 17.0f * app.zoom) + 7.0f * app.zoom;
    const float ep = std::max(2.0f, 2.2f * app.zoom), pointe = std::max(5.0f, 5.5f * app.zoom);
    const float fin = milieu + sens * 0.75f;
    ImVec2 arc[21];
    for (int k = 0; k <= 20; ++k) {
        const float a = milieu - sens * 0.95f + (fin - milieu + sens * 0.95f) * k / 20.0f;
        arc[k] = centre + ImVec2(std::cos(a), std::sin(a)) * r;
    }
    dl->AddPolyline(arc, 21, couleur, ImDrawFlags_None, ep);
    const ImVec2 rayon(std::cos(fin), std::sin(fin));
    const ImVec2 avant = perpendiculaire(rayon) * sens;
    const ImVec2 p = centre + rayon * r;
    dl->AddTriangleFilled(p + avant * (pointe * 1.5f), p + rayon * pointe, p - rayon * pointe, couleur);
}

// Le bouton à bascule sous l'interrupteur : c'est lui qu'on actionne.
ImVec2 centreBouton(const App& app, const Elem& e)
{
    const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b), m = (A + B) * 0.5f;
    if (e.kind == Kind::EntreeLogique) return B;
    if (e.kind == Kind::Inverseur)            // à l'opposé de la troisième borne
        return m + normalise(B - versEcran(app, troisiemeBorne(e))) * (22.0f * app.zoom);
    return m + coteBouton(A, B) * (26.0f * app.zoom);
}

void dessineBouton(ImDrawList* dl, const App& app, const Elem& e)
{
    if (e.kind == Kind::EntreeLogique) return;       // le symbole est déjà un bouton
    const ImVec2 c = centreBouton(app, e);
    const float r = 13.0f * app.zoom, k = 7.0f * app.zoom;
    dl->AddRectFilled(c - ImVec2(r, r), c + ImVec2(r, r), IM_COL32(200, 200, 196, 255));
    dl->AddRect(c - ImVec2(r, r), c + ImVec2(r, r), IM_COL32(110, 110, 106, 255));
    if (estPoussoir(e)) {       // rond et rouge ; enfoncé, il est plus petit et plus sombre
        const bool appuye = e.ferme != fermeAuRepos(e);
        dl->AddCircleFilled(c, r * 0.78f, IM_COL32(110, 110, 106, 255), 24);
        dl->AddCircleFilled(c, r * (appuye ? 0.56f : 0.68f), appuye ? IM_COL32(150, 25, 20, 255) : IM_COL32(225, 50, 40, 255), 24);
        return;
    }
    dl->AddRectFilled(c - ImVec2(k, r * 0.75f), c + ImVec2(k, r * 0.75f), IM_COL32(248, 248, 246, 255));
    // La moitié enfoncée est dans l'ombre : en bas quand le circuit est fermé.
    if (e.ferme) dl->AddRectFilled(c - ImVec2(k, 0), c + ImVec2(k, r * 0.75f), IM_COL32(150, 150, 146, 255));
    else         dl->AddRectFilled(c - ImVec2(k, r * 0.75f), c + ImVec2(k, 0), IM_COL32(150, 150, 146, 255));
    dl->AddRect(c - ImVec2(k, r * 0.75f), c + ImVec2(k, r * 0.75f), kColEncre);
}

int boutonSousLaSouris(const App& app, ImVec2 souris)
{
    const float r = std::max(15.0f, 14.0f * app.zoom);
    for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
        const Elem& e = app.circuit.elems[k];
        if (e.kind != Kind::Interrupteur && e.kind != Kind::Inverseur && e.kind != Kind::EntreeLogique) continue;
        const ImVec2 d = souris - centreBouton(app, e);
        if (std::fabs(d.x) <= r && std::fabs(d.y) <= r) return k;
    }
    return -1;
}

int etiquetteSousLaSouris(const App& app, ImVec2 souris)
{
    for (int k = (int)app.circuit.elems.size() - 1; k >= 0; --k)
        if (etiquette(app, app.circuit.elems[k]).contient(souris)) return k;
    return -1;
}

// Recadre la vue sur le montage : c'est ce qui manque le plus quand on ouvre
// un circuit de la bibliothèque, dont l'étendue n'a aucune raison de coïncider
// avec la fenêtre de l'utilisateur.
void ajusterLaVue(App& app, ImVec2 origine, ImVec2 taille)
{
    if (app.circuit.elems.empty()) {
        app.pan = ImVec2(origine.x + 60.0f, origine.y + 60.0f);
        app.zoom = 1.0f;
        return;
    }
    int xmin = 1 << 30, xmax = -(1 << 30), ymin = 1 << 30, ymax = -(1 << 30);
    for (const Elem& e : app.circuit.elems) {
        const Pt c = nbBornes(e.kind) == 3 ? troisiemeBorne(e) : e.a;
        xmin = std::min({xmin, e.a.x, e.b.x, c.x});
        xmax = std::max({xmax, e.a.x, e.b.x, c.x});
        ymin = std::min({ymin, e.a.y, e.b.y, c.y});
        ymax = std::max({ymax, e.a.y, e.b.y, c.y});
    }
    // Place pour les étiquettes, un peu moins sur un écran peu haut.
    const float marge = 90.0f, margeY = std::clamp(taille.y * 0.18f, 65.0f, 110.0f);
    const float largeur = std::max(1.0f, (float)(xmax - xmin)) * kGrille;
    const float hauteur = std::max(1.0f, (float)(ymax - ymin)) * kGrille;
    const float zx = (taille.x - 2 * marge) / largeur;
    const float zy = (taille.y - 2 * margeY) / hauteur;
    app.zoom = std::clamp(std::min(zx, zy), 0.2f, 1.6f);

    const ImVec2 centreCanevas(origine.x + taille.x * 0.5f, origine.y + taille.y * 0.5f);
    const float cx = (xmin + xmax) * 0.5f * kGrille * app.zoom;
    const float cy = (ymin + ymax) * 0.5f * kGrille * app.zoom;
    app.pan = ImVec2(centreCanevas.x - cx, centreCanevas.y - cy);
}

int dipoleSousLaSouris(const App& app, ImVec2 souris)
{
    int trouve = -1;
    float meilleure = 12.0f * std::max(0.6f, app.zoom);
    for (int k = (int)app.circuit.elems.size() - 1; k >= 0; --k) {
        const Elem& e = app.circuit.elems[k];
        const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
        float d = distancePointSegment(souris, A, B);
        if (nbBornes(e.kind) == 3) d = std::min(d, distancePointSegment(souris, (A + B) * 0.5f, versEcran(app, troisiemeBorne(e))));
        if (e.kind == Kind::Aop || e.kind == Kind::Porte) {
            const Boite b = boite(e, A, B);
            const ImVec2 p = souris - b.o;
            if (std::fabs(p.x) <= std::fabs(b.x.x) + std::fabs(b.y.x) && std::fabs(p.y) <= std::fabs(b.x.y) + std::fabs(b.y.y)) d = 0.0f;
        }
        if (d < meilleure) { meilleure = d; trouve = k; }
    }
    return trouve;
}

// Extrémité de dipôle sous le pointeur : c'est de là qu'on tire un fil, comme
// dans Crocodile Clips. La zone est volontairement petite pour ne pas gêner
// la sélection du dipôle lui-même, qu'on attrape par son milieu.
bool extremiteSousLaSouris(const App& app, ImVec2 souris, Pt& extremite)
{
    // Assez large pour un doigt, sans empiéter sur le corps du composant.
    const float rayon = std::clamp(kGrille * app.zoom * 0.6f, 9.0f, 18.0f);
    float meilleure = rayon;
    bool trouve = false;
    for (const Elem& e : app.circuit.elems) {
        for (Pt p : bornes(e)) {
            const float d = longueur(souris - versEcran(app, p));
            if (d < meilleure) { meilleure = d; extremite = p; trouve = true; }
        }
    }
    return trouve;
}

// Pose un fil orthogonal de `a` à `b` : un ou deux segments. Rend l'indice
// du dernier posé.
int poserFil(App& app, Pt a, Pt b)
{
    Elem fil;
    fil.kind = Kind::Fil;
    const Pt coude = coudeDuFil(a, b);
    int index = -1;
    if (coude != b) {
        fil.a = a; fil.b = coude;
        index = app.circuit.ajouter(fil);
        a = coude;
    }
    fil.a = a; fil.b = b;
    index = app.circuit.ajouter(fil);
    return index;
}

Elem fabrique(Kind k, Pt a, Pt b, int variante)
{
    Elem e;
    e.kind = k;
    e.a = a;
    e.b = b;
    switch (k) {
    case Kind::Pile:        e.valeur = 4.5;  e.valeur2 = 0.0;  break; // pile plate de collège
    case Kind::Resistance:  e.valeur = 100.0;                  break;
    case Kind::Moteur:      e.valeur = variante ? 1000.0 : 20.0; e.valeur2 = variante; break;
    case Kind::Lampe:       e.valeur = 6.0;  e.valeur2 = 0.6;  break; // 6 V / 0,6 W → 60 Ω, 100 mA
    case Kind::Del:         e.valeur = 2.0;  e.valeur2 = 0.03; break; // seuil 2 V, 30 mA max
    case Kind::Prise:       e.valeur = 230.0; e.valeur2 = 16.0; break; // disjoncteur 16 A
    case Kind::Fusible:     e.valeur = 0.5;                    break;
    case Kind::Materiau:    e.valeur = 0;                      break; // cuivre
    case Kind::Condensateur: e.valeur = 1e-3;                  break; // 1000 µF : avec 100 Ω, τ = 0,1 s
    case Kind::Bobine:      e.valeur = 0.1;  e.valeur2 = 10.0; break;
    case Kind::Gbf:         e.valeur = 5.0;  e.valeur2 = 1.0;  e.calibre = 1; break; // 1 Hz : visible à l'œil
    case Kind::Potentiometre:   e.valeur = 1000; e.valeur2 = 0.5; break;
    case Kind::Diode:           e.valeur = 0.6;  e.valeur2 = 1.0; break;
    case Kind::Thermistance:    e.valeur = 1000; e.valeur2 = 20;  break;
    case Kind::Photoresistance: e.valeur = 400;  e.valeur2 = 100; break;
    case Kind::Buzzer:          e.valeur = 300;                   break;
    case Kind::Transistor:      e.valeur = 100;                   break;
    case Kind::Aop:             e.valeur = 15;   e.valeur2 = -15; break;
    case Kind::Porte:           e.valeur = variante;              break;
    case Kind::EntreeLogique:   e.valeur = 5;    e.ferme = false; break;
    case Kind::Interrupteur:                      // posé ouvert, comme sur la paillasse
        e.valeur2 = variante;
        e.ferme = (variante == 2);
        break;
    default: break;
    }
    return e;
}

// Le composant en main, posé à cheval sur le pointeur : quatre carreaux.
// Au-dessus d'un fil, il se met dans l'axe pour s'y insérer ; près d'une borne
// libre, il s'y accroche.
Elem composantEnMain(const App& app, ImVec2 souris)
{
    const Pt g = versGrille(app, souris);
    // D'abord le fil visé, sinon son voisin à une case : un doigt ne vise pas mieux.
    for (int tolerance = 0; tolerance <= 1; ++tolerance)
    for (const Elem& f : app.circuit.elems) {
        if (nbBornes(app.enMain) != 2) break;
        if (f.kind != Kind::Fil || (f.a.x != f.b.x && f.a.y != f.b.y)) continue;
        const bool v = (f.a.x == f.b.x);
        const int mini = v ? std::min(f.a.y, f.b.y) : std::min(f.a.x, f.b.x);
        const int maxi = v ? std::max(f.a.y, f.b.y) : std::max(f.a.x, f.b.x);
        const int le = v ? g.y : g.x, travers = v ? f.a.x : f.a.y;
        if (std::abs((v ? g.x : g.y) - travers) != tolerance || le <= mini || le >= maxi) continue;
        if (tolerance && maxi - mini < 4) continue;      // trop court pour l'aimanter de loin
        const int l = std::min(4, maxi - mini);
        const int d = std::clamp(le - l / 2, mini, maxi - l);
        Pt a = v ? Pt{travers, d} : Pt{d, travers}, b = v ? Pt{travers, d + l} : Pt{d + l, travers};
        if (v && app.enMain == Kind::Pile) std::swap(a, b);
        return fabrique(app.enMain, a, b, app.enMainVariante);
    }
    Pt a = g, b = g;
    if (app.enMainVertical) { a.y -= 2; b.y += 2; }
    else                    { a.x -= 2; b.x += 2; }
    if (app.enMainVertical && app.enMain == Kind::Pile) std::swap(a, b);   // borne + en haut
    if (app.enMain == Kind::Aop || app.enMain == Kind::Porte) {        // entrées à gauche, sortie à droite
        a = app.enMainVertical ? Pt{g.x + 1, g.y - 2} : Pt{g.x - 2, g.y - 1};
        b = app.enMainVertical ? Pt{g.x - 1, g.y - 2} : Pt{g.x - 2, g.y + 1};
    } else if (nbBornes(app.enMain) == 1) {
        a = g;
        b = app.enMain == Kind::Masse           ? Pt{g.x, g.y + 1}
          : app.enMain == Kind::Point           ? Pt{g.x, g.y - 1}
          : app.enMain == Kind::EntreeLogique   ? Pt{g.x - 2, g.y}
                                                : Pt{g.x + 2, g.y};
        if (app.enMainVertical && std::abs(b.x - a.x) == 2) b = Pt{g.x, g.y + b.x - a.x};
    }
    Pt decalage{0, 0};
    bool accroche = false;
    for (Pt l : extremitesLibres(app.circuit))
        for (Pt p : bornes(fabrique(app.enMain, a, b, app.enMainVariante))) {
            const Pt d{l.x - p.x, l.y - p.y};
            if (std::abs(d.x) > 1 || std::abs(d.y) > 1) continue;
            if (!accroche || std::abs(d.x) + std::abs(d.y) < std::abs(decalage.x) + std::abs(decalage.y)) decalage = d;
            accroche = true;
        }
    a.x += decalage.x; a.y += decalage.y;
    b.x += decalage.x; b.y += decalage.y;
    return fabrique(app.enMain, a, b, app.enMainVariante);
}

} // namespace

// ── Schéma seul, pour l'export en image (Export.cpp) ─────────────────────

ImRect etendueMontage(const App& app)
{
    ImRect r(ImVec2(FLT_MAX, FLT_MAX), ImVec2(-FLT_MAX, -FLT_MAX));
    for (const Elem& e : app.circuit.elems) {
        const float m = (e.kind == Kind::Fil ? 2.0f : 28.0f) * app.zoom;      // symbole, halo, flèche du moteur
        const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
        const ImVec2 n = perpendiculaire(normalise(B - A));
        const ImVec2 cote(std::fabs(n.x) * m, std::fabs(n.y) * m);
        r.Add(ImRect(ImMin(A, B) - cote, ImMax(A, B) + cote));
        if (nbBornes(e.kind) == 3) r.Add(versEcran(app, troisiemeBorne(e)));
        if (e.kind == Kind::Aop || e.kind == Kind::Porte) {       // la boîte dépasse de ses bornes
            const Boite b = boite(e, A, B);
            const ImVec2 d(std::fabs(b.x.x) + std::fabs(b.y.x) + 2, std::fabs(b.x.y) + std::fabs(b.y.y) + 2);
            r.Add(ImRect(b.o - d, b.o + d));
        }
        const Etiquette t = etiquette(app, e);
        if (!t.lignes.empty()) r.Add(ImRect(t.pos - ImVec2(4, 2), t.pos + t.taille + ImVec2(4, 2)));
    }
    if (r.Min.x > r.Max.x) r = ImRect(0, 0, 100, 60);
    return r;
}

void dessineMontage(Toile& t, const App& app)
{
    t.bornesSignees = app.reglages.lycee;
    const std::vector<char> secteur = surSecteur(app.circuit);
    for (std::size_t k = 0; k < app.circuit.elems.size(); ++k) {
        const Elem& e = app.circuit.elems[k];
        dessineSymbole(&t, e, versEcran(app, e.a), versEcran(app, e.b), app.zoom, e.grillee ? kColGrillee : kColEncre);
        if (e.kind == Kind::Moteur) dessineSensRotation(&t, app, e, vitesseMoteur(e, secteur[k]));
    }
    for (const Elem& e : app.circuit.elems) dessineEtiquette(&t, etiquette(app, e), app.zoom, false);
    if (app.reglages.afficherNoeuds)
        for (Pt p : pointsDeJonction(app.circuit)) t.AddCircleFilled(versEcran(app, p), 4.0f * app.zoom, kColNoeud, 14);
}

void panneauSchema(App& app)
{
    ImGui::Begin("Schéma");

    // ── Canevas ──────────────────────────────────────────────────────────
    const ImVec2 origine = ImGui::GetCursorScreenPos();
    ImVec2 taille = ImGui::GetContentRegionAvail();
    taille.x = std::max(taille.x, 80.0f);
    taille.y = std::max(taille.y, 80.0f);

    ImGui::InvisibleButton("canevas", taille,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    // Deux doigts : la vue bouge, et rien d'autre jusqu'à ce qu'ils se lèvent.
    static bool pince = false;
    if (app.pincement) pince = true;
    const bool survole = ImGui::IsItemHovered() && !pince;

    // Les premières images, la disposition des panneaux n'est pas encore
    // construite et le canevas n'a pas sa taille définitive : recadrer une
    // seule fois à ce moment-là laisserait le montage hors de l'écran.
    if (!app.vueInitialisee || app.ajusterVue || ImGui::GetFrameCount() < 4) {
        ajusterLaVue(app, origine, taille);
        app.vueInitialisee = true;
        app.ajusterVue = false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(origine, origine + taille, true);
    dl->AddRectFilled(origine, origine + taille, kColFond);

    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 souris = io.MousePos;

    // Zoom à la molette, centré sur le pointeur.
    if (survole && io.MouseWheel != 0.0f) {
        const Pt sousSouris = versGrille(app, souris);
        app.zoom = std::clamp(app.zoom * (io.MouseWheel > 0 ? 1.12f : 1.0f / 1.12f), 0.2f, 3.5f);
        const ImVec2 apres = versEcran(app, sousSouris);
        app.pan = app.pan + (souris - apres);
    }

    if (app.pincement) {
        const float avant = app.zoom;
        app.zoom = std::clamp(app.zoom * app.pinceFacteur, 0.2f, 3.5f);
        app.pan = app.pinceCentre + (app.pan - app.pinceCentre) * (app.zoom / avant) + app.pinceDecalage;
        app.pincement = false;
        app.pinceFacteur = 1.0f;
        app.pinceDecalage = ImVec2(0, 0);
        app.lacher();
    }

    // Zoom du menu Affichage (sans molette, au doigt) : centré sur la vue.
    if (app.facteurZoom != 1.0f) {
        const ImVec2 milieu = origine + taille * 0.5f;
        const float avant = app.zoom;
        app.zoom = std::clamp(app.zoom * app.facteurZoom, 0.2f, 3.5f);
        app.pan = milieu + (app.pan - milieu) * (app.zoom / avant);
        app.facteurZoom = 1.0f;
    }

    // Déplacement de la vue : bouton du milieu, ou glissé dans le vide en
    // mode Sélection (geste naturel, et transposable au doigt plus tard).
    static bool deplaceVue = false;
    static int  dipoleDeplace = -1;
    static Pt   accroche;
    static ImVec2 pointDePression;
    static bool deplacementCommence = false;   // vrai une fois le seuil franchi
    static bool aAnnoncer = false;             // le déplacement a changé le montage
    static Circuit avantDeplacement;           // les fils sont retendus depuis l'état de départ
    static int  dipoleAvant = -1;
    static bool ouvrirMenu = false;
    if (pince) {
        dipoleDeplace = -1;
        deplaceVue = false;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) pince = false;
    }

    const int survoleBouton = survole ? boutonSousLaSouris(app, souris) : -1;
    const int survoleValeur = (survole && survoleBouton < 0) ? etiquetteSousLaSouris(app, souris) : -1;
    const bool libre = app.outil == Outil::Selection && app.enMain == Kind::COUNT;
    static bool ouvrirValeur = false;
    const int survoleDipole = survole ? dipoleSousLaSouris(app, souris) : -1;

    if (survole && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) deplaceVue = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && deplaceVue && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        deplaceVue = false;
    if (deplaceVue && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
        app.pan = app.pan + io.MouseDelta;
    }

    static int  poussoirTenu = -1;       // bouton poussoir sous le doigt
    static bool gommeActive = false;     // bouton enfoncé avec la gomme
    static bool gommeAEfface = false;    // l'annulation ne mémorise qu'une fois par geste

    Pt extremite;
    const bool surExtremite = survole && libre && survoleBouton < 0 &&
                              extremiteSousLaSouris(app, souris, extremite);

    // Composant en main : posé quand on lâche le bouton sur le plan de travail,
    // que l'on vienne de le glisser ou de cliquer.
    if (app.enMain != Kind::COUNT) {
        if (survole && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            app.memoriser();
            app.selection = poser(app.circuit, composantEnMain(app, souris));
            app.lacher();
            app.recalculer();
        }
    } else if (app.trace) {
        // Le fil est en cours : ce clic-ci sert à l'accrocher (voir plus bas).
    } else if (survole && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (survoleBouton >= 0 && app.outil == Outil::Selection) {
            Elem& e = app.circuit.elems[survoleBouton];
            if (estPoussoir(e)) {
                poussoirTenu = survoleBouton;
            } else {
                app.memoriser();
                basculer(app.circuit, survoleBouton);
                if (e.kind == Kind::Interrupteur) app.note(e.nom + (e.ferme ? " fermé : le circuit est fermé." : " ouvert : le circuit est ouvert."));
                app.recalculer();
            }
        } else if (surExtremite) {
            app.trace = true;
            app.bobine = false;
            app.traceDepart = extremite;
            app.traceFin = extremite;
            dipoleDeplace = -1;
        } else if (app.outil == Outil::Gomme) {
            // Grillé : ce coup-ci répare, le suivant effacera.
            if (survoleDipole >= 0 && app.circuit.elems[survoleDipole].grillee) {
                app.mordre(survoleDipole);
            } else {
                gommeActive = true;
                gommeAEfface = false;
            }
        } else if (survoleValeur >= 0) {
            app.selection = survoleValeur;
            ouvrirValeur = true;
        } else {
            app.selection = survoleDipole;
            if (survoleDipole >= 0) {
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
                    app.circuit.elems[survoleDipole].kind != Kind::Fil) {
                    ouvrirValeur = true;
                } else {
                    dipoleDeplace = survoleDipole;
                    accroche = versGrille(app, souris);
                    pointDePression = souris;
                    deplacementCommence = false;
                }
            } else {
                deplaceVue = true;
            }
        }
    }

    // Poussoirs : enfoncé tant qu'on appuie ; les autres reviennent au repos,
    // quoi qu'il soit arrivé entre-temps (annulation, suppression…).
    if (pince || !ImGui::IsMouseDown(ImGuiMouseButton_Left)) poussoirTenu = -1;
    {
        bool change = false;
        for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
            Elem& e = app.circuit.elems[k];
            if (!estPoussoir(e)) continue;
            const bool ferme = (k == poussoirTenu) ? !fermeAuRepos(e) : fermeAuRepos(e);
            change = change || e.ferme != ferme;
            e.ferme = ferme;
        }
        if (change) app.recalculer();
    }

    // Gomme : tout ce que le pointeur touche, bouton enfoncé, disparaît.
    if (gommeActive) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            gommeActive = false;
        } else if (survole) {
            const int cible = dipoleSousLaSouris(app, souris);
            if (cible >= 0 && !app.circuit.elems[cible].grillee) {
                if (!gommeAEfface) { app.memoriser(); gommeAEfface = true; }
                app.circuit.supprimer(cible);
                app.selection = -1;
                app.recalculer();
            }
        }
    }

    if (deplaceVue && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        app.pan = app.pan + io.MouseDelta;

    // Déplacement d'un dipôle. Le seuil de quelques pixels est indispensable :
    // sans lui, le simple clic qui sélectionne un dipôle (ou qui manœuvre un
    // interrupteur) le déplace d'une case et déforme le montage.
    if (dipoleDeplace >= 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
        dipoleDeplace < (int)app.circuit.elems.size()) {
        if (!deplacementCommence && longueur(souris - pointDePression) > 6.0f) {
            deplacementCommence = true;
            app.memoriser();
            avantDeplacement = app.circuit;
            dipoleAvant = dipoleDeplace;
        }
        const Pt maintenant = versGrille(app, souris);
        static Pt dernier;
        if (deplacementCommence && maintenant != dernier) {
            garderEtats(app.circuit, avantDeplacement);    // la charge a pu changer pendant le geste
            app.circuit = avantDeplacement;
            dipoleDeplace = deplacer(app.circuit, dipoleAvant, maintenant.x - accroche.x, maintenant.y - accroche.y);
            app.selection = dipoleDeplace;
            // Les positions traversées ne comptent pas : on n'annonce rien (lampe
            // grillée, court-circuit…) avant que l'élève ait lâché.
            app.diag = resoudre(app.circuit);
            aAnnoncer = true;
        }
        dernier = maintenant;
        // Appui long sans bouger : le menu du clic droit, pour les tablettes.
        if (!deplacementCommence && io.MouseDownDuration[ImGuiMouseButton_Left] > 0.6f) {
            ouvrirMenu = true;
            dipoleDeplace = -1;
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (aAnnoncer) for (const std::string& m : app.diag.messages) app.note(m);
        aAnnoncer = false;
        // Un simple appui sur un appareil de mesure ouvre son multimètre. Le
        // second d'un double-clic vient de la refermer : on la rouvre.
        const int vise = ImGui::IsMouseReleased(ImGuiMouseButton_Left) && libre
                             ? (dipoleDeplace >= 0 && !deplacementCommence ? dipoleDeplace
                                : io.MouseClickedLastCount[0] == 2         ? survoleDipole : -1)
                             : -1;
        if (vise >= 0 && vise == app.selection && vise < (int)app.circuit.elems.size() &&
            estAppareil(app.circuit.elems[vise].kind) && !ImGui::IsPopupOpen("valeur"))
            ouvrirValeur = true;
        dipoleDeplace = -1;
        deplacementCommence = false;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle)) deplaceVue = false;
    }

    if (app.trace) {
        // Le fil s'aimante à la borne la plus proche : inutile de viser juste.
        Pt borne;
        app.traceFin = extremiteSousLaSouris(app, souris, borne) ? borne : versGrille(app, souris);
        if (survole && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            if (app.traceFin != app.traceDepart) {
                app.memoriser();
                poserFil(app, app.traceDepart, app.traceFin);
                app.selection = -1;
                app.lacher();
                app.recalculer();
            } else if (!app.bobine) {
                app.bobine = true;       // simple clic : le fil se déroule
            } else {
                app.lacher();            // recliqué au départ : abandon
            }
        }
    }

    // ── Fenêtre de réglage d'une valeur ──────────────────────────────────
    if (app.demanderValeur) { ouvrirValeur = true; app.demanderValeur = false; }
    static ImVec2 placeValeur(0, 0);
    static ImVec2 pivotValeur(0, 0);
    if (ouvrirValeur) {
        ImGui::OpenPopup("valeur");
        ouvrirValeur = false;
        // Du côté qui cache le moins de récepteurs : on veut voir la lampe
        // réagir au curseur. À égalité, à l'opposé du composant réglé.
        const float largeur = ImGui::GetFontSize() * 25.0f + 8.0f;
        int cachesGauche = 0, cachesDroite = 0;
        bool aDroite = true;
        for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
            const Elem& e = app.circuit.elems[k];
            const float x = (versEcran(app, e.a).x + versEcran(app, e.b).x) * 0.5f - origine.x;
            if (k == app.selection) aDroite = x < taille.x * 0.5f;
            if (e.kind != Kind::Lampe && e.kind != Kind::Moteur && e.kind != Kind::Del) continue;
            const float marge = kGrille * app.zoom;      // l'ampoule et son halo
            if (x < largeur + marge) ++cachesGauche;
            if (x > taille.x - largeur - marge) ++cachesDroite;
        }
        if (cachesGauche != cachesDroite) aDroite = cachesDroite < cachesGauche;
        pivotValeur = ImVec2(aDroite ? 1.0f : 0.0f, 0.0f);
        placeValeur = ImVec2(aDroite ? origine.x + taille.x - 8 : origine.x + 8, origine.y + 8);
        // Tablette tenue debout : en bas, par-dessus les panneaux. Tout le
        // montage reste visible.
        const ImGuiViewport* vue = ImGui::GetMainViewport();
        if (vue->Size.x < vue->Size.y) {
            pivotValeur = ImVec2(0.5f, 1.0f);
            placeValeur = ImVec2(vue->Pos.x + vue->Size.x * 0.5f, vue->Pos.y + vue->Size.y - 8);
        }
    }
    ImGui::SetNextWindowPos(placeValeur, ImGuiCond_Appearing, pivotValeur);
    {
        const float l = std::min(ImGui::GetFontSize() * 25.0f, ImGui::GetMainViewport()->WorkSize.x - 20.0f);
        ImGui::SetNextWindowSizeConstraints(ImVec2(l, 0), ImVec2(l, 10000.0f));
        if (ImGui::BeginPopup("valeur")) {
            ImGui::PushItemWidth(-ImGui::GetFontSize() * 12.5f);   // place pour les libellés
            contenuProprietes(app);
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (ImGui::Button("OK", ImVec2(80, 0)) || app.selection < 0) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    // ── Menu contextuel : pannes, polarité, suppression ──────────────────
    static int dipoleMenu = -1;
    if (survole && ImGui::IsMouseClicked(ImGuiMouseButton_Right) &&
        (app.enMain != Kind::COUNT || app.trace || app.outil == Outil::Gomme)) {
        app.lacher();                    // clic droit : on repose ce qu'on tenait
        app.outil = Outil::Selection;
    } else if (survole && (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ouvrirMenu) && survoleDipole >= 0) {
        dipoleMenu = survoleDipole;
        app.selection = survoleDipole;
        ImGui::OpenPopup("menuDipole");
    }
    ouvrirMenu = false;
    if (ImGui::BeginPopup("menuDipole")) {
        if (dipoleMenu >= 0 && dipoleMenu < (int)app.circuit.elems.size()) {
            Elem& e = app.circuit.elems[dipoleMenu];
            ImGui::TextDisabled("%s — %s", e.nom.c_str(), nomComposant(e.kind, variante(e)));
            ImGui::Separator();

            if (e.kind == Kind::Lampe || e.kind == Kind::Del) {
                if (!e.grillee && ImGui::MenuItem("Faire griller (panne)")) {
                    app.memoriser();
                    e.grillee = true;
                    app.note(e.nom + " est grillée : observe ce que deviennent les autres dipôles.");
                    app.recalculer();
                }
                if (e.grillee && ImGui::MenuItem("Remplacer")) {
                    app.memoriser();
                    e.grillee = false;
                    app.recalculer();
                }
            }
            if ((e.kind == Kind::Fusible || e.kind == Kind::Amperemetre) && e.grillee && ImGui::MenuItem("Remplacer le fusible")) {
                app.memoriser();
                e.grillee = false;
                app.recalculer();
            }
            if (e.kind == Kind::Prise && e.grillee && ImGui::MenuItem("Réarmer le disjoncteur")) {
                app.memoriser();
                e.grillee = false;
                app.recalculer();
            }
            if (e.kind == Kind::Multimetre && e.grillee && ImGui::MenuItem("Remplacer le fusible")) {
                app.memoriser();
                e.grillee = false;
                app.recalculer();
            }
            if (e.kind == Kind::Interrupteur && !estPoussoir(e) && ImGui::MenuItem(e.ferme ? "Ouvrir" : "Fermer")) {
                app.memoriser();
                e.ferme = !e.ferme;
                app.recalculer();
            }
            if (e.kind == Kind::Condensateur && ImGui::MenuItem("Décharger")) { e.uC = 0; app.recalculer(); }
            if (e.kind == Kind::Pile && ImGui::MenuItem("Inverser les bornes + et −")) {
                app.memoriser();
                std::swap(e.a, e.b);
                app.recalculer();
            }
            if (ImGui::MenuItem("Tourner d'un quart de tour", "R")) app.tournerSelection();
            if (nbBornes(e.kind) == 3 && ImGui::MenuItem("Passer la troisième borne de l'autre côté")) {
                app.memoriser();
                e.borne = e.borne == BorneMultimetre::VOhm ? BorneMultimetre::DixAmperes : BorneMultimetre::VOhm;
                app.recalculer();
            }
            if (e.kind == Kind::Transistor && e.grillee && ImGui::MenuItem("Remplacer")) {
                app.memoriser();
                e.grillee = false;
                app.recalculer();
            }
            if (nbBornes(e.kind) == 3 && ImGui::MenuItem("Échanger les deux autres bornes")) {
                app.memoriser();
                std::swap(e.a, e.b);             // la troisième ne bouge pas
                e.borne = e.borne == BorneMultimetre::VOhm ? BorneMultimetre::DixAmperes : BorneMultimetre::VOhm;
                app.recalculer();
            }
            if (nbBornes(e.kind) == 2 && ImGui::MenuItem("Retourner le dipôle")) {
                app.memoriser();
                std::swap(e.a, e.b);
                app.recalculer();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Supprimer")) {
                app.memoriser();
                app.circuit.supprimer(dipoleMenu);
                app.selection = -1;
                dipoleMenu = -1;
                app.recalculer();
            }
        }
        ImGui::EndPopup();
    }

    // ── Quadrillage ──────────────────────────────────────────────────────
    if (app.reglages.afficherGrille) {
        const float pas = kGrille * app.zoom;
        const float x0 = std::fmod(app.pan.x - origine.x, pas);
        const float y0 = std::fmod(app.pan.y - origine.y, pas);
        const int   i0 = (int)std::floor((origine.x + x0 - app.pan.x) / pas);
        const int   j0 = (int)std::floor((origine.y + y0 - app.pan.y) / pas);
        int i = i0;
        for (float x = origine.x + x0; x < origine.x + taille.x; x += pas, ++i)
            dl->AddLine(ImVec2(x, origine.y), ImVec2(x, origine.y + taille.y),
                        (i % 5 == 0) ? kColGrille5 : kColGrille);
        int j = j0;
        for (float y = origine.y + y0; y < origine.y + taille.y; y += pas, ++j)
            dl->AddLine(ImVec2(origine.x, y), ImVec2(origine.x + taille.x, y),
                        (j % 5 == 0) ? kColGrille5 : kColGrille);
    }

    // ── Dipôles ──────────────────────────────────────────────────────────
    Toile toile(dl);
    toile.bornesSignees = app.reglages.lycee;
    const std::vector<char> secteur = surSecteur(app.circuit);
    bool aPrise = false;
    for (const Elem& e : app.circuit.elems) aPrise = aPrise || e.kind == Kind::Prise;

    for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
        const Elem& e = app.circuit.elems[k];
        const ImVec2 A = versEcran(app, e.a);
        const ImVec2 B = versEcran(app, e.b);

        ImU32 couleur = kColEncre;
        if (e.grillee) couleur = kColGrillee;

        if (k == app.selection) {
            const ImVec2 n = perpendiculaire(normalise(B - A)) * (14.0f * app.zoom);
            if (nbBornes(e.kind) == 3) {
                const ImVec2 C = versEcran(app, troisiemeBorne(e)), m(8.0f * app.zoom, 8.0f * app.zoom);
                dl->AddRectFilled(ImMin(ImMin(A, B), C) - m, ImMax(ImMax(A, B), C) + m, IM_COL32(20, 110, 200, 28));
            } else
            dl->AddQuadFilled(A + n, B + n, B - n, A - n, IM_COL32(20, 110, 200, 28));
        }
        if (k == survoleDipole && k != app.selection && libre)
            dl->AddCircle(e.kind == Kind::Aop || e.kind == Kind::Porte ? boite(e, A, B).o : (A + B) * 0.5f, 16.0f * app.zoom, kColAide, 20, 1.5f);

        dessineSymbole(&toile, e, A, B, app.zoom, k == app.selection ? kColSelection : couleur);
        dessineCourant(dl, app, e, A, B, secteur[k]);
        if (e.kind == Kind::Moteur) dessineSensRotation(&toile, app, e, vitesseMoteur(e, secteur[k]));
        if (e.kind == Kind::Interrupteur || e.kind == Kind::Inverseur) dessineBouton(dl, app, e);
    }
    // Les étiquettes par-dessus tout le reste, pour rester lisibles.
    for (int k = 0; k < (int)app.circuit.elems.size(); ++k)
        dessineEtiquette(&toile, etiquette(app, app.circuit.elems[k]), app.zoom, k == survoleValeur && libre && !app.trace);

    // ── Nœuds ────────────────────────────────────────────────────────────
    if (app.reglages.afficherNoeuds) {
        const float r = electronique(app.circuit) ? 3.5f : 5.0f;
        for (Pt p : pointsDeJonction(app.circuit)) dl->AddCircleFilled(versEcran(app, p), r * app.zoom, kColNoeud, 14);
    }

    // Bornes qui ne touchent rien : c'est presque toujours là qu'est l'erreur.
    if (app.reglages.conseils)
        for (Pt p : extremitesLibres(app.circuit)) {
            const float r = std::max(4.5f, 5.0f * app.zoom);
            dl->AddCircleFilled(versEcran(app, p), r, kColFond, 16);
            dl->AddCircle(versEcran(app, p), r, IM_COL32(215, 45, 35, 255), 16, 2.0f);
        }

    // Fil en cours, et sa bobine au bout du pointeur.
    if (app.trace) {
        const ImVec2 A = versEcran(app, app.traceDepart);
        const ImVec2 B = versEcran(app, app.traceFin);
        const ImVec2 C = versEcran(app, coudeDuFil(app.traceDepart, app.traceFin));
        dl->AddLine(A, C, kColEncre, 2.0f);
        dl->AddLine(C, B, kColEncre, 2.0f);
        dl->AddCircleFilled(A, 4.0f, kColEncre, 12);
        dl->AddCircleFilled(B, 4.0f, kColEncre, 12);
        Pt borne;
        if (extremiteSousLaSouris(app, souris, borne) && borne != app.traceDepart)
            dl->AddCircle(B, 10.0f, IM_COL32(20, 170, 60, 255), 20, 3.0f);   // accroché
        const ImVec2 p = souris + ImVec2(14, 14);
        dl->AddRectFilled(p - ImVec2(6, 5), p + ImVec2(6, 5), kColCorps);
        for (float x : {-4.0f, 0.0f, 4.0f}) dl->AddLine(p + ImVec2(x, -5), p + ImVec2(x, 5), kColEncre);
        dl->AddRectFilled(p - ImVec2(9, 8), p - ImVec2(6, -8), kColEncre);
        dl->AddRectFilled(p + ImVec2(6, -8), p + ImVec2(9, 8), kColEncre);
    }

    // Composant en main.
    if (app.enMain != Kind::COUNT && survole) {
        const Elem e = composantEnMain(app, souris);
        dessineSymbole(&toile, e, versEcran(app, e.a), versEcran(app, e.b), app.zoom, kColSelection);
    }

    // Extrémité d'où l'on peut tirer un fil : on la montre au survol.
    if (surExtremite && !app.trace)
        dl->AddCircleFilled(versEcran(app, extremite), 5.0f * std::max(1.0f, app.zoom), kColEncre, 12);

    // Bulle verte : ce qui se passe à l'endroit pointé.
    if (app.reglages.bulles && survole && libre && !app.trace && survoleDipole >= 0 && survoleValeur < 0 &&
        survoleBouton < 0 && dipoleDeplace < 0) {
        const Elem& e = app.circuit.elems[survoleDipole];
        std::string texte = fmtIntensite(std::fabs(e.i));
        if (e.kind != Kind::Fil) texte = fmtTension(std::fabs(e.u)) + ", " + texte;
        if (electronique(app.circuit) && e.kind != Kind::Masse) {
            // Là où l'on raisonne en potentiels : celui de l'endroit pointé.
            auto pot = [&](int nd) { return fmtTension(nd >= 0 && nd < (int)app.circuit.net.potentiel.size() ? app.circuit.net.potentiel[nd] : 0.0); };
            if (e.kind == Kind::Fil || nbBornes(e.kind) == 1)        texte = "potentiel : " + pot(e.na);
            else if (e.kind == Kind::Aop || e.kind == Kind::Porte)   texte = "entrées : " + pot(e.na) + " et " + pot(e.nb) + ", sortie : " + pot(e.nc);
            else if (e.kind == Kind::Non)                            texte = "entrée : " + pot(e.na) + ", sortie : " + pot(e.nb);
            else if (e.kind == Kind::Transistor)
                texte = "IB = " + fmtIntensite(e.ic) + ", IC = " + fmtIntensite(e.i) + ", UCE = " + fmtTension(e.u) +
                        (e.etat == 0 ? " (bloqué)" : e.etat == 1 ? " (amplificateur)" : " (saturé)");
            else if (e.kind == Kind::Potentiometre)                  texte = "curseur : " + pot(e.nc);
        }
        if (e.kind == Kind::Condensateur) texte += ", q = " + fmtCharge(std::fabs(e.valeur * e.uC));
        const ImVec2 t = ImGui::CalcTextSize(texte.c_str());
        ImVec2 p = souris + ImVec2(16, 18);
        p.x = std::min(p.x, origine.x + taille.x - t.x - 12);
        p.y = std::min(p.y, origine.y + taille.y - t.y - 8);
        dl->AddRectFilled(p, p + t + ImVec2(10, 6), IM_COL32(150, 245, 160, 255));
        dl->AddRect(p, p + t + ImVec2(10, 6), kColEncre);
        dl->AddText(p + ImVec2(5, 3), kColEncre, texte.c_str());
    }

    // Le crocodile suit le pointeur ; rouge et gueule ouverte sur une proie.
    if (survole && app.outil == Outil::Gomme) {
        if (survoleDipole >= 0) {
            const Elem& e = app.circuit.elems[survoleDipole];
            dl->AddLine(versEcran(app, e.a), versEcran(app, e.b), IM_COL32(225, 45, 35, 90), 10.0f * app.zoom);
        }
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);
        // Le bout de la gueule est sur le pointeur.
        dessineCrocodile(dl, souris - ImVec2(18, 0), 20.0f, survoleDipole >= 0);
    }

    // ── Bandeau de danger ────────────────────────────────────────────────
    // § 6.7 : un montage sur le secteur n'apparaît jamais sans cet avertissement.
    if (aPrise) {
        const float h = ImGui::GetFontSize() + 12.0f;
        dl->AddRectFilled(origine, ImVec2(origine.x + taille.x, origine.y + h), IM_COL32(170, 30, 25, 235));
        dl->AddText(ImVec2(origine.x + 10.0f, origine.y + 6.0f), IM_COL32(255, 255, 255, 255), kDangerSecteur);
    }

    dl->PopClipRect();

    // ── Clavier ──────────────────────────────────────────────────────────
    // Actif partout, sauf pendant une saisie : après un clic dans la barre
    // d'icônes, Échap et Suppr doivent encore répondre.
    if (!io.WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) app.supprimerSelection();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            app.lacher();
            app.outil = Outil::Selection;
        }
        if (io.KeyCtrl) {
            if (ImGui::IsKeyPressed(ImGuiKey_Z)) { if (io.KeyShift) app.refaire(); else app.annuler(); }
            if (ImGui::IsKeyPressed(ImGuiKey_Y)) app.refaire();
            if (ImGui::IsKeyPressed(ImGuiKey_C)) app.copier();
            if (ImGui::IsKeyPressed(ImGuiKey_X)) { app.copier(); app.supprimerSelection(); }
            if (ImGui::IsKeyPressed(ImGuiKey_V)) app.coller();
        } else if (ImGui::IsKeyPressed(ImGuiKey_R)) {
            if (app.enMain != Kind::COUNT) app.enMainVertical = !app.enMainVertical;
            else app.tournerSelection();
        }
    }

    ImGui::End();
}

} // namespace croc
