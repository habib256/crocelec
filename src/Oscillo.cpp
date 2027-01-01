// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Oscillo.cpp — moteur de l'oscilloscope de paillasse.
//
// Deux régimes. Balayage lent (50 ms/div et plus) : le spot avance en direct, au rythme
// du montage. Balayage rapide : on repart de l'état réel du montage, on calcule la suite
// sur une copie, on y cherche l'instant du déclenchement, et on recommence là avec un
// pas très fin. Un signal de 100 kHz se voit ainsi aussi bien qu'un signal de 1 Hz, et
// un signal mal synchronisé défile ou se dédouble, comme sur l'appareil.
#include "Oscillo.h"
#include "Solver.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace croc {

bool mesurable(const Elem& e)
{
    return e.kind == Kind::Voltmetre || e.kind == Kind::Point || e.kind == Kind::SortieLogique || estGenerateur(e.kind) ||
           estRecepteur(e.kind) || e.kind == Kind::Condensateur || e.kind == Kind::Bobine;
}

namespace {

constexpr double kDeuxPi = 6.283185307179586;
constexpr double kTauCA = 1.0 / (kDeuxPi * 10.0);          // couplage CA : coupe sous 10 Hz
constexpr double kTauFiltre = 1.0 / (kDeuxPi * 20e3);      // filtre des voies : coupe au-dessus de 20 kHz
constexpr double kTauRejet = 1.0 / (kDeuxPi * 30e3);       // rejet HF du déclenchement
constexpr double kLent = 0.05;                             // s/div : au-delà, le spot se suit à l'œil

using Trois = std::array<double, 3>;
using Filtre = Oscillo::Filtre;

double tensionDe(const Circuit& c, const Elem& e)
{
    if (nbBornes(e.kind) == 1) return e.na >= 0 && e.na < (int)c.net.potentiel.size() ? c.net.potentiel[e.na] : 0.0;
    return estGenerateur(e.kind) ? -e.u : e.u;             // du − vers le + pour un générateur
}

int rangDe(const Circuit& c, const std::string& nom)
{
    if (nom == kSondeCalibration) return -2;
    for (int k = 0; k < (int)c.elems.size(); ++k)
        if (!nom.empty() && c.elems[k].nom == nom && c.elems[k].kind != Kind::Fil) return k;
    return -1;
}

double passer(Filtre& f, double v, double dt, double tauBas, bool alternatif)
{
    if (!f.pret) { f.bas = f.avant = v; f.haut = 0; f.pret = true; }
    f.bas = tauBas > 0 ? f.bas + (v - f.bas) * (1 - std::exp(-dt / tauBas)) : v;
    const double a = std::exp(-dt / kTauCA), pente = dt > 1e-9 * kTauCA ? (1 - a) * kTauCA / dt : 1.0;
    f.haut = a * f.haut + (f.bas - f.avant) * pente;
    f.avant = f.bas;
    return alternatif ? f.haut : f.bas;
}

// Le montage, et ce qui le suit dans l'appareil : sondes, couplages, étage de déclenchement.
struct Chaine {
    const Oscillo* o = nullptr;
    Circuit c;
    std::array<int, 3> rang{};
    Filtre f[3], fd;
    int    voieDecl = 0;                                   // voie balayée, pour la source « Vertical »
    bool   bouge = false;
    int    sauts = 60;                                     // pas permis pour franchir ce qui ne se voit pas
    double t = 0;                                          // depuis l'état de départ
    Trois  v{};                                            // après couplage
    double decl = 0;                                       // signal de déclenchement

