// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Courbe.cpp — le temps qui passe : charge d'un condensateur, courant dans une
// bobine, signal d'un GBF, et leur courbe (mode Lycée).
#include "App.h"
#include "Format.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace croc {
namespace {

const Elem* premierGenerateur(const Circuit& c)
{
    for (const Elem& e : c.elems)
        if (estGenerateur(e.kind)) return &e;
    return nullptr;
}

const Elem* premierGbf(const Circuit& c)
{
    for (const Elem& e : c.elems)
        if (e.kind == Kind::Gbf) return &e;
    return nullptr;
}

bool etudiable(const Elem& e) { return e.kind == Kind::Condensateur || e.kind == Kind::Bobine || estRecepteur(e.kind) || glisse(e); }
std::string nomDe(const Elem& e) { return glisse(e) ? std::string(nomModele(e.modele)) + " " + e.nom : e.nom; }
const char* symbole(Grandeur g) { return g == Grandeur::Charge ? "q" : g == Grandeur::Tension ? "u" : g == Grandeur::Intensite ? "i" : g == Grandeur::Position ? "x" : "v"; }
const char* uniteSi(Grandeur g) { return g == Grandeur::Charge ? "C" : g == Grandeur::Tension ? "V" : g == Grandeur::Intensite ? "A" : g == Grandeur::Position ? "m" : "m/s"; }

// Tension due à la seule inductance : elle est nulle quand le courant est établi.
double tensionInductive(const Elem& e) { return e.u - e.valeur2 * e.i; }

// Durée visible avec un GBF : cinq périodes.
double fenetreGbf(const Elem& gbf) { return 5.0 / std::max(gbf.valeur2, 1e-3); }

double lire(const PointCourbe& p, Grandeur g)
{
    return g == Grandeur::Charge ? p.q : g == Grandeur::Tension ? p.u : g == Grandeur::Intensite ? p.i : g == Grandeur::Position ? p.x : p.v;
}

// Pas de graduation rond (1, 2 ou 5 × 10ⁿ) donnant au plus `n` intervalles.
double pasRond(double etendue, int n)
{
    const double brut = etendue / n, dix = std::pow(10.0, std::floor(std::log10(brut)));
    for (double k : {1.0, 2.0, 5.0})
        if (k * dix >= brut * 0.999) return k * dix;
    return 10.0 * dix;
}

// Toutes les graduations d'un axe dans la même unité, celle de la plus grande.
struct Unite { double facteur; std::string nom; };
Unite uniteDe(double maxi, const char* base)
{
    if (maxi >= 0.9999)    return {1.0, base};
    if (maxi >= 0.9999e-3) return {1e3, std::string("m") + base};
    if (maxi >= 0.9999e-6) return {1e6, std::string("µ") + base};
    return {1e9, std::string("n") + base};
}

} // namespace

// ── Écoulement du temps ──────────────────────────────────────────────────

int App::indiceCourbe() const
{
    const int n = (int)circuit.elems.size();
    for (int k = 0; k < n; ++k)
        if (etudiable(circuit.elems[k]) && circuit.elems[k].nom == dipoleCourbe) return k;
    for (Kind k : {Kind::Condensateur, Kind::Bobine})
        for (int j = 0; j < n; ++j)
            if (circuit.elems[j].kind == k) return j;
    for (int j = 0; j < n; ++j)
        if (glisse(circuit.elems[j])) return j;
    for (int j = 0; j < n; ++j)
        if (estRecepteur(circuit.elems[j].kind)) return j;
    return -1;
}

void App::effacerCourbe()
{
    courbe.clear();
    tempsCourbe = picCondensateur = picBobine = signeCourbe = 0.0;
    tangente = false;
}

void App::recommencer()
{
    for (Elem& e : circuit.elems) {
        e.uC = e.iL = e.phase = e.v = e.v2 = 0.0;
        if (e.modele != Modele::Ressort) e.x = 0.0;
        if (estMecanique(e) && e.modele == Modele::Chariots) e.x2 = butees(e).second;
    }
    effacerCourbe();
    recalculer();
}

