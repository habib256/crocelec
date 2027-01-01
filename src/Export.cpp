// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Export.cpp — le schéma en image, pour les cours et les évaluations.
//
// SVG : chaque trait est réécrit dans le fichier (voir Toile.h). PNG : les
// triangles d'ImGui sont remplis ici même, sans la carte graphique, ce qui donne
// la même image nette sur le bureau et dans un navigateur.
#include "App.h"
#include "Png.h"
#include "Toile.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace croc {

// ── Toile ────────────────────────────────────────────────────────────────

namespace {

std::string couleurSvg(const char* attribut, ImU32 col)
{
    char b[96];
    const unsigned r = col >> IM_COL32_R_SHIFT & 255, v = col >> IM_COL32_G_SHIFT & 255,
                   bl = col >> IM_COL32_B_SHIFT & 255, a = col >> IM_COL32_A_SHIFT & 255;
    if (a == 0) std::snprintf(b, sizeof b, " %s=\"none\"", attribut);
    else if (a == 255) std::snprintf(b, sizeof b, " %s=\"#%02x%02x%02x\"", attribut, r, v, bl);
    else std::snprintf(b, sizeof b, " %s=\"#%02x%02x%02x\" %s-opacity=\"%.2f\"", attribut, r, v, bl, attribut, a / 255.0);
    return b;
}

std::string nombre(const char* format, double x, double y = 0, double z = 0)
{
    char b[120];
    std::snprintf(b, sizeof b, format, x, y, z);
    return b;
}

} // namespace

ImU32 Toile::fond(ImU32 col) const { return corpsBlancs && col == kColCorps ? IM_COL32_WHITE : col; }

void Toile::polygone(const ImVec2* p, int n, bool ferme, ImU32 remplissage, ImU32 trait, float ep)
{
    *svg += ferme ? "<polygon points=\"" : "<polyline points=\"";
    for (int k = 0; k < n; ++k) *svg += nombre(k ? " %.2f,%.2f" : "%.2f,%.2f", p[k].x, p[k].y);
    *svg += "\"" + couleurSvg("fill", remplissage);
    if (trait) *svg += couleurSvg("stroke", trait) + nombre(" stroke-width=\"%.2f\"", ep);
    *svg += "/>\n";
}

void Toile::AddLine(ImVec2 a, ImVec2 b, ImU32 col, float ep)
{
    if (dl) { dl->AddLine(a, b, col, ep); return; }
    const ImVec2 p[] = {a, b};
    polygone(p, 2, false, 0, col, ep);
}

void Toile::AddPolyline(const ImVec2* p, int n, ImU32 col, ImDrawFlags drapeaux, float ep)
{
    if (dl) dl->AddPolyline(p, n, col, drapeaux, ep);
    else    polygone(p, n, false, 0, col, ep);
}

void Toile::AddCircle(ImVec2 c, float r, ImU32 col, int segments, float ep)
{
    if (dl) dl->AddCircle(c, r, col, segments, ep);
    else *svg += nombre("<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\" fill=\"none\"", c.x, c.y, r) + couleurSvg("stroke", col) +
                 nombre(" stroke-width=\"%.2f\"/>\n", ep);
}

void Toile::AddCircleFilled(ImVec2 c, float r, ImU32 col, int segments)
{
    if (dl) dl->AddCircleFilled(c, r, fond(col), segments);
    else *svg += nombre("<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\"", c.x, c.y, r) + couleurSvg("fill", fond(col)) + "/>\n";
}

void Toile::AddQuad(ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col, float ep)
{
    if (dl) { dl->AddQuad(a, b, c, d, col, ep); return; }
    const ImVec2 p[] = {a, b, c, d};
    polygone(p, 4, true, 0, col, ep);
}

void Toile::AddQuadFilled(ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col)
{
    if (dl) { dl->AddQuadFilled(a, b, c, d, fond(col)); return; }
    const ImVec2 p[] = {a, b, c, d};
    polygone(p, 4, true, fond(col), 0, 0);
}

void Toile::AddTriangle(ImVec2 a, ImVec2 b, ImVec2 c, ImU32 col, float ep)
{
    if (dl) { dl->AddTriangle(a, b, c, col, ep); return; }
    const ImVec2 p[] = {a, b, c};
    polygone(p, 3, true, 0, col, ep);
}

void Toile::AddTriangleFilled(ImVec2 a, ImVec2 b, ImVec2 c, ImU32 col)
{
    if (dl) { dl->AddTriangleFilled(a, b, c, fond(col)); return; }
    const ImVec2 p[] = {a, b, c};
    polygone(p, 3, true, fond(col), 0, 0);
}