    Chaine(const Oscillo& osc, const Circuit& montage) : o(&osc), c(montage), bouge(dependDuTemps(montage))
    {
        const std::string* noms[] = {&osc.voie[0].source, &osc.voie[1].source, &osc.externe};
        for (int k = 0; k < 3; ++k) rang[k] = rangDe(c, *noms[k]);
    }
    Trois brut() const
    {
        Trois r{};
        for (int k = 0; k < 3; ++k) {
            if (rang[k] >= 0) r[k] = tensionDe(c, c.elems[rang[k]]);
            if (rang[k] == -2) { const double x = (o->temps + t) * 1e3; r[k] = x - std::floor(x) < 0.5 ? 0.5 : 0.0; }
        }
        return r;
    }
    double brutDecl(const Trois& u) const
    {
        switch (o->source) {
        case SourceDecl::Voie1:   return o->deviation(0, u[0]);
        case SourceDecl::Voie2:   return o->deviation(1, u[1]);
        case SourceDecl::Externe: return u[2];
        case SourceDecl::Secteur: return 4 * std::sin(kDeuxPi * 50 * (o->temps + t));
        default: break;
        }
        if (voieDecl < 2) return o->deviation(voieDecl, u[voieDecl]);
        return o->deviation(0, u[0]) + o->deviation(1, u[1]);
    }
    void conditionner(const Trois& b, double dt)
    {
        for (int k = 0; k < 3; ++k) {
            const Couplage g = k < 2 ? o->voie[k].couplage : Couplage::CC;
            v[k] = passer(f[k], b[k], dt, k < 2 && o->filtre ? kTauFiltre : 0, g == Couplage::CA);
            if (g == Couplage::Masse) v[k] = 0;
        }
        decl = passer(fd, brutDecl(v), dt, o->couplage == CouplageDecl::RejetHF ? kTauRejet : 0, o->couplage == CouplageDecl::CA);
    }
    void avance(double dt)
    {
        if (dt <= 0) return;
        if (bouge) avancer(c, dt);
        t += dt;
        conditionner(brut(), dt);
    }
};

struct Seuil {
    double niveau = 0, hysteresis = 0.05;
    bool   descente = false, possible = true;
    double sens(double x) const { return descente ? niveau - x : x - niveau; }
};

// Mode automatique : le bouton parcourt le signal de crête à crête.
Seuil seuilDe(const Oscillo& o, double bas, double haut)
{
    Seuil s;
    s.descente = o.descente;
    const double crete = haut - bas, mini = o.source == SourceDecl::Externe ? 0.05 : 0.3;
    if (o.mode == ModeDecl::Auto) {
        s.niveau = 0.5 * (bas + haut) + 0.49 * crete * o.niveau;
        s.possible = crete >= mini;
        s.hysteresis = std::min(0.05, 0.02 * crete);
    } else {
        s.niveau = 8 * o.niveau;
        s.hysteresis = mini / 6;
    }
    return s;
}

// Affine l'instant où `seuil` est franchi entre l'état `ch` et ch.t + pas : `ch` s'arrête juste avant.
void approcher(Chaine& ch, double pas, const Seuil& seuil, double precision)
{
    for (int n = 0; n < 26 && pas > precision; ++n) {
        Chaine milieu = ch;
        milieu.avance(pas * 0.5);
        if (seuil.sens(milieu.decl) < 0) ch = std::move(milieu);
        pas *= 0.5;
    }
}

void noter(TraceOscillo& t, double x, const Chaine& ch)
{
    t.x.push_back((float)x);
    t.v1.push_back((float)ch.v[0]);
    t.v2.push_back((float)ch.v[1]);
    t.vd.push_back((float)ch.decl);
}

void avancerJusqua(Chaine& ch, double t, double pasMaxi)
{
    const double d = t - ch.t;
    if (d <= 0) return;
    const int n = std::clamp((int)std::ceil(d / pasMaxi), 1, ch.sauts);
    for (int k = 0; k < n; ++k) ch.avance(d / n);
}

// Un balayage complet à partir de l'état `ch`. Seule la partie visible est calculée finement.
void balayer(TraceOscillo& t, Chaine& ch, double parDiv, const Oscillo& o, int points, double pasMaxi)
{
    double x0 = 0, x1 = 10;
    if (o.fois10) { x0 = std::clamp(4.5 - o.positionX, 0.0, 10.0); x1 = std::clamp(5.5 - o.positionX, 0.0, 10.0); }
    if (x1 <= x0) return;
    const double depart = ch.t;
    noter(t, 0, ch);
    avancerJusqua(ch, depart + x0 * parDiv, pasMaxi);
    for (int k = 0; k <= points; ++k) {
        const double x = x0 + (x1 - x0) * k / points;
        if (k) ch.avance(depart + x * parDiv - ch.t);
        noter(t, x, ch);
    }
}

std::vector<int> voiesMontrees(const Oscillo& o)
{
    std::vector<int> v;
    if (o.voies != Voies::Deux) v.push_back(o.voies == Voies::Un ? 0 : 1);
    else if (o.partage == Partage::Add) v.push_back(2);
    else { v.push_back(0); v.push_back(1); }
    return v;
}

std::vector<double> periodes(const Oscillo& o, const Circuit& c)
{
    std::vector<double> p;
    for (const Elem& e : c.elems)
        if (e.kind == Kind::Gbf || (e.kind == Kind::Boitier && e.modele == Modele::Horloge)) p.push_back(1.0 / std::max(e.valeur2, 1e-3));
    for (const std::string* s : {&o.voie[0].source, &o.voie[1].source, &o.externe}) if (*s == kSondeCalibration) p.push_back(1e-3);
    if (o.source == SourceDecl::Secteur) p.push_back(0.02);
    return p;
}

// Acquisition rapide.
void acquerir(Oscillo& o, const Circuit& montage, bool touche, double budget)
{
    const auto debut = std::chrono::steady_clock::now();
    auto ecoule = [&]() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count(); };

