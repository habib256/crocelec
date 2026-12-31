#include "Circuit.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <numeric>

namespace croc {

const char* nomKind(Kind k)
{
    switch (k) {
    case Kind::Fil:          return "Fil";
    case Kind::Pile:         return "Pile";
    case Kind::Interrupteur: return "Interrupteur";
    case Kind::Lampe:        return "Lampe";
    case Kind::Resistance:   return "Résistance";
    case Kind::Moteur:       return "Moteur";
    case Kind::Del:          return "DEL";
    case Kind::Voltmetre:    return "Voltmètre";
    case Kind::Amperemetre:  return "Ampèremètre";
    case Kind::Multimetre:   return "Multimètre";
    case Kind::Prise:        return "Prise secteur";
    case Kind::Fusible:      return "Fusible";
    case Kind::Materiau:     return "Matériau test";
    default:                 return "?";
    }
}

const char* prefixeKind(Kind k)
{
    switch (k) {
    case Kind::Fil:          return "f";
    case Kind::Pile:         return "G";
    case Kind::Interrupteur: return "K";
    case Kind::Lampe:        return "L";
    case Kind::Resistance:   return "R";
    case Kind::Moteur:       return "M";
    case Kind::Del:          return "D";
    case Kind::Voltmetre:    return "V";
    case Kind::Amperemetre:  return "A";
    case Kind::Multimetre:   return "MM";
    case Kind::Prise:        return "S";
    case Kind::Fusible:      return "F";
    case Kind::Materiau:     return "T";
    default:                 return "X";
    }
}

const char* aideKind(Kind k)
{
    switch (k) {
    case Kind::Fil:          return "Relie les dipôles. Conducteur : il laisse passer le courant.";
    case Kind::Pile:         return "Générateur : il fournit l'énergie électrique au circuit.";
    case Kind::Interrupteur: return "Ouvre ou ferme le circuit. Clique dessus pour le manœuvrer.";
    case Kind::Lampe:        return "Récepteur : convertit l'électricité en lumière et en chaleur.";
    case Kind::Resistance:   return "Conducteur ohmique : U = R x I. Il s'oppose au passage du courant.";
    case Kind::Moteur:       return "Récepteur : convertit l'électricité en mouvement.";
    case Kind::Del:          return "Diode électroluminescente : le courant ne passe que dans un sens.";
    case Kind::Voltmetre:    return "Mesure la tension. Il se branche EN DÉRIVATION, aux bornes du dipôle.";
    case Kind::Amperemetre:  return "Mesure l'intensité. Il se branche EN SÉRIE, dans la boucle.";
    case Kind::Multimetre:   return "Voltmètre, ampèremètre et ohmmètre en un seul appareil. Choisis les bornes et le calibre.";
    case Kind::Prise:        return "Prise du secteur, 230 V : DANGER DE MORT. Son disjoncteur coupe tout en cas de surintensité.";
    case Kind::Fusible:      return "Protège le circuit : il fond et ouvre la boucle si l'intensité dépasse sa valeur.";
    case Kind::Materiau:     return "Objet placé entre deux pinces : la lampe dit s'il est conducteur ou isolant.";
    default:                 return "";
    }
}

const char* nomComposant(Kind k, int variante)
{
    if (k == Kind::Interrupteur && variante == 1) return "Poussoir";
    if (k == Kind::Interrupteur && variante == 2) return "Poussoir à ouverture";
    if (k == Kind::Moteur) return variante == 1 ? "Moteur secteur" : "Moteur continu";
    return nomKind(k);
}

const char* aideComposant(Kind k, int variante)
{
    if (k == Kind::Interrupteur && variante == 1) return "Le courant passe tant qu'on appuie sur son bouton, comme une sonnette.";
    if (k == Kind::Interrupteur && variante == 2) return "Le courant est coupé tant qu'on appuie sur son bouton, comme la lampe du réfrigérateur.";
    if (k == Kind::Moteur) return variante == 1 ? "Moteur de ventilateur ou de perceuse : il lui faut le courant alternatif du secteur."
                                                : "Petit moteur à brancher sur une pile. Inverser la pile inverse son sens.";
    return aideKind(k);
}

namespace {

struct Materiau {
    const char* nom;
    double resistance;   // Ω, pour l'échantillon tenu entre les pinces
};

// Valeurs d'ordre de grandeur, choisies pour ce que l'élève observe avec une
// pile 4,5 V et une lampe 6 V : le cuivre allume franchement, la mine de
// graphite allume moins, l'eau salée laisse passer un courant trop faible
// pour que la lampe brille franchement (elle luit à peine), les isolants ne
// laissent rien passer.
const Materiau kMateriaux[] = {
    {"cuivre",     1e-3},
    {"graphite",   20.0},
    {"eau salée",  100.0},
    {"plastique",  1e13},
    {"bois sec",   1e11},
    {"verre",      1e14},
};

} // namespace

int nbMateriaux() { return (int)(sizeof kMateriaux / sizeof kMateriaux[0]); }

const char* nomMateriau(int index)
{
    if (index < 0 || index >= nbMateriaux()) index = 0;
    return kMateriaux[index].nom;
}

double resistanceMateriau(int index)
{
    if (index < 0 || index >= nbMateriaux()) index = 0;
    return kMateriaux[index].resistance;
}

bool estConducteur(int index) { return resistanceMateriau(index) < 1e6; }

void tourner(Elem& e)
{
    // Coordonnées doublées : le milieu d'un dipôle tombe souvent entre deux
    // points de grille. On tourne autour de ce milieu exact, (x, y) → (−y, x).
    const int cx2 = e.a.x + e.b.x, cy2 = e.a.y + e.b.y;
    auto quart = [&](Pt p) { return Pt{cx2 - (2 * p.y - cy2), cy2 + (2 * p.x - cx2)}; };
    Pt a2 = quart(e.a), b2 = quart(e.b);

    // Si dx + dy est impair, les extrémités tournées tombent au milieu des
    // cases : on les recale d'un demi-pas en diagonale. Le sens du recalage
    // alterne avec l'orientation du dipôle, si bien que les quatre recalages
    // d'un tour complet s'annulent et que le dipôle revient à sa place.
    const int dx = e.b.x - e.a.x, dy = e.b.y - e.a.y;
    if ((dx + dy) & 1) {
        const int nx = -dy, ny = dx;                  // direction après rotation
        int quadrant;
        if (nx > 0 && ny >= 0)       quadrant = 0;
        else if (nx <= 0 && ny > 0)  quadrant = 1;
        else if (nx < 0 && ny <= 0)  quadrant = 2;
        else                         quadrant = 3;
        const int s = (quadrant % 2 == 0) ? -1 : 1;
        a2.x += s; a2.y += s;
        b2.x += s; b2.y += s;
    }
    e.a = Pt{a2.x / 2, a2.y / 2};
    e.b = Pt{b2.x / 2, b2.y / 2};
}

Pt coudeDuFil(Pt a, Pt b)
{
    if (a.x == b.x || a.y == b.y) return b;
    return Pt{b.x, a.y};
}

int Circuit::ajouter(const Elem& e)
{
    Elem copie = e;
    if (copie.nom.empty()) copie.nom = nomDisponible(copie.kind);
    elems.push_back(copie);
    construireNetlist();
    return (int)elems.size() - 1;
}

void Circuit::supprimer(int index)
{
    if (index < 0 || index >= (int)elems.size()) return;
    elems.erase(elems.begin() + index);
    construireNetlist();
}

void Circuit::vider()
{
    elems.clear();
    construireNetlist();
}

std::string Circuit::nomDisponible(Kind k) const
{
    const std::string pref = prefixeKind(k);
    for (int n = 1; n < 1000; ++n) {
        std::string candidat = pref + std::to_string(n);
        bool pris = false;
        for (const Elem& e : elems)
            if (e.nom == candidat) { pris = true; break; }
        if (!pris) return candidat;
    }
    return pref;
}

void Circuit::construireNetlist()
{
    net = Netlist{};
    if (elems.empty()) return;

    // Union-find sur les points de grille : deux extrémités au même point,
    // c'est le même nœud ; un fil fusionne ses deux extrémités.
    struct Cmp {
        bool operator()(Pt l, Pt r) const {
            return (l.x != r.x) ? (l.x < r.x) : (l.y < r.y);
        }
    };
    std::map<Pt, int, Cmp> indexDuPoint;
    std::vector<Pt> points;

    auto idPoint = [&](Pt p) {
        auto it = indexDuPoint.find(p);
        if (it != indexDuPoint.end()) return it->second;
        int id = (int)points.size();
        points.push_back(p);
        indexDuPoint.emplace(p, id);
        return id;
    };

    for (Elem& e : elems) { idPoint(e.a); idPoint(e.b); }

    std::vector<int> parent(points.size());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> trouver = [&](int x) {
        while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; }
        return x;
    };
    auto unir = [&](int x, int y) {
        x = trouver(x); y = trouver(y);
        if (x != y) parent[y] = x;
    };

