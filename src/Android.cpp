// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Android.cpp — l'application Android : fenêtre, doigts, clavier et fichiers.
//
// Fournit Fenetre.h (à la place de GLFW) et Web.h (à la place du navigateur) :
// le reste de CrocElec est celui du web et du bureau. Ce qu'Android ne sait
// faire qu'en Java, saisie et choix d'un fichier, est dans Activite.java.
//
// Le programme tourne dans son propre fil ; Java répond depuis le sien. Ce qui
// passe de l'un à l'autre est dans « courrier », sous verrou.
#include "Fenetre.h"
#include "Son.h"
#include "Web.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_android.h"
#include "backends/imgui_impl_opengl3.h"

#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <jni.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

// main.cpp, compilé avec -Dmain=crocelec_main : Android n'appelle pas main().
int crocelec_main(int nbArguments, char** arguments);

namespace {

constexpr const char* kJournal = "CrocElec";

android_app* appli = nullptr;
bool         arretee = false;        // plus à l'écran
bool         retour = false;         // touche ou geste Retour

EGLDisplay ecran = EGL_NO_DISPLAY;
EGLConfig  reglage = nullptr;
EGLContext contexte = EGL_NO_CONTEXT;
EGLSurface surface = EGL_NO_SURFACE;
bool       imguiBranche = false;

// ImGui compte en « dp » : mêmes tailles que sur le web, quel que soit l'écran.
// Un téléphone est trop étroit pour la barre de menus : tout y est réduit un peu.
constexpr float kLargeurMini = 520.0f;
float densiteEcran = 1.0f, densite = 1.0f;

// Bords couverts par les barres du système ou l'encoche, en pixels.
struct Marges { int gauche = 0, haut = 0, droite = 0, bas = 0; } marges;

struct Courrier {
    std::mutex  verrou;
    Marges      marges;
    bool        reponse = false, fichier = false;
    std::string cle, valeur;
    std::string nom, contenu;
} courrier;

// Gestes, dans le fil du programme seulement.
bool             doigt = true;       // ou stylet ; faux pour une souris
int32_t          premierDoigt = 0;
bool             aDeux = false, pinceFaite = false, pince = false;
float            milieuX = 0, milieuY = 0, ecart = 1;
croc::web::Pince geste;

// ─── Java ─────────────────────────────────────────────────────────────────

JNIEnv* java()
{
    static JNIEnv* env = nullptr;
    if (!env) appli->activity->vm->AttachCurrentThread(&env, nullptr);
    return env;
}

// Les textes passent en octets : les chaînes de JNI ne sont pas du vrai UTF-8.
jbyteArray octets(JNIEnv* env, const std::string& s)
{
    jbyteArray t = env->NewByteArray((jsize)s.size());
    if (t) env->SetByteArrayRegion(t, 0, (jsize)s.size(), (const jbyte*)s.data());
    return t;
}
std::string texte(JNIEnv* env, jbyteArray t)
{
    std::string s(t ? env->GetArrayLength(t) : 0, '\0');
    if (!s.empty()) env->GetByteArrayRegion(t, 0, (jsize)s.size(), (jbyte*)&s[0]);
    return s;
}

// Appelle une méthode d'Activite qui rend un entier ou un booléen (tous deux
// lus comme un entier par l'appelant).
struct Appel {
    JNIEnv*   env = java();
    jobject   activite = appli->activity->clazz;
    jmethodID methode = nullptr;
    Appel(const char* nom, const char* signature)
    {
        env->PushLocalFrame(8);
        methode = env->GetMethodID(env->GetObjectClass(activite), nom, signature);
    }
    ~Appel()
    {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        env->PopLocalFrame(nullptr);
    }
};

// ─── OpenGL ES ────────────────────────────────────────────────────────────

bool creerContexte()
{
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    contexte = eglCreateContext(ecran, reglage, EGL_NO_CONTEXT, version);
    return contexte != EGL_NO_CONTEXT;
}

bool demarrerEgl()
{
    ecran = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(ecran, nullptr, nullptr)) return false;
    const EGLint voulu[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLint n = 0;
    return eglChooseConfig(ecran, voulu, &reglage, 1, &n) && n > 0 && creerContexte();
}

void lacherSurface()
{
    if (surface == EGL_NO_SURFACE) return;
    eglMakeCurrent(ecran, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(ecran, surface);
    surface = EGL_NO_SURFACE;
}

// La puce graphique a tout oublié, au réveil par exemple : textures et
// programmes sont à refaire.
bool refaireContexte()
{
    __android_log_print(ANDROID_LOG_INFO, kJournal, "Contexte OpenGL perdu, refait");
    eglMakeCurrent(ecran, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (imguiBranche) ImGui_ImplOpenGL3_Shutdown();
    eglDestroyContext(ecran, contexte);
    if (!creerContexte() || !eglMakeCurrent(ecran, surface, surface, contexte)) return false;
    if (imguiBranche) ImGui_ImplOpenGL3_Init("#version 100");
    return true;
}

void prendreSurface()
{
    lacherSurface();
    if (!appli->window || ecran == EGL_NO_DISPLAY) return;
    EGLint format = 0;
    eglGetConfigAttrib(ecran, reglage, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(appli->window, 0, 0, format);
    surface = eglCreateWindowSurface(ecran, reglage, appli->window, nullptr);
    if (surface == EGL_NO_SURFACE) return;
    if (!eglMakeCurrent(ecran, surface, surface, contexte) && !(eglGetError() == EGL_CONTEXT_LOST && refaireContexte()))
        lacherSurface();
    if (imguiBranche && surface != EGL_NO_SURFACE) ImGui_ImplAndroid_Init(appli->window);
}

// ─── Évènements ───────────────────────────────────────────────────────────

void lireDensite()
{
    const int32_t d = AConfiguration_getDensity(appli->config);
    densiteEcran = d > 0 && d < ACONFIGURATION_DENSITY_ANY ? d / 160.0f : 1.0f;
}

void commande(android_app*, int32_t c)
{
    switch (c) {
    case APP_CMD_INIT_WINDOW:    prendreSurface(); break;
    case APP_CMD_TERM_WINDOW:    lacherSurface(); break;
    case APP_CMD_CONFIG_CHANGED: lireDensite(); break;
    case APP_CMD_START:          arretee = false; break;
    case APP_CMD_STOP:           arretee = true; break;
    case APP_CMD_RESUME:         croc::suspendreSon(false); break;
    case APP_CMD_PAUSE:          croc::suspendreSon(true); break;
    case APP_CMD_GAINED_FOCUS:
    case APP_CMD_LOST_FOCUS:
        if (imguiBranche) ImGui::GetIO().AddFocusEvent(c == APP_CMD_GAINED_FOCUS);
        break;
    default: break;
    }
}

ImVec2 position(const AInputEvent* e, size_t k)
{
    return ImVec2((AMotionEvent_getX(e, k) - marges.gauche) / densite, (AMotionEvent_getY(e, k) - marges.haut) / densite);
}

// Deux doigts : zoom et déplacement de la vue, cumulés entre deux images.
void pincer(const AInputEvent* e, bool debut)
{
    const ImVec2 a = position(e, 0), b = position(e, 1);
    const float x = (a.x + b.x) / 2, y = (a.y + b.y) / 2, d = std::max(10.0f, std::hypot(a.x - b.x, a.y - b.y));
    if (debut) { milieuX = x; milieuY = y; ecart = d; }
    if (!pince) geste = croc::web::Pince{};
    pince = pinceFaite = aDeux = true;
    geste.facteur *= d / ecart;
    geste.x = milieuX;
    geste.y = milieuY;
    geste.dx += x - milieuX;
    geste.dy += y - milieuY;
    milieuX = x;
    milieuY = y;
    ecart = d;
}

int32_t toucher(const AInputEvent* e)
{
    ImGuiIO& io = ImGui::GetIO();
    const int32_t complete = AMotionEvent_getAction(e), action = complete & AMOTION_EVENT_ACTION_MASK;
    const size_t n = AMotionEvent_getPointerCount(e);

    if (AMotionEvent_getToolType(e, 0) == AMOTION_EVENT_TOOL_TYPE_MOUSE) {
        doigt = false;
        io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
        const ImVec2 p = position(e, 0);
        io.AddMousePosEvent(p.x, p.y);
        if (action == AMOTION_EVENT_ACTION_SCROLL)
            io.AddMouseWheelEvent(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HSCROLL, 0),
                                  AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_VSCROLL, 0));
        const int32_t boutons = action == AMOTION_EVENT_ACTION_CANCEL ? 0 : AMotionEvent_getButtonState(e);
        io.AddMouseButtonEvent(0, boutons & AMOTION_EVENT_BUTTON_PRIMARY);
        io.AddMouseButtonEvent(1, boutons & AMOTION_EVENT_BUTTON_SECONDARY);
        io.AddMouseButtonEvent(2, boutons & AMOTION_EVENT_BUTTON_TERTIARY);
        return 1;
    }

    doigt = true;
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    switch (action) {
    case AMOTION_EVENT_ACTION_DOWN: {
        premierDoigt = AMotionEvent_getPointerId(e, 0);
        aDeux = pinceFaite = false;
        const ImVec2 p = position(e, 0);
        io.AddMousePosEvent(p.x, p.y);
        io.AddMouseButtonEvent(0, true);
        break;
    }
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
        pincer(e, true);
        break;
    case AMOTION_EVENT_ACTION_POINTER_UP:
        aDeux = false;                       // un doigt levé : le suivant repart d'un nouvel écart
        break;
    case AMOTION_EVENT_ACTION_MOVE:
        if (n >= 2) { pincer(e, !aDeux); break; }
        [[fallthrough]];
    case AMOTION_EVENT_ACTION_UP:
        // Après un geste à deux doigts, celui qui reste ne déplace plus rien.
        if (!pinceFaite && AMotionEvent_getPointerId(e, 0) == premierDoigt) {
            const ImVec2 p = position(e, 0);
            io.AddMousePosEvent(p.x, p.y);
        }
        if (action == AMOTION_EVENT_ACTION_UP) io.AddMouseButtonEvent(0, false);
        break;
    case AMOTION_EVENT_ACTION_CANCEL:
        io.AddMouseButtonEvent(0, false);
        break;
    default: break;
    }
    return 1;
}

int32_t touche(const AInputEvent* e)
{
    const int32_t code = AKeyEvent_getKeyCode(e), action = AKeyEvent_getAction(e);
    if (code == AKEYCODE_BACK) {
        if (action == AKEY_EVENT_ACTION_UP && !(AKeyEvent_getFlags(e) & AKEY_EVENT_FLAG_CANCELED)) retour = true;
        return 1;
    }
    if (code == AKEYCODE_VOLUME_UP || code == AKEYCODE_VOLUME_DOWN || code == AKEYCODE_VOLUME_MUTE) return 0;
    ImGui_ImplAndroid_HandleInputEvent(e);
    const int32_t meta = AKeyEvent_getMetaState(e);
    if (action == AKEY_EVENT_ACTION_DOWN && !(meta & (AMETA_CTRL_ON | AMETA_META_ON))) {   // clavier physique
        Appel a("caractere", "(III)I");
        const jint c = a.env->CallIntMethod(a.activite, a.methode, (jint)AInputEvent_getDeviceId(e), (jint)code, (jint)meta);
        if (!a.env->ExceptionCheck() && c >= 32) ImGui::GetIO().AddInputCharacter((unsigned)c);
    }
    return 1;
}

int32_t entree(android_app*, AInputEvent* e)
{
    if (!imguiBranche) return 0;
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) return touche(e);
    return (AInputEvent_getSource(e) & AINPUT_SOURCE_CLASS_POINTER) ? toucher(e) : 0;
}

void pomper(int millisecondes)
{
    android_poll_source* source = nullptr;
    while (ALooper_pollOnce(millisecondes, nullptr, nullptr, (void**)&source) >= 0) {
        if (source) source->process(appli, source);
        if (appli->destroyRequested) return;
        source = nullptr;
        millisecondes = 0;
    }
}

bool visible() { return surface != EGL_NO_SURFACE && !arretee; }

std::string cheminSecours() { return std::string(appli->activity->internalDataPath) + "/secours.croc"; }

} // namespace

