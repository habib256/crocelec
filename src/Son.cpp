// Son.cpp — sortie audio : Web Audio dans un navigateur, AudioToolbox sur Mac.
// Ailleurs, CrocElec reste muet.
#include "Son.h"
#include "App.h"

#include <algorithm>
#include <cmath>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(__APPLE__)
#include <AudioToolbox/AudioToolbox.h>
#include <mutex>
#endif

namespace croc {
namespace {

#if defined(__EMSCRIPTEN__)

// Un navigateur ne laisse partir le son qu'après un geste : on réessaie à chacun d'eux.
EM_JS(void, js_son, (const float* s, int n, int taux, int repete), {
    var A = window["AudioContext"] || window["webkitAudioContext"];
    if (!A) return;
    var w = window["crocSon"];
    if (!w) {
        w = window["crocSon"] = { "ctx": new A(), "gain": null, "source": null };
        var reveiller = function() { if (w["ctx"]["state"] !== "running") w["ctx"]["resume"](); };
        ["pointerdown", "touchend", "keydown"].forEach(function(e) { document.addEventListener(e, reveiller, true); });
    }
    var ctx = w["ctx"], t = ctx["currentTime"];
    if (ctx["state"] !== "running") ctx["resume"]();
    if (repete && w["source"]) {             // fondu : pas de claquement entre deux boucles
        w["gain"]["gain"]["setTargetAtTime"](0, t, 0.008);
        w["source"]["stop"](t + 0.06);
        w["source"] = null;
    }
    if (!n) return;
    var tampon = ctx["createBuffer"](1, n, taux);
    tampon["getChannelData"](0)["set"](HEAPF32.subarray(s >> 2, (s >> 2) + n));
    var source = ctx["createBufferSource"](), gain = ctx["createGain"]();
    source["buffer"] = tampon;
    source["loop"] = !!repete;
    gain["gain"]["setValueAtTime"](repete ? 0 : 1, t);
    if (repete) gain["gain"]["setTargetAtTime"](1, t, 0.008);
    source["connect"](gain);
    gain["connect"](ctx["destination"]);
    source["start"](t);
    if (repete) { w["source"] = source; w["gain"] = gain; }
});
void jouer(const std::vector<float>& s, bool repete) { js_son(s.data(), (int)s.size(), kTauxSon, repete); }

#elif defined(__APPLE__)

struct Lecteur {
    std::mutex verrou;
    std::vector<float> boucle, ancienne, bref;     // ancienne : elle s'éteint pendant que la nouvelle monte
    std::size_t p = 0, pAncienne = 0, pBref = 0;
    float fondu = 1.0f;
    AudioQueueRef file = nullptr;
    bool echec = false;

