// Ricerca di pacchetti nRF24 dentro i bit grezzi ascoltati dalla radio.
#pragma once
#include <stdint.h>
#include <string.h>

struct Trovato {
  bool ok;            // pacchetto valido
  bool esb;           // formato con testata di 9 bit
  bool dubbio;        // i dati tornano anche con l'altro formato, spostato di un bit
  uint8_t ind[5];     // indirizzo, nell'ordine in cui viaggia
  uint8_t n;          // byte di dati
  uint8_t dati[32];
  uint8_t lungCampo;  // campo lunghezza dichiarato nella testata
};

static inline uint8_t leggiBit(const uint8_t *b, int i) { return (b[i >> 3] >> (7 - (i & 7))) & 1; }

static uint32_t leggiBits(const uint8_t *b, int da, int n) {
  uint32_t v = 0;
  while (n--) v = v << 1 | leggiBit(b, da++);
  return v;
}

// Prova ogni allineamento e ogni lunghezza: il pacchetto e' valido solo se torna il CRC a 16 bit.
static uint16_t crcPasso(uint16_t crc, uint8_t bit) {
  uint8_t x = bit ^ (crc >> 15);
  crc <<= 1;
  return x ? crc ^ 0x1021 : crc;
}

static Trovato cerca(const uint8_t *b, int bitTot) {
  Trovato t;
  memset(&t, 0, sizeof t);
  for (int s = 0; s <= 16; s++) {
    uint16_t crc = 0xFFFF;
    for (int p = 0; s + p + 16 <= bitTot; p++) {
      bool esb = p >= 57 && (p - 49) % 8 == 0;
      bool semplice = p >= 48 && p % 8 == 0;
      if ((esb || semplice) && crc == leggiBits(b, s + p, 16)) {
        // Un pacchetto ESB puo' sembrare "semplice" un bit prima della fine: in quel caso vale ESB, con dubbio.
        int fineDati = p;
        bool dubbio = false;
        if (semplice && p >= 56 && s + p + 17 <= bitTot && crcPasso(crc, leggiBit(b, s + p)) == leggiBits(b, s + p + 1, 16)) {
          esb = true; dubbio = true; fineDati = p + 1;
        }
        int ini = esb ? 49 : 40, n = (fineDati - ini) / 8;
        bool uguali = true;  // scarta gli indirizzi tutti uguali, tipici del rumore
        for (int i = 0; i < 5; i++) {
          t.ind[i] = leggiBits(b, s + i * 8, 8);
          if (t.ind[i] != t.ind[0]) uguali = false;
        }
        if (n <= 32 && !uguali) {
          t.ok = true;
          t.esb = esb;
          t.dubbio = dubbio;
          t.n = n;
          t.lungCampo = esb ? leggiBits(b, s + 40, 6) : 0;
          for (int i = 0; i < n; i++) t.dati[i] = leggiBits(b, s + ini + i * 8, 8);
          return t;
        }
      }
      crc = crcPasso(crc, leggiBit(b, s + p));
    }
  }
  return t;
}
