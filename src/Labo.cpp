// Labo.cpp — oscilloscope et tracé d'une grandeur en fonction d'une autre
// (mode Lycée).
#include "App.h"
#include "Format.h"
#include "Serialize.h"
#ifdef __EMSCRIPTEN__
#include "Web.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace croc {
namespace {

const ImU32 kEncre = IM_COL32(60, 70, 82, 255), kTrame = IM_COL32(120, 130, 145, 70);
const ImU32 kRouge = IM_COL32(198, 62, 35, 255), kBleu = IM_COL32(20, 110, 200, 255);

double potentielDe(const Circuit& c, int nd)
{
    return nd >= 0 && nd < (int)c.net.potentiel.size() ? c.net.potentiel[nd] : 0.0;
}

// ── Oscilloscope ─────────────────────────────────────────────────────────

bool mesurable(const Elem& e)
{
    return e.kind == Kind::Voltmetre || e.kind == Kind::Point || e.kind == Kind::SortieLogique || estGenerateur(e.kind) ||
           estRecepteur(e.kind) || e.kind == Kind::Condensateur || e.kind == Kind::Bobine;
}

double tensionVoie(const Circuit& c, const std::string& nom)
{
    for (const Elem& e : c.elems) {
        if (e.nom != nom || e.kind == Kind::Fil) continue;
        if (nbBornes(e.kind) == 1) return potentielDe(c, e.na);
        return estGenerateur(e.kind) ? -e.u : e.u;      // du − vers le + pour un générateur
    }
    return 0.0;
}

constexpr int kDivX = 10, kDivY = 8, kFinesse = 600;

// Une acquisition : le montage est recopié et avancé à part, sans toucher au temps
// de l'écran. Un signal de 2 500 Hz se voit donc aussi bien qu'un signal de 1 Hz.
struct Acquisition {
    std::string cle;                 // montage et réglages pour lesquels elle vaut
    std::vector<double> a, b;
};

void acquerir(Acquisition& q, const App& app)
{
    const double duree = kDivX * app.balayage;
    Circuit c = app.circuit;
    const Elem* gbf = nullptr;
    bool memoire = false;
    for (Elem& e : c.elems) {
        if (e.kind == Kind::Gbf) { e.phase = 0; if (!gbf) gbf = &e; }
        if (e.kind == Kind::Condensateur || e.kind == Kind::Bobine) memoire = true;
    }
    c.construireNetlist();
    resoudre(c);
    if (gbf && memoire) {            // laisser passer le régime transitoire, un nombre entier de périodes
        const double periode = 1.0 / std::max(gbf->valeur2, 1e-3);
        const int periodes = std::clamp((int)std::ceil(duree / periode), 5, 20);
        for (int k = 0; k < periodes * 40; ++k) avancer(c, periode / 40);
    }
    q.a.clear();
    q.b.clear();
    for (int k = 0; k <= kFinesse; ++k) {
        if (k && gbf) avancer(c, duree / kFinesse);
        q.a.push_back(tensionVoie(c, app.voieA));
        q.b.push_back(tensionVoie(c, app.voieB));
    }
}

bool choixVoie(const App& app, const char* id, std::string& voie, bool aucune)
{
    bool change = false;
    if (!ImGui::BeginCombo(id, voie.empty() ? "aucune" : voie.c_str())) return false;
    if (aucune && ImGui::Selectable("aucune", voie.empty())) { voie.clear(); change = true; }
    for (const Elem& e : app.circuit.elems)
        if (mesurable(e) && ImGui::Selectable(e.nom.c_str(), e.nom == voie)) { voie = e.nom; change = true; }
    ImGui::EndCombo();
    return change;
}

// Réglages en 1, 2, 5, comme sur le bouton de l'appareil.
void molette(const char* id, double& v, double mini, double maxi, std::string (*ecrire)(double))
{
    if (!ImGui::BeginCombo(id, (ecrire(v) + "/div").c_str())) return;
    for (double dix = mini; dix <= maxi * 1.001; dix *= 10)
        for (double k : {1.0, 2.0, 5.0}) {
            const double x = k * dix;
            if (x <= maxi * 1.001 && ImGui::Selectable((ecrire(x) + "/div").c_str(), std::fabs(x - v) < 1e-3 * x)) v = x;
        }
    ImGui::EndCombo();
}

std::string volts(double v) { return v < 0.999 ? fmtCourt(v * 1e3, 0) + " mV" : fmtCourt(v, 0) + " V"; }
std::string secondes(double t)
{
    return t < 0.999e-3 ? fmtCourt(t * 1e6, 0) + " µs" : t < 0.999 ? fmtCourt(t * 1e3, 0) + " ms" : fmtCourt(t, 0) + " s";
}

// ── Tracé ────────────────────────────────────────────────────────────────

struct Mesure { std::string nom; double v; const char* unite; };

std::vector<Mesure> mesures(const Circuit& c)
{
    std::vector<Mesure> m;
    for (const Elem& e : c.elems) {
        const std::string n = "(" + e.nom + ")";
        if (e.kind == Kind::Thermistance || (e.kind == Kind::Del || e.kind == Kind::Diode))
            m.push_back({"T" + n, e.kind == Kind::Thermistance ? e.valeur2 : e.calibre, "°C"});
        if (e.kind == Kind::Photoresistance) m.push_back({"E" + n, e.valeur2, "%"});
        if (e.kind == Kind::Thermistance || e.kind == Kind::Photoresistance) m.push_back({"R" + n, resistanceCapteur(e), "ohm"});
        if (e.kind == Kind::Transistor) {
            m.push_back({"IB" + n, e.ic, "A"});
            m.push_back({"IC" + n, e.i, "A"});
            m.push_back({"UCE" + n, e.u, "V"});
        }
        if (e.kind == Kind::Point || e.kind == Kind::SortieLogique) m.push_back({"V" + n, potentielDe(c, e.na), "V"});
        // Une résistance, une DEL : valeurs positives. Un appareil garde son signe.
        const double s = estAppareil(e.kind) ? 1.0 : e.u < 0 ? -1.0 : 1.0;
        if (estGenerateur(e.kind)) m.push_back({"U" + n, -e.u, "V"});
        else if (estRecepteur(e.kind) || e.kind == Kind::Voltmetre) m.push_back({"U" + n, s * e.u, "V"});
        if (estRecepteur(e.kind) || e.kind == Kind::Amperemetre) m.push_back({"I" + n, s * e.i, "A"});
    }
    return m;
}

std::string ecrire(double v, const std::string& unite)
{
    if (v == 0) return "0";
    if (unite == "V") return fmtTension(v);
    if (unite == "A") return fmtIntensite(v);
    if (unite == "ohm") return fmtResistance(v);
    return fmtCourt(v, 1) + " " + unite;
}

double pasRond(double etendue, int n)
{
    const double brut = etendue / n, dix = std::pow(10.0, std::floor(std::log10(brut)));
    for (double k : {1.0, 2.0, 5.0})
        if (k * dix >= brut * 0.999) return k * dix;
    return 10.0 * dix;
}

// Élément suivant sur la même ligne, ou à la ligne s'il ne tient pas.
void suite(float largeur)
{
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < largeur) ImGui::NewLine();
}

} // namespace

