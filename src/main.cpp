// main.cpp — fenêtre, boucle principale et DockSpace.
//
// Dear ImGui branche docking : les panneaux de CrocElec forment une
// disposition persistante (Schéma, Propriétés, Mesures, Lois,
// Journal, Bibliothèque) au lieu d'une pile de fenêtres flottantes.
//
// Le multi-viewport de la branche docking est volontairement laissé OFF :
// il n'apporte rien en classe (un seul écran, souvent vidéoprojeté) et il
// n'existe pas dans la future version WebAssembly, cible Galaxy Tab 4.
#include "App.h"
#include "Son.h"
#include "Format.h"
#include "Serialize.h"

#ifdef __EMSCRIPTEN__
#include "PoliceWeb.h"
#include "Web.h"
#include <emscripten.h>
#endif

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#endif
#include <GLFW/glfw3.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>

namespace {

void erreurGlfw(int code, const char* description)
{
    std::fprintf(stderr, "GLFW %d : %s\n", code, description);
}

// Cherche une police système capable de dessiner les accents ET le symbole Ω.
// À défaut, on garde la police intégrée d'ImGui et l'ohm s'écrit « ohm » :
// mieux vaut un mot lisible qu'un carré vide au tableau.
bool chargerPolice(ImGuiIO& io)
{
#ifdef __EMSCRIPTEN__
    // Pas de police système dans un navigateur : on embarque la nôtre.
    if (!io.Fonts->AddFontFromMemoryCompressedTTF(policeWeb_compressed_data,
                                                  policeWeb_compressed_size, 17.0f))
        return false;
    croc::kOhm = "\xCE\xA9"; // Ω en UTF-8
    return true;
#else
    const char* candidats[] = {
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/Library/Fonts/Arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
    };
    for (const char* chemin : candidats) {
        if (FILE* f = std::fopen(chemin, "rb")) {
            std::fclose(f);
            if (io.Fonts->AddFontFromFileTTF(chemin, 17.0f)) {
                croc::kOhm = "\xCE\xA9"; // Ω en UTF-8
                return true;
            }
        }
    }
    return false;
#endif
}

// Écrit le montage sur le disque, ou le fait télécharger sur le web.
// « C:\\…\\PONT.CKT » → « PONT ». Un montage de Crocodile Clips s'enregistre en .croc :
// l'original n'est jamais remplacé.
bool finitPar(const std::string& s, const char* fin)
{
    const std::size_t n = std::strlen(fin);
    if (s.size() < n) return false;
    for (std::size_t k = 0; k < n; ++k)
        if (std::tolower((unsigned char)s[s.size() - n + k]) != fin[k]) return false;
    return true;
}
std::string sansExtension(const std::string& s)
{
    return finitPar(s, ".croc") ? s.substr(0, s.size() - 5) : finitPar(s, ".ckt") ? s.substr(0, s.size() - 4) : s;
}

#ifndef __EMSCRIPTEN__
bool lireFichier(const std::string& chemin, std::string& octets)
{
    std::ifstream f(chemin, std::ios::binary);
    if (!f) return false;
    std::ostringstream t;
    t << f.rdbuf();
    octets = t.str();
    return true;
}
std::string fichierDepose;       // glissé sur la fenêtre, ou donné au lancement
#endif

void sauver(croc::App& app, const std::string& chemin)
{
#ifdef __EMSCRIPTEN__
    croc::web::telecharger(chemin, croc::versTexte(app.circuit), "application/octet-stream");
    app.fichierCourant = chemin;
    app.note("Montage téléchargé : " + chemin);
#else
    std::string erreur;
    if (croc::enregistrer(app.circuit, chemin, erreur)) {
        app.fichierCourant = chemin;
        app.note("Montage enregistré dans " + chemin);
    } else {
        app.note("Échec de l'enregistrement : " + erreur);
    }
#endif
}

// Le plan de travail occupe toute la largeur, sans onglet ; les panneaux du
// cours se partagent le volet du bas, à la place de l'oscillogramme de
// Crocodile Clips. On remonte ou on descend la barre horizontale à volonté.
//
// Écran en hauteur (tablette tenue debout) : un seul volet, une rangée
// d'onglets. Côte à côte, les panneaux seraient trop étroits pour leurs tableaux.
bool enHauteur()
{
    const ImVec2 t = ImGui::GetMainViewport()->WorkSize;
    return t.x < t.y;
}

void construireDisposition(ImGuiID dockspace, bool simple, bool lycee)
{
    ImGui::DockBuilderRemoveNode(dockspace);
    ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace, ImGui::GetMainViewport()->WorkSize);

