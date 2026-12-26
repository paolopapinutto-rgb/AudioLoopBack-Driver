// Prova del cavo fuori dal kernel: g++ -O2 -o prova prove/prova_cavo.cpp && ./prova
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../Source/Main/cavo.h"
static int errori = 0;
static void ok(bool c, const char* t, double v = 0) { printf("%s %s (%g)\n", c ? "OK    " : "ERRORE", t, v); errori += !c; }
static const int F = 8, MS = 48 * F;      // byte per frame, byte al millisecondo
int main() {
    static CAVO c; memset(&c, 0, sizeof c); srand(7);
    std::vector<unsigned char> x(400 * MS), y(400 * MS); unsigned long long n = 0, atteso = 0; int salti = 0, vuoti = 0, latenza = 0; bool via = false;
    auto suona = [&](int ms) { for (int i = 0; i < ms * 48; i++) { unsigned long long v = ++n; memcpy(&x[i * F], &v, 8); } CavoCopiaDentro(&c, x.data(), ms * MS); };
    auto registra = [&](int ms) { CavoCopiaFuori(&c, y.data(), ms * MS); for (int i = 0; i < ms * 48; i++) { unsigned long long v; memcpy(&v, &y[i * F], 8);
        if (!v) { if (via) vuoti++; continue; } if (via && v != atteso) salti++; via = true; atteso = v + 1; } latenza = (int)(n - atteso); };
    // Un'ora: pacchetti da 10 ms, ognuno in ritardo da 0 a 9 ms a caso (il driver recupera al giro dopo).
    CavoNuovoLettore(&c); long ts = 0, tl = 5; for (long t = 10; t < 3600000; t += 10) { long a = t + rand() % 9, b = t + 5 + rand() % 9; bool prima = a <= b;
        if (prima) { suona(a - ts); ts = a; } registra(b - tl); tl = b; if (!prima) { suona(a - ts); ts = a; } }
    ok(salti == 0 && vuoti == 0, "un'ora di audio identico, campione per campione", salti + vuoti); ok(latenza < 48 * 40, "ritardo in ms", latenza / 48.0);
    // Chi suona si ferma e riparte.
    for (int i = 0; i < 5; i++) registra(10); ok(!c.pronto && y[0] == 0, "chi suona si ferma: silenzio"); via = false; for (int i = 0; i < 20; i++) { suona(10); registra(10); } ok(salti == 0 && via, "riparte pulito", salti);
    // Nessuno registra per un po', poi arriva un lettore: niente audio vecchio.
    for (int i = 0; i < 500; i++) suona(10); unsigned long long prima = n; CavoNuovoLettore(&c); via = false; atteso = 0; for (int i = 0; i < 6; i++) { suona(10); registra(10); } unsigned long long primo = atteso - 1; ok(primo > prima, "nuovo lettore: non sente il passato", (double)(primo - prima));
    // Lettore fermo a lungo (PC bloccato): riparte vicino, senza leggere memoria sbagliata.
    for (int i = 0; i < 100; i++) suona(10); registra(10); ok(latenza <= 48 * 16, "lettore rimasto indietro: si rimette in pari", latenza / 48.0);
    suona(400); registra(400); ok(y[0] == 0, "blocco piu' grande del cavo: silenzio, nessun danno"); CavoCopiaDentro(&c, 0, 20 * MS); CavoCopiaDentro(&c, 0, 20 * MS); for (int i = 0; i < 3; i++) { CavoCopiaDentro(&c, 0, 10 * MS); CavoCopiaFuori(&c, y.data(), 10 * MS); } ok(y[100] == 0, "contenuto protetto: silenzio");
    printf(errori ? "\n%d ERRORI\n" : "\nTutto a posto\n", errori); return errori != 0;
}