    // Seuls les fils fusionnent des points distincts : un fil est un morceau
    // de cuivre, pas un dipôle. Tous les autres gardent deux nœuds séparés,
    // même l'interrupteur fermé (le solveur lui donnera une résistance
    // négligeable) — c'est ce qui permet d'afficher le courant qui le traverse.
    for (const Elem& e : elems)
        if (e.kind == Kind::Fil) unir(idPoint(e.a), idPoint(e.b));

    // Jonction en T : une extrémité posée AU MILIEU d'un fil est reliée à ce
    // fil. Sans cela, un élève qui branche une dérivation sur un fil déjà
    // tendu obtient un circuit ouvert sans comprendre pourquoi — alors que sur
    // la paillasse, la pince crocodile mord bien le fil au milieu.
    for (const Elem& fil : elems) {
        if (fil.kind != Kind::Fil) continue;
        const int dx = fil.b.x - fil.a.x, dy = fil.b.y - fil.a.y;
        if (dx == 0 && dy == 0) continue;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const Pt p = points[i];
            if (p == fil.a || p == fil.b) continue;
            const int ex = p.x - fil.a.x, ey = p.y - fil.a.y;
            if (ex * dy - ey * dx != 0) continue;                 // pas aligné
            const int t = ex * dx + ey * dy;                      // projection
            if (t <= 0 || t >= dx * dx + dy * dy) continue;       // hors segment
            unir((int)i, idPoint(fil.a));
        }
    }

    // Numérotation compacte des nœuds.
    std::map<int, int> numero;
    for (std::size_t i = 0; i < points.size(); ++i) {
        int r = trouver((int)i);
        if (numero.find(r) == numero.end()) {
            int n = (int)numero.size();
            numero[r] = n;
            net.position.push_back(points[r]);
        }
    }
    net.nbNoeuds = (int)numero.size();
    net.degre.assign(net.nbNoeuds, 0);
    net.degreTotal.assign(net.nbNoeuds, 0);

    for (Elem& e : elems) {
        e.na = numero[trouver(idPoint(e.a))];
        e.nb = numero[trouver(idPoint(e.b))];
        net.degreTotal[e.na]++;
        net.degreTotal[e.nb]++;
        if (e.kind != Kind::Fil) {
            net.degre[e.na]++;
            net.degre[e.nb]++;
        }
    }

    // Le point représentatif d'un nœud sert au dessin : on préfère un point
    // où plusieurs fils se rejoignent réellement, sinon la pastille de nœud
    // apparaît à un endroit où l'élève ne voit aucune jonction.
    std::map<std::pair<int, int>, int> compteParPoint;
    for (const Elem& e : elems) {
        compteParPoint[{e.a.x, e.a.y}]++;
        compteParPoint[{e.b.x, e.b.y}]++;
    }
    std::vector<int> meilleur(net.nbNoeuds, 0);
    for (const auto& kv : indexDuPoint) {
        int n = numero[trouver(kv.second)];
        int c = compteParPoint[{kv.first.x, kv.first.y}];
        if (c > meilleur[n]) {
            meilleur[n] = c;
            net.position[n] = kv.first;
        }
    }

    trouverCircuits();
}