    ImGuiID centre = dockspace;
    const ImGuiID bas = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, lycee ? 0.45f : simple ? 0.30f : 0.38f, nullptr, &centre);
    ImGuiID basDroite = bas, basGauche = bas;
    if (!enHauteur()) basGauche = ImGui::DockBuilderSplitNode(bas, ImGuiDir_Left, 0.5f, nullptr, &basDroite);

    ImGui::DockBuilderDockWindow("Schéma", centre);
    if (ImGuiDockNode* n = ImGui::DockBuilderGetNode(centre))
        n->SetLocalFlags(n->LocalFlags | ImGuiDockNodeFlags_NoTabBar);
    for (const char* nom : {"Bibliothèque", "Propriétés", "Relevés", "Journal"})
        ImGui::DockBuilderDockWindow(nom, basGauche);
    for (const char* nom : {"Lois", "Mesures", "Multimètre", "Graphique", "Énergie", "Oscilloscope", "Tracé", "Courbe"})
        ImGui::DockBuilderDockWindow(nom, basDroite);
    ImGui::DockBuilderFinish(dockspace);
}

// Les panneaux du menu Fenêtre.
struct Panneau {
    const char* nom;
    void (*dessine)(croc::App&);
    bool simple;       // existe aussi en mode simple
    bool visible;
    bool lycee = false;   // seulement en mode Lycée

    bool existe(const croc::Reglages& r) const { return (simple || !r.modeSimple) && (!lycee || r.lycee); }
};

Panneau panneaux[] = {
    {"Bibliothèque", croc::panneauBibliotheque, true,  true},
    {"Propriétés",   croc::panneauProprietes,   true,  false},   // un clic sur la valeur suffit
    {"Lois",         croc::panneauLois,         true,  true},
    {"Mesures",      croc::panneauMesures,      true,  true},
    {"Multimètre",   croc::panneauMultimetre,   false, true},
    {"Relevés",      croc::panneauReleves,      false, true},
    {"Graphique",    croc::panneauGraphique,    false, true},
    {"Énergie",      croc::panneauEnergie,      false, true},
    {"Journal",      croc::panneauJournal,      false, true},
    {"Courbe",       croc::panneauCourbe,       true,  true, true},
    {"Oscilloscope", croc::panneauOscilloscope, true,  true, true},
    {"Tracé",        croc::panneauTrace,        true,  true, true},
};

// Écrit le schéma en image, à partir d'un nom sans extension.
void exporterImage(croc::App& app, const std::string& base, bool png)
{
    const std::string chemin = base + (png ? ".png" : ".svg");
    const std::string contenu = png ? croc::schemaPng(app) : croc::schemaSvg(app);
#ifdef __EMSCRIPTEN__
    croc::web::telechargerOctets(chemin, contenu, png ? "image/png" : "image/svg+xml");
    app.note("Schéma téléchargé : " + chemin);
#else
    FILE* f = std::fopen(chemin.c_str(), "wb");
    bool ecrit = f && std::fwrite(contenu.data(), 1, contenu.size(), f) == contenu.size();
    if (f) ecrit = std::fclose(f) == 0 && ecrit;
    app.note(ecrit ? "Schéma exporté dans " + chemin : "Export impossible vers " + chemin);
#endif
}

void contenuAide()
{
    const char* lignes[][2] = {
        {"Poser un composant", "Clique sa famille dans la barre, puis glisse-le sur le plan de travail."},
        {"Relier",             "Clique l'extrémité d'un composant : le fil se déroule. Clique l'autre extrémité."},
        {"Effacer",            "Clique le crocodile, puis ce que tu veux effacer. Échap pour le reposer."},
        {"Changer une valeur", "Clique la valeur écrite à côté du composant."},
        {"Interrupteur",       "Clique le bouton dessiné sous l'interrupteur."},
        {"Poussoir",           "Garde son bouton rouge appuyé : il revient quand tu le lâches."},
        {"Insérer",            "Lâche un composant sur un fil : il se branche en série."},
        {"Déplacer",           "Glisse un composant : ses fils le suivent."},
        {"Mesurer",            "Laisse le pointeur sur un composant : une bulle verte donne U et I."},
        {"Réparer",            "Clique avec le crocodile un composant grillé : il le répare. Le coup suivant l'efface."},
        {"Exporter",           "Fichier > Exporter une image : le schéma en PNG ou en SVG, pour un cours."},
        {"Tourner",            "Touche R. Clic droit ou appui long sur un composant : toutes les actions."},
        {"Se déplacer",        "Molette ou deux doigts pour zoomer, glisser dans le vide pour déplacer la vue."},
    };
    if (ImGui::BeginTable("aide", 2, ImGuiTableFlags_SizingFixedFit)) {
        for (const auto& l : lignes) {
            ImGui::TableNextColumn(); ImGui::TextUnformatted(l[0]);
            ImGui::TableNextColumn(); ImGui::TextDisabled("%s", l[1]);
        }
        ImGui::EndTable();
    }
}