void App::montageOuvert()
{
    lacher();
    effacerCourbe();
    dipoleCourbe.clear();
    vitesseTemps = 1.0;
    // Un montage de lycée fait quitter le mode Collège, qui ne saurait pas le montrer.
    const bool college = !reglages.lycee;
    for (const Elem& e : circuit.elems)
        if (estDynamique(e) || (estElectronique(e.kind) && !estDecor(e)) || e.kind == Kind::Diode || e.kind == Kind::Thermistance ||
            e.kind == Kind::Photoresistance || e.kind == Kind::Buzzer) reglages.lycee = true;
    if (college && reglages.lycee) note("Ce montage sort du programme du collège : le mode Collège vient de s'éteindre (menu Options).");
    courbeGenerateur = premierGbf(circuit) != nullptr;
    grandeur = courbeGenerateur ? Grandeur::Tension : Grandeur::Charge;
}

void App::avancerTemps(double dtReel)
{
    transitoire = false;
    if (!pause) tempsSimule += std::min(dtReel, 0.5) * vitesseTemps;
    if (!dependDuTemps(circuit)) {
        if (!courbe.empty()) effacerCourbe();
        return;
    }
    if (pause) return;
    // Un onglet resté caché rend la main après des minutes : on ne les rattrape pas.
    const double dt = std::min(dtReel, 0.5) * vitesseTemps;
    if (dt <= 0.0) return;

    const std::vector<std::string> dejaDits = diag.messages;
    diag = avancer(circuit, dt);
    const bool bouge = enMouvement(circuit);
    for (const std::string& m : diag.messages)
        if (std::find(dejaDits.begin(), dejaDits.end(), m) == dejaDits.end()) note(m);

    const Elem* gbf = premierGbf(circuit);
    const bool peine = diag.pas > 40 || (gbf && gbf->valeur2 * dt > 0.1);
    tropRapide = peine ? tropRapide + 1 : 0;
    noterCourbe(dt);
    transitoire = transitoire || bouge;
}

void App::noterCourbe(double dt)
{
    const int k = indiceCourbe();
    if (k < 0 || !dependDuTemps(circuit)) return;
    const Elem& e = circuit.elems[k];
    const Elem* gen = premierGenerateur(circuit);
    const Elem* gbf = premierGbf(circuit);

    // Régime permanent : plus aucun condensateur ne se charge, plus aucune
    // bobine ne voit son courant varier.
    bool permanent = !gbf && !(glisse(e) && enMouvement(circuit));
    for (const Elem& x : circuit.elems) {
        const bool cond = x.kind == Kind::Condensateur;
        if (!cond && x.kind != Kind::Bobine) continue;
        const double activite = std::fabs(cond ? x.i : tensionInductive(x));
        double& pic = cond ? picCondensateur : picBobine;
        if (dt > 0.0 && activite > (cond ? 1e-9 : 1e-4)) pic = std::max(pic, activite);
        if (activite > std::max(1e-3 * pic, cond ? 1e-9 : 1e-4)) permanent = false;
    }

    PointCourbe p;
    if (courbe.empty()) {
        if (permanent) return;              // t = 0 au premier changement
        signeCourbe = 0.0;
    }
    if (signeCourbe == 0.0) {
        // Positif dans le sens du courant que fournit le générateur, quel que
        // soit le sens dans lequel l'élève a posé le composant.
        const double repere = (gen && std::fabs(gen->i) > 1e-12) ? e.i * gen->i : std::fabs(e.u) > 1e-6 ? e.u : 0.0;
        if (repere != 0.0) signeCourbe = repere > 0 ? 1.0 : -1.0;
    }
    const double s = signeCourbe == 0.0 ? 1.0 : signeCourbe;
    p.u = s * (e.kind == Kind::Condensateur ? e.uC : e.u);
    p.q = e.kind == Kind::Condensateur ? p.u * e.valeur : 0.0;
    p.i = s * e.i;
    p.x = e.x;
    p.v = e.v;
    p.x2 = e.x2;
    p.v2 = e.v2;
    p.g = gen ? -gen->u : 0.0;
    p.rupture = (dt <= 0.0);

    // En régime permanent, la courbe attend : sans cela, le temps que l'élève
    // passe à réfléchir écraserait la partie intéressante sur la gauche.
    if (permanent && !courbe.empty()) {
        const PointCourbe& d = courbe.back();
        if (glisse(e) && p.x == d.x) return;
        if (!glisse(e) && std::fabs(p.u - d.u) <= 1e-3 * std::max(1e-3, std::fabs(d.u)) && std::fabs(p.i - d.i) <= 1e-3 * std::fabs(d.i) + 1e-9) return;
    }
    transitoire = true;
    tempsCourbe += dt;
    p.t = tempsCourbe;
    courbe.push_back(p);

    if (gbf) {                              // défile, comme un oscilloscope
        const double debut = tempsCourbe - 1.2 * fenetreGbf(*gbf);
        auto garde = std::find_if(courbe.begin(), courbe.end(), [&](const PointCourbe& x) { return x.t >= debut; });
        if (garde - courbe.begin() > 200) courbe.erase(courbe.begin(), garde);
    }
    if (courbe.size() > 6000) {             // un point sur deux suffit, sauf aux ruptures
        std::vector<PointCourbe> reduite;
        for (std::size_t n = 0; n < courbe.size(); ++n)
            if (n % 2 == 0 || courbe[n].rupture || n + 1 == courbe.size()) reduite.push_back(courbe[n]);
        if (reduite.size() > 5000) reduite.erase(reduite.begin(), reduite.begin() + 2000);
        courbe.swap(reduite);
    }
}