bool estVoltmetre(const Elem& e)
{
    return e.kind == Kind::Voltmetre ||
           (e.kind == Kind::Multimetre && e.borne == BorneMultimetre::VOhm && e.mode != ModeMultimetre::Intensite);
}

bool estAmperemetre(const Elem& e)
{
    return e.kind == Kind::Amperemetre || (e.kind == Kind::Multimetre && !estVoltmetre(e));
}

// Range chaque dipôle dans son circuit fermé. Deux dipôles sont dans le même
// quand une boucle passe par les deux (composantes biconnexes, algorithme de
// Tarjan) : un montage posé à côté ou un composant en l'air n'y changent rien.
void Circuit::trouverCircuits()
{
    net.nbCircuits = 0;
    net.derivation.assign(net.nbNoeuds, 0);
    std::vector<std::vector<int>> voisins(net.nbNoeuds);
    for (int k = 0; k < (int)elems.size(); ++k) {
        Elem& e = elems[k];
        e.circuit = -1;
        if (e.kind == Kind::Fil || estVoltmetre(e) || e.na == e.nb) continue;
        voisins[e.na].push_back(k);
        voisins[e.nb].push_back(k);
    }

    std::vector<int> ordre(net.nbNoeuds, 0), bas(net.nbNoeuds, 0), pile;
    std::vector<char> vu(elems.size(), 0);
    int horloge = 0;
    std::function<void(int)> visiter = [&](int n) {
        ordre[n] = bas[n] = ++horloge;
        for (int k : voisins[n]) {
            if (vu[k]) continue;
            vu[k] = 1;
            pile.push_back(k);
            const int m = (elems[k].na == n) ? elems[k].nb : elems[k].na;
            if (ordre[m]) { bas[n] = std::min(bas[n], ordre[m]); continue; }
            visiter(m);
            bas[n] = std::min(bas[n], bas[m]);
            if (bas[m] < ordre[n]) continue;
            // Tout ce qui est empilé depuis k forme un bloc. Un seul dipôle :
            // aucune boucle ne passe par lui.
            const std::size_t debut = std::find(pile.begin(), pile.end(), k) - pile.begin();
            if (pile.size() - debut > 1) {
                std::vector<int> branches(net.nbNoeuds, 0);
                for (std::size_t p = debut; p < pile.size(); ++p) {
                    Elem& e = elems[pile[p]];
                    e.circuit = net.nbCircuits;
                    if (++branches[e.na] >= 3) net.derivation[e.na] = 1;
                    if (++branches[e.nb] >= 3) net.derivation[e.nb] = 1;
                }
                ++net.nbCircuits;
            }
            pile.resize(debut);
        }
    };
    for (int n = 0; n < net.nbNoeuds; ++n)
        if (!ordre[n]) visiter(n);
}