    Chaine base(o, montage);
    const Trois v0 = base.brut();
    const double parDiv = o.dureeA();

    // ── 1. Reconnaissance : une période entière si on la connaît ─────────
    std::vector<double> ps = periodes(o, montage);
    double grande = 0, petite = 1e9;
    for (double p : ps) { grande = std::max(grande, p); petite = std::min(petite, p); }
    bool periodique = !ps.empty();
    for (double p : ps) if (std::fabs(grande / p - std::round(grande / p)) > 1e-6 * grande / p) periodique = false;
    const bool fixe = !base.bouge && ps.empty();
    const bool memoire = std::any_of(montage.elems.begin(), montage.elems.end(), [](const Elem& e) { return e.kind == Kind::Boitier && e.pattes.size() > 2; });

    int parPeriode = 0, n = 0;
    double pas = 0;
    if (!fixe) {
        if (!ps.empty()) {
            parPeriode = (int)std::clamp(24 * std::ceil(grande / petite), memoire ? 120.0 : 240.0, 1200.0);
            pas = grande / parPeriode;
            n = parPeriode * (memoire ? 8 : 1);
            n = std::min(n, 2400);
        } else {
            const double duree = std::max(10 * parDiv, 0.1);
            pas = std::min(duree / 250, parDiv / 5);
            n = (int)std::min(duree / pas, 1200.0);
        }
    }
    constexpr int kJalon = 16;
    std::vector<Circuit> jalons;
    std::vector<Trois> brut{v0};
    {
        Chaine ch = base;
        for (int k = 0; k < n; ++k) {
            if (k % kJalon == 0) jalons.push_back(ch.c);
            if (ch.bouge) avancer(ch.c, pas);
            ch.t += pas;
            brut.push_back(ch.brut());
            if (ecoule() > 0.5 * budget) break;
        }
    }
    const int lus = (int)brut.size() - 1;
    // Sur une tablette, chaque pas coûte dix fois plus cher : moins de points, mais pas de saccade.
    const int parcours = (o.voies == Voies::Deux ? 2 : 1) * (o.horizontal == Horizontal::Alt ? 2 : 1);
    const double unPas = lus ? ecoule() / lus : 0;
    const int points = unPas > 0 ? (int)std::clamp(0.5 * budget / unPas / parcours, 120.0, 500.0) : 500;
    if (memoire) base.sauts = 2000;

    // La vraie période : avec un compteur, elle dure plusieurs coups d'horloge.
    int cycle = 0;
    if (periodique && lus >= parPeriode) {
        Trois amplitude{};
        for (int i = 0; i < 3; ++i) {
            double a = 1e9, b = -1e9;
            for (const Trois& x : brut) { a = std::min(a, x[i]); b = std::max(b, x[i]); }
            amplitude[i] = b - a;
        }
        for (int m = 1; m * parPeriode <= lus && !cycle; ++m) {
            int faux = 0, vus = 0;
            for (int k = 0; k + m * parPeriode <= lus; ++k, ++vus)
                for (int i = 0; i < 3; ++i)
                    if (std::fabs(brut[k][i] - brut[k + m * parPeriode][i]) > 0.03 * amplitude[i] + 1e-9) { ++faux; break; }
            if (faux <= vus / 50) cycle = m * parPeriode;
        }
    }

    // ── 2. Couplages, en partant du régime établi si le signal se répète ─
    for (int i = 0; i < 3; ++i) base.f[i] = o.fVoie[i];
    std::vector<std::array<Filtre, 3>> etats(lus + 1);
    std::vector<Trois> u(lus + 1);
    auto parcourir = [&](int fin) {
        for (int k = 0; k <= fin; ++k) {
            base.t = k * pas;
            base.conditionner(brut[k], k ? pas : 0.0);
            for (int i = 0; i < 3; ++i) etats[k][i] = base.f[i];
            u[k] = base.v;
        }
    };
    if (cycle) {
        const double a = std::exp(-cycle * pas / kTauCA);
        for (int i = 0; i < 3; ++i) { base.f[i] = {}; passer(base.f[i], brut[0][i], 0, 0, false); }
        parcourir(cycle);                                  // le filtre passe-bas s'établit
        for (int i = 0; i < 3; ++i) base.f[i].haut = 0;
        parcourir(cycle);
        for (int i = 0; i < 3; ++i) base.f[i].haut = base.f[i].haut / (1 - a);
    }
    parcourir(lus);
    base.t = 0;