// ── Panneau ──────────────────────────────────────────────────────────────

void panneauCourbe(App& app)
{
    ImGui::Begin("Courbe");
    if (!dependDuTemps(app.circuit)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Pose un condensateur, une bobine, un GBF ou une masse, ou ouvre un montage « Lycée » de la Bibliothèque : "
                            "la courbe en fonction du temps se tracera ici.");
        ImGui::PopTextWrapPos();
        ImGui::End();
        return;
    }
    const int index = app.indiceCourbe();
    if (index < 0) {
        ImGui::TextDisabled("Ajoute un condensateur, une bobine, une résistance ou une masse.");
        ImGui::End();
        return;
    }
    const Elem& e = app.circuit.elems[index];
    const bool condensateur = e.kind == Kind::Condensateur;
    const bool meca = glisse(e);
    const bool deplacement = app.grandeur == Grandeur::Position || app.grandeur == Grandeur::Vitesse;
    if (meca && !deplacement) app.grandeur = Grandeur::Position;
    if (!meca && deplacement) app.grandeur = Grandeur::Tension;
    if (!condensateur && app.grandeur == Grandeur::Charge) app.grandeur = Grandeur::Tension;

    // ── Réglages ─────────────────────────────────────────────────────────
    const float em = ImGui::GetFontSize();
    // À la ligne si le panneau est trop étroit pour l'élément suivant.
    auto suite = [&](float largeur) {
        ImGui::SameLine();
        if (ImGui::GetContentRegionAvail().x < largeur) ImGui::NewLine();
    };
    if (ImGui::Button("Recommencer")) app.recommencer();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Décharge les condensateurs, ramène les masses à gauche et reprend à t = 0");
    suite(em * 5.0f);
    ImGui::SetNextItemWidth(em * 4.5f);
    if (ImGui::BeginCombo("##dipole", nomDe(e).c_str())) {
        for (const Elem& x : app.circuit.elems)
            if (etudiable(x) && ImGui::Selectable(nomDe(x).c_str(), x.nom == e.nom) && x.nom != e.nom) {
                app.dipoleCourbe = x.nom;
                app.effacerCourbe();
            }
        ImGui::EndCombo();
    }
    const struct { const char* nom; Grandeur g; } grandeurs[] = {{"q", Grandeur::Charge}, {"u", Grandeur::Tension}, {"i", Grandeur::Intensite},
                                                              {"x", Grandeur::Position}, {"v", Grandeur::Vitesse}};
    for (const auto& g : grandeurs) {
        if ((g.g == Grandeur::Charge && !condensateur) || meca != (g.g == Grandeur::Position || g.g == Grandeur::Vitesse)) continue;
        suite(em * 2.5f);
        if (ImGui::RadioButton(g.nom, app.grandeur == g.g)) app.grandeur = g.g;
    }
    if (app.grandeur == Grandeur::Tension) {
        suite(em * 7.0f);
        ImGui::Checkbox("générateur", &app.courbeGenerateur);
    }
    suite(em * 7.0f);
    ImGui::SetNextItemWidth(em * 7.0f);
    const struct { const char* nom; double v; } vitesses[] = {{"10 x plus vite", 10}, {"temps réel", 1}, {"ralenti 10 x", 0.1},
                                                              {"ralenti 100 x", 0.01}, {"ralenti 1000 x", 0.001}, {"ralenti 10000 x", 0.0001}};
    const char* actuelle = "temps réel";
    for (const auto& v : vitesses) if (v.v == app.vitesseTemps) actuelle = v.nom;
    if (ImGui::BeginCombo("##vitesse", actuelle)) {
        for (const auto& v : vitesses) if (ImGui::Selectable(v.nom, v.v == app.vitesseTemps)) app.vitesseTemps = v.v;
        ImGui::EndCombo();
    }
    if (app.tangente) {
        suite(em * 9.0f);
        if (ImGui::Button("Effacer la tangente")) app.tangente = false;
    }
    if (app.tropRapide > 10) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(0.72f, 0.19f, 0.12f, 1.0f), "Trop rapide pour l'œil : choisis un ralenti.");
        ImGui::PopTextWrapPos();
    }

    // ── Repère ───────────────────────────────────────────────────────────
    const std::vector<PointCourbe>& pts = app.courbe;
    const Grandeur g = app.grandeur;
    const bool second = e.kind == Kind::Boitier && e.modele == Modele::Chariots;      // sa courbe, en bleu
    const bool generateur = (g == Grandeur::Tension && app.courbeGenerateur) || second;
    auto autre = [&](const PointCourbe& p) { return !second ? p.g : g == Grandeur::Vitesse ? p.v2 : p.x2; };
    const Elem* gbf = premierGbf(app.circuit);

    double haut = 0, bas = 0, tension = 0;
    for (const PointCourbe& p : pts) {
        // Un pic de court-circuit, le temps d'un instant, écraserait tout le reste.
        if (g == Grandeur::Intensite && p.rupture && std::fabs(p.i) > 1.0) continue;
        haut = std::max({haut, lire(p, g), generateur ? autre(p) : 0.0});
        bas  = std::min({bas,  lire(p, g), generateur ? autre(p) : 0.0});
    }
    // La tension du générateur annonce la hauteur finale : l'échelle ne saute pas.
    for (const Elem& x : app.circuit.elems) if (estGenerateur(x.kind)) tension = std::max(tension, x.valeur);
    if (g == Grandeur::Tension) haut = std::max(haut, tension);
    if (g == Grandeur::Charge)  haut = std::max(haut, tension * e.valeur);
    if (gbf && !meca && g != Grandeur::Intensite) bas = std::min(bas, -haut);
    if (haut - bas < 1e-12) haut = g == Grandeur::Intensite ? 1e-3 : g == Grandeur::Charge ? 1e-6 : meca ? 0.01 : 1.0;

    const double tFin = gbf ? std::max(app.tempsCourbe, fenetreGbf(*gbf)) : std::max(app.tempsCourbe, 10.0 * app.vitesseTemps);
    const double tDebut = gbf ? tFin - fenetreGbf(*gbf) : 0.0;

    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 taille = ImGui::GetContentRegionAvail();
    taille = ImVec2(std::max(taille.x, 140.0f), std::max(taille.y, 110.0f));
    ImGui::InvisibleButton("trace", taille);
    const bool survole = ImGui::IsItemHovered() || ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 encre = IM_COL32(60, 70, 82, 255), grille = IM_COL32(120, 130, 145, 70);
    const ImU32 rouge = IM_COL32(198, 62, 35, 255), bleu = IM_COL32(20, 110, 200, 255), vert = IM_COL32(20, 125, 70, 255);

    const float mg = em * 3.4f, mb = em * 1.5f, mh = em * 1.4f, md = em * 1.2f;
    const ImVec2 c1(o.x + mg, o.y + mh), c2(o.x + taille.x - md, o.y + taille.y - mb);
    dl->AddRectFilled(c1, c2, IM_COL32(255, 253, 225, 255));

    const double pasY = pasRond(haut - bas, std::clamp((int)((c2.y - c1.y) / (em * 1.4f)), 2, 8));
    const double y1 = std::ceil(haut * 1.02 / pasY - 1e-6) * pasY, y0 = std::floor(bas * 1.02 / pasY + 1e-6) * pasY;
    const double pasT = pasRond(tFin - tDebut, std::clamp((int)((c2.x - c1.x) / (em * 4.0f)), 2, 12));
    const double x1 = gbf ? tFin : std::ceil(tFin / pasT - 1e-6) * pasT;
    auto X = [&](double t) { return c1.x + (float)((t - tDebut) / (x1 - tDebut)) * (c2.x - c1.x); };
    auto Y = [&](double v) { return c2.y - (float)((v - y0) / (y1 - y0)) * (c2.y - c1.y); };

    const Unite uy = uniteDe(std::max(std::fabs(y1), std::fabs(y0)), uniteSi(g));
    const Unite ut = uniteDe(x1 - tDebut, "s");
    for (int k = 0; y0 + k * pasY <= y1 + pasY * 0.01; ++k) {
        const double v = y0 + k * pasY;
        dl->AddLine(ImVec2(c1.x, Y(v)), ImVec2(c2.x, Y(v)), grille);
        const std::string t = fmtCourt(std::fabs(v) < pasY * 1e-6 ? 0.0 : v * uy.facteur, 2);
        const ImVec2 d = ImGui::CalcTextSize(t.c_str());
        dl->AddText(ImVec2(c1.x - d.x - 5, Y(v) - d.y * 0.5f), encre, t.c_str());
    }
    for (double t = std::ceil(tDebut / pasT - 1e-6) * pasT; t <= x1 + pasT * 0.01; t += pasT) {
        dl->AddLine(ImVec2(X(t), c1.y), ImVec2(X(t), c2.y), grille);
        const std::string n = fmtCourt(std::fabs(t) < pasT * 1e-6 ? 0.0 : t * ut.facteur, 2);
        const float l = ImGui::CalcTextSize(n.c_str()).x;
        if (X(t) + l * 0.5f < o.x + taille.x - em * 2.6f || t < pasT * 0.5) dl->AddText(ImVec2(X(t) - l * 0.5f, c2.y + 3), encre, n.c_str());
    }
    dl->AddLine(ImVec2(c1.x, Y(0)), ImVec2(c2.x, Y(0)), encre, 2.0f);
    dl->AddLine(c1, ImVec2(c1.x, c2.y), encre, 2.0f);
    const std::string titreY = std::string(symbole(g)) + " (" + uy.nom + ")  " + nomDe(e);
    dl->AddText(ImVec2(o.x + 2, o.y), rouge, titreY.c_str());
    if (generateur) dl->AddText(ImVec2(o.x + 2 + ImGui::CalcTextSize(titreY.c_str()).x + em, o.y), bleu, second ? "chariot de droite" : "générateur");
    const std::string titreT = "t (" + ut.nom + ")";
    dl->AddText(ImVec2(o.x + taille.x - ImGui::CalcTextSize(titreT.c_str()).x - 2, c2.y + 3), encre, titreT.c_str());

    // ── Courbes ──────────────────────────────────────────────────────────
    dl->PushClipRect(ImVec2(c1.x, c1.y - 2), ImVec2(c2.x + 2, c2.y + 2), true);
    std::vector<ImVec2> ligne;
    auto tracer = [&](bool gen, ImU32 col) {
        ligne.clear();
        for (const PointCourbe& p : pts) {
            const ImVec2 q(X(p.t), std::clamp(Y(gen ? autre(p) : lire(p, g)), c1.y - 50.0f, c2.y + 50.0f));
            // Inutile d'empiler des points dans le même pixel.
            if (ligne.size() > 1 && std::fabs(q.x - ligne.back().x) < 0.5f && std::fabs(q.y - ligne.back().y) < 0.5f) continue;
            ligne.push_back(q);
        }
        dl->AddPolyline(ligne.data(), (int)ligne.size(), col, ImDrawFlags_None, 2.2f);
    };
    if (generateur) tracer(true, bleu);
    tracer(false, rouge);

    // Point visé : le plus proche en temps, attiré par les changements de pente.
    auto pointA = [&](float x) {
        int trouve = -1;
        float meilleure = 1e9f;
        for (int k = 0; k < (int)pts.size(); ++k) {
            float d = std::fabs(X(pts[k].t) - x);
            if (pts[k].rupture && d < em * 0.6f) d = -1.0f + d * 1e-3f;
            if (d <= meilleure) { meilleure = d; trouve = k; }
        }
        return trouve;
    };
    const float sx = ImGui::GetIO().MousePos.x;
    int vise = (survole && !pts.empty() && sx >= c1.x - em && sx <= c2.x + em) ? pointA(sx) : -1;
    if (vise >= 0 && ImGui::IsItemActive()) {       // au clic, la tangente se pose et suit le doigt
        app.tangente = true;
        app.tangenteT = pts[vise].t;
    }
    if (app.tangente && !pts.empty()) {
        int k = 0;                                  // dernier point à cet instant : la pente d'après
        for (int j = 0; j < (int)pts.size(); ++j)
            if (pts[j].t <= app.tangenteT + 1e-12) k = j;
        int apres = k + 1;
        while (apres < (int)pts.size() && pts[apres].t - pts[k].t < 1e-12) ++apres;
        int avant = k;
        if (apres >= (int)pts.size()) { apres = k; while (avant > 0 && pts[k].t - pts[avant].t < 1e-12) --avant; }
        if (pts[apres].t > pts[avant].t) {
            const double pente = (lire(pts[apres], g) - lire(pts[avant], g)) / (pts[apres].t - pts[avant].t);
            const double t0 = pts[k].t, v0 = lire(pts[k], g);
            dl->AddLine(ImVec2(X(tDebut), Y(v0 + pente * (tDebut - t0))), ImVec2(X(x1), Y(v0 + pente * (x1 - t0))), vert, 1.8f);
            dl->AddCircleFilled(ImVec2(X(t0), Y(v0)), 4.5f, vert, 14);
        }
        double maxi = 0;
        for (const PointCourbe& p : pts) if (!(g == Grandeur::Intensite && p.rupture)) maxi = std::max(maxi, lire(p, g));
        for (float x = c1.x; x < c2.x; x += 10.0f) dl->AddLine(ImVec2(x, Y(maxi)), ImVec2(x + 5.0f, Y(maxi)), vert, 1.2f);
    }
    dl->PopClipRect();

    if (vise >= 0) {
        // Entre deux points, on lit à l'endroit exact du pointeur.
        double t = pts[vise].t, v = lire(pts[vise], g);
        if (!pts[vise].rupture) {
            const double ts = tDebut + (sx - c1.x) / (c2.x - c1.x) * (x1 - tDebut);
            for (std::size_t k = 0; k + 1 < pts.size(); ++k)
                if (pts[k].t <= ts && ts < pts[k + 1].t) {
                    const double f = (ts - pts[k].t) / (pts[k + 1].t - pts[k].t);
                    t = ts;
                    v = lire(pts[k], g) * (1 - f) + lire(pts[k + 1], g) * f;
                }
        }
        const ImVec2 p(X(t), std::clamp(Y(v), c1.y, c2.y));
        dl->AddLine(ImVec2(p.x, c1.y), ImVec2(p.x, c2.y), IM_COL32(24, 30, 38, 110));
        dl->AddLine(ImVec2(c1.x, p.y), ImVec2(c2.x, p.y), IM_COL32(24, 30, 38, 110));
        const std::string lu = "t = " + fmtDureeCourte(t) + "   " + (g == Grandeur::Charge ? "q = " + fmtCharge(v) :
                               g == Grandeur::Tension ? "u = " + fmtTension(v) : g == Grandeur::Intensite ? "i = " + fmtIntensite(v) :
                               std::string(symbole(g)) + " = " + fmtCourt(v * 1000, 1) + (g == Grandeur::Position ? " mm" : " mm/s"));
        const ImVec2 d = ImGui::CalcTextSize(lu.c_str());
        ImVec2 b(std::min(p.x + 10, c2.x - d.x - 10), p.y - d.y - 12);
        b.x = std::max(b.x, c1.x);
        if (b.y < c1.y) b.y = p.y + 10;
        dl->AddRectFilled(b, ImVec2(b.x + d.x + 10, b.y + d.y + 6), IM_COL32(150, 245, 160, 255));
        dl->AddRect(b, ImVec2(b.x + d.x + 10, b.y + d.y + 6), encre);
        dl->AddText(ImVec2(b.x + 5, b.y + 3), encre, lu.c_str());
    } else if (pts.empty()) {
        const char* t = "La courbe commencera au premier changement.";
        const ImVec2 d = ImGui::CalcTextSize(t);
        dl->AddText(ImVec2(std::max(c1.x + 4, (c1.x + c2.x - d.x) * 0.5f), (c1.y + c2.y - d.y) * 0.5f), encre, t);
    }
    ImGui::End();
}

} // namespace croc