void App::reglerAxes(const std::string& axes)
{
    const std::size_t p = axes.find(';');
    const std::string un = axes.substr(0, p), deux = p == std::string::npos ? "" : axes.substr(p + 1);
    const bool grandeurs = axes.find('(') != std::string::npos;
    axeX = grandeurs ? un : "";
    axeY = grandeurs ? deux : "";
    voieA = grandeurs ? "" : un;
    voieB = grandeurs ? "" : deux;
    trace_xy.clear();
    numerique = false;
    nbPoints = 192;
    sensA = sensB = 2.0;
    balayage = 1e-3;
    if (!voieB.empty()) { sensA = 1.0; sensB = 5.0; }
}

void panneauOscilloscope(App& app)
{
    ImGui::Begin("Oscilloscope");
    auto existe = [&](const std::string& nom) {
        return std::any_of(app.circuit.elems.begin(), app.circuit.elems.end(), [&](const Elem& e) { return e.nom == nom && mesurable(e); });
    };
    if (!existe(app.voieB)) app.voieB.clear();
    if (!existe(app.voieA)) {
        app.voieA.clear();
        for (Kind k : {Kind::Voltmetre, Kind::Gbf, Kind::Pile})
            for (const Elem& e : app.circuit.elems) if (app.voieA.empty() && e.kind == k) app.voieA = e.nom;
    }
    if (app.voieA.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Branche un voltmètre là où tu veux observer la tension : il sert d'entrée à l'oscilloscope.");
        ImGui::PopTextWrapPos();
        ImGui::End();
        return;
    }

    const float em = ImGui::GetFontSize();
    // Réglages à gauche de l'écran si la place le permet, au-dessus sinon.
    const bool cote = ImGui::GetContentRegionAvail().x > em * 27.0f;
    if (cote) ImGui::BeginChild("reglages", ImVec2(em * 16.5f, 0));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(kRouge), "Voie 1");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em * 5.0f);
    choixVoie(app, "##a", app.voieA, false);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em * 6.5f);
    molette("##sa", app.sensA, 0.01, 50, volts);
    suite(em * 16.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(kBleu), "Voie 2");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em * 5.0f);
    choixVoie(app, "##b", app.voieB, true);
    if (!app.voieB.empty()) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(em * 6.5f);
        molette("##sb", app.sensB, 0.01, 50, volts);
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Balayage");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em * 6.5f);
    molette("##t", app.balayage, 1e-5, 1, secondes);
    suite(em * 7.0f);
    ImGui::Checkbox("numérique", &app.numerique);
    if (app.numerique) {
        suite(em * 12.0f);
        ImGui::SetNextItemWidth(em * 6.0f);
        ImGui::SliderInt("points", &app.nbPoints, 2, 400, "%d", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Nombre de mesures pendant la durée de l'écran (%s)", secondes(kDivX * app.balayage).c_str());
    }
    if (app.numerique) {
        const double te = kDivX * app.balayage / app.nbPoints;
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Un point toutes les %s : échantillonnage à %s", fmtDureeCourte(te).c_str(), fmtFrequence(1.0 / te).c_str());
        ImGui::PopTextWrapPos();
    }
    if (cote) { ImGui::EndChild(); ImGui::SameLine(); }

    // Recalculé seulement si le montage ou le balayage a changé. L'état des portes et
    // des composants grillés fait partie du montage écrit ; les charges n'y sont pas.
    static Acquisition acq;
    char reglages[40];
    std::snprintf(reglages, sizeof reglages, "%g;", app.balayage);
    const std::string cle = reglages + app.voieA + ";" + app.voieB + ";" + versTexte(app.circuit);
    if (cle != acq.cle) { acquerir(acq, app); acq.cle = cle; }

    // ── Écran : 10 divisions sur 8 ───────────────────────────────────────
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 t = ImGui::GetContentRegionAvail();
    t = ImVec2(std::max(t.x, 160.0f), std::max(t.y, 120.0f));
    ImGui::InvisibleButton("ecran", t);
    const bool survole = ImGui::IsItemHovered() || ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c1(o.x + 2, o.y + 2), c2(o.x + t.x - 2, o.y + t.y - 2);
    const float dx = (c2.x - c1.x) / kDivX, dy = (c2.y - c1.y) / kDivY, milieu = (c1.y + c2.y) * 0.5f;
    dl->AddRectFilled(c1, c2, IM_COL32(246, 252, 244, 255));
    for (int k = 0; k <= kDivX; ++k) dl->AddLine(ImVec2(c1.x + k * dx, c1.y), ImVec2(c1.x + k * dx, c2.y), k == kDivX / 2 ? kEncre : kTrame);
    for (int k = 0; k <= kDivY; ++k) dl->AddLine(ImVec2(c1.x, c1.y + k * dy), ImVec2(c2.x, c1.y + k * dy), k == kDivY / 2 ? kEncre : kTrame);
    // Petits traits de 0,2 division sur les axes.
    for (int k = 0; k < kDivX * 5; ++k) dl->AddLine(ImVec2(c1.x + k * dx / 5, milieu - 3), ImVec2(c1.x + k * dx / 5, milieu + 3), kEncre);
    const float mx = c1.x + dx * kDivX / 2;
    for (int k = 0; k < kDivY * 5; ++k) dl->AddLine(ImVec2(mx - 3, c1.y + k * dy / 5), ImVec2(mx + 3, c1.y + k * dy / 5), kEncre);

    dl->PushClipRect(c1, c2, true);
    auto tracer = [&](const std::vector<double>& v, double sens, ImU32 col) {
        auto Y = [&](double u) { return std::clamp(milieu - (float)(u / sens) * dy, c1.y - 20.0f, c2.y + 20.0f); };
        std::vector<ImVec2> p;
        const int n = app.numerique ? app.nbPoints : kFinesse + 1;
        for (int k = 0; k < n; ++k) {
            // Points régulièrement espacés : le premier à t = 0, un par période d'échantillonnage.
            const double x = app.numerique ? (double)k / n : (double)k / kFinesse;
            const double r = x * kFinesse;
            const int i = std::min((int)r, kFinesse - 1);
            p.push_back(ImVec2(c1.x + (float)x * (c2.x - c1.x), Y(v[i] + (v[i + 1] - v[i]) * (r - i))));
        }
        dl->AddPolyline(p.data(), (int)p.size(), col, ImDrawFlags_None, app.numerique ? 1.2f : 2.2f);
        if (app.numerique) for (const ImVec2& q : p) dl->AddCircleFilled(q, 2.8f, col, 8);
    };
    if (!app.voieB.empty()) tracer(acq.b, app.sensB, kBleu);
    tracer(acq.a, app.sensA, kRouge);
    dl->PopClipRect();
    dl->AddRect(c1, c2, kEncre);

    std::string lu;
    if (survole) {                                   // en divisions : à l'élève de convertir
        const ImVec2 s = ImGui::GetIO().MousePos;
        lu = "x = " + fmtCourt((s.x - c1.x) / dx, 1) + " div,  y = " + fmtCourt((milieu - s.y) / dy, 1) + " div";
        dl->AddLine(ImVec2(s.x, c1.y), ImVec2(s.x, c2.y), IM_COL32(24, 30, 38, 90));
        dl->AddLine(ImVec2(c1.x, s.y), ImVec2(c2.x, s.y), IM_COL32(24, 30, 38, 90));
    }
    if (!lu.empty()) {
        const ImVec2 d = ImGui::CalcTextSize(lu.c_str());
        dl->AddRectFilled(ImVec2(c1.x + 4, c1.y + 4), ImVec2(c1.x + d.x + 12, c1.y + d.y + 8), IM_COL32(150, 245, 160, 230));
        dl->AddText(ImVec2(c1.x + 8, c1.y + 6), kEncre, lu.c_str());
    }
    ImGui::End();
}

