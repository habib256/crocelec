// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// FenetreGlfw.cpp — Fenetre.h par GLFW : macOS, Windows, Linux et web.
#include "Fenetre.h"

#ifdef __EMSCRIPTEN__
#include "Web.h"
#endif

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#endif
#if defined(CROCELEC_GLES)
#define GLFW_INCLUDE_ES2
#endif
#if defined(_WIN32)
#include <windows.h>     // avant GLFW, qui définit sinon les mêmes macros
#endif
#include <GLFW/glfw3.h>

#include <cstdio>

namespace croc::fenetre {
namespace {

GLFWwindow* fenetre = nullptr;
float       grossissement = 1.0f;

#if defined(__EMSCRIPTEN__) || defined(CROCELEC_GLES)
const char* const kGlsl = "#version 100";
#elif defined(__APPLE__)
const char* const kGlsl = "#version 150";
#else
const char* const kGlsl = "#version 130";
#endif

void erreurGlfw(int code, const char* description)
{
    std::fprintf(stderr, "GLFW %d : %s\n", code, description);
}

// Après un double-clic sous Windows, stderr ne va nulle part : sans cette boîte,
// rien ne se passerait sur un poste sans pilote graphique. Pas de boîte si la
// sortie est un fichier ou un tube : personne n'est là pour la fermer.
bool renoncer()
{
#if defined(_WIN32)
    const DWORD sortie = GetFileType(GetStdHandle(STD_ERROR_HANDLE));
    if (sortie != FILE_TYPE_DISK && sortie != FILE_TYPE_PIPE)
        MessageBoxW(nullptr, L"CrocElec n'a pas pu ouvrir sa fenêtre : il lui faut OpenGL 3.0.\n\n"
                             L"Installe le pilote de la carte graphique, ou utilise la version web.",
                    L"CrocElec", MB_OK | MB_ICONERROR);
#endif
    return false;
}

} // namespace

const char* const kBibliotheque = "GLFW (zlib)";
std::string fichierDepose;

bool ouvrir()
{
    glfwSetErrorCallback(erreurGlfw);
#if defined(__APPLE__)
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE);   // ne pas travailler à l'intérieur de CrocElec.app
#endif
    if (!glfwInit()) return renoncer();

#if defined(__EMSCRIPTEN__)
    // WebGL 1 (OpenGL ES 2) : le plancher des tablettes du collège (§ 8.1).
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE); // net sur écran haute densité
#elif defined(CROCELEC_GLES)
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(__APPLE__)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

#ifndef __EMSCRIPTEN__
    // Rattache la fenêtre à crocelec.desktop, donc à son icône (sans effet ailleurs).
    glfwWindowHintString(GLFW_X11_CLASS_NAME, "crocelec");
    glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "crocelec");
#ifdef GLFW_WAYLAND_APP_ID
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "crocelec");
#endif
#endif

    grossissement = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    int largeur = (int)(1440 * grossissement), hauteur = (int)(900 * grossissement);
#ifndef __EMSCRIPTEN__
    // Petit écran (portable en 1366 × 768) : tout l'écran, plutôt qu'une fenêtre qui en déborde.
    if (GLFWmonitor* ecran = glfwGetPrimaryMonitor()) {
        int x = 0, y = 0, l = 0, h = 0;
        glfwGetMonitorWorkarea(ecran, &x, &y, &l, &h);
        const int barre = (int)(40 * grossissement);      // la barre de titre
        if (l > 0 && h > 2 * barre && (l < largeur || h < hauteur + barre)) {
            if (l < largeur) largeur = l;
            if (h < hauteur + barre) hauteur = h - barre;
            glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
        }
    }
#endif
    fenetre = glfwCreateWindow(largeur, hauteur,
                               "CrocElec — simulateur de circuits électriques", nullptr, nullptr);
    if (!fenetre) { glfwTerminate(); return renoncer(); }
    glfwMakeContextCurrent(fenetre);
#ifndef __EMSCRIPTEN__
    glfwSetDropCallback(fenetre, [](GLFWwindow*, int n, const char** chemins) { if (n > 0) fichierDepose = chemins[0]; });
#endif
    glfwSwapInterval(1);
    return true;
}

float echelle() { return grossissement; }

void brancherImGui()
{
    ImGui_ImplGlfw_InitForOpenGL(fenetre, true);
#ifdef __EMSCRIPTEN__
    croc::web::preparerAffichage();
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(fenetre, "#canvas"); // suit la taille de la page
#endif
    ImGui_ImplOpenGL3_Init(kGlsl);
}

void fermer()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(fenetre);
    glfwTerminate();
}

bool evenements()
{
    glfwPollEvents();
#ifndef __EMSCRIPTEN__
    if (glfwGetWindowAttrib(fenetre, GLFW_ICONIFIED)) { glfwWaitEventsTimeout(0.1); return false; }
#endif
    return true;
}

void attendre(double secondes)
{
#ifdef __EMSCRIPTEN__
    (void)secondes;                          // c'est le navigateur qui rappellera
#else
    glfwWaitEventsTimeout(secondes);
#endif
}

double temps() { return glfwGetTime(); }
void   taille(int& largeur, int& hauteur) { glfwGetFramebufferSize(fenetre, &largeur, &hauteur); }

void commencerImage()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
}

void presenter()
{
    int largeur = 0, hauteur = 0;
    taille(largeur, hauteur);
    glViewport(0, 0, largeur, hauteur);
    glClearColor(0.93f, 0.93f, 0.92f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(fenetre);
}

void titre(const std::string& texte) { glfwSetWindowTitle(fenetre, texte.c_str()); }
void demanderFermeture() { glfwSetWindowShouldClose(fenetre, 1); }
bool fermee() { return glfwWindowShouldClose(fenetre); }
std::string pilote() { return (const char*)glGetString(GL_VERSION); }

} // namespace croc::fenetre