void Toile::AddRectFilled(ImVec2 a, ImVec2 b, ImU32 col)
{
    AddQuadFilled(a, ImVec2(b.x, a.y), b, ImVec2(a.x, b.y), col);
}

void Toile::AddText(ImVec2 pos, ImU32 col, const char* texte)
{
    if (dl) { dl->AddText(pos, col, texte); return; }
    const float taille = ImGui::GetFontSize();
    // textLength : la même largeur qu'à l'écran, quelle que soit la police du poste.
    *svg += nombre("<text x=\"%.2f\" y=\"%.2f\" font-size=\"%.2f\"", pos.x, pos.y + ImGui::GetFontBaked()->Ascent, taille) +
            nombre(" textLength=\"%.2f\" lengthAdjust=\"spacingAndGlyphs\"", ImGui::CalcTextSize(texte).x) + couleurSvg("fill", col) + ">";
    for (const char* c = texte; *c; ++c)
        *svg += *c == '&' ? "&amp;" : *c == '<' ? "&lt;" : *c == '>' ? "&gt;" : std::string(1, *c);
    *svg += "</text>\n";
}

// ── Mise en page ─────────────────────────────────────────────────────────

namespace {

// Cadre la vue sur le montage à l'échelle demandée, le temps d'un dessin.
struct VueExport {
    App& app;
    const ImVec2 pan;
    const float  zoom;
    ImVec2 taille;
    float  bandeau = 0;

    VueExport(App& a, float echelle) : app(a), pan(a.pan), zoom(a.zoom)
    {
        const ImGuiStyle& s = ImGui::GetStyle();
        ImGui::PushFont(nullptr, 15.0f * echelle / (s.FontScaleMain * s.FontScaleDpi));
        app.zoom = echelle;
        app.pan = ImVec2(0, 0);
        const ImRect r = etendueMontage(app);
        const float marge = 12.0f * echelle;
        taille = ImVec2(r.GetWidth() + 2 * marge, r.GetHeight() + 2 * marge);
        for (const Elem& e : app.circuit.elems)
            if (e.kind == Kind::Prise) bandeau = ImGui::GetFontSize() * 1.8f;
        if (bandeau > 0) taille.x = std::max(taille.x, ImGui::CalcTextSize(kDangerSecteur).x + 2 * marge);
        taille = ImVec2(std::ceil(taille.x), std::ceil(taille.y + bandeau));
        app.pan = ImVec2(std::floor((taille.x - r.GetWidth()) * 0.5f - r.Min.x), std::floor(bandeau + marge - r.Min.y));
    }
    ~VueExport()
    {
        app.pan = pan;
        app.zoom = zoom;
        ImGui::PopFont();
    }

    void dessiner(Toile& t)
    {
        t.corpsBlancs = app.exportSansCouleur;
        t.AddRectFilled(ImVec2(0, 0), taille, IM_COL32_WHITE);
        dessineMontage(t, app);
        if (bandeau > 0) {          // § 6.7 : jamais de montage sur le secteur sans cet avertissement
            t.AddRectFilled(ImVec2(0, 0), ImVec2(taille.x, bandeau), IM_COL32(170, 30, 25, 255));
            t.AddText(ImVec2(ImGui::GetFontSize() * 0.6f, ImGui::GetFontSize() * 0.35f), IM_COL32_WHITE, kDangerSecteur);
        }
    }
};

// Remplit un triangle d'ImGui : couleur des sommets × texture (les lettres).
void remplir(std::vector<std::uint8_t>& image, int l, int h, const ImDrawVert& a, const ImDrawVert& b0, const ImDrawVert& c0,
             const ImTextureData& tex)
{
    const ImDrawVert *b = &b0, *c = &c0;
    auto aire = [](ImVec2 p, ImVec2 q, double x, double y) { return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x); };
    double total = aire(a.pos, b->pos, c->pos.x, c->pos.y);
    if (total == 0) return;
    if (total < 0) { std::swap(b, c); total = -total; }
    // Un pixel pile sur une arête commune n'appartient qu'à un des deux triangles.
    auto dedans = [](double w, ImVec2 p, ImVec2 q) { return w > 0 || (w == 0 && (q.y < p.y || (q.y == p.y && q.x > p.x))); };