// ─── Fenetre.h ────────────────────────────────────────────────────────────

namespace croc::fenetre {

const char* const kBibliotheque = "android_native_app_glue (Apache 2.0)";
std::string fichierDepose;

bool ouvrir()
{
    lireDensite();
    if (!demarrerEgl()) { std::fprintf(stderr, "OpenGL ES 2 absent (EGL 0x%x)\n", (unsigned)eglGetError()); return false; }
    prendreSurface();
    while (!visible() && !appli->destroyRequested) pomper(-1);
    return !appli->destroyRequested;
}

float echelle() { return 1.0f; }

void brancherImGui()
{
    ImGui_ImplAndroid_Init(appli->window);
    ImGui_ImplOpenGL3_Init("#version 100");
    imguiBranche = true;
}

void fermer()
{
    imguiBranche = false;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext();
    lacherSurface();
    eglDestroyContext(ecran, contexte);
    eglTerminate(ecran);
}

bool evenements()
{
    pomper(0);
    while (!visible() && !fermee()) pomper(-1);      // en arrière-plan : aucun calcul
    return !fermee();
}

void attendre(double secondes) { pomper(std::max(1, (int)(secondes * 1000))); }

double temps()
{
    static double origine = 0;
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    const double s = t.tv_sec + t.tv_nsec * 1e-9;
    if (origine == 0) origine = s;
    return s - origine;
}

void taille(int& largeur, int& hauteur)
{
    EGLint l = 0, h = 0;
    eglQuerySurface(ecran, surface, EGL_WIDTH, &l);
    eglQuerySurface(ecran, surface, EGL_HEIGHT, &h);
    largeur = l;
    hauteur = h;
}

void commencerImage()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplAndroid_NewFrame();
    {
        const std::lock_guard<std::mutex> garde(courrier.verrou);
        marges = courrier.marges;
    }
    int l = 0, h = 0;
    taille(l, h);
    densite = std::clamp(std::min(l, h) / kLargeurMini, 0.5f, densiteEcran);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(std::max(1, l - marges.gauche - marges.droite) / densite,
                            std::max(1, h - marges.haut - marges.bas) / densite);
    io.DisplayFramebufferScale = ImVec2(densite, densite);
    io.DeltaTime = std::min(io.DeltaTime, 1.0f);     // au réveil, le montage ne rattrape pas son sommeil