    // ── 3. Un passage par voie montrée ───────────────────────────────────
    const std::vector<int> voies = o.xy ? std::vector<int>{4} : voiesMontrees(o);
    const double pasMaxi = pas > 0 ? pas : 1.0;
    std::vector<TraceOscillo> neuves;
    bool declenche = false, montrer = false;

    auto reprendre = [&](int k, int voie, const std::vector<Filtre>& fd) {
        Chaine ch = base;
        ch.voieDecl = voie;
        if (k > 0 && ch.bouge) {
            const int j = std::min(k / kJalon, (int)jalons.size() - 1);
            ch.c = jalons[j];
            for (int q = j * kJalon; q < k; ++q) avancer(ch.c, pas);
        }
        ch.t = k * pas;
        for (int i = 0; i < 3; ++i) ch.f[i] = etats[k][i];
        ch.fd = fd[k];
        ch.v = u[k];
        ch.decl = o.couplage == CouplageDecl::CA ? ch.fd.haut : ch.fd.bas;
        return ch;
    };

    if (o.xy) {                                            // voie 1 en X, voie 2 en Y, sans balayage
        TraceOscillo t;
        t.voie = 4;
        for (int k = 0; k <= (cycle ? cycle : lus); ++k) {
            base.v = u[k];
            noter(t, 0, base);
        }
        neuves.push_back(std::move(t));
        montrer = true;
    }
    for (std::size_t p = 0; p < voies.size() && !o.xy; ++p) {
        const int voie = voies[p];
        // Une seule source pour les deux voies : le même balayage sert deux fois.
        const bool partage = p == 1 && !neuves.empty() && !(o.source == SourceDecl::Vertical && o.partage == Partage::Alt);
        if (partage) {
            const std::size_t m = neuves.size();
            for (std::size_t k = 0; k < m; ++k) { neuves.push_back(neuves[k]); neuves.back().voie = voie; }
            break;
        }
        const int suivie = o.source == SourceDecl::Vertical && o.voies == Voies::Deux && o.partage == Partage::Chop ? 2 : voie;
        base.voieDecl = suivie;

        // Signal de déclenchement sur toute la reconnaissance.
        std::vector<Filtre> fd(lus + 1);
        std::vector<double> d(lus + 1);
        Filtre f = o.fDecl[p];
        auto suivreDecl = [&](int fin) {
            for (int k = 0; k <= fin; ++k) {
                base.t = k * pas;
                d[k] = passer(f, base.brutDecl(u[k]), k ? pas : 0.0, o.couplage == CouplageDecl::RejetHF ? kTauRejet : 0, o.couplage == CouplageDecl::CA);
                fd[k] = f;
            }
            base.t = 0;
        };
        if (cycle) {
            f = {};
            suivreDecl(cycle);
            f.haut = 0;
            suivreDecl(cycle);
            f.haut /= 1 - std::exp(-cycle * pas / kTauCA);
        }
        const double avant = o.fDecl[p].pret ? (o.couplage == CouplageDecl::CA ? o.fDecl[p].haut : o.fDecl[p].bas) : d[0];
        suivreDecl(lus);
        double bas = *std::min_element(d.begin(), d.end()), haut = *std::max_element(d.begin(), d.end());
        const bool saut = touche && ps.empty() && o.fDecl[p].pret;   // on vient de basculer un interrupteur
        if (saut) { bas = std::min(bas, avant); haut = std::max(haut, avant); }
        o.fDecl[p] = fd[0];
        const Seuil seuil = seuilDe(o, bas, haut);

        // Franchissements, hystérésis comprise.
        std::vector<int> passages;
        const int fin = cycle ? cycle : lus;
        if (seuil.possible) {
            bool pret = false;
            for (int k = 0; cycle && k <= cycle; ++k) {
                if (seuil.sens(d[k]) < -seuil.hysteresis) pret = true;
                else if (seuil.sens(d[k]) >= 0) pret = false;
            }
            for (int k = 1; k <= fin; ++k) {
                if (seuil.sens(d[k - 1]) < -seuil.hysteresis) pret = true;
                if (pret && seuil.sens(d[k]) >= 0) { passages.push_back(k - 1); pret = false; }
            }
        }

        // Départs retenus. Un signal qui se répète finit par toujours repartir des mêmes
        // points ; s'il y en a plusieurs, l'image se dédouble et la retenue peut l'arranger.
        std::vector<int> departs;
        const bool immediat = saut && seuil.possible && seuil.sens(avant) < -seuil.hysteresis && seuil.sens(d[0]) >= 0;
        if (!passages.empty() && cycle && o.mode != ModeDecl::Unique) {
            const double duree = (10 + 1 + 9 * o.retenue) * parDiv / pas;
            std::size_t i = 0;
            auto suivant = [&](std::size_t de) {
                const double voulu = std::fmod(passages[de] + duree, (double)cycle);
                for (std::size_t k = 0; k < passages.size(); ++k) if (passages[k] >= voulu) return k;
                return (std::size_t)0;
            };
            for (int k = 0; k < 64; ++k) i = suivant(i);
            const std::size_t premier = i;
            do { departs.push_back(passages[i]); i = suivant(i); } while (i != premier && departs.size() < 3);
        } else if (!passages.empty()) {
            departs.push_back(passages.front());
        }

        auto enregistrer = [&](Chaine ch, double eclat, bool amorce) {
            const double depart = ch.t;
            TraceOscillo a;
            a.voie = voie;
            a.eclat = eclat;
            if (amorce) {                                  // le saut qui a déclenché, au bord gauche
                Chaine veille = ch;
                for (int i = 0; i < 2; ++i)
                    if (o.voie[i].couplage == Couplage::CC) veille.v[i] = o.dernier[i];
                veille.decl = avant;
                noter(a, 0, veille);
            }
            double debutB = 0;
            TraceOscillo tb;
            if (o.horizontal != Horizontal::A) {
                Chaine b = ch;
                debutB = o.retardB * parDiv;
                avancerJusqua(b, depart + debutB, pasMaxi);
                bool partie = o.niveauB > 0.98;            // « part après le retard »
                if (!partie) {
                    Seuil sb = seuil;
                    sb.descente = o.descenteB;
                    sb.niveau = o.mode == ModeDecl::Auto ? 0.5 * (bas + haut) + 0.49 * (haut - bas) * o.niveauB : 8 * o.niveauB;
                    const double petit = std::min(pasMaxi, parDiv / 40);
                    bool pret = false;
                    while (b.t < depart + 10 * parDiv && !partie && ecoule() < budget) {
                        if (sb.sens(b.decl) < -sb.hysteresis) pret = true;
                        Chaine apres = b;
                        apres.avance(petit);
                        if (pret && sb.sens(apres.decl) >= 0) { approcher(b, petit, sb, o.dureeB() / 1000); partie = true; }
                        else b = std::move(apres);
                    }
                    debutB = b.t - depart;
                }
                if (partie) {
                    tb.voie = voie;
                    tb.b = true;
                    tb.eclat = eclat;
                    balayer(tb, b, o.dureeB(), o, points, pasMaxi);
                    a.debutB = (float)(debutB / parDiv);
                    a.finB = (float)((debutB + 10 * o.dureeB()) / parDiv);
                }
            }
            if (o.horizontal != Horizontal::B) { balayer(a, ch, parDiv, o, points, pasMaxi); neuves.push_back(std::move(a)); }
            if (tb.b) neuves.push_back(std::move(tb));
        };

        if (immediat) {
            Chaine ch = reprendre(0, suivie, fd);
            enregistrer(ch, 1.0, true);
            declenche = montrer = true;
        } else if (!departs.empty()) {
            for (std::size_t k = 0; k < departs.size(); ++k) {
                if (k && ecoule() > budget) break;
                Chaine ch = reprendre(departs[k], suivie, fd);
                approcher(ch, pas, seuil, parDiv / 1000);
                enregistrer(ch, departs.size() > 1 ? 0.7 : 1.0, false);
            }
            declenche = montrer = true;
        } else if (o.mode == ModeDecl::Auto) {             // rien à accrocher : le balayage part tout seul
            enregistrer(reprendre(0, suivie, fd), 1.0, false);
            montrer = true;
        }
    }
    if (o.mode == ModeDecl::Unique && !o.xy) {
        if (!declenche) return;                            // toujours armé
        o.arme = false;
    }
    o.declenche = declenche;
    o.etabli = declenche && cycle;
    if (!montrer) return;
    // Sans synchronisation, la trace précédente reste un instant : l'image se brouille.
    std::vector<TraceOscillo> vieilles;
    if (!declenche && !o.xy && !fixe)
        for (TraceOscillo& t : o.traces) if (t.eclat > 0.6) { t.eclat = 0.35; vieilles.push_back(std::move(t)); }
    o.traces = std::move(vieilles);
    for (TraceOscillo& t : neuves) o.traces.push_back(std::move(t));
}

