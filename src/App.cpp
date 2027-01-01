// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "App.h"

#include "Ckt.h"
#include "Format.h"
#include "Serialize.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace croc {

void App::note(const std::string& message)
{
    if (!journal.empty() && journal.back() == message) return; // pas de rabâchage
    journal.push_back(message);
    while (journal.size() > 200) journal.pop_front();
}

void App::memoriser() { memoriser(circuit); }

void App::memoriser(const Circuit& avant)
{
    historique.push_back(avant);
    if (historique.size() > 50) historique.erase(historique.begin());
    refaits.clear();
}

void App::annuler()
{
    if (historique.empty()) return;
    refaits.push_back(circuit);
    garderEtats(circuit, historique.back());
    circuit = historique.back();
    historique.pop_back();
    selection = -1;
    lacher();
    recalculer();
}

void App::refaire()
{
    if (refaits.empty()) return;
    historique.push_back(circuit);
    garderEtats(circuit, refaits.back());
    circuit = refaits.back();
    refaits.pop_back();
    selection = -1;
    lacher();
    recalculer();
}

// Un seul conseil à la fois, le premier obstacle rencontré : une liste
// d'erreurs ne se lit pas. On décrit le geste, jamais la réponse du cours.
std::string App::conseil() const
{
    if (enMain != Kind::COUNT)
        return std::string(nomComposant(enMain, enMainVariante)) + " : clique sur le plan de travail pour le poser. R pour tourner, Échap pour abandonner.";
    if (trace && bobine) return "Clique l'extrémité à relier. Échap pour abandonner le fil.";
    if (outil == Outil::Gomme) return "Clique ce que tu veux effacer ; un composant grillé est d'abord réparé. Reclique le crocodile pour le reposer.";
    if (circuit.elems.empty()) return "Glisse une pile depuis la barre du haut pour commencer.";

    bool generateur = false, recepteur = false;
    const Elem* detruit = nullptr;
    const Elem* ouvert = nullptr;
    for (const Elem& e : circuit.elems) {
        if (estGenerateur(e.kind)) generateur = true;
        if (e.kind == Kind::Lampe || e.kind == Kind::Moteur || estRecepteur(e.kind) ||
            e.kind == Kind::Condensateur || e.kind == Kind::Bobine)
            recepteur = true;
        // Chargé, un condensateur n'a plus besoin de pile.
        if (e.kind == Kind::Condensateur && std::fabs(e.uC) > 0.01) generateur = true;
        if (e.grillee && !detruit) detruit = &e;
        if (e.kind == Kind::Interrupteur && !e.ferme && !ouvert && variante(e) != 2) ouvert = &e;
    }
    if (diag.courtCircuit) return "Court-circuit : un fil relie directement les deux bornes du générateur.";
    if (!diag.branchement.empty()) return diag.branchement;
    if (detruit) return detruit->nom + " ne fonctionne plus : clique dessus avec le crocodile pour le réparer.";
    if (diag.instable) return "Ce montage n'a pas d'état stable : une sortie revient sur sa propre entrée et la contredit.";
    const bool elec = electronique(circuit);
    if (!generateur && !elec) return "Il manque une pile pour faire circuler le courant.";
    if (!recepteur && !elec) return "Ajoute une lampe ou un autre récepteur.";
    const int libres = (int)extremitesLibres(circuit).size();
    if (libres == 1) return "Il reste une borne à relier (rond rouge) : clique dessus pour dérouler un fil.";
    if (libres > 1) return "Il reste " + std::to_string(libres) + " bornes à relier (ronds rouges) : clique l'une, puis l'autre.";
    // Condensateur chargé : le courant s'arrête, circuit fermé ou non.
    if (!elec && !diag.boucleFermee && ouvert && courbe.empty())
        return estPoussoir(*ouvert) ? "Le circuit est ouvert : garde le bouton de " + ouvert->nom + " appuyé pour le fermer."
                                    : "Le circuit est ouvert : clique le bouton de " + ouvert->nom + " pour le fermer.";
    const std::vector<char> secteur = surSecteur(circuit);
    for (size_t k = 0; k < circuit.elems.size(); ++k) {
        const Elem& e = circuit.elems[k];
        if (!moteurInadapte(e, secteur[k])) continue;
        return e.nom + (secteur[k] ? " vibre sans tourner : c'est un moteur à courant continu, branché sur le secteur."
                                   : " ne tourne pas : c'est un moteur pour le secteur, branché sur une pile.");
    }
    return "";
}