void panneauTrace(App& app)
{
    ImGui::Begin("Tracé");
    const std::vector<Mesure> m = mesures(app.circuit);
    auto cherche = [&](const std::string& nom) -> const Mesure* {
        for (const Mesure& x : m) if (x.nom == nom) return &x;
        return nullptr;
    };
    if (m.size() < 2) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Construis un montage, puis choisis ici deux grandeurs : tu relèveras leurs valeurs point par point.");
        ImGui::PopTextWrapPos();
        ImGui::End();
        return;
    }
    if (!cherche(app.axeX)) { app.axeX = m[0].nom; app.trace_xy.clear(); }
    if (!cherche(app.axeY)) { app.axeY = m[1].nom; app.trace_xy.clear(); }

    const float em = ImGui::GetFontSize();
    auto choix = [&](const char* id, const char* titre, std::string& axe) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(titre);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(em * 6.0f);
        if (!ImGui::BeginCombo(id, axe.c_str())) return;
        for (const Mesure& x : m)
            if (ImGui::Selectable(x.nom.c_str(), x.nom == axe) && x.nom != axe) { axe = x.nom; app.trace_xy.clear(); }
        ImGui::EndCombo();
    };
    choix("##y", "Tracer", app.axeY);
    ImGui::SameLine();
    choix("##x", "en fonction de", app.axeX);
    const Mesure x = *cherche(app.axeX), y = *cherche(app.axeY);
    if (ImGui::Button("Relever")) app.trace_xy.push_back({x.v, y.v});
    ImGui::SameLine();
    ImGui::BeginDisabled(app.trace_xy.empty());
    if (ImGui::Button("Enlever le dernier")) app.trace_xy.pop_back();
    ImGui::SameLine();
    if (ImGui::Button("Effacer")) app.trace_xy.clear();
    ImGui::SameLine();
    if (ImGui::Button("CSV")) {
        auto fr = [](double v) {
            char b[32];
            std::snprintf(b, sizeof b, "%.6g", v);
            std::string s = b;
            std::replace(s.begin(), s.end(), '.', ',');
            return s;
        };
        std::string csv = x.nom + " (" + x.unite + ");" + y.nom + " (" + y.unite + ")\n";
        for (const auto& p : app.trace_xy) csv += fr(p.first) + ";" + fr(p.second) + "\n";
#ifdef __EMSCRIPTEN__
        web::telecharger("trace.csv", csv, "text/csv");
        app.note("Tableau téléchargé : trace.csv");
#else
        std::ofstream f("trace.csv");
        f << csv;
        f.flush();
        app.note(f ? "Tableau écrit dans trace.csv" : "Impossible d'écrire trace.csv");
#endif
    }
    ImGui::EndDisabled();

    std::vector<std::pair<double, double>> pts = app.trace_xy;
    std::sort(pts.begin(), pts.end());
    // Droite des moindres carrés, annoncée seulement si les points y sont vraiment.
    double pente = 0, ordonnee = 0;
    bool droite = false;
    if (pts.size() >= 3) {
        double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
        for (const auto& p : pts) { sx += p.first; sy += p.second; }
        sx /= (double)pts.size();
        sy /= (double)pts.size();
        for (const auto& p : pts) {
            sxx += (p.first - sx) * (p.first - sx);
            sxy += (p.first - sx) * (p.second - sy);
            syy += (p.second - sy) * (p.second - sy);
        }
        if (sxx > 0 && syy > 0 && sxy * sxy > 0.999 * sxx * syy) {
            droite = true;
            pente = sxy / sxx;
            ordonnee = sy - pente * sx;
        }
        ImGui::PushTextWrapPos(0.0f);
        if (droite) ImGui::TextColored(ImVec4(0.09f, 0.45f, 0.32f, 1), "Points alignés. Coefficient directeur : %s %s/%s",
                                       fmtNombre(pente).c_str(), y.unite, x.unite);
        else        ImGui::TextDisabled("Les points ne sont pas tous alignés.");
        ImGui::PopTextWrapPos();
    }

    // ── Repère : zéro toujours visible, le point actuel en creux ─────────
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 t = ImGui::GetContentRegionAvail();
    t = ImVec2(std::max(t.x, 160.0f), std::max(t.y, 110.0f));
    ImGui::InvisibleButton("repere", t);
    const bool survole = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    double x0 = std::min(0.0, x.v), x1 = std::max(0.0, x.v), y0 = std::min(0.0, y.v), y1 = std::max(0.0, y.v);
    for (const auto& p : pts) {
        x0 = std::min(x0, p.first);  x1 = std::max(x1, p.first);
        y0 = std::min(y0, p.second); y1 = std::max(y1, p.second);
    }
    if (x1 - x0 < 1e-12) x1 = x0 + 1;
    if (y1 - y0 < 1e-12) y1 = y0 + 1;
    const float mg = em * 4.6f, mb = em * 1.5f, mh = em * 1.5f, md = em * 1.5f;
    const ImVec2 c1(o.x + mg, o.y + mh), c2(o.x + t.x - md, o.y + t.y - mb);
    const double px = pasRond(x1 - x0, std::clamp((int)((c2.x - c1.x) / (em * 5.0f)), 2, 10));
    const double py = pasRond(y1 - y0, std::clamp((int)((c2.y - c1.y) / (em * 1.5f)), 2, 8));
    x0 = std::floor(x0 / px + 1e-9) * px; x1 = std::ceil(x1 / px - 1e-9) * px;
    y0 = std::floor(y0 / py + 1e-9) * py; y1 = std::ceil(y1 / py - 1e-9) * py;
    auto P = [&](double a, double b) {
        return ImVec2(c1.x + (float)((a - x0) / (x1 - x0)) * (c2.x - c1.x), c2.y - (float)((b - y0) / (y1 - y0)) * (c2.y - c1.y));
    };
    dl->AddRectFilled(c1, c2, IM_COL32(255, 253, 225, 255));
    auto zero = [](double v, double pas) { return std::fabs(v) < pas * 1e-6 ? 0.0 : v; };
    for (double v = x0; v <= x1 + px * 0.01; v += px) {
        dl->AddLine(P(v, y0), P(v, y1), kTrame);
        const std::string s = ecrire(zero(v, px), x.unite);
        const float l = ImGui::CalcTextSize(s.c_str()).x;
        dl->AddText(ImVec2(std::min(P(v, y0).x - l * 0.5f, o.x + t.x - l), c2.y + 3), kEncre, s.c_str());
    }
    for (double v = y0; v <= y1 + py * 0.01; v += py) {
        dl->AddLine(P(x0, v), P(x1, v), kTrame);
        const std::string s = ecrire(zero(v, py), y.unite);
        const ImVec2 d = ImGui::CalcTextSize(s.c_str());
        dl->AddText(ImVec2(c1.x - d.x - 5, P(x0, v).y - d.y * 0.5f), kEncre, s.c_str());
    }
    dl->AddLine(P(x0, 0), P(x1, 0), kEncre, 1.6f);
    dl->AddLine(P(0, y0), P(0, y1), kEncre, 1.6f);
    const std::string titre = y.nom + " en fonction de " + x.nom;
    dl->AddText(ImVec2(c1.x, o.y), kRouge, titre.c_str());

    dl->PushClipRect(ImVec2(c1.x - 5, c1.y - 5), ImVec2(c2.x + 5, c2.y + 5), true);
    if (droite) dl->AddLine(P(x0, ordonnee + pente * x0), P(x1, ordonnee + pente * x1), kBleu, 1.6f);
    else for (std::size_t k = 1; k < pts.size(); ++k) dl->AddLine(P(pts[k - 1].first, pts[k - 1].second), P(pts[k].first, pts[k].second), IM_COL32(20, 110, 200, 130), 1.4f);
    for (const auto& p : pts) dl->AddCircleFilled(P(p.first, p.second), 4.0f, kRouge, 12);
    dl->AddCircle(P(x.v, y.v), 6.0f, kEncre, 16, 1.6f);
    dl->PopClipRect();

    std::string lu = x.nom + " = " + ecrire(x.v, x.unite) + "   " + y.nom + " = " + ecrire(y.v, y.unite);
    if (survole) {
        const ImVec2 s = ImGui::GetIO().MousePos;
        for (const auto& p : pts) {
            const ImVec2 q = P(p.first, p.second);
            if (std::fabs(q.x - s.x) < 9 && std::fabs(q.y - s.y) < 9) lu = x.nom + " = " + ecrire(p.first, x.unite) + "   " + y.nom + " = " + ecrire(p.second, y.unite);
        }
        ImGui::SetTooltip("%s", lu.c_str());
    }
    ImGui::End();
}

} // namespace croc