// Balayage lent : le spot avance avec le montage.
void defiler(Oscillo& o, double dt)
{
    Chaine ch(o, o.vif);
    for (int i = 0; i < 3; ++i) ch.f[i] = o.fVoie[i];
    const std::vector<int> voies = voiesMontrees(o);
    const double parDiv = o.dureeA();
    double pas = o.xy ? 0.002 : parDiv / 40;
    for (double p : periodes(o, o.vif)) pas = std::min(pas, p / 24);
    const int n = std::clamp((int)std::ceil(dt / pas), 1, 250);
    pas = dt / n;

    for (int k = 0; k < n; ++k) {
        o.tour %= (int)voies.size();
        const bool alterne = o.partage == Partage::Alt;
        ch.voieDecl = o.source == SourceDecl::Vertical && !alterne && voies.size() > 1 ? 2 : voies[o.tour];
        ch.fd = o.fDecl[alterne ? o.tour : 0];
        ch.avance(pas);
        o.fDecl[alterne ? o.tour : 0] = ch.fd;

        if (o.xy) {
            if (o.traces.empty() || o.traces.back().voie != 4) { o.traces.assign(1, {}); o.traces.back().voie = 4; }
            noter(o.traces.back(), 0, ch);
            continue;
        }
        if (!o.bornes) { o.mini = o.maxi = ch.decl; o.bornes = true; }
        o.mini = std::min(o.mini, ch.decl);
        o.maxi = std::max(o.maxi, ch.decl);
        o.tPhase += pas;

        if (o.phase == 2 && o.tPhase >= (1 + 9 * o.retenue) * parDiv) {
            o.phase = 0;
            o.tPhase = 0;
            o.pretAMonter = false;
        }
        if (o.phase == 0 && (o.mode != ModeDecl::Unique || o.arme)) {
            const Seuil s = seuilDe(o, std::min(o.creteBas, o.mini), std::max(o.creteHaut, o.maxi));
            bool partir = false;
            o.declenche = o.declenche && o.mode == ModeDecl::Auto && o.tPhase < 1.0;
            if (s.possible && o.pretAMonter && s.sens(ch.decl) >= 0) { partir = true; o.declenche = true; }
            if (s.sens(ch.decl) < -s.hysteresis) o.pretAMonter = true;
            // Le mode automatique n'attend pas indéfiniment un signal trop lent ou trop faible.
            if (!partir && o.mode == ModeDecl::Auto && o.tPhase > (s.possible ? 10 * parDiv : 0.05)) { partir = true; o.declenche = false; }
            if (partir) {
                o.arme = false;
                o.phase = 1;
                o.tPhase = 0;
                const std::vector<int> neuves = alterne ? std::vector<int>{voies[o.tour]} : voies;
                // La trace précédente de cette voie pâlit ; les plus vieilles ont disparu.
                o.traces.erase(std::remove_if(o.traces.begin(), o.traces.end(), [&](const TraceOscillo& t) {
                    return t.eclat < 1 && std::find(neuves.begin(), neuves.end(), t.voie) != neuves.end(); }), o.traces.end());
                for (TraceOscillo& t : o.traces) if (std::find(neuves.begin(), neuves.end(), t.voie) != neuves.end()) t.eclat = 0.4;
                for (int v : neuves) { TraceOscillo t; t.voie = v; o.traces.push_back(std::move(t)); }
            }
        }
        if (o.phase == 1) {
            const double x = o.tPhase / parDiv;
            const std::size_t actives = alterne ? 1 : voies.size();
            for (std::size_t q = 0; q < std::min(actives, o.traces.size()); ++q) noter(o.traces[o.traces.size() - 1 - q], x, ch);
            if (x >= 10) {
                o.phase = 2;
                o.tPhase = 0;
                o.creteBas = o.mini;
                o.creteHaut = o.maxi;
                o.bornes = false;
                if (alterne) ++o.tour;
            }
        }
    }
    for (int i = 0; i < 3; ++i) o.fVoie[i] = ch.f[i];
    if (o.xy && !o.traces.empty()) {                       // traînée d'environ deux secondes
        TraceOscillo& t = o.traces.back();
        const std::size_t garde = 1000;
        if (t.x.size() > garde)
            for (auto* x : {&t.x, &t.v1, &t.v2, &t.vd}) x->erase(x->begin(), x->end() - garde);
    }
}

} // namespace