int App::indiceSuivi()
{
    const int n = (int)circuit.elems.size();
    if (selection >= 0 && selection < n && estRecepteur(circuit.elems[selection].kind)) {
        dipoleSuivi = circuit.elems[selection].nom;
        return selection;
    }
    int premier = -1;
    for (int k = 0; k < n; ++k) {
        if (!estRecepteur(circuit.elems[k].kind)) continue;
        if (circuit.elems[k].nom == dipoleSuivi) return k;
        if (premier < 0) premier = k;
    }
    return premier;
}

void App::relever()
{
    const int suivi = indiceSuivi();
    if (suivi < 0) {
        note("Rien à relever : le montage n'a ni lampe, ni résistance, ni autre récepteur.");
        return;
    }
    const Elem& e = circuit.elems[suivi];
    Releve r;
    r.dipole = e.nom;
    r.u = std::fabs(e.u);
    r.i = std::fabs(e.i);
    r.r = (e.rEff > 0 && e.rEff < 1e6) ? e.rEff : 0.0;
    r.p = std::fabs(e.p);
    releves.push_back(r);
    note("Relevé n°" + std::to_string(releves.size()) + " sur " + e.nom + " : U = " +
         fmtTension(r.u) + ", I = " + fmtIntensite(r.i));
}

void App::prendre(Kind k, bool vertical, int variante)
{
    lacher();
    outil = Outil::Selection;
    selection = -1;
    enMain = k;
    enMainVariante = variante;
    enMainVertical = vertical;
}

void App::lacher()
{
    enMain = Kind::COUNT;
    trace = bobine = false;
}

void App::nouveau()
{
    memoriser();
    lacher();
    circuit.vider();
    selection = -1;
    fichierCourant.clear();
    note("Nouveau montage.");
    recalculer();
}

bool App::ouvrirOctets(const std::string& octets, const std::string& nom)
{
    std::string erreur, remarque;
    Circuit neuf;
    if (!depuisOctets(neuf, octets, erreur, remarque)) {
        avis = "Ouverture impossible : " + erreur + ".";
        note(avis);
        return false;
    }
    memoriser();
    circuit = neuf;
    fichierCourant = nom;
    selection = -1;
    ajusterVue = true;
    note("Montage ouvert : " + nom);
    if (!remarque.empty()) { note(remarque); avis = remarque; }
    montageOuvert();
    if (estCkt(octets)) {
        // Comme dans l'original : les valeurs sur le schéma, pas les noms. Ses sondes
        // deviennent les voies de l'oscilloscope.
        reglages.afficherNoms = false;
        voieA = voieB = "";
        for (const Elem& e : circuit.elems) {
            if (e.kind != Kind::Point) continue;
            if (voieA.empty()) voieA = e.nom;
            else if (voieB.empty()) voieB = e.nom;
        }
        // Balayage : quelques périodes du signal, ou 2 s pour une minuterie.
        balayage = 0.2;
        for (const Elem& e : circuit.elems) {
            if (e.kind != Kind::Gbf || e.valeur2 <= 0) continue;
            const double voulu = std::clamp(0.3 / e.valeur2, 1e-5, 1.0), dix = std::pow(10.0, std::floor(std::log10(voulu)));
            balayage = (voulu < 1.5 * dix ? 1 : voulu < 3.5 * dix ? 2 : 5) * dix;
            break;
        }
        sensA = sensB = 5.0;
        panneauDemande = voieA.empty() ? "Mesures" : "Oscilloscope";
        if (std::any_of(circuit.elems.begin(), circuit.elems.end(), glisse)) panneauDemande = "Courbe";
    }
    recalculer();
    return true;
}

