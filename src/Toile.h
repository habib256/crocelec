// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Toile.h — ce sur quoi on dessine un schéma : l'écran, ou un fichier SVG.
//
// Mêmes noms de fonctions qu'ImDrawList, pour que les symboles ne soient écrits
// qu'une fois : ce que le professeur imprime est exactement ce que l'élève voit.
#pragma once

#include "imgui.h"

#include <string>

namespace croc {

struct Toile {
    explicit Toile(ImDrawList* ecran) : dl(ecran) {}
    explicit Toile(std::string* texteSvg) : svg(texteSvg) {}

    bool bornesSignees = false;    // lycée : marquer la borne COM des appareils, qui affichent un signe
    bool corpsBlancs = false;      // pour l'imprimante : pas de fond vert dans les composants

    void AddLine(ImVec2 a, ImVec2 b, ImU32 col, float ep = 1.0f);
    void AddPolyline(const ImVec2* p, int n, ImU32 col, ImDrawFlags, float ep);
    void AddCircle(ImVec2 c, float r, ImU32 col, int segments = 0, float ep = 1.0f);
    void AddCircleFilled(ImVec2 c, float r, ImU32 col, int segments = 0);
    void AddQuad(ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col, float ep = 1.0f);
    void AddQuadFilled(ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col);
    void AddTriangle(ImVec2 a, ImVec2 b, ImVec2 c, ImU32 col, float ep = 1.0f);
    void AddTriangleFilled(ImVec2 a, ImVec2 b, ImVec2 c, ImU32 col);
    void AddRectFilled(ImVec2 a, ImVec2 b, ImU32 col);
    void AddText(ImVec2 pos, ImU32 col, const char* texte);

private:
    ImU32 fond(ImU32 col) const;
    void polygone(const ImVec2* p, int n, bool ferme, ImU32 fond, ImU32 trait, float ep);

    ImDrawList*  dl  = nullptr;
    std::string* svg = nullptr;
};

inline constexpr ImU32 kColCorps = IM_COL32(40, 230, 70, 255);   // corps vert des composants

} // namespace croc