    // Retour ferme ce qui est ouvert, sinon quitte l'écran. Le montage reste en mémoire.
    if (retour) {
        retour = false;
        if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
            ImGui::ClosePopupToLevel(0, true);
            io.AddKeyEvent(ImGuiKey_Escape, true);
            io.AddKeyEvent(ImGuiKey_Escape, false);
        } else {
            Appel a("arrierePlan", "()V");
            a.env->CallVoidMethod(a.activite, a.methode);
        }
    }
}

// ImGui ne dessine que dans la zone dégagée : on décale son image, et la
// couleur de fond remplit les bords.
void presenter()
{
    int l = 0, h = 0;
    taille(l, h);
    ImDrawData* d = ImGui::GetDrawData();
    d->DisplayPos = ImVec2(-marges.gauche / densite, -marges.haut / densite);
    d->DisplaySize = ImVec2((l + 0.25f) / densite, (h + 0.25f) / densite);
    glViewport(0, 0, l, h);
    glClearColor(0.925f, 0.914f, 0.847f, 1.0f);      // le beige de la barre de menus
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(d);
    if (!eglSwapBuffers(ecran, surface)) {
        const EGLint e = eglGetError();
        if (e == EGL_CONTEXT_LOST) { if (!refaireContexte()) lacherSurface(); }
        else if (e == EGL_BAD_SURFACE || e == EGL_BAD_NATIVE_WINDOW) lacherSurface();   // une autre arrive
    }
}