bool Circuit::estNoeudDeDerivation(int noeud) const
{
    return noeud >= 0 && noeud < net.nbNoeuds && net.derivation[noeud];
}

bool Circuit::estJonction(int noeud) const
{
    return noeud >= 0 && noeud < net.nbNoeuds && net.degre[noeud] >= 3;
}

int Circuit::nbNoeudsDeDerivation() const
{
    int n = 0;
    for (int i = 0; i < net.nbNoeuds; ++i)
        if (estNoeudDeDerivation(i)) ++n;
    return n;
}

bool Circuit::estEnSerie() const { return nbNoeudsDeDerivation() == 0; }

std::vector<std::vector<int>> Circuit::groupesParalleles() const
{
    std::map<std::pair<int, int>, std::vector<int>> parPaire;
    for (std::size_t i = 0; i < elems.size(); ++i) {
        const Elem& e = elems[i];
        if (e.circuit < 0) continue;          // fil, voltmètre, composant hors circuit
        parPaire[{std::min(e.na, e.nb), std::max(e.na, e.nb)}].push_back((int)i);
    }
    std::vector<std::vector<int>> groupes;
    for (auto& kv : parPaire)
        if (kv.second.size() >= 2) groupes.push_back(kv.second);
    return groupes;
}

// ── Gestes d'édition ─────────────────────────────────────────────────────