// Le mode simple agrandit tout le texte : lisible pour un élève au fond de
// la salle, et cohérent avec les cibles tactiles du cahier des charges.
void appliquerEchelleDuMode(bool simple)
{
    ImGui::GetStyle().FontScaleMain = simple ? 1.2f : 1.0f;
}

void styleCrocElec(ImGuiStyle& style)
{
    ImGui::StyleColorsLight(&style);           // thème clair : lisible au vidéoprojecteur
    style.WindowRounding    = 0.0f;             // l'aspect Windows classique de l'original
    style.FrameRounding     = 0.0f;
    style.GrabRounding      = 0.0f;
    style.TabRounding       = 0.0f;
    style.FrameBorderSize   = 1.0f;
    style.WindowPadding     = ImVec2(10, 10);
    style.FramePadding      = ImVec2(8, 5);
    style.ItemSpacing       = ImVec2(8, 7);
    style.ScrollbarSize     = 16.0f;
    style.WindowTitleAlign  = ImVec2(0.02f, 0.5f);
    const ImVec4 beige(0.925f, 0.914f, 0.847f, 1.0f), beigeFonce(0.85f, 0.835f, 0.76f, 1.0f);
    const ImVec4 bleu(0.19f, 0.42f, 0.77f, 0.35f), bleuFort(0.19f, 0.42f, 0.77f, 0.55f);
    style.Colors[ImGuiCol_WindowBg]           = ImVec4(1, 1, 1, 1);
    style.Colors[ImGuiCol_MenuBarBg]          = beige;
    style.Colors[ImGuiCol_PopupBg]            = ImVec4(1, 1, 1, 1);
    style.Colors[ImGuiCol_TitleBg]            = beige;
    style.Colors[ImGuiCol_TitleBgActive]      = beige;
    style.Colors[ImGuiCol_Tab]                = beigeFonce;
    style.Colors[ImGuiCol_TabDimmed]          = beigeFonce;
    style.Colors[ImGuiCol_TabSelected]        = ImVec4(1, 1, 1, 1);
    style.Colors[ImGuiCol_TabDimmedSelected]  = ImVec4(1, 1, 1, 1);
    style.Colors[ImGuiCol_TabHovered]         = ImVec4(1.0f, 0.97f, 0.85f, 1.0f);
    style.Colors[ImGuiCol_Border]             = ImVec4(0.60f, 0.59f, 0.54f, 1.0f);
    style.Colors[ImGuiCol_Separator]          = ImVec4(0.67f, 0.66f, 0.60f, 1.0f);
    style.Colors[ImGuiCol_ScrollbarBg]        = beige;
    style.Colors[ImGuiCol_Button]             = beige;
    style.Colors[ImGuiCol_ButtonHovered]      = ImVec4(0.97f, 0.96f, 0.91f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive]       = beigeFonce;
    style.Colors[ImGuiCol_Header]             = bleu;
    style.Colors[ImGuiCol_HeaderHovered]      = bleu;
    style.Colors[ImGuiCol_HeaderActive]       = bleuFort;
}

} // namespace

int main(int nbArguments, char** arguments)
{
    glfwSetErrorCallback(erreurGlfw);
    if (!glfwInit()) return 1;

#if defined(__EMSCRIPTEN__)
    // WebGL 1 (OpenGL ES 2) : le plancher des tablettes du collège (§ 8.1).
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE); // net sur écran haute densité
    const char* glsl_version = "#version 100";
#elif defined(__APPLE__)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    const char* glsl_version = "#version 150";
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    const char* glsl_version = "#version 130";
#endif

    const float echelle = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    GLFWwindow* fenetre = glfwCreateWindow((int)(1440 * echelle), (int)(900 * echelle),
                                           "CrocElec — simulateur de circuits électriques", nullptr, nullptr);
    if (!fenetre) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(fenetre);
#ifndef __EMSCRIPTEN__
    if (nbArguments > 1) fichierDepose = arguments[1];
    glfwSetDropCallback(fenetre, [](GLFWwindow*, int n, const char** chemins) { if (n > 0) fichierDepose = chemins[0]; });
