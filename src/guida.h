// Motore di guida: decide quanto spingere il joystick e quando scattare, leggendo gli angoli della testa.
// Non dipende dall'hardware, cosi' si puo' provare anche su un computer.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

const int MAX_POSIZIONI = 1500;
enum Stato { FERMO = 0, JOY = 1, VAI = 2, CORSA = 3, PAUSA = 4, FINE = 5 };

struct Asse {
  int minimo = 1;          // spinta minima che muove davvero la testa, imparata sul campo
  int versi = 0;           // quante volte ha oltrepassato il punto
  int ultimoVerso = 0;
  float posPrima = 0, errMin = 1e9f;  // errMin: quanto ci si e' avvicinati finora
  bool fuga = false;       // si allontana invece di avvicinarsi
  uint32_t tPrima = 0, tMosso = 0;

  void nuovo(float pos, uint32_t ms) {
    if (minimo > 1) minimo--;
    versi = 0; ultimoVerso = 0; errMin = 1e9f; fuga = false; posPrima = pos; tPrima = ms; tMosso = ms;
  }
  bool bloccato(uint32_t ms) const { return fuga || ms - tMosso > 4000; }

  // Spinta da -8 a 8. passo = gradi di errore per ogni livello di spinta
  int calcola(float err, float pos, uint32_t ms, int massimo, float passo) {
    float toll = versi > 3 ? 0.15f : 0.05f;
    if (fabsf(err) <= toll) { tPrima = ms; posPrima = pos; tMosso = ms; return 0; }
    if (fabsf(err) < errMin) errMin = fabsf(err);
    if (fabsf(err) > errMin + 3) fuga = true;
    int verso = err > 0 ? 1 : -1;
    if (ultimoVerso && verso != ultimoVerso) versi++;
    ultimoVerso = verso;
    if (ms - tPrima >= 250) {
      if (fabsf(pos - posPrima) < 0.012f) { if (minimo < 8) minimo++; }
      else tMosso = ms;
      posPrima = pos; tPrima = ms;
    }
    int m = 1 + (int)(fabsf(err) / passo);
    if (m > massimo) m = massimo;
    if (m < minimo) m = minimo;
    return verso * (m > 8 ? 8 : m);
  }
};

struct Guida {
  // Ingressi, aggiornati dalla radio
  float az = 0, el = 0;    // gradi: destra e su positivi
  bool collegata = false;
  // Uscite
  int jx = 0, jy = 0;      // da -8 a 8
  bool scatto = false;
  // Stato
  Stato stato = FERMO;
  char msg[96] = "";
  float v8 = 1.1f;         // gradi al secondo a tutta spinta, misurati
  // Piano degli scatti
  float pa[MAX_POSIZIONI], pe[MAX_POSIZIONI];
  int n = 0, k = 0, scattiFatti = 0;
  float attesa = 0.5f, pausaMin = 2.5f, posa = 0;
  int perPosizione = 1, massimo = 8;

 private:
  enum Fase { PARTI, VIAGGIO, ASSESTA, PREMI, ESPONI } fase = PARTI;
  Asse ax, ay;
  float ma = 0, me = 0;
  uint32_t tFase = 0, tScatto = 0, tJoy = 0, tFermo = 0, tContatto = 0, tVel = 0, premiFino = 0;
  float velDa = 0;
  int velTipo = 0, nf = 0, joyX = 0, joyY = 0, maxVai = 8;
  bool scattato = false;

  void dillo(const char *s) { strncpy(msg, s, sizeof msg - 1); msg[sizeof msg - 1] = 0; }
  void mira(float a, float e, uint32_t ms) { ma = a; me = e; ax.nuovo(az, ms); ay.nuovo(el, ms); tFermo = 0; }
  // 1 = arrivata, 0 = in viaggio, -1 = bloccata
  int insegui(uint32_t ms, int maxM) {
    float passo = v8 * 0.12f;
    if (passo < 0.1f) passo = 0.1f;
    jx = ax.calcola(ma - az, az, ms, maxM, passo);
    jy = ay.calcola(me - el, el, ms, maxM, passo);
    if (jx || jy) {
      tFermo = 0;
      if (jx && ax.bloccato(ms)) return -1;
      if (jy && ay.bloccato(ms)) return -1;
      return 0;
    }
    if (!tFermo) tFermo = ms ? ms : 1;
    return ms - tFermo >= 150 ? 1 : 0;
  }
  void misuraVelocita(uint32_t ms) {
    int t = abs(jx) == 8 ? 1 : abs(jy) == 8 ? 2 : 0;
    float p = t == 1 ? az : el;
    if (!t || t != velTipo) { velTipo = t; velDa = p; tVel = ms; return; }
    if (ms - tVel < 600) return;
    float v = fabsf(p - velDa) * 1000 / (ms - tVel);
    if (v > 0.2f) v8 += (v - v8) * 0.4f;
    velDa = p; tVel = ms;
  }

