// Motore di guida vero, con una testa simulata: usato dalle prove su computer.
#include "../src/guida.h"
#include <cstdio>
#include <deque>
#include <utility>
struct Testa {  // risposta non lineare, inerzia, ritardo, errore di scala
  double x = 0, y = 0, vx = 0, vy = 0, vmax = 1.1, soglia = 1, fineSu = 90;
  std::deque<std::pair<int, int>> coda;
  void passo(int jx, int jy, double dt) {
    coda.push_back({jx, jy});
    if (coda.size() <= 12) return;  // circa 30 ms di ritardo
    auto c = coda.front(); coda.pop_front();
    auto v = [&](int j) { int a = abs(j); return a < soglia ? 0.0 : (j > 0 ? 1 : -1) * vmax * pow(a / 8.0, 1.5); };
    vx += (v(c.first) - vx) * dt / 0.05; vy += (v(c.second) - vy) * dt / 0.05;
    x += vx * dt; y += vy * dt; if (y > fineSu) y = fineSu;
  }
};
static int IX=0,IY=0,SA=0,rotta=0;
static Guida g; static Testa t; static uint32_t ms = 1000; static double resto = 0; static int scatti = 0; static bool prima = false; static bool contatto = true;
extern "C" {
void assi(int a, int b, int c) { IX = a; IY = b; SA = c; }
int quali() { return IX + 2 * IY + 4 * SA; }
void azzera(double vmax, double soglia, double fineSu) { g = Guida(); t = Testa(); t.vmax = vmax; t.soglia = soglia; t.fineSu = fineSu; scatti = 0; contatto = true; }
void contattoSi(int s) { contatto = s; }
void avanti(double sec) {
  for (resto += sec * 1000; resto >= 2.5; resto -= 2.5) {
    static double fr = 0; fr += 2.5; ms += (uint32_t)fr; fr -= (uint32_t)fr;
    g.collegata = contatto;
    if (contatto) { double a = round(t.x * 728) / 728, e = round(t.y * 728) / 728; if (SA) std::swap(a, e); g.az = IX ? -a : a; g.el = IY ? -e : e; }
    g.passo(ms); int jx = IX ? -g.jx : g.jx, jy = IY ? -g.jy : g.jy; if (SA) std::swap(jx, jy); if (rotta) jx = -jx;
    t.passo(g.scatto ? 0 : jx, g.scatto ? 0 : jy, 0.0025);
    if (g.scatto && !prima) scatti++;
    prima = g.scatto;
  }
}
int piano(const char *p) { return g.leggiPiano(p) && g.avvia(ms); }
void joy(int x, int y) { g.joystick(x, y, ms); } void vai(float a, float e, int v) { g.vai(a, e, v, ms); }
void ferma() { g.ferma(); } void scatta() { g.scattaProva(ms); } void pausa() { g.pausa(); } void riprendi() { g.riprendi(ms); } void annulla() { g.annulla(); }
double gaz() { return g.az; } double gel() { return g.el; } double tx() { return t.x; } double ty() { return t.y; } int st() { return g.stato; } int kk() { return g.k; } int nn() { return g.n; } int sc() { return g.scattiFatti; }
double vv() { return g.v8; } const char *msg() { return g.msg; } int nscatti() { return scatti; } uint32_t ora() { return ms; }
void zero() { t.x = t.y = 0; }
}
int main() {
  struct { double v, s; } casi[] = {{1.1, 1}, {1.1, 3}, {6, 1}, {20, 1}, {20, 2}};
  for (auto c : casi) {
    double peggio = 0, tempo = 0; int male = 0;
    azzera(c.v, c.s, 90);
    float mete[][2] = {{5, 0}, {5, 7.5}, {-12.5, 21}, {-12.4, 21}, {0, 0}, {0.5, 0}, {0.5, -0.5}, {12, -20}};
    for (auto &m : mete) {
      vai(m[0], m[1], 8); uint32_t t0 = ms;
      while (st() == VAI && ms - t0 < 120000) avanti(0.01);
      avanti(0.5); double e = fmax(fabs(tx() - m[0]), fabs(ty() - m[1])); peggio = fmax(peggio, e); tempo += (ms - t0) / 1000.0;
      if (st() != FERMO || g.msg[0]) male++;
    }
    printf("vmax %4.1f soglia %.0f: errore massimo %.3f gradi, %3.0f s, falliti %d, velocita' misurata %.2f\n", c.v, c.s, peggio, tempo, male, vv());
  }
  azzera(1.1, 1, 10); vai(0, 20, 8); avanti(60); printf("fine corsa: stato %d, \"%s\"\n", st(), g.msg);
  azzera(6, 1, 90); printf("piano valido %d, ", piano("0.5,2.5,0,3,8\n0,0\n5,0\n5,-5\n")); uint32_t t0 = ms; while (st() == CORSA && ms - t0 < 200000) avanti(0.01);
  printf("stato %d, scatti %d (attesi 9), %.1f s\n", st(), scatti, (ms - t0) / 1000.0);
  printf("piano rotto %d %d %d\n", piano("ciao"), piano("1,2,3,1,8\n5;6\n"), piano("1,2,3,1,8\n"));
  azzera(6, 1, 90); piano("0,0,0,1,8\n0,0\n50,0\n"); avanti(2); contattoSi(0); avanti(3); printf("contatto perso: stato %d, \"%s\"\n", st(), g.msg);
  contattoSi(1); avanti(0.1); riprendi(); avanti(30); printf("ripresa: stato %d\n", st());
  azzera(1.1, 1, 90); joy(8, 0); avanti(2); printf("joystick senza rinnovo: stato %d\n", st());
  for (int q = 0; q < 8; q++) { azzera(6, 1, 90); assi(q & 1, q >> 1 & 1, q >> 2); vai(7, -4, 8); avanti(12); printf("assi %d: guida %.2f %.2f, testa %.2f %.2f, stato %d %s\n", q, g.az, g.el, tx(), ty(), st(), g.msg); }
  assi(0, 0, 0); azzera(6, 1, 90); rotta = 1; vai(10, 0, 8); avanti(20); printf("verso sbagliato: si ferma a %.1f, stato %d, %s\n", tx(), st(), g.msg);
}