namespace {

// p est-il sur le segment [a, b], extrémités exclues ?
bool dansLeSegment(Pt p, Pt a, Pt b)
{
    if (p == a || p == b) return false;
    const int dx = b.x - a.x, dy = b.y - a.y, ex = p.x - a.x, ey = p.y - a.y;
    if (ex * dy - ey * dx != 0) return false;
    const int t = ex * dx + ey * dy;
    return t > 0 && t < dx * dx + dy * dy;
}

bool auMilieuDUnFil(const Circuit& c, Pt p, int sauf = -1)
{
    for (int k = 0; k < (int)c.elems.size(); ++k)
        if (k != sauf && c.elems[k].kind == Kind::Fil && dansLeSegment(p, c.elems[k].a, c.elems[k].b)) return true;
    return false;
}

// Une extrémité est-elle branchée au milieu de ce fil ? (hors dipôle `sauf`)
bool porteUneJonction(const Circuit& c, const Elem& fil, int sauf)
{
    for (int k = 0; k < (int)c.elems.size(); ++k)
        if (k != sauf && (dansLeSegment(c.elems[k].a, fil.a, fil.b) || dansLeSegment(c.elems[k].b, fil.a, fil.b)))
            return true;
    return false;
}

std::vector<int> branchesEn(const Circuit& c, Pt p, int sauf1, int sauf2 = -1)
{
    std::vector<int> v;
    for (int k = 0; k < (int)c.elems.size(); ++k)
        if (k != sauf1 && k != sauf2 && (c.elems[k].a == p || c.elems[k].b == p)) v.push_back(k);
    return v;
}

void tendreFil(Circuit& c, Pt a, Pt b)
{
    if (a == b) return;
    Elem f;
    f.kind = Kind::Fil;
    const Pt coude = coudeDuFil(a, b);
    if (coude != b) { f.a = a; f.b = coude; f.nom.clear(); c.ajouter(f); a = coude; }
    f.a = a; f.b = b; f.nom.clear();
    c.ajouter(f);
}

// La borne du dipôle `index` passe de `avant` à `apres` : ses fils suivent.
void suivre(Circuit& c, int index, Pt avant, Pt apres)
{
    const std::vector<int> v = branchesEn(c, avant, index);
    const bool surUnFil = auMilieuDUnFil(c, avant, index);
    if (v.empty() && !surUnFil) return;                       // borne en l'air

    // Plusieurs branches ici : elles ne bougent pas, un fil comble l'écart.
    if (v.size() != 1 || surUnFil || c.elems[v[0]].kind != Kind::Fil ||
        porteUneJonction(c, c.elems[v[0]], index)) {
        tendreFil(c, avant, apres);
        return;
    }

    Elem& fil = c.elems[v[0]];
    const bool parA = (fil.a == avant);
    const Pt loin = parA ? fil.b : fil.a;
    auto fixer = [parA](Elem& f, Pt proche, Pt autre) { (parA ? f.a : f.b) = proche; (parA ? f.b : f.a) = autre; };

    if (apres.x == loin.x || apres.y == loin.y) { fixer(fil, apres, loin); return; }

    const bool vertical = (avant.x == loin.x);
    // Au coude suivant, un seul fil perpendiculaire : on fait coulisser le
    // coude, le montage garde sa forme rectangulaire.
    const std::vector<int> w = branchesEn(c, loin, v[0], index);
    const bool moiAussi = (c.elems[index].a == loin || c.elems[index].b == loin);
    if (w.size() == 1 && !moiAussi && c.elems[w[0]].kind == Kind::Fil && !auMilieuDUnFil(c, loin, index) &&
        !porteUneJonction(c, c.elems[w[0]], index)) {
        Elem& suite = c.elems[w[0]];
        const Pt bout = (suite.a == loin) ? suite.b : suite.a;
        if (vertical ? (bout.y == loin.y) : (bout.x == loin.x)) {
            const Pt coude = vertical ? Pt{apres.x, loin.y} : Pt{loin.x, apres.y};
            (suite.a == loin ? suite.a : suite.b) = coude;
            fixer(fil, apres, coude);
            return;
        }
    }
    // Sinon le fil garde sa direction, et un second rejoint la borne.
    const Pt coude = vertical ? Pt{loin.x, apres.y} : Pt{apres.x, loin.y};
    fixer(fil, coude, loin);
    tendreFil(c, coude, apres);
}

} // namespace

int deplacer(Circuit& c, int index, int dx, int dy)
{
    if (index < 0 || index >= (int)c.elems.size() || (dx == 0 && dy == 0)) return index;
    const Pt a = c.elems[index].a, b = c.elems[index].b;
    const Pt a2{a.x + dx, a.y + dy}, b2{b.x + dx, b.y + dy};
    c.elems[index].a = a2;
    c.elems[index].b = b2;
    suivre(c, index, a, a2);
    suivre(c, index, b, b2);
    // Les fils réduits à un point ont fini leur travail.
    for (int k = (int)c.elems.size() - 1; k >= 0; --k) {
        const Elem& e = c.elems[k];
        if (k == index || e.kind != Kind::Fil || e.a != e.b) continue;
        c.elems.erase(c.elems.begin() + k);
        if (k < index) --index;
    }
    c.construireNetlist();
    return index;
}