 public:
  void joystick(int x, int y, uint32_t ms) {
    if (stato == CORSA || stato == PAUSA) return;
    if (stato != JOY) msg[0] = 0;
    stato = JOY; joyX = x > 8 ? 8 : x < -8 ? -8 : x; joyY = y > 8 ? 8 : y < -8 ? -8 : y; tJoy = ms;
  }
  void vai(float a, float e, int maxM, uint32_t ms) {
    if (stato == CORSA || stato == PAUSA) return;
    msg[0] = 0; maxVai = maxM < 1 ? 1 : maxM > 8 ? 8 : maxM; stato = VAI; mira(a, e, ms);
  }
  void ferma() { if (stato == JOY || stato == VAI) stato = FERMO; jx = jy = 0; }
  void scattaProva(uint32_t ms) { if (stato != CORSA) premiFino = ms + 150; }
  bool avvia(uint32_t ms) {
    if (!n) return false;
    k = 0; nf = 0; scattiFatti = 0; scattato = false; fase = PARTI; msg[0] = 0; stato = CORSA; tContatto = ms;
    return true;
  }
  void pausa() { if (stato == CORSA) { stato = PAUSA; fase = PARTI; nf = 0; jx = jy = 0; } }
  void riprendi(uint32_t ms) { if (stato == PAUSA) { stato = CORSA; fase = PARTI; msg[0] = 0; tContatto = ms; } }
  void annulla() { if (stato == CORSA || stato == PAUSA) { stato = FERMO; jx = jy = 0; dillo("Sequenza fermata."); } }

  // Riga 1: attesa,pausa minima,posa,scatti per posizione,velocita'. Poi una riga "orizzontale,verticale" per posizione.
  bool leggiPiano(const char *p) {
    if (stato == CORSA || stato == PAUSA) return false;
    float v[5];
    char *f;
    for (int i = 0; i < 5; i++) { v[i] = strtof(p, &f); if (f == p) return false; p = f; if (*p == ',') p++; }
    int c = 0;
    while (c < MAX_POSIZIONI) {
      while (*p == '\r' || *p == '\n' || *p == ' ') p++;
      if (!*p) break;
      float a = strtof(p, &f); if (f == p || *f != ',') return false; p = f + 1;
      float e = strtof(p, &f); if (f == p) return false; p = f;
      if (!isfinite(a) || !isfinite(e) || fabsf(a) > 3600 || fabsf(e) > 90) return false;
      pa[c] = a; pe[c++] = e;
    }
    if (!c) return false;
    auto lim = [](float x, float a, float b) { return x < a ? a : x > b ? b : x; };
    attesa = lim(v[0], 0, 30); pausaMin = lim(v[1], 0, 60); posa = lim(v[2], 0, 120);
    perPosizione = (int)lim(v[3], 1, 9); massimo = (int)lim(v[4], 1, 8); n = c;
    return true;
  }

  // Da chiamare spesso, qualche centinaio di volte al secondo
  void passo(uint32_t ms) {
    scatto = (int32_t)(premiFino - ms) > 0;
    if (collegata) tContatto = ms;
    if (stato == JOY) {
      if (ms - tJoy > 600) { stato = FERMO; jx = jy = 0; }
      else { jx = joyX; jy = joyY; misuraVelocita(ms); }
    } else if (stato == VAI) {
      if (ms - tContatto > 1500) { stato = FERMO; jx = jy = 0; dillo("Ho perso il contatto con la testa."); return; }
      int r = insegui(ms, maxVai);
      misuraVelocita(ms);
      if (r) { stato = FERMO; jx = jy = 0; if (r < 0) dillo("La testa non riesce ad arrivarci: fine corsa o blocco."); }
    } else if (stato == CORSA) {
      if (ms - tContatto > 1500) { pausa(); dillo("Ho perso il contatto con la testa: sequenza in pausa."); return; }
      corsa(ms);
    } else jx = jy = 0;
  }

 private:
  void corsa(uint32_t ms) {
    switch (fase) {
      case PARTI:
        mira(pa[k], pe[k], ms); fase = VIAGGIO;
        break;
      case VIAGGIO: {
        int r = insegui(ms, massimo);
        misuraVelocita(ms);
        if (r < 0) { pausa(); dillo("La testa non riesce ad arrivare a questa posizione: fine corsa o blocco."); }
        else if (r) { fase = ASSESTA; tFase = ms; }
        break;
      }
      case ASSESTA:
        jx = jy = 0;
        if (ms - tFase >= attesa * 1000 && (!scattato || ms - tScatto >= pausaMin * 1000)) {
          premiFino = ms + 150; scatto = true; scattato = true; tScatto = ms; tFase = ms; fase = PREMI;
        }
        break;
      case PREMI:
        jx = jy = 0;
        if (ms - tFase >= 250) fase = ESPONI;
        break;
      case ESPONI:
        jx = jy = 0;
        if (ms - tFase < posa * 1000 + 250) break;
        scattiFatti++;
        if (++nf < perPosizione) { fase = ASSESTA; tFase = ms - (uint32_t)(attesa * 1000); break; }
        nf = 0; fase = PARTI;
        if (++k >= n) stato = FINE;
        break;
    }
  }
};
