// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// OuvertureMac.mm — double-clic sur un .croc ou un .ckt dans le Finder.
//
// macOS ne donne pas le fichier en argument : il envoie un évènement, que GLFW
// ignore. On ajoute à son délégué la méthode qui manque, et le fichier suit le
// même chemin que s'il était glissé sur la fenêtre.
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

#include <GLFW/glfw3.h>

#include <string>

namespace {

std::string enAttente;      // au lancement, l'évènement arrive avant la fenêtre
bool remisePrevue = false;

void remettre()
{
    remisePrevue = false;
    if (enAttente.empty()) return;
    // Sans fenêtre, glfwInit() n'est peut-être pas fini : ne rien demander à GLFW.
    GLFWwindow* fenetre = NSApp.windows.count > 0 ? glfwGetCurrentContext() : nullptr;
    GLFWdropfun depot = fenetre ? glfwSetDropCallback(fenetre, nullptr) : nullptr;
    if (!depot) {           // fenêtre pas encore prête
        remisePrevue = true;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ remettre(); });
        return;
    }
    glfwSetDropCallback(fenetre, depot);
    const std::string chemin = enAttente;
    enAttente.clear();
    const char* chemins[] = { chemin.c_str() };
    depot(fenetre, 1, chemins);
    glfwPostEmptyEvent();
}

void ouvrirFichiers(id, SEL, NSApplication* appli, NSArray<NSString*>* fichiers)
{
    if (fichiers.count > 0) enAttente = fichiers.firstObject.fileSystemRepresentation;
    [appli replyToOpenOrPrint:NSApplicationDelegateReplySuccess];
    if (!remisePrevue) remettre();
}

// Avant main(), donc avant que glfwInit() n'installe son délégué.
__attribute__((constructor)) void preparer()
{
    @autoreleasepool {
        // Les arguments de la ligne de commande sont déjà lus par main().
        [NSUserDefaults.standardUserDefaults registerDefaults:@{ @"NSTreatUnknownArgumentsAsOpen" : @"NO" }];
        if (Class delegue = objc_getClass("GLFWApplicationDelegate"))
            class_addMethod(delegue, @selector(application:openFiles:), (IMP)ouvrirFichiers, "v@:@@");
    }
}

} // namespace