double tensionVoie(const Circuit& c, const std::string& nom)
{
    const int k = rangDe(c, nom);
    return k >= 0 ? tensionDe(c, c.elems[k]) : 0.0;
}

double Oscillo::ordonnee(const TraceOscillo& t, std::size_t k) const
{
    double y = 0;
    switch (t.voie) {
    case 0:  y = deviation(0, t.v1[k]) + voie[0].position; break;
    case 1:  y = deviation(1, t.v2[k]) + voie[1].position; break;
    case 2:  y = deviation(0, t.v1[k]) + deviation(1, t.v2[k]) + voie[0].position + voie[1].position; break;
    case 3:  y = t.vd[k]; break;
    default: y = deviation(1, t.v2[k]) + voie[1].position; break;
    }
    return t.b && horizontal == Horizontal::Alt ? y + separation : y;
}

double Oscillo::abscisse(const TraceOscillo& t, std::size_t k) const
{
    if (t.voie == 4) return 5 + deviation(0, t.v1[k]) + positionX;
    const double x = t.x[k] + positionX;
    return fois10 ? 5 + (x - 5) * 10 : x;
}

void Oscillo::armer()
{
    mode = ModeDecl::Unique;
    arme = true;
    declenche = false;
    traces.clear();
    phase = 0;
    tPhase = 0;
    pretAMonter = false;
    attendre = 0;
}