int poser(Circuit& c, const Elem& e)
{
    if (e.kind != Kind::Fil) {
        for (int k = 0; k < (int)c.elems.size(); ++k) {
            const Elem fil = c.elems[k];
            if (fil.kind != Kind::Fil) continue;
            auto dessus = [&](Pt p) { return p == fil.a || p == fil.b || dansLeSegment(p, fil.a, fil.b); };
            if (!dessus(e.a) || !dessus(e.b)) continue;
            bool gene = false;      // une branche part du morceau à retirer
            for (const Elem& autre : c.elems)
                if (dansLeSegment(autre.a, e.a, e.b) || dansLeSegment(autre.b, e.a, e.b)) gene = true;
            if (gene) continue;
            auto d2 = [&](Pt p) { return (p.x - fil.a.x) * (p.x - fil.a.x) + (p.y - fil.a.y) * (p.y - fil.a.y); };
            const Pt pres = d2(e.a) < d2(e.b) ? e.a : e.b, loin = d2(e.a) < d2(e.b) ? e.b : e.a;
            c.supprimer(k);
            tendreFil(c, fil.a, pres);
            tendreFil(c, loin, fil.b);
            break;
        }
    }
    return c.ajouter(e);
}

std::vector<Pt> extremitesLibres(const Circuit& c)
{
    std::vector<Pt> v;
    for (int k = 0; k < (int)c.elems.size(); ++k)
        for (Pt p : {c.elems[k].a, c.elems[k].b})
            if (branchesEn(c, p, k).empty() && !auMilieuDUnFil(c, p)) v.push_back(p);
    return v;
}

bool enSerieAvecUnRecepteur(const Circuit& c, int index)
{
    const Elem& appareil = c.elems[index];
    if (appareil.na < 0 || appareil.na == appareil.nb) return false;
    // On va d'une borne à l'autre sans passer par l'appareil. Un récepteur
    // hors de tout circuit fermé est sur tous les chemins possibles : c'est
    // donc l'appareil qui occupe la place du fil manquant.
    std::vector<int> venu(c.net.nbNoeuds, -1), file{appareil.na};
    std::vector<char> vu(c.net.nbNoeuds, 0);
    vu[appareil.na] = 1;
    for (std::size_t t = 0; t < file.size(); ++t)
        for (int k = 0; k < (int)c.elems.size(); ++k) {
            const Elem& e = c.elems[k];
            if (e.kind == Kind::Fil || estVoltmetre(e) || (e.na != file[t] && e.nb != file[t])) continue;
            const int m = (e.na == file[t]) ? e.nb : e.na;
            if (vu[m]) continue;
            vu[m] = 1;
            venu[m] = k;
            file.push_back(m);
        }
    if (!vu[appareil.nb]) return false;
    for (int n = appareil.nb; n != appareil.na;) {
        const Elem& e = c.elems[venu[n]];
        if (e.circuit < 0 && estRecepteur(e.kind)) return true;
        n = (e.na == n) ? e.nb : e.na;
    }
    return false;
}

std::vector<char> surSecteur(const Circuit& c)
{
    // Un même montage peut mêler les deux : on raisonne par îlot relié.
    const int nb = c.net.nbNoeuds;
    std::vector<int> ilot(nb);
    for (int k = 0; k < nb; ++k) ilot[k] = k;
    auto racine = [&](int x) {
        while (ilot[x] != x) x = ilot[x] = ilot[ilot[x]];
        return x;
    };
    for (const Elem& e : c.elems)
        if (e.na >= 0 && e.nb >= 0) ilot[racine(e.na)] = racine(e.nb);
    std::vector<char> prise(nb, 0), pile(nb, 0), rendu;
    for (const Elem& e : c.elems) {
        if (e.na < 0) continue;
        if (e.kind == Kind::Prise) prise[racine(e.na)] = 1;
        if (e.kind == Kind::Pile)  pile[racine(e.na)] = 1;
    }
    for (const Elem& e : c.elems)
        rendu.push_back(e.na >= 0 && prise[racine(e.na)] && !pile[racine(e.na)]);
    return rendu;
}

} // namespace croc