void titre(const std::string&) {}                    // pas de barre de titre
void demanderFermeture() { ANativeActivity_finish(appli->activity); }
bool fermee() { return appli->destroyRequested != 0; }
std::string pilote() { return (const char*)glGetString(GL_VERSION); }

} // namespace croc::fenetre

// ─── Web.h ────────────────────────────────────────────────────────────────

namespace croc::web {

// Un montage va dans le dossier de l'application ; une image ou un tableau,
// destinés à un autre logiciel, là où l'élève le décide.
bool telecharger(const std::string& nom, const std::string& contenu, const char* typeMime)
{
    if (nom.size() < 5 || nom.compare(nom.size() - 5, 5, ".croc") != 0) {
        telechargerOctets(nom, contenu, typeMime);
        return true;
    }
    Appel a("ranger", "([B[B)Z");
    const bool ecrit = a.env->CallBooleanMethod(a.activite, a.methode, octets(a.env, nom), octets(a.env, contenu));
    return !a.env->ExceptionCheck() && ecrit;
}

void telechargerOctets(const std::string& nom, const std::string& contenu, const char* typeMime)
{
    Appel a("exporter", "([B[BLjava/lang/String;)V");
    a.env->CallVoidMethod(a.activite, a.methode, octets(a.env, nom), octets(a.env, contenu), a.env->NewStringUTF(typeMime));
}

void demanderFichier()
{
    Appel a("ouvrir", "()V");
    a.env->CallVoidMethod(a.activite, a.methode);
}

bool fichierRecu(std::string& nom, std::string& contenu)
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    if (!courrier.fichier) return false;
    courrier.fichier = false;
    nom.swap(courrier.nom);
    contenu.swap(courrier.contenu);
    return true;
}

