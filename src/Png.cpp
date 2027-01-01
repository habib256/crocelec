// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Png.h"

#include <algorithm>

namespace croc {
namespace {

void entier(std::string& s, std::uint32_t v)
{
    for (int d = 24; d >= 0; d -= 8) s += (char)(v >> d & 255);
}

void bloc(std::string& png, const std::string& type, const std::string& donnees)
{
    entier(png, (std::uint32_t)donnees.size());
    const std::string corps = type + donnees;
    std::uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char o : corps) {
        crc ^= o;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    png += corps;
    entier(png, ~crc);
}

// Compression « deflate » réduite à l'essentiel : codes de Huffman fixes, et
// répétitions cherchées à deux endroits seulement, le pixel d'avant et la ligne
// d'au-dessus. Un schéma est surtout blanc : cela suffit à diviser par cent.
struct Deflate {
    std::string sortie;
    std::uint32_t tampon = 0;
    int nb = 0;

    void bits(std::uint32_t v, int n)               // bit de poids faible d'abord
    {
        tampon |= v << nb;
        for (nb += n; nb >= 8; nb -= 8, tampon >>= 8) sortie += (char)(tampon & 255);
    }
    void code(std::uint32_t v, int n)               // code de Huffman : l'inverse
    {
        std::uint32_t r = 0;
        for (int k = 0; k < n; ++k) r |= (v >> k & 1) << (n - 1 - k);
        bits(r, n);
    }
    void symbole(int s)
    {
        if (s < 144)      code(0x30 + s, 8);
        else if (s < 256) code(0x190 + s - 144, 9);
        else if (s < 280) code(s - 256, 7);
        else              code(0xC0 + s - 280, 8);
    }
    void repetition(int longueur, int distance)     // longueur de 3 à 258
    {
        if (longueur == 258) symbole(285);
        else {
            int s = 257, base = 3, extra = 0;
            for (;; ++s) {
                extra = s < 265 ? 0 : (s - 261) / 4;
                if (longueur < base + (1 << extra)) break;
                base += 1 << extra;
            }
            symbole(s);
            bits((std::uint32_t)(longueur - base), extra);
        }
        int s = 0, base = 1, extra = 0;
        for (;; ++s) {
            extra = s < 4 ? 0 : s / 2 - 1;
            if (distance < base + (1 << extra)) break;
            base += 1 << extra;
        }
        code((std::uint32_t)s, 5);
        bits((std::uint32_t)(distance - base), extra);
    }
};

} // namespace

std::string versPng(const std::vector<std::uint8_t>& rvb, int largeur, int hauteur, int ppp)
{
    const std::size_t ligne = (std::size_t)largeur * 3 + 1;
    std::vector<std::uint8_t> brut;
    brut.reserve(ligne * hauteur);
    for (int y = 0; y < hauteur; ++y) {
        brut.push_back(0);                          // ligne sans filtre
        brut.insert(brut.end(), rvb.begin() + (ligne - 1) * y, rvb.begin() + (ligne - 1) * (y + 1));
    }

    Deflate d;
    d.bits(1, 1);                                   // un seul bloc, codes fixes
    d.bits(1, 2);
    for (std::size_t i = 0; i < brut.size();) {
        std::size_t meilleure = 0, distance = 0;
        for (std::size_t dist : {(std::size_t)3, ligne}) {
            if (i < dist || dist > 32768) continue;
            std::size_t n = 0;
            while (n < 258 && i + n < brut.size() && brut[i + n] == brut[i + n - dist]) ++n;
            if (n > meilleure) { meilleure = n; distance = dist; }
        }
        if (meilleure >= 3) { d.repetition((int)meilleure, (int)distance); i += meilleure; }
        else d.symbole(brut[i++]);
    }
    d.symbole(256);
    d.bits(0, 7);                                   // complète le dernier octet

    std::uint32_t a = 1, b = 0;
    for (std::uint8_t o : brut) { a = (a + o) % 65521; b = (b + a) % 65521; }
    std::string zlib = "\x78\x01" + d.sortie;
    entier(zlib, b << 16 | a);

    std::string png = "\x89PNG\r\n\x1a\n", tete, taille;
    entier(tete, (std::uint32_t)largeur);
    entier(tete, (std::uint32_t)hauteur);
    tete += std::string("\x08\x02\x00\x00\x00", 5); // 8 bits, rouge-vert-bleu
    const std::uint32_t parMetre = (std::uint32_t)(ppp / 0.0254 + 0.5);
    entier(taille, parMetre);
    entier(taille, parMetre);
    taille += '\x01';
    bloc(png, "IHDR", tete);
    bloc(png, "pHYs", taille);
    bloc(png, "IDAT", zlib);
    bloc(png, "IEND", "");
    return png;
}

} // namespace croc