#endif
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigDpiScaleFonts = true;
#ifdef __EMSCRIPTEN__
    io.IniFilename = nullptr;        // pas de disque : disposition d'origine à chaque visite
#else
    io.IniFilename = "crocelec-v8.ini";  // la disposition survit à la fermeture
                                     // (suffixe de version : une disposition enregistrée
                                     //  avant l'ajout d'un panneau le laisserait flotter)
#endif

    styleCrocElec(ImGui::GetStyle());
    ImGui::GetStyle().ScaleAllSizes(echelle);
    ImGui::GetStyle().FontScaleDpi = echelle;

    chargerPolice(io);

    ImGui_ImplGlfw_InitForOpenGL(fenetre, true);
#ifdef __EMSCRIPTEN__
    croc::web::preparerAffichage();
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(fenetre, "#canvas"); // suit la taille de la page
#endif
    ImGui_ImplOpenGL3_Init(glsl_version);

    croc::App app;
    croc::exemples()[0].construire(app.circuit);
    app.note("Bienvenue. Choisis un montage dans la Bibliothèque, ou glisse des composants depuis la barre.");
    app.recalculer();
    appliquerEchelleDuMode(app.reglages.modeSimple);

    bool dispositionFaite = false;
    bool afficherApropos = false;
    bool afficherAide = false;
    bool demandeOuvrir = false;
    bool demandeEnregistrer = false;
    bool demandeExport = false;
    // Pas de sélecteur de fichiers natif : une seule zone de saisie, qui se
    // comporte pareil sur les trois plateformes. Le web a le sien (Web.h).
    static char chemin[512] = "montage.croc";

    // Une image de l'interface. Sur le bureau on la répète ; dans un
    // navigateur c'est lui qui l'appelle, une page n'ayant pas le droit de
    // boucler sans rendre la main.
    std::function<void()> image = [&]() {
        glfwPollEvents();
#ifndef __EMSCRIPTEN__
        if (glfwGetWindowAttrib(fenetre, GLFW_ICONIFIED)) { glfwWaitEventsTimeout(0.1); return; }
#endif

        // On ne redessine que s'il y a une raison (§ 8.1) : à pleine vitesse
        // pendant un geste et juste après, 30 images par seconde quand seul le
        // courant bouge, 2 sinon. La batterie de la tablette en dépend.
        {
            static double actifJusqua = 2.0, derniere = -1.0;
            static int lAvant = 0, hAvant = 0;
            const double t = glfwGetTime();
            int l = 0, h = 0;
            glfwGetFramebufferSize(fenetre, &l, &h);
            bool evenement = ImGui::GetCurrentContext()->InputEventsQueue.Size > 0 ||
                             ImGui::GetIO().MouseDown[0] || l != lAvant || h != hAvant;
#ifdef __EMSCRIPTEN__
            evenement = evenement || croc::web::gesteEnAttente();
#endif
            lAvant = l;
            hAvant = h;
            if (evenement) actifJusqua = t + 0.6;
            const bool anime = !app.pause && (app.compteurEnMarche || app.moteurTourne || app.transitoire || app.oscillo.vivant ||
                                              (app.reglages.animerCourant && app.diag.boucleFermee));
            const double attente = (t < actifJusqua ? 0.0 : anime ? 0.030 : 0.5) - (t - derniere);
            if (attente > 0.0) {
#ifndef __EMSCRIPTEN__
                glfwWaitEventsTimeout(attente);
#endif
                return;
            }
            derniere = t;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
#ifdef __EMSCRIPTEN__
        // Un doigt ne survole rien avant d'appuyer. Sans cette précision, il
        // faut deux appuis pour changer d'onglet.
        ImGui::GetIO().AddMouseSourceEvent(croc::web::tactile() ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
#endif
        ImGui::NewFrame();

        if (!app.pause) app.tempsAnim += ImGui::GetIO().DeltaTime;
        app.avancerCompteur(ImGui::GetIO().DeltaTime);
        app.tournerMoteurs(ImGui::GetIO().DeltaTime);
        app.avancerTemps(ImGui::GetIO().DeltaTime);
        croc::sonoriser(app, glfwGetTime());

        const ImGuiID dockspace = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
        if (!dispositionFaite) {
            if (!ImGui::DockBuilderGetNode(dockspace) ||
                ImGui::DockBuilderGetNode(dockspace)->IsEmpty())
                construireDisposition(dockspace, app.reglages.modeSimple, app.reglages.lycee);
            dispositionFaite = true;
        }
#ifdef __EMSCRIPTEN__
        // La tablette a tourné : les panneaux se rangent autrement.
        // Android passe par des tailles intermédiaires : on attend la dernière.
        static bool debout = enHauteur();
        static ImVec2 tailleVue;
        static int stable = 0;
        static bool cadrer = false;
        const ImVec2 taille = ImGui::GetMainViewport()->WorkSize;
        stable = taille.x == tailleVue.x && taille.y == tailleVue.y ? stable + 1 : 0;
        if (taille.x != tailleVue.x) cadrer = true;
        tailleVue = taille;
        if (debout != enHauteur() && stable >= 8) {
            debout = enHauteur();
            construireDisposition(dockspace, app.reglages.modeSimple, app.reglages.lycee);
            stable = 0;
            cadrer = true;
        }
        if (cadrer && stable >= 3) { cadrer = false; app.ajusterVue = true; }
#endif

        // Un montage de TP a besoin d'un panneau du mode complet : on l'ouvre.
        // Le focus attend que les panneaux soient en place.
        if (!app.panneauDemande.empty()) {
            static int attente = 0;
            for (Panneau& p : panneaux)
                if (app.panneauDemande == p.nom || (app.panneauDemande == "Graphique" && p.dessine == croc::panneauReleves))
                    p.visible = true;
            if (app.reglages.modeSimple && std::none_of(std::begin(panneaux), std::end(panneaux), [&](const Panneau& p) {
                    return (p.lycee || p.simple) && app.panneauDemande == p.nom; })) {
                app.reglages.modeSimple = false;
                appliquerEchelleDuMode(false);
                construireDisposition(dockspace, false, app.reglages.lycee);
                app.ajusterVue = true;
            }
            // À gauche les relevés ou la consigne, à droite le panneau demandé :
            // un seul onglet peut passer devant à chaque image.
            if (++attente == 4) ImGui::SetWindowFocus(app.panneauDemande == "Graphique" ? "Relevés" : "Bibliothèque");
            if (attente > 6) {
                ImGui::SetWindowFocus(app.panneauDemande.c_str());
                app.panneauDemande.clear();
                app.ajusterVue = true;
                attente = 0;
            }
        }

        if (ImGui::BeginMainMenuBar()) {
            // Menus de la version française de Crocodile Clips : Fichier,
            // Edition, Affichage, Mesure, Options, Fenêtre, ?.
            croc::Reglages& r = app.reglages;
            const bool choisi = app.selection >= 0;
            if (ImGui::BeginMenu("Fichier")) {
                if (ImGui::MenuItem("Nouveau")) app.nouveau();
                if (ImGui::MenuItem("Ouvrir...", "Ctrl+O")) demandeOuvrir = true;
                ImGui::Separator();
                if (ImGui::MenuItem("Enregistrer", "Ctrl+S")) {
                    if (app.fichierCourant.empty() || finitPar(app.fichierCourant, ".ckt")) demandeEnregistrer = true;
                    else sauver(app, app.fichierCourant);
                }
                if (ImGui::MenuItem("Enregistrer sous...")) demandeEnregistrer = true;
                ImGui::Separator();
                if (ImGui::MenuItem("Exporter une image...", nullptr, false, !app.circuit.elems.empty())) demandeExport = true;
#ifndef __EMSCRIPTEN__
                ImGui::Separator();
                if (ImGui::MenuItem("Quitter")) glfwSetWindowShouldClose(fenetre, 1);
#endif
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Édition")) {
                if (ImGui::MenuItem("Annuler", "Ctrl+Z", false, !app.historique.empty())) app.annuler();
                if (ImGui::MenuItem("Refaire", "Ctrl+Y", false, !app.refaits.empty())) app.refaire();
                ImGui::Separator();
                if (ImGui::MenuItem("Couper", "Ctrl+X", false, choisi)) { app.copier(); app.supprimerSelection(); }
                if (ImGui::MenuItem("Copier", "Ctrl+C", false, choisi)) app.copier();
                if (ImGui::MenuItem("Coller", "Ctrl+V", false, !app.pressePapier.empty())) app.coller();
                if (ImGui::MenuItem("Supprimer", "Suppr", false, choisi)) app.supprimerSelection();
                ImGui::Separator();
                if (ImGui::MenuItem("Tourner", "R", false, choisi)) app.tournerSelection();
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Affichage")) {
                ImGui::MenuItem("Sens du courant", nullptr, &r.animerCourant);
                if (!r.modeSimple)
                    ImGui::MenuItem("Déplacement des électrons", nullptr, &r.sensElectrons, r.animerCourant);
                ImGui::MenuItem("Bulles d'information", nullptr, &r.bulles);
                ImGui::MenuItem("U et I sur les composants", nullptr, &r.afficherValeurs);
                ImGui::MenuItem("Noms des composants", nullptr, &r.afficherNoms);
                ImGui::MenuItem("Pastilles sur les nœuds", nullptr, &r.afficherNoeuds);
                ImGui::MenuItem("Quadrillage", nullptr, &r.afficherGrille);
                ImGui::MenuItem("Son des haut-parleurs et des buzzers", nullptr, &r.son);
                ImGui::Separator();
                if (ImGui::MenuItem("Zoom avant")) app.facteurZoom = 1.25f;
                if (ImGui::MenuItem("Zoom arrière")) app.facteurZoom = 0.8f;
                if (ImGui::MenuItem("Ajuster la vue sur le montage")) app.ajusterVue = true;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Mesure")) {
                if (ImGui::MenuItem("Voltmètre")) app.prendre(croc::Kind::Voltmetre, true);
                if (ImGui::MenuItem("Ampèremètre")) app.prendre(croc::Kind::Amperemetre, false);
                if (r.lycee) ImGui::MenuItem("Oscilloscope de paillasse", nullptr, &app.oscilloOuvert);
                if (!r.modeSimple) {
                    if (ImGui::MenuItem("Multimètre")) app.prendre(croc::Kind::Multimetre, true);
                    ImGui::Separator();
                    if (ImGui::MenuItem("Relever les mesures", "Ctrl+R", false, app.indiceSuivi() >= 0)) app.relever();
                    if (ImGui::MenuItem("Effacer les relevés", nullptr, false, !app.releves.empty())) app.releves.clear();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Options")) {
                ImGui::MenuItem("Pause", nullptr, &app.pause);
                ImGui::MenuItem("Conseils à l'élève", nullptr, &r.conseils);
                ImGui::Separator();
                if (ImGui::MenuItem("Mode simple (élève)", nullptr, r.modeSimple) && !r.modeSimple) {
                    r.modeSimple = true;
                    if (app.enMain == croc::Kind::Multimetre) app.lacher();
                    appliquerEchelleDuMode(true);
                    construireDisposition(dockspace, true, r.lycee);
                }
                if (ImGui::MenuItem("Mode complet (professeur)", nullptr, !r.modeSimple) && r.modeSimple) {
                    r.modeSimple = false;
                    appliquerEchelleDuMode(false);
                    construireDisposition(dockspace, false, app.reglages.lycee);
                }
                ImGui::Separator();
                if (ImGui::BeginMenu("Niveau de la classe")) {
                    const struct { const char* libelle; int niveau; } niveaux[] = {
                        {"6e", 6}, {"5e", 5}, {"4e", 4}, {"3e", 3}, {"Lycée", 2}, {"Tous les composants", 0}};
                    for (const auto& n : niveaux)
                        if ((n.niveau != 2 || r.lycee) && ImGui::MenuItem(n.libelle, nullptr, r.niveau == n.niveau)) r.niveau = n.niveau;
                    ImGui::EndMenu();
                }
                if (ImGui::MenuItem("Mode Lycée (électronique, GBF, condensateur)", nullptr, r.lycee)) {
                    r.lycee = !r.lycee;
                    r.niveau = r.lycee ? 2 : 0;
                    app.lacher();
                    construireDisposition(dockspace, r.modeSimple, r.lycee);
                    app.ajusterVue = true;
                    if (r.lycee) app.note("Mode Lycée : ses montages sont dans la Bibliothèque, avec les panneaux Courbe, Oscilloscope et Tracé.");
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Fenêtre")) {
                for (Panneau& p : panneaux)
                    if (p.existe(r)) ImGui::MenuItem(p.nom, nullptr, &p.visible);
                if (r.lycee) ImGui::MenuItem("Oscilloscope de paillasse", nullptr, &app.oscilloOuvert);
                ImGui::Separator();
                if (ImGui::MenuItem("Plan de travail seul"))
                    for (Panneau& p : panneaux) p.visible = false;
                if (ImGui::MenuItem("Disposition d'origine")) {
                    for (Panneau& p : panneaux) p.visible = p.dessine != croc::panneauProprietes;
                    construireDisposition(dockspace, r.modeSimple, r.lycee);
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("?")) {
                if (ImGui::MenuItem("Sommaire de l'aide", "F1")) afficherAide = true;
                ImGui::Separator();
                if (ImGui::MenuItem("À propos de CrocElec")) afficherApropos = true;
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }

        croc::barreOutils(app);
        croc::barreEtat(app);
        croc::panneauSchema(app);
        for (Panneau& p : panneaux)
            if (p.visible && p.existe(app.reglages)) p.dessine(app);
        if (!app.reglages.lycee) app.oscilloOuvert = false;
        croc::fenetreOscilloscope(app);

        // « CrocElec - [montage.croc] », comme la barre de titre de l'original.
        static std::string titre;
        const std::string voulu = "CrocElec - [" + (app.fichierCourant.empty() ? "Montage1" : app.fichierCourant) + "]";
        if (voulu != titre) { titre = voulu; glfwSetWindowTitle(fenetre, titre.c_str()); }

        {
            const ImGuiIO& clavier = ImGui::GetIO();
            if (ImGui::IsKeyPressed(ImGuiKey_F1)) afficherAide = true;
            if (clavier.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O)) demandeOuvrir = true;
            if (clavier.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_R) && !app.reglages.modeSimple) app.relever();
            if (clavier.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
                if (app.fichierCourant.empty() || finitPar(app.fichierCourant, ".ckt")) demandeEnregistrer = true;
                else sauver(app, app.fichierCourant);
            }
        }

#ifdef __EMSCRIPTEN__
        if (demandeOuvrir) { croc::web::demanderFichier(); demandeOuvrir = false; }
        // La saisie du navigateur : la seule qui ouvre le clavier d'une tablette.
        if (demandeEnregistrer) {
            demandeEnregistrer = false;
            croc::web::demander("enregistrer", "Nom du fichier :",
                                app.fichierCourant.empty() ? "montage.croc" : sansExtension(app.fichierCourant) + ".croc", false);
        }
        {
            std::string nom;
            if (croc::web::reponse("enregistrer", nom) && !nom.empty()) {
                if (nom.size() < 5 || nom.compare(nom.size() - 5, 5, ".croc") != 0) nom += ".croc";
                sauver(app, nom);
            }
        }
        {
            croc::web::Pince p;
            if (croc::web::pincement(p)) {
                app.pincement = true;
                app.pinceFacteur = p.facteur;
                app.pinceCentre = ImVec2(p.x, p.y);
                app.pinceDecalage = ImVec2(p.dx, p.dy);
            }
        }
        // Copie de secours dans le navigateur, si la page est rechargée ou
        // fermée par mégarde. La tablette passant d'un élève à l'autre, on
        // propose la reprise au lieu de l'imposer.
        {
            static std::string secours = croc::web::lireSecours();
            static bool proposer = !secours.empty();
            static double prochaine = 0.0;
            if (proposer) { ImGui::OpenPopup("Montage retrouvé"); proposer = false; }
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            if (ImGui::BeginPopupModal("Montage retrouvé", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextUnformatted("Un montage n'avait pas été terminé sur cet appareil.");
                if (ImGui::Button("Le reprendre")) {
                    std::string erreur;
                    app.memoriser();
                    if (croc::depuisTexte(app.circuit, secours, erreur)) { app.ajusterVue = true; app.montageOuvert(); app.recalculer(); }
                    else app.note("Reprise impossible : " + erreur);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Commencer autre chose")) {
                    croc::web::ecrireSecours("");
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            } else if (ImGui::GetTime() > prochaine && !app.historique.empty()) {
                prochaine = ImGui::GetTime() + 2.0;
                static std::string ecrit;
                const std::string texte = app.circuit.elems.empty() ? "" : croc::versTexte(app.circuit);
                if (texte != ecrit) { croc::web::ecrireSecours(texte); ecrit = texte; }
            }
        }
        std::string nomRecu, contenuRecu;
        if (croc::web::fichierRecu(nomRecu, contenuRecu)) {
            app.ouvrirOctets(contenuRecu, nomRecu);
        }
#else
        if (!fichierDepose.empty()) {
            std::string octets;
            if (lireFichier(fichierDepose, octets)) app.ouvrirOctets(octets, fichierDepose);
            else app.avis = "Fichier introuvable : " + fichierDepose;
            fichierDepose.clear();
        }
#endif
        if (!app.avis.empty() && !ImGui::IsPopupOpen("Ouverture du fichier")) ImGui::OpenPopup("Ouverture du fichier");
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal("Ouverture du fichier", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
            ImGui::TextUnformatted(app.avis.c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::Button("OK") || ImGui::IsKeyPressed(ImGuiKey_Escape)) { app.avis.clear(); ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
        if (demandeOuvrir)      { ImGui::OpenPopup("Ouvrir un montage"); demandeOuvrir = false; }
        if (demandeEnregistrer) {
            if (!app.fichierCourant.empty()) std::snprintf(chemin, sizeof chemin, "%s.croc", sansExtension(app.fichierCourant).c_str());
            ImGui::OpenPopup("Enregistrer le montage");
            demandeEnregistrer = false;
        }

        if (ImGui::BeginPopupModal("Ouvrir un montage", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Chemin du fichier .croc, ou .CKT de Crocodile Clips :");
            ImGui::SetNextItemWidth(420);
            ImGui::InputText("##chemin", chemin, sizeof chemin);
            if (ImGui::Button("Ouvrir")) {
#ifndef __EMSCRIPTEN__
                fichierDepose = chemin;
#endif
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
            ImGui::TextDisabled("Tu peux aussi glisser le fichier sur la fenêtre.");
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Enregistrer le montage", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Enregistrer sous :");
            ImGui::SetNextItemWidth(420);
            ImGui::InputText("##cheminEnr", chemin, sizeof chemin);
            if (ImGui::Button("Enregistrer")) {
                sauver(app, chemin);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (demandeExport) { ImGui::OpenPopup("Exporter le schéma"); demandeExport = false; }
        if (ImGui::BeginPopupModal("Exporter le schéma", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            static char base[512] = "montage";
            static bool mesures = true;
            if (ImGui::IsWindowAppearing() && !app.fichierCourant.empty()) {
                const std::string nom = sansExtension(app.fichierCourant);
                std::snprintf(base, sizeof base, "%s", nom.c_str());
            }
#ifndef __EMSCRIPTEN__
            ImGui::TextUnformatted("Nom du fichier, sans extension :");
            ImGui::SetNextItemWidth(420);
            ImGui::InputText("##base", base, sizeof base);
#endif
            ImGui::Checkbox("Montrer les valeurs mesurées", &mesures);
            ImGui::TextDisabled("À décocher pour une évaluation : U et I disparaissent du schéma.");
            ImGui::Checkbox("Composants sur fond blanc (pour l'imprimante)", &app.exportSansCouleur);
            ImGui::Separator();
            app.masquerMesures = !mesures;
            bool fini = false;
            if (ImGui::Button("PNG"))  { exporterImage(app, base, true);  fini = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Image, pour LibreOffice, Word ou un diaporama");
            ImGui::SameLine();
            if (ImGui::Button("SVG"))  { exporterImage(app, base, false); fini = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dessin vectoriel, modifiable dans Inkscape");
            ImGui::SameLine();
            if (ImGui::Button("Annuler")) fini = true;
            app.masquerMesures = false;
            if (fini) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (afficherAide) { ImGui::OpenPopup("Aide de CrocElec"); afficherAide = false; }
        if (ImGui::BeginPopupModal("Aide de CrocElec", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            contenuAide();
            if (ImGui::Button("Fermer") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (afficherApropos) {
            ImGui::OpenPopup("À propos de CrocElec");
            afficherApropos = false;
        }
        if (ImGui::BeginPopupModal("À propos de CrocElec", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("CrocElec — simulateur de circuits électriques pour le collège");
            ImGui::TextDisabled("Physique-Chimie · cycle 4 · symboles normalisés, unités françaises");
            ImGui::Separator();
            ImGui::TextUnformatted("© 2026 Arnaud Verhille");
            ImGui::TextUnformatted("Logiciel libre sous licence GNU GPL version 3, fourni sans aucune garantie :");
            ImGui::TextUnformatted("tu peux l'utiliser, le partager et le modifier selon cette licence.");
            ImGui::TextUnformatted("Code source : https://github.com/habib256/crocelec");
            ImGui::Separator();
            ImGui::TextDisabled("Avec Dear ImGui (licence MIT), GLFW (zlib) et, sur le web, la police DejaVu.");
            if (ImGui::Button("Fermer")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::Render();
        int largeur = 0, hauteur = 0;
        glfwGetFramebufferSize(fenetre, &largeur, &hauteur);
        glViewport(0, 0, largeur, hauteur);
        glClearColor(0.93f, 0.93f, 0.92f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(fenetre);
    };

#ifdef __EMSCRIPTEN__
    // Ne revient jamais : les variables locales ci-dessus restent vivantes.
    emscripten_set_main_loop_arg([](void* f) { (*static_cast<std::function<void()>*>(f))(); },
                                 &image, 0, true);
#else
    while (!glfwWindowShouldClose(fenetre)) image();
#endif

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(fenetre);
    glfwTerminate();
    return 0;
}