    void remplir(float* s, int n)
    {
        const std::lock_guard<std::mutex> garde(verrou);
        for (int k = 0; k < n; ++k) {
            fondu = std::min(1.0f, fondu + 1.0f / (0.02f * kTauxSon));
            float v = 0;
            if (!boucle.empty()) { v += fondu * boucle[p]; p = (p + 1) % boucle.size(); }
            if (!ancienne.empty() && fondu < 1.0f) { v += (1.0f - fondu) * ancienne[pAncienne]; pAncienne = (pAncienne + 1) % ancienne.size(); }
            if (pBref < bref.size()) v += bref[pBref++];
            s[k] = std::clamp(v, -1.0f, 1.0f);
        }
    }
    static void suite(void* moi, AudioQueueRef q, AudioQueueBufferRef b)
    {
        b->mAudioDataByteSize = b->mAudioDataBytesCapacity;
        ((Lecteur*)moi)->remplir((float*)b->mAudioData, (int)(b->mAudioDataByteSize / sizeof(float)));
        AudioQueueEnqueueBuffer(q, b, 0, nullptr);
    }
    void demarrer()
    {
        if (file || echec) return;
        AudioStreamBasicDescription f{};
        f.mSampleRate = kTauxSon;
        f.mFormatID = kAudioFormatLinearPCM;
        f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
        f.mBytesPerPacket = f.mBytesPerFrame = sizeof(float);
        f.mFramesPerPacket = f.mChannelsPerFrame = 1;
        f.mBitsPerChannel = 32;
        echec = AudioQueueNewOutput(&f, suite, this, nullptr, nullptr, 0, &file) != noErr;
        for (int k = 0; k < 3 && !echec; ++k) {
            AudioQueueBufferRef b = nullptr;
            echec = AudioQueueAllocateBuffer(file, 1024 * sizeof(float), &b) != noErr;
            if (!echec) suite(this, file, b);
        }
        echec = echec || AudioQueueStart(file, nullptr) != noErr;
    }
};

void jouer(const std::vector<float>& s, bool repete)
{
    static Lecteur* l = new Lecteur;             // jamais détruit : la file audio s'en sert jusqu'au bout
    {
        const std::lock_guard<std::mutex> garde(l->verrou);
        if (repete) {
            l->ancienne.swap(l->boucle);
            l->pAncienne = l->p;
            l->boucle = s;
            l->p = 0;
            l->fondu = 0.0f;
        } else {
            l->bref = s;
            l->pBref = 0;
        }
    }
    if (!s.empty()) l->demarrer();
}

#else
void jouer(const std::vector<float>&, bool) {}
#endif

// Des volts à l'amplitude : un haut-parleur sature vers 10 V, et l'oreille aussi.
std::vector<float> amplitude(std::vector<float> volts)
{
    for (float& v : volts) v = 0.45f * std::tanh(v / 4.0f);
    return volts;
}

double efficace(const std::vector<float>& s)
{
    double e = 0;
    for (float v : s) e += v * v;
    return s.empty() ? 0.0 : std::sqrt(e / s.size());
}

} // namespace

void sonoriser(App& app, double maintenant)
{
    static std::vector<float> enCours;
    static double prochain = 0.0, uAvant = 0.0;
    static bool buzzerAvant = false;
    double u = 0;
    bool haut = false, buzzer = false;
    for (const Elem& e : app.circuit.elems) {
        if (e.kind == Kind::Boitier && e.modele == Modele::HautParleur) { haut = true; u += e.u; }
        if (e.kind == Kind::Buzzer && e.allume) buzzer = true;
    }
    const bool muet = !app.reglages.son || app.pause;
    auto changer = [&](std::vector<float> s) {
        // La même note : la laisser sonner évite un hoquet.
        const double a = efficace(s), b = efficace(enCours);
        if (s.empty() && enCours.empty()) return;
        if (!s.empty() && std::abs((int)s.size() - (int)enCours.size()) <= 1 && std::fabs(a - b) < 0.03 * b) return;
        enCours = std::move(s);
        jouer(enCours, true);
    };
    if (muet || (!haut && !buzzer)) {
        changer({});
        prochain = 0.0;
        uAvant = u;
        buzzerAvant = false;
        return;
    }
    if (maintenant >= prochain || buzzer != buzzerAvant) {
        prochain = maintenant + 0.25;
        buzzerAvant = buzzer;
        std::vector<float> s = haut ? amplitude(boucleSonore(app.circuit, kTauxSon, 0.025)) : std::vector<float>{};
        if (s.empty() && buzzer) {
            s.resize(kTauxSon / 10);              // 2 300 Hz : 230 périodes exactement
            for (std::size_t k = 0; k < s.size(); ++k) {
                const double x = 6.283185307179586 * 2300.0 * k / kTauxSon;
                s[k] = (float)(0.12 * (std::sin(x) + 0.33 * std::sin(3 * x)));
            }
        }
        changer(std::move(s));
    }
    // Trop lent pour faire une note : on entend la membrane claquer.
    if (enCours.empty() && haut && std::fabs(u - uAvant) > 0.3) {
        std::vector<float> clac(kTauxSon / 60);
        for (std::size_t k = 0; k < clac.size(); ++k) clac[k] = (float)(0.45 * std::tanh((u - uAvant) / 4.0) * std::exp(-(double)k / 60.0));
        jouer(clac, false);
    }
    uAvant = u;
}

} // namespace croc