void Oscillo::brancher(const Circuit& c)
{
    for (std::string* s : {&voie[0].source, &voie[1].source, &externe}) {
        if (s->empty() || *s == kSondeCalibration) continue;
        const int k = rangDe(c, *s);
        if (k < 0 || !mesurable(c.elems[k])) s->clear();
    }
}

void Oscillo::autoregler(const Circuit& c)
{
    Oscillo neuf;
    for (int k = 0; k < 2; ++k) { neuf.voie[k].source = voie[k].source; neuf.voie[k].sonde10 = voie[k].sonde10; }
    neuf.externe = externe;
    neuf.intensite = intensite;
    neuf.focus = focus;
    neuf.eclairage = eclairage;
    neuf.temps = temps;
    const bool deux = !voie[0].source.empty() && !voie[1].source.empty();
    neuf.voies = deux ? Voies::Deux : voie[0].source.empty() && !voie[1].source.empty() ? Voies::Seconde : Voies::Un;

    // Balayage : environ trois périodes du signal le plus lent.
    std::vector<double> ps = periodes(neuf, c);
    Chaine ch(neuf, c);
    double duree = 0.5;
    if (!ps.empty()) {
        const double T = *std::max_element(ps.begin(), ps.end());
        duree = T;
        while (neuf.tempsA > 0 && kTempsDiv[neuf.tempsA] < 0.25 * T) --neuf.tempsA;
        while (neuf.tempsA + 1 < (int)kTempsDiv.size() && kTempsDiv[neuf.tempsA + 1] >= 0.25 * T) ++neuf.tempsA;
    } else if (ch.bouge) {
        neuf.tempsA = 2;
    }
    neuf.tempsB = std::min(neuf.tempsA + 2, (int)kTempsDiv.size() - 1);
    Trois bas = ch.brut(), haut = bas;
    std::vector<Trois> lus{bas};
    for (int k = 0; k < 400 && (ch.bouge || !ps.empty()); ++k) {
        if (ch.bouge) avancer(ch.c, duree / 400);
        ch.t += duree / 400;
        const Trois v = ch.brut();
        lus.push_back(v);
        for (int i = 0; i < 3; ++i) { bas[i] = std::min(bas[i], v[i]); haut[i] = std::max(haut[i], v[i]); }
    }
    if (ps.empty() && ch.bouge) {                          // un oscillateur sans GBF : compter ses montées
        for (int i = 0; i < 2; ++i) {
            const double milieu = 0.5 * (bas[i] + haut[i]), h = 0.1 * (haut[i] - bas[i]);
            int montees = 0, premier = 0, dernierPassage = 0;
            bool pret = false;
            for (int k = 0; k < (int)lus.size() && haut[i] - bas[i] > 1e-3; ++k) {
                if (lus[k][i] < milieu - h) pret = true;
                if (pret && lus[k][i] > milieu + h) { if (!montees++) premier = k; dernierPassage = k; pret = false; }
            }
            if (montees < 2) continue;
            const double T = (dernierPassage - premier) * duree / 400 / (montees - 1);
            neuf.tempsA = 0;
            while (neuf.tempsA + 1 < (int)kTempsDiv.size() && kTempsDiv[neuf.tempsA + 1] >= 0.25 * T) ++neuf.tempsA;
            break;
        }
    }
    for (int i = 0; i < 2; ++i) {
        const double place = deux ? 1.8 : 3.6, pic = std::max(std::fabs(bas[i]), std::fabs(haut[i])) / (neuf.voie[i].sonde10 ? 10 : 1);
        int k = 0;
        while (k + 1 < (int)kVoltsDiv.size() && pic > place * kVoltsDiv[k]) ++k;
        neuf.voie[i].calibre = pic < 1e-6 ? 8 : k;
        if (deux) neuf.voie[i].position = i ? -2 : 2;
    }
    *this = std::move(neuf);
}