void demander(const std::string& cle, const std::string& question, const std::string& valeur, bool nombre)
{
    Appel a("demander", "([B[B[BZ)V");
    a.env->CallVoidMethod(a.activite, a.methode, octets(a.env, cle), octets(a.env, question), octets(a.env, valeur), (jboolean)nombre);
}

bool reponse(const std::string& cle, std::string& valeur)
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    if (!courrier.reponse || courrier.cle != cle) return false;
    courrier.reponse = false;
    valeur = courrier.valeur;
    return true;
}

bool tactile() { return doigt; }
void preparerAffichage() {}

bool pincement(Pince& p)
{
    if (!pince) return false;
    pince = false;
    p = geste;
    return true;
}

bool gesteEnAttente()
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    const Marges& m = courrier.marges;
    return pince || retour || courrier.reponse || courrier.fichier || m.gauche != marges.gauche || m.haut != marges.haut ||
           m.droite != marges.droite || m.bas != marges.bas;
}

void ecrireSecours(const std::string& texte)
{
    // Écrit à côté puis renommé : jamais de copie à moitié faite.
    const std::string chemin = cheminSecours(), neuf = chemin + ".neuf";
    if (texte.empty()) { std::remove(chemin.c_str()); return; }
    std::ofstream f(neuf, std::ios::binary);
    f << texte;
    f.close();
    if (f) std::rename(neuf.c_str(), chemin.c_str());
}

std::string lireSecours()
{
    std::ifstream f(cheminSecours(), std::ios::binary);
    std::ostringstream t;
    if (f) t << f.rdbuf();
    return t.str();
}

} // namespace croc::web

// ─── Ce que Java envoie (Activite.java), depuis son propre fil ────────────

#define DE_JAVA(nom) extern "C" JNIEXPORT void JNICALL Java_io_github_habib256_crocelec_Activite_##nom

DE_JAVA(marges)(JNIEnv*, jclass, jint gauche, jint haut, jint droite, jint bas)
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    courrier.marges = {gauche, haut, droite, bas};
}

DE_JAVA(reponse)(JNIEnv* env, jclass, jbyteArray cle, jbyteArray valeur)
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    courrier.cle = texte(env, cle);
    courrier.valeur = texte(env, valeur);
    courrier.reponse = true;
}

DE_JAVA(fichierRecu)(JNIEnv* env, jclass, jbyteArray nom, jbyteArray contenu)
{
    const std::lock_guard<std::mutex> garde(courrier.verrou);
    courrier.nom = texte(env, nom);
    courrier.contenu = texte(env, contenu);
    courrier.fichier = true;
}

// ─── Point d'entrée ───────────────────────────────────────────────────────

void android_main(android_app* a)
{
    appli = a;
    a->onAppCmd = commande;
    a->onInputEvent = entree;

    // « --essai » (packaging/android/essayer.sh) : ce que le programme écrit part au journal d'Android.
    bool essai = false;
    {
        Appel appel("essai", "()Z");
        essai = appel.env->CallBooleanMethod(appel.activite, appel.methode);
    }
    const std::string sortie = std::string(a->activity->internalDataPath) + "/essai.txt";
    if (essai) {
        const int f = open(sortie.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0600);
        if (f >= 0) { dup2(f, 1); dup2(f, 2); close(f); }
    }
    std::string nom = "crocelec", option = "--essai";
    char* arguments[] = {&nom[0], &option[0], nullptr};
    const int code = crocelec_main(essai ? 2 : 1, arguments);
    std::fflush(nullptr);
    if (essai) {
        std::ifstream f(sortie);
        for (std::string ligne; std::getline(f, ligne);) __android_log_print(ANDROID_LOG_INFO, kJournal, "%s", ligne.c_str());
        __android_log_print(ANDROID_LOG_INFO, kJournal, "fin de l'essai, code %d", code);
    }
    // Android garde le processus pour la prochaine ouverture, avec toutes ses
    // variables. Un programme neuf à chaque lancement évite les surprises.
    _exit(code);
}
