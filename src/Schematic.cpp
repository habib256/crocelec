// Schematic.cpp — le canevas : quadrillage, symboles normalisés, animation du
// courant et édition du montage.
//
// Tout est dessiné à l'ImDrawList, sans texture : c'est ce qui permet de tenir
// la contrainte WebGL 1 de la Galaxy Tab 4 (§ 8.1). Les symboles suivent le
// tracé du cahier de l'élève — rectangle pour la résistance, cercle barré pour
// la lampe, trait long / trait court pour la pile.
#include "App.h"
#include "Format.h"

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
const ImU32 kColCorps     = IM_COL32(40, 230, 70, 255);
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

void traitEpais(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float ep)
{
    dl->AddLine(a, b, col, ep);
}

} // namespace

void dessineSymbole(ImDrawList* dl, const Elem& e, ImVec2 A, ImVec2 B, float zoom, ImU32 col)
{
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

    case Kind::Resistance: {
        amenees();
        const float h = 7.0f * zoom;
        ImVec2 p1 = c1 + n * h, p2 = c2 + n * h, p3 = c2 - n * h, p4 = c1 - n * h;
        dl->AddQuadFilled(p1, p2, p3, p4, kColCorps);
        dl->AddQuad(p1, p2, p3, p4, col, ep);
        break;
    }

    case Kind::Multimetre: {
        // Boîtier rectangulaire avec l'unité mesurée : on reconnaît l'appareil
        // du TP, pas un symbole normalisé de plus.
        amenees();
        const float demiL = corps * 0.62f, demiH = 11.0f * zoom;
        const ImVec2 p1 = centre + d * demiL + n * demiH;
        const ImVec2 p2 = centre + d * demiL - n * demiH;
        const ImVec2 p3 = centre - d * demiL - n * demiH;
        const ImVec2 p4 = centre - d * demiL + n * demiH;
        dl->AddQuadFilled(p1, p2, p3, p4, e.grillee ? IM_COL32(250, 235, 235, 255) : kColCorps);
        dl->AddQuad(p1, p2, p3, p4, e.grillee ? kColGrillee : col, ep);
        const char* lettre = (e.mode == ModeMultimetre::Tension)     ? "V"
                             : (e.mode == ModeMultimetre::Intensite) ? "A"
                                                                     : kOhm;
        const ImVec2 ts = ImGui::CalcTextSize(lettre);
        dl->AddText(ImVec2(centre.x - ts.x * 0.5f, centre.y - ts.y * 0.5f),
                    e.grillee ? kColGrillee : col, lettre);
        break;
    }

    case Kind::Moteur:
    case Kind::Voltmetre:
    case Kind::Amperemetre: {
        amenees();
        const float r = corps * 0.5f;
        dl->AddCircleFilled(centre, r, kColCorps, 24);
        dl->AddCircle(centre, r, col, 24, ep);
        const char* lettre = (e.kind == Kind::Moteur) ? "M" : (e.kind == Kind::Voltmetre ? "V" : "A");
        const ImVec2 ts = ImGui::CalcTextSize(lettre);
        dl->AddText(ImVec2(centre.x - ts.x * 0.5f, centre.y - ts.y * 0.5f), col, lettre);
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
        if (e.ferme) {
            traitEpais(dl, g, dr, col, ep);
        } else {
            const ImVec2 leve = g + d * (2.0f * ecart * 0.85f) - n * (11.0f * zoom);
            traitEpais(dl, g, leve, col, ep);
        }
        break;
    }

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
        for (int k = 0; k < 2; ++k) {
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
    if (!app.reglages.animerCourant) return;
    if (std::fabs(e.i) < 1e-5) return;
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
    case Kind::Resistance: return fmtResistance(e.valeur);
    case Kind::Fusible:    return fmtIntensite(e.valeur);
    case Kind::Materiau:   return nomMateriau((int)e.valeur);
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
    if (e.kind == Kind::Fil) return t;

    if (app.reglages.afficherNoms && !e.nom.empty()) t.lignes.push_back(e.nom);
    switch (e.kind) {
    // Un appareil de mesure affiche toujours ce qu'il lit.
    case Kind::Voltmetre:   t.lignes.push_back(fmtTension(std::fabs(e.u))); break;
    case Kind::Amperemetre: t.lignes.push_back(e.grillee ? "fusible fondu" : fmtIntensite(std::fabs(e.i))); break;
    case Kind::Multimetre:
        if (e.grillee)          t.lignes.push_back("fusible fondu");
        else if (e.depassement) t.lignes.push_back("1.  (dépassement)");
        else if (e.mode == ModeMultimetre::Tension)   t.lignes.push_back(fmtTension(e.lecture));
        else if (e.mode == ModeMultimetre::Intensite) t.lignes.push_back(fmtIntensite(e.lecture));
        else                                          t.lignes.push_back(fmtResistance(e.lecture));
        break;
    default: {
        const std::string v = valeurNominale(e);
        if (!v.empty()) t.lignes.push_back(v);
        if (e.grillee)
            t.lignes.push_back(e.kind == Kind::Prise ? "disjoncteur déclenché" : e.kind == Kind::Fusible ? "fondu" : "grillée");
        else if (app.reglages.afficherValeurs)
            t.lignes.push_back("U = " + fmtTension(std::fabs(e.u)) + "  I = " + fmtIntensite(std::fabs(e.i)));
        break;
    }
    }
    if (t.lignes.empty()) return t;

    for (const std::string& l : t.lignes) t.taille.x = std::max(t.taille.x, ImGui::CalcTextSize(l.c_str()).x);
    t.taille.y = ImGui::GetTextLineHeight() * (float)t.lignes.size();

    // Dipôle horizontal : étiquette posée au-dessus. Dipôle vertical : à
    // gauche. De l'autre côté si elle y cache moins de composants et de fils ;
    // jamais du côté du bouton d'un interrupteur.
    const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
    const ImVec2 centre = (A + B) * 0.5f;
    const float ecart = 22.0f * app.zoom + 4.0f;
    const bool vertical = std::fabs(B.y - A.y) > std::fabs(B.x - A.x);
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
    t.pos = place(false);
    if (e.kind != Kind::Interrupteur) {
        const int cout = caches(t.pos);
        if (cout > 0 && caches(place(true)) < cout) t.pos = place(true);
    }
    return t;
}

void dessineEtiquette(ImDrawList* dl, const Etiquette& t, bool survolee)
{
    if (t.lignes.empty()) return;
    dl->AddRectFilled(ImVec2(t.pos.x - 4, t.pos.y - 2), ImVec2(t.pos.x + t.taille.x + 4, t.pos.y + t.taille.y + 2),
                      survolee ? IM_COL32(215, 232, 252, 255) : IM_COL32(255, 255, 255, 215));
    float y = t.pos.y;
    for (const std::string& l : t.lignes) {
        dl->AddText(ImVec2(t.pos.x + (t.taille.x - ImGui::CalcTextSize(l.c_str()).x) * 0.5f, y), kColEncre, l.c_str());
        y += ImGui::GetTextLineHeight();
    }
}

// Le bouton à bascule sous l'interrupteur : c'est lui qu'on actionne.
ImVec2 centreBouton(const App& app, const Elem& e)
{
    const ImVec2 A = versEcran(app, e.a), B = versEcran(app, e.b);
    return (A + B) * 0.5f + coteBouton(A, B) * (26.0f * app.zoom);
}

void dessineBouton(ImDrawList* dl, const App& app, const Elem& e)
{
    const ImVec2 c = centreBouton(app, e);
    const float r = 13.0f * app.zoom, k = 7.0f * app.zoom;
    dl->AddRectFilled(c - ImVec2(r, r), c + ImVec2(r, r), IM_COL32(200, 200, 196, 255));
    dl->AddRect(c - ImVec2(r, r), c + ImVec2(r, r), IM_COL32(110, 110, 106, 255));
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
        if (e.kind != Kind::Interrupteur) continue;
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
        xmin = std::min({xmin, e.a.x, e.b.x});
        xmax = std::max({xmax, e.a.x, e.b.x});
        ymin = std::min({ymin, e.a.y, e.b.y});
        ymax = std::max({ymax, e.a.y, e.b.y});
    }
    // Place pour les étiquettes, un peu moins sur un écran peu haut.
    const float marge = 90.0f, margeY = std::clamp(taille.y * 0.18f, 65.0f, 110.0f);
    const float largeur = std::max(1.0f, (float)(xmax - xmin)) * kGrille;
    const float hauteur = std::max(1.0f, (float)(ymax - ymin)) * kGrille;
    const float zx = (taille.x - 2 * marge) / largeur;
    const float zy = (taille.y - 2 * margeY) / hauteur;
    app.zoom = std::clamp(std::min(zx, zy), 0.35f, 1.6f);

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
        const float d = distancePointSegment(souris, versEcran(app, e.a), versEcran(app, e.b));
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
        for (Pt p : {e.a, e.b}) {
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

Elem fabrique(Kind k, Pt a, Pt b)
{
    Elem e;
    e.kind = k;
    e.a = a;
    e.b = b;
    switch (k) {
    case Kind::Pile:        e.valeur = 4.5;  e.valeur2 = 0.0;  break; // pile plate de collège
    case Kind::Resistance:  e.valeur = 100.0;                  break;
    case Kind::Moteur:      e.valeur = 20.0;                   break;
    case Kind::Lampe:       e.valeur = 6.0;  e.valeur2 = 0.6;  break; // 6 V / 0,6 W → 60 Ω, 100 mA
    case Kind::Del:         e.valeur = 2.0;  e.valeur2 = 0.03; break; // seuil 2 V, 30 mA max
    case Kind::Prise:       e.valeur = 230.0; e.valeur2 = 16.0; break; // disjoncteur 16 A
    case Kind::Fusible:     e.valeur = 0.5;                    break;
    case Kind::Materiau:    e.valeur = 0;                      break; // cuivre
    case Kind::Interrupteur: e.ferme = false;                  break; // posé ouvert, comme sur la paillasse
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
        return fabrique(app.enMain, a, b);
    }
    Pt a = g, b = g;
    if (app.enMainVertical) { a.y -= 2; b.y += 2; }
    else                    { a.x -= 2; b.x += 2; }
    if (app.enMainVertical && app.enMain == Kind::Pile) std::swap(a, b);   // borne + en haut
    Pt decalage{0, 0};
    bool accroche = false;
    for (Pt l : extremitesLibres(app.circuit))
        for (Pt p : {a, b}) {
            const Pt d{l.x - p.x, l.y - p.y};
            if (std::abs(d.x) > 1 || std::abs(d.y) > 1) continue;
            if (!accroche || std::abs(d.x) + std::abs(d.y) < std::abs(decalage.x) + std::abs(decalage.y)) decalage = d;
            accroche = true;
        }
    a.x += decalage.x; a.y += decalage.y;
    b.x += decalage.x; b.y += decalage.y;
    return fabrique(app.enMain, a, b);
}

} // namespace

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
        app.zoom = std::clamp(app.zoom * (io.MouseWheel > 0 ? 1.12f : 1.0f / 1.12f), 0.35f, 3.5f);
        const ImVec2 apres = versEcran(app, sousSouris);
        app.pan = app.pan + (souris - apres);
    }

    if (app.pincement) {
        const float avant = app.zoom;
        app.zoom = std::clamp(app.zoom * app.pinceFacteur, 0.35f, 3.5f);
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
        app.zoom = std::clamp(app.zoom * app.facteurZoom, 0.35f, 3.5f);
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
    static bool ouvrirValeur = false, ouvrirDetruit = false;
    static int  dipoleDetruit = -1;
    const int survoleDipole = survole ? dipoleSousLaSouris(app, souris) : -1;

    if (survole && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) deplaceVue = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && deplaceVue && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        deplaceVue = false;
    if (deplaceVue && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
        app.pan = app.pan + io.MouseDelta;
    }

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
            app.memoriser();
            e.ferme = !e.ferme;
            app.note(e.nom + (e.ferme ? " fermé : le circuit est fermé." : " ouvert : le circuit est ouvert."));
            app.recalculer();
        } else if (surExtremite) {
            app.trace = true;
            app.bobine = false;
            app.traceDepart = extremite;
            app.traceFin = extremite;
            dipoleDeplace = -1;
        } else if (app.outil == Outil::Gomme) {
            // Composant détruit : on dit pourquoi, et on propose de le remplacer.
            if (survoleDipole >= 0 && app.circuit.elems[survoleDipole].grillee) {
                dipoleDetruit = survoleDipole;
                ouvrirDetruit = true;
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

    // ── Composant détruit, touché par le crocodile ───────────────────────
    if (ouvrirDetruit) { ImGui::OpenPopup("detruit"); ouvrirDetruit = false; }
    if (ImGui::BeginPopup("detruit")) {
        if (dipoleDetruit < 0 || dipoleDetruit >= (int)app.circuit.elems.size()) {
            ImGui::CloseCurrentPopup();
        } else {
            Elem& e = app.circuit.elems[dipoleDetruit];
            ImGui::Text("%s ne fonctionne plus : la tension ou l'intensité reçue était trop grande.", e.nom.c_str());
            if (ImGui::Button("Remplacer")) {
                app.memoriser();
                e.grillee = false;
                app.recalculer();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Supprimer")) {
                app.selection = dipoleDetruit;
                app.supprimerSelection();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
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
            ImGui::TextDisabled("%s — %s", e.nom.c_str(), nomKind(e.kind));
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
            if (e.kind == Kind::Interrupteur && ImGui::MenuItem(e.ferme ? "Ouvrir" : "Fermer")) {
                app.memoriser();
                e.ferme = !e.ferme;
                app.recalculer();
            }
            if (e.kind == Kind::Pile && ImGui::MenuItem("Inverser les bornes + et −")) {
                app.memoriser();
                std::swap(e.a, e.b);
                app.recalculer();
            }
            if (ImGui::MenuItem("Tourner d'un quart de tour", "R")) app.tournerSelection();
            if (ImGui::MenuItem("Retourner le dipôle")) {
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
    // Le courant est alternatif dans les îlots du montage alimentés par une
    // prise, continu ailleurs : le montage des applications mélange les deux.
    const int nbNoeuds = app.circuit.net.nbNoeuds;
    std::vector<int> ilot(nbNoeuds);
    for (int k = 0; k < nbNoeuds; ++k) ilot[k] = k;
    auto racine = [&](int x) {
        while (ilot[x] != x) x = ilot[x] = ilot[ilot[x]];
        return x;
    };
    for (const Elem& e : app.circuit.elems)
        if (e.na >= 0 && e.nb >= 0) ilot[racine(e.na)] = racine(e.nb);
    std::vector<char> surSecteur(nbNoeuds, 0), surPile(nbNoeuds, 0);
    bool aPrise = false;
    for (const Elem& e : app.circuit.elems) {
        if (e.na < 0) continue;
        if (e.kind == Kind::Prise) { surSecteur[racine(e.na)] = 1; aPrise = true; }
        if (e.kind == Kind::Pile)  surPile[racine(e.na)] = 1;
    }

    for (int k = 0; k < (int)app.circuit.elems.size(); ++k) {
        const Elem& e = app.circuit.elems[k];
        const ImVec2 A = versEcran(app, e.a);
        const ImVec2 B = versEcran(app, e.b);

        ImU32 couleur = kColEncre;
        if (e.grillee) couleur = kColGrillee;

        if (k == app.selection) {
            const ImVec2 n = perpendiculaire(normalise(B - A)) * (14.0f * app.zoom);
            dl->AddQuadFilled(A + n, B + n, B - n, A - n, IM_COL32(20, 110, 200, 28));
        }
        if (k == survoleDipole && k != app.selection && libre)
            dl->AddCircle(ImVec2((A.x + B.x) / 2, (A.y + B.y) / 2), 16.0f * app.zoom, kColAide, 20, 1.5f);

        dessineSymbole(dl, e, A, B, app.zoom, k == app.selection ? kColSelection : couleur);
        const bool alternatif = e.na >= 0 && surSecteur[racine(e.na)] && !surPile[racine(e.na)];
        dessineCourant(dl, app, e, A, B, alternatif);
        if (e.kind == Kind::Interrupteur) dessineBouton(dl, app, e);
    }
    // Les étiquettes par-dessus tout le reste, pour rester lisibles.
    for (int k = 0; k < (int)app.circuit.elems.size(); ++k)
        dessineEtiquette(dl, etiquette(app, app.circuit.elems[k]), k == survoleValeur && libre && !app.trace);

    // ── Nœuds ────────────────────────────────────────────────────────────
    if (app.reglages.afficherNoeuds) {
        for (int nd = 0; nd < app.circuit.net.nbNoeuds; ++nd) {
            if (!app.circuit.estJonction(nd)) continue;
            const ImVec2 p = versEcran(app, app.circuit.net.position[nd]);
            dl->AddCircleFilled(p, 5.0f * app.zoom, kColNoeud, 14);
        }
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
        dessineSymbole(dl, e, versEcran(app, e.a), versEcran(app, e.b), app.zoom, kColSelection);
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
        const char* texte = "230 V : DANGER DE MORT. Simulation seulement, ne jamais reproduire à la maison.";
        const float h = ImGui::GetFontSize() + 12.0f;
        dl->AddRectFilled(origine, ImVec2(origine.x + taille.x, origine.y + h), IM_COL32(170, 30, 25, 235));
        dl->AddText(ImVec2(origine.x + 10.0f, origine.y + 6.0f), IM_COL32(255, 255, 255, 255), texte);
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