void Oscillo::suivre(const Circuit& c, double dt, bool touche, double budget)
{
    vivant = false;
    if (!marche) {
        traces.clear();
        aVif = false;
        arme = declenche = false;
        return;
    }
    tempsB = std::max(tempsB, tempsA);                     // B ne peut pas être plus lente que A
    temps += dt;
    const std::vector<double> ps = periodes(*this, c);
    const bool bouge = dependDuTemps(c) || !ps.empty();
    double T = 0;
    for (double p : ps) T = std::max(T, p);
    const bool lent = xy ? bouge && (ps.empty() || T > 0.2) : dureeA() >= kLent && horizontal == Horizontal::A && !fois10;

    // Réglages qui obligent à recommencer l'acquisition. Les autres (position, calibre
    // fin, intensité…) agissent sur la trace déjà là.
    char b[400];
    std::snprintf(b, sizeof b, "%d%d%d%d%d%d%d%d%d %d %d %g %g %g %g %g %d%d %d%d %d%d%d%d %g %g %g|", (int)voies, (int)partage, (int)horizontal, (int)mode,
                  (int)source, (int)couplage, fois10, xy, filtre, tempsA, tempsB, finT, retardB, retenue, niveau, niveauB, descente, descenteB,
                  (int)voie[0].couplage, (int)voie[1].couplage, voie[0].inverse, voie[1].inverse, voie[0].sonde10, voie[1].sonde10,
                  voltsDiv(0) / voie[0].fin, voltsDiv(1) / voie[1].fin, fois10 ? positionX : 0.0);
    const std::string nouvelle = b + voie[0].source + "|" + voie[1].source + "|" + externe;
    const bool regle = nouvelle != cle;
    if (regle) {
        cle = nouvelle;
        if (mode != ModeDecl::Unique) { traces.clear(); phase = 0; tPhase = 0; }
        bornes = false;
        creteBas = creteHaut = 0;
        for (Filtre& f : fDecl) f = {};
    }

    if (lent) {
        vivant = dt > 0 || regle;
        if (aVif && dt > 0) {
            temps -= dt;                                   // l'image va de temps − dt à temps
            defiler(*this, dt);
            temps += dt;
        }
        if (phase == 1 && bouge) vivant = true;
        attendre = 0;
    } else {
        attendre -= dt;
        // Signal constant, rien de touché : l'image ne change pas.
        const bool utile = touche || regle || traces.empty() || (bouge && attendre <= 0);
        if (mode == ModeDecl::Unique && !arme && !xy) { /* on garde l'image */ }
        else if (utile) {
            const auto t0 = std::chrono::steady_clock::now();
            acquerir(*this, c, touche && aVif, budget);
            const double cout = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            attendre = etabli ? std::max(0.3, 10 * cout) : std::max(0.06, 4 * cout);   // une image stable n'a pas à être refaite sans cesse
        }
        if (mode == ModeDecl::Normal && !declenche && !xy) traces.clear();
        vivant = bouge;
        // Entretenir les filtres de couplage entre deux acquisitions.
        Chaine ch(*this, c);
        const Trois v = ch.brut();
        for (int k = 0; k < 3; ++k) passer(fVoie[k], v[k], dt, 0, true);
    }
    vif = c;
    aVif = true;
    dernier = Chaine(*this, c).brut();
}

} // namespace croc