void App::supprimerSelection()
{
    if (selection < 0 || selection >= (int)circuit.elems.size()) return;
    memoriser();
    circuit.supprimer(selection);
    selection = -1;
    recalculer();
}

void App::mordre(int index)
{
    if (index < 0 || index >= (int)circuit.elems.size()) return;
    // Rien n'a changé depuis une réparation qui n'a pas tenu : recommencer ne
    // servirait à rien, et le composant ne pourrait plus jamais être effacé.
    if (!circuit.elems[index].grillee || versTexte(circuit) == rechute) {
        selection = index;
        supprimerSelection();
        return;
    }
    memoriser();
    const std::string nom = circuit.elems[index].nom;
    circuit.elems[index].grillee = false;
    selection = -1;
    recalculer();
    if (circuit.elems[index].grillee) {
        rechute = versTexte(circuit);
        note(nom + " réparé, mais aussitôt hors d'usage : change le circuit, ou reclique pour l'effacer.");
    } else {
        note(nom + " est réparé. Reclique dessus pour l'effacer.");
    }
}

void App::copier()
{
    if (selection < 0 || selection >= (int)circuit.elems.size()) return;
    pressePapier.assign(1, circuit.elems[selection]);
}

void App::coller()
{
    if (pressePapier.empty()) return;
    memoriser();
    for (Elem& e : pressePapier) {
        // Décalé, sinon la copie serait branchée exactement sur l'original.
        e.a.x += 2; e.a.y += 2;
        e.b.x += 2; e.b.y += 2;
        e.uC = e.iL = e.phase = 0;
        e.nom.clear();                       // la pose lui donne un nom libre
        selection = circuit.ajouter(e);
    }
    recalculer();
}

void App::tournerSelection()
{
    if (selection < 0 || selection >= (int)circuit.elems.size()) return;
    memoriser();
    Elem& e = circuit.elems[selection];
    const Pt c1 = e.coin1, c2 = e.coin2;
    tourner(e);
    if (e.kind == Kind::Boitier) recentrer(e, c1, c2, circuit.finesse);
    recalculer();
}

void App::avancerCompteur(double dtReel)
{
    if (!compteurEnMarche || pause) return;
    const double dt = dtReel * acceleration;
    compteurSecondes += dt;
    compteurJoules   += energieJoules(std::max(0.0, puissanceFournie(circuit)), dt);
}

void App::tournerMoteurs(double dtReel)
{
    const std::vector<char> secteur = surSecteur(circuit);
    moteurTourne = false;
    for (size_t k = 0; k < circuit.elems.size(); ++k) {
        Elem& e = circuit.elems[k];
        if (e.kind != Kind::Moteur) continue;
        const double vitesse = vitesseMoteur(e, secteur[k]);
        if (secteur[k] && moteurInadapte(e, true)) {       // il change de sens sans arrêt : il vibre
            moteurTourne = true;
            e.angle = 0.14 * std::sin(tempsAnim * 45.0);
            continue;
        }
        if (vitesse == 0.0) { e.angle = 0.0; continue; }   // à l'arrêt, le M se lit droit
        moteurTourne = true;
        if (!pause) e.angle = std::fmod(e.angle + vitesse * dtReel * 6.283185307, 6.283185307);
    }
}

std::string App::signatureMontage() const
{
    std::string s;
    char b[200];
    for (const Elem& e : circuit.elems) {
        std::snprintf(b, sizeof b, "%d %d %d %d %d %.9g %.9g %.9g %d%d;", (int)e.kind, e.a.x, e.a.y, e.b.x, e.b.y, e.valeur, e.valeur2, e.calibre, e.ferme, e.grillee);
        s += b + e.nom;
    }
    return s;
}

void App::recalculer()
{
    diag = resoudre(circuit);
    for (const std::string& m : diag.messages) note(m);
    noterCourbe(0.0);
}

} // namespace croc