    const int x0 = std::max(0, (int)std::floor(std::min({a.pos.x, b->pos.x, c->pos.x})));
    const int x1 = std::min(l - 1, (int)std::ceil(std::max({a.pos.x, b->pos.x, c->pos.x})));
    const int y0 = std::max(0, (int)std::floor(std::min({a.pos.y, b->pos.y, c->pos.y})));
    const int y1 = std::min(h - 1, (int)std::ceil(std::max({a.pos.y, b->pos.y, c->pos.y})));
    auto texel = [&](int x, int y, int canal) {
        x = std::clamp(x, 0, tex.Width - 1);
        y = std::clamp(y, 0, tex.Height - 1);
        const unsigned char* p = tex.Pixels + ((std::size_t)y * tex.Width + x) * tex.BytesPerPixel;
        return tex.BytesPerPixel == 4 ? p[canal] / 255.0 : canal == 3 ? p[0] / 255.0 : 1.0;
    };
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const double px = x + 0.5, py = y + 0.5;
            const double wa = aire(b->pos, c->pos, px, py), wb = aire(c->pos, a.pos, px, py), wc = aire(a.pos, b->pos, px, py);
            if (!dedans(wa, b->pos, c->pos) || !dedans(wb, c->pos, a.pos) || !dedans(wc, a.pos, b->pos)) continue;
            const double ka = wa / total, kb = wb / total, kc = wc / total;
            const double u = (ka * a.uv.x + kb * b->uv.x + kc * c->uv.x) * tex.Width - 0.5;
            const double v = (ka * a.uv.y + kb * b->uv.y + kc * c->uv.y) * tex.Height - 0.5;
            const int iu = (int)std::floor(u), iv = (int)std::floor(v);
            const double fu = u - iu, fv = v - iv;
            double canal[4];
            for (int k = 0; k < 4; ++k) {
                const int d = k == 0 ? IM_COL32_R_SHIFT : k == 1 ? IM_COL32_G_SHIFT : k == 2 ? IM_COL32_B_SHIFT : IM_COL32_A_SHIFT;
                const double sommet = ka * (a.col >> d & 255) + kb * (b->col >> d & 255) + kc * (c->col >> d & 255);
                const double t = (texel(iu, iv, k) * (1 - fu) + texel(iu + 1, iv, k) * fu) * (1 - fv) +
                                 (texel(iu, iv + 1, k) * (1 - fu) + texel(iu + 1, iv + 1, k) * fu) * fv;
                canal[k] = sommet * t;
            }
            std::uint8_t* p = &image[((std::size_t)y * l + x) * 3];
            const double alpha = canal[3] / 255.0;
            for (int k = 0; k < 3; ++k) p[k] = (std::uint8_t)std::lround(p[k] * (1 - alpha) + canal[k] * alpha);
        }
}

} // namespace

std::string schemaSvg(App& app)
{
    VueExport vue(app, 1.0f);
    std::string dessin;
    Toile t(&dessin);
    vue.dessiner(t);
    const std::string l = nombre("%.0f", vue.taille.x), h = nombre("%.0f", vue.taille.y);
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + l + "\" height=\"" + h +
           "\" viewBox=\"0 0 " + l + " " + h + "\" font-family=\"Arial, 'DejaVu Sans', sans-serif\" stroke-linecap=\"square\">\n" +
           "<title>Schéma CrocElec</title>\n" + dessin + "</svg>\n";
}

std::string schemaPng(App& app)
{
    // Trois pixels par point : net à l'impression. Moins si le montage est immense.
    float echelle = 3.0f;
    {
        VueExport essai(app, 1.0f);
        echelle = std::min(echelle, std::sqrt(12e6f / std::max(1.0f, essai.taille.x * essai.taille.y)));
    }
    VueExport vue(app, echelle);
    const int l = (int)vue.taille.x, h = (int)vue.taille.y;
    std::vector<std::uint8_t> image((std::size_t)l * h * 3, 255);

    ImDrawList liste(ImGui::GetDrawListSharedData());
    // Deux fois : la première prépare les lettres à cette taille, ce qui peut
    // agrandir la texture et décaler celles déjà placées.
    for (int tour = 0; tour < 2; ++tour) {
        liste._ResetForNewFrame();
        liste.Flags = ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill | ImDrawListFlags_AllowVtxOffset;
        liste.PushTexture(ImGui::GetIO().Fonts->TexRef);
        liste.PushClipRect(ImVec2(0, 0), vue.taille);
        Toile t(&liste);
        vue.dessiner(t);
    }
    for (const ImDrawCmd& cmd : liste.CmdBuffer) {
        const ImTextureData* tex = cmd.TexRef._TexData;
        if (!tex || !tex->Pixels) continue;
        for (unsigned k = 0; k + 2 < cmd.ElemCount; k += 3) {
            const ImDrawIdx* i = &liste.IdxBuffer[(int)(cmd.IdxOffset + k)];
            const ImDrawVert* v = liste.VtxBuffer.Data + cmd.VtxOffset;
            remplir(image, l, h, v[i[0]], v[i[1]], v[i[2]], *tex);
        }
    }
    liste._ClearFreeMemory();
    return versPng(image, l, h, (int)std::lround(96.0f * echelle));
}

} // namespace croc
